// Last modified: 2026-12-03--1402
// Touch plausibility guard (S4 of the phantom-touch safeguards).
//
// Phantom touches from the capacitive panel (WCH USB controller) have started
// the pump unattended 2-3 times. This singleton gates START actions only —
// anything that begins pumping/heating (FLUSH, PRIME, STEAM, brew start,
// replay, autotune). STOP actions are never guarded: nothing may ever sit
// between the user and stopping the machine.
//
// Two tests, both invisible to a real finger:
//  - min contact time: phantom contacts are typically 1-2 panel scan frames
//    (<35 ms); a deliberate human tap is 80-150 ms. Starts need >= minPressMs.
//  - storm lockout: >= stormCount presses scattered > stormSpreadPx within
//    stormWindowMs reads as a phantom burst, not a hand — starts are then
//    refused for stormLockoutMs. Rapid same-spot taps (temp/dose steppers)
//    never trigger it because their spread is ~0.
//
// Every rejection is logged to the session log (TOUCH_GUARD lines) so it can
// be diffed against the raw-touch black box (touch_blackbox.py).
pragma Singleton
import QtQuick

QtObject {
    id: guard

    // Wired by the root window: function(msg) -> controller.logTouchGuard(msg)
    property var logFn: null

    property int minPressMs: 60
    property int stormWindowMs: 700
    property int stormCount: 3
    property int stormSpreadPx: 200
    property int stormLockoutMs: 2000

    property var _presses: []
    property double _lockedUntil: 0

    // Fed by the root PointHandler with every press anywhere on screen.
    function notePress(x, y) {
        var now = Date.now()
        var keep = []
        for (var i = 0; i < _presses.length; i++)
            if (now - _presses[i].t < stormWindowMs) keep.push(_presses[i])
        keep.push({ t: now, x: x, y: y })
        _presses = keep
        if (keep.length >= stormCount) {
            var minx = 1e9, maxx = -1e9, miny = 1e9, maxy = -1e9
            for (var j = 0; j < keep.length; j++) {
                var p = keep[j]
                if (p.x < minx) minx = p.x
                if (p.x > maxx) maxx = p.x
                if (p.y < miny) miny = p.y
                if (p.y > maxy) maxy = p.y
            }
            if (maxx - minx > stormSpreadPx || maxy - miny > stormSpreadPx) {
                _lockedUntil = now + stormLockoutMs
                _log("TOUCH_GUARD storm: " + keep.length + " scattered presses in "
                     + stormWindowMs + "ms — start-actions locked " + stormLockoutMs + "ms")
            }
        }
    }

    // Verdict for a guarded START action. pressMs = measured contact duration.
    function allowStart(pressMs, what) {
        if (pressMs < minPressMs) {
            _log("TOUCH_GUARD rejected " + what + ": contact " + Math.round(pressMs)
                 + "ms < " + minPressMs + "ms (phantom-like)")
            return false
        }
        if (Date.now() < _lockedUntil) {
            _log("TOUCH_GUARD rejected " + what + ": storm lockout active")
            return false
        }
        return true
    }

    function _log(msg) { if (logFn) logFn(msg) }
}
