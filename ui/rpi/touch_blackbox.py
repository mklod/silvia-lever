#!/usr/bin/env python3
# Last modified: 2026-12-03--1402
"""Raw-touch black box — forensic logger for the phantom-touch investigation.

Logs every contact the touch panel physically reports (down time, duration,
down/up coordinates), independently of the UI: a passive evdev reader with no
grab, so the UI receives everything exactly as before. This log is ground
truth for "did the panel physically report a touch when that command fired?"
— diff it against the UI session log's CMD_SENT / TOUCH_GUARD lines.

Interpretation of the next ghost event:
  raw touch logged here + CMD_SENT in UI log  -> hardware phantom touch
  CMD_SENT in UI log, nothing logged here     -> software-side (Qt/QML) bug
  pump ran, neither log has anything          -> firmware/electrical (ruled
                                                 out so far by code audit)

Also logs device disappear/reappear (USB re-enumeration of the WCH touch
controller is itself evidence) and contacts held >5 s (stuck-touch failure).

Runs as systemd service touch-blackbox.service (User=gram, Restart=always).
Log: ~/silvia-lever/ui/source/logs/touch/touch_events.log (rotating 2MB x 5).
"""

import logging
import os
import select
import time
from logging.handlers import RotatingFileHandler

import evdev
from evdev import ecodes

LOG_DIR = os.path.expanduser("~/silvia-lever/ui/source/logs/touch")
LONG_HOLD_S = 5.0     # contact held longer than this logs a LONGHOLD warning
RESCAN_S = 3.0        # how often to look for (re)appearing touch devices

os.makedirs(LOG_DIR, exist_ok=True)
log = logging.getLogger("touch")
log.setLevel(logging.INFO)
_handler = RotatingFileHandler(os.path.join(LOG_DIR, "touch_events.log"),
                               maxBytes=2_000_000, backupCount=5)
# Same asctime format as the UI session log so the two merge/diff cleanly.
_handler.setFormatter(logging.Formatter("%(asctime)s - %(levelname)s - %(message)s"))
log.addHandler(_handler)


class SlotTracker:
    """Tracks contacts on one device. MT type-B (slots/tracking ids) when the
    device has it, BTN_TOUCH+ABS_X/Y single-touch fallback otherwise."""

    def __init__(self, name, has_mt):
        self.name = name
        self.has_mt = has_mt
        self.slot = 0
        self.slots = {}          # slot -> contact dict
        self.st = None           # single-touch fallback contact

    @staticmethod
    def _contact(t):
        return {"down": t, "x": None, "y": None, "dx": None, "dy": None,
                "long": False}

    def _close(self, slot, t):
        c = self.slots.pop(slot, None)
        if c is None:
            return
        dur = (t - c["down"]) * 1000.0
        log.info("TOUCH %s slot=%d dur=%.0fms down=(%s,%s) up=(%s,%s)",
                 self.name, slot, dur, c["dx"], c["dy"], c["x"], c["y"])

    def feed(self, ev):
        t = ev.timestamp()
        if self.has_mt:
            if ev.type == ecodes.EV_ABS:
                if ev.code == ecodes.ABS_MT_SLOT:
                    self.slot = ev.value
                elif ev.code == ecodes.ABS_MT_TRACKING_ID:
                    if ev.value >= 0:
                        self.slots[self.slot] = self._contact(t)
                    else:
                        self._close(self.slot, t)
                elif ev.code == ecodes.ABS_MT_POSITION_X:
                    c = self.slots.get(self.slot)
                    if c is not None:
                        c["x"] = ev.value
                        if c["dx"] is None:
                            c["dx"] = ev.value
                elif ev.code == ecodes.ABS_MT_POSITION_Y:
                    c = self.slots.get(self.slot)
                    if c is not None:
                        c["y"] = ev.value
                        if c["dy"] is None:
                            c["dy"] = ev.value
        else:
            if ev.type == ecodes.EV_KEY and ev.code == ecodes.BTN_TOUCH:
                if ev.value:
                    self.st = self._contact(t)
                elif self.st is not None:
                    c, self.st = self.st, None
                    dur = (t - c["down"]) * 1000.0
                    log.info("TOUCH %s dur=%.0fms down=(%s,%s) up=(%s,%s)",
                             self.name, dur, c["dx"], c["dy"], c["x"], c["y"])
            elif ev.type == ecodes.EV_ABS and self.st is not None:
                if ev.code == ecodes.ABS_X:
                    self.st["x"] = ev.value
                    if self.st["dx"] is None:
                        self.st["dx"] = ev.value
                elif ev.code == ecodes.ABS_Y:
                    self.st["y"] = ev.value
                    if self.st["dy"] is None:
                        self.st["dy"] = ev.value

    def tick(self, t):
        contacts = list(self.slots.items()) + ([(-1, self.st)] if self.st else [])
        for s, c in contacts:
            if c and not c["long"] and t - c["down"] > LONG_HOLD_S:
                c["long"] = True
                log.warning("LONGHOLD %s slot=%d held %.1fs at (%s,%s)",
                            self.name, s, t - c["down"], c["x"], c["y"])


def is_touch_device(dev):
    return ecodes.BTN_TOUCH in dev.capabilities().get(ecodes.EV_KEY, [])


def main():
    log.info("touch-blackbox start pid=%d", os.getpid())
    devs = {}        # fd -> (InputDevice, SlotTracker)
    bypath = {}      # /dev/input/eventN -> fd
    last_scan = 0.0

    while True:
        now = time.time()

        if now - last_scan >= RESCAN_S:
            last_scan = now
            for path in evdev.list_devices():
                if path in bypath:
                    continue
                try:
                    d = evdev.InputDevice(path)
                except OSError:
                    continue
                if not is_touch_device(d):
                    d.close()
                    continue
                absc = [a[0] if isinstance(a, tuple) else a
                        for a in d.capabilities().get(ecodes.EV_ABS, [])]
                has_mt = ecodes.ABS_MT_TRACKING_ID in absc
                devs[d.fd] = (d, SlotTracker(d.name.strip() or path, has_mt))
                bypath[path] = d.fd
                log.info("WATCH %s '%s' mt=%s", path, d.name, has_mt)

        if not devs:
            time.sleep(RESCAN_S)
            continue

        readable, _, _ = select.select(list(devs), [], [], 1.0)
        for fd in readable:
            d, trk = devs[fd]
            try:
                for ev in d.read():
                    trk.feed(ev)
            except OSError:
                log.warning("DEVICE LOST %s — possible USB re-enumeration",
                            trk.name)
                for p in [p for p, f in bypath.items() if f == fd]:
                    bypath.pop(p, None)
                devs.pop(fd, None)
                try:
                    d.close()
                except OSError:
                    pass

        t = time.time()
        for _, trk in devs.values():
            trk.tick(t)


if __name__ == "__main__":
    main()
