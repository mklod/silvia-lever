#!/usr/bin/env python3
# Last modified: 2026-12-03--1402
"""One-shot self-test for touch_blackbox.py: creates a synthetic MT
touchscreen via uinput (needs sudo), waits for the blackbox rescan to pick it
up, emits one 120 ms contact at abs (123,456) — maps to an empty top-left
dead zone of the UI — then exits. Expect in touch_events.log:
  WATCH ... 'blackbox-selftest' mt=True
  TOUCH blackbox-selftest slot=0 dur=~120ms down=(123,456) up=(123,456)
"""
import time

from evdev import UInput, AbsInfo, ecodes as e

cap = {
    e.EV_KEY: [e.BTN_TOUCH],
    e.EV_ABS: [
        (e.ABS_MT_SLOT, AbsInfo(0, 0, 9, 0, 0, 0)),
        (e.ABS_MT_TRACKING_ID, AbsInfo(0, 0, 65535, 0, 0, 0)),
        (e.ABS_MT_POSITION_X, AbsInfo(0, 0, 4095, 0, 0, 0)),
        (e.ABS_MT_POSITION_Y, AbsInfo(0, 0, 4095, 0, 0, 0)),
        (e.ABS_X, AbsInfo(0, 0, 4095, 0, 0, 0)),
        (e.ABS_Y, AbsInfo(0, 0, 4095, 0, 0, 0)),
    ],
}
ui = UInput(cap, name="blackbox-selftest")
print("synthetic device up; waiting out the blackbox rescan interval...")
time.sleep(5)
ui.write(e.EV_ABS, e.ABS_MT_SLOT, 0)
ui.write(e.EV_ABS, e.ABS_MT_TRACKING_ID, 77)
ui.write(e.EV_ABS, e.ABS_MT_POSITION_X, 123)
ui.write(e.EV_ABS, e.ABS_MT_POSITION_Y, 456)
ui.write(e.EV_KEY, e.BTN_TOUCH, 1)
ui.syn()
time.sleep(0.12)
ui.write(e.EV_ABS, e.ABS_MT_TRACKING_ID, -1)
ui.write(e.EV_KEY, e.BTN_TOUCH, 0)
ui.syn()
time.sleep(0.3)
ui.close()
print("done — device removed")
