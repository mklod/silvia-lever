/*
 * Configuration file for Silvia Lever Coffee Machine
 * Hardware revision: dual PT1000, dual heaters, dual 3-way valves, NAU7802 scale
 * Adjust pin assignments and calibration values to match your wiring.
 */

#ifndef CONFIG_H
#define CONFIG_H

// ─── Pump ────────────────────────────────────────────────────────────────────
#define POT_PIN         A0   // Potentiometer for manual pump speed control
#define PUMP_PWM_PIN     9   // PWM output to pump motor driver
#define PUMP_ENA_PIN     3   // Optoisolator enable — HIGH to pass PWM to motor driver

// ─── Heaters (two separate SSRs) ─────────────────────────────────────────────
#define HEATER_BREW_PIN  15  // Thermoblock SSR (brew / PID) — pin 15 IS PWM-capable
#define HEATER_STEAM_PIN 16  // Steam boiler SSR (on/off thermostat). NOTE: Teensy
                             // 4.0 pin 16 is NOT PWM-capable (PWM pins: 0–15,
                             // 18–19, 22–25, 28–29, 33–39). The boiler is on/off
                             // anyway, so firmware drives it with digitalWrite —
                             // analogWrite() on pin 16 is a silent no-op.

// ─── 3-Way Valves ────────────────────────────────────────────────────────────
// VALVE1 (VALVE_PUMP): de-energised → pump → thermoblock (default, heaviest duty)
//                      energised    → pump → boiler (intermittent steam use)
// VALVE2 (VALVE_THERMOBLOCK): energised    → thermoblock → portafilter manifold
//                             de-energised → thermoblock → drain (pressure relief)
//
// Both valves chosen so the most-used state is de-energised — saves coil power
// and heat. V2 is energised only during brewing/flushing through portafilter.
// V1 is energised only when steaming/filling boiler.
#define VALVE_PUMP_PIN         21  // VALVE1 — routes pump to thermoblock (LOW) vs boiler (HIGH)
#define VALVE_THERMOBLOCK_PIN  20  // VALVE2 — routes thermoblock outlet to drain (LOW) vs portafilter (HIGH)

// ─── PT1000 Temperature Sensors (SPI via MAX31865) ───────────────────────────
// MOSI / MISO / CLK are shared; each sensor has its own CS pin.
#define PT1000_MOSI     11
#define PT1000_MISO     12
#define PT1000_CLK      13
#define PT1000_BREW_CS  10   // Thermoblock PT1000 chip-select
#define PT1000_STEAM_CS  6   // Steam boiler PT1000 chip-select

// PT1000 calibration — verify RREF matches the resistor on your MAX31865 board.
// PT1000 boards typically use a 4.3 kΩ reference resistor (10× the PT100 value).
#define RREF     4300.0   // Reference resistor (Ω) — adjust to your board
#define RNOMINAL 1000.0   // PT1000 nominal resistance at 0°C

// ─── Pressure Sensor (ADS1115 via I2C) ───────────────────────────────────────
#define I2C_SDA         18
#define I2C_SCL         19
#define ADS1115_ADDRESS 0x48

// Pressure sensor voltage→bar mapping (auto-calibrated zero at startup)
#define V_ZERO  0.0    // Zero-pressure voltage — overwritten during setup()
#define V_MAX   4.5    // Full-scale voltage (V)
#define P_MIN   0.0    // Minimum pressure (bar)
#define P_MAX   16.0   // Maximum pressure (bar)

// ─── Scale (NAU7802 via I2C, shares bus with ADS1115) ────────────────────────
#define NAU7802_ADDRESS 0x2A   // Fixed I2C address of NAU7802
// Single calibration factor — tune with a known weight after assembly
#define SCALE_CALIB     420.0  // Placeholder; update after calibration

// ─── Default Temperature Setpoints ───────────────────────────────────────────
#define DEFAULT_BREW_TEMP   93.0   // Thermoblock target (°C)
#define DEFAULT_STEAM_TEMP 121.11  // Steam boiler target (°C) = 250 °F

// ─── Brew Thermoblock PID ─────────────────────────────────────────────────────
// Tune these after testing on the real machine.
// Tuning note (2026-04-23): Kp dropped from 30 → 8 after observing major
// overshoot at first hot test. At Kp=30 the output saturates at 100 % duty
// until error < 8.5 °C — guarantees overshoot given thermoblock lag. Kp=8
// saturates until error < 32 °C (i.e. the last third of warm-up is
// PID-modulated). Next step once behaviour settles: relay-feedback autotune.
#define PID_KP   8.0   // Proportional gain
#define PID_KI   0.5   // Integral gain
#define PID_KD   5.0   // Derivative gain

// ─── Steam Boiler Thermostat ─────────────────────────────────────────────────
#define STEAM_HYSTERESIS  2.0   // Switch off when within 2°C of target; on when 2°C below
// Boiler holds steamTemp + this overshoot. Banks thermal margin so the boiler
// is still at usable steam temp after coasting (thermoblock-priority ticks)
// through a 30–60 s shot. See HEATING.md §5.
#define STEAM_PREHEAT_OVERSHOOT 5.0

// ─── Auto-Prime ──────────────────────────────────────────────────────────────
// Priming runs until the user confirms overflow via the UI (PRIME_DONE command).
// The safety timeout below is a watchdog only — it stops the pump if the UI
// never sends confirmation (e.g. disconnected). Set generously.
#define PRIME_SAFETY_TIMEOUT_MS  120000   // 2 minutes hard abort

// ─── Flush / Prime auto-stop (one-tap routine ops) ───────────────────────────
// Measured from 3 months of session logs (post-50%-PWM-cap era): the cup-warm
// flush runs 11–18 s (median ~15); the boiler prime tap lands 12–15 s after
// start (median ~13, and that includes seeing overflow + reaction time). With
// these, one tap starts the op and the firmware stops it at the routine
// duration — convenience AND the safety cap that keeps a phantom-touch or
// dead-UI flush from running forever. 0 disables. Runtime-tunable without a
// reflash via SET_FLUSH_AUTO_MS / SET_PRIME_AUTO_MS — the UI pushes the
// values from settings.json (flush_auto_s / prime_auto_s) on connect.
#define FLUSH_AUTO_STOP_MS  15000
#define PRIME_AUTO_STOP_MS  12000   // live-tuned from 14 s (2026-12-03, user test)

// ─── Heater PWM ──────────────────────────────────────────────────────────────
// Used by the steam boiler thermostat (PID drives brew heater directly).
#define HEATER_PWM_FULL  255

// ─── Pump PWM ────────────────────────────────────────────────────────────────
// Max pump speed for priming/flushing. Use 254 (not 255) to ensure Teensy 4.0
// outputs actual PWM edges — analogWrite(pin, 255) produces constant HIGH
// which some motor drivers don't respond to.
#define PUMP_PWM_FULL  254

// Quiet cap for the open-loop full-speed states (FLUSHING + both PRIMING
// fills): 50% of full. Spectrogram analysis (2026-08-19) found the dominant
// noise is gear-mesh orders (7–16x shaft) amplified by a ~650–1000 Hz
// structural resonance; at 50% the mesh fundamentals sit below that band.
// (65% still clipped its lower edge.) Costs fill/flush time, removes the
// whine. Manual pot control and the brew pressure loops keep full range.
#define PUMP_PWM_QUIET 127

// Manual-drive zero deadband (pot counts, 0–255 scale ≈ 4%). At/below this the
// pump is forced OFF, overriding the bumpless handover offset. Without it,
// (a) pot-zero after a takeover still ran the pump at the residual offset, and
// (b) a few counts of pot/ADC offset put 0.2–0.3 V on SPEED_IN — the region
// where the Fluid-o-Tech driver runs its 300 rpm floor instead of stopping.
#define POT_ZERO_DEADBAND 10

// ─── Auto Pre-Infusion (BREWING sub-state machine) ───────────────────────────
// Auto-brew sub-state machine (Stage 0 — slew-rate-limited single-loop):
//   PREINFUSE: closed-loop PI to PREINFUSE_TARGET_BAR (1.0 bar). Exits on the
//              first of: PREINFUSE_END_WEIGHT_G in cup OR PREINFUSE_MAX_MS.
//   RAMP/HOLD: ONE PI(D) loop, ONE set of gains, ONE feedforward base. The
//              setpoint slowly slews from the preinfuse target up to
//              BREW_TARGET_BAR at BREW_SLEW_RATE bar/sec, then holds. The
//              integrator naturally adapts to whatever PWM the current puck
//              needs — no per-phase BASE_PWM, no integrator surgery, no
//              bumpless math. Slow setpoint avoids the pump→pressure transport
//              lag that previously caused HOLD overshoot.
//   The RAMP / HOLD distinction below is telemetry-only (UI shows which sub-
//   phase we're in). The controller does not change behavior at the boundary.
#define PREINFUSE_TARGET_BAR     1.0f   // bar setpoint — gentle wetting
#define PREINFUSE_END_WEIGHT_G   1.0f   // exit when scale ≥ this (first drips), OR
#define PREINFUSE_MAX_MS         10000  // hard ceiling on PREINFUSE duration. Prevents
                                        // a choked / dosed-too-tight puck from holding
                                        // 1 bar forever — first of (weight, time) wins.
#define PREINFUSE_BASE_PWM       60     // feed-forward — ~minimum to start flow
#define PREINFUSE_KP             30.0f
#define PREINFUSE_KI             5.0f
#define PREINFUSE_KD             0.0f
#define PREINFUSE_MIN_PWM        30
#define PREINFUSE_MAX_PWM        180

#define BREW_TARGET_BAR          9.0f   // final OPV-limited line pressure
#define BREW_SLEW_RATE           0.8f   // bar/sec — 1.0→9.0 in ~10 s. Lower
                                        // = gentler/safer. Higher → approaches
                                        // the dead-time-induced overshoot regime.
// Manual takeover: if the pump pot is rotated more than this many PWM units
// away from where it was at brew start, the auto loop hands over to the pot
// with a bumpless offset (no pressure crash on transition). 25/254 ≈ 10 %
// of pot range — deliberate gesture, not noise. Tune lower if pot is finer.
#define MANUAL_TAKEOVER_DELTA    25
#define BREW_BASE_PWM            80     // small feed-forward; integrator does the work
#define BREW_KP                  20.0f
#define BREW_KI                  6.0f
#define BREW_KD                  10.0f  // small D-term — slow setpoint, modest dP/dt
#define BREW_MIN_PWM             30
#define BREW_MAX_PWM             254
// D-term low-pass filter time constant (sec). Smooths dP/dt to prevent
// noise from the pressure sensor whipping the pump. ~0.2 s is a balance
// between responsiveness to real pressure changes and noise rejection.
#define PUMP_D_FILTER_TAU        0.2f
// Anti-windup clamp on the pump pressure integrator (units = bar·sec).
// Bounds the I-term contribution at PUMP_PI_INTEGRAL_MAX × Ki PWM units.
// At Ki=6 this caps the I contribution at ±300 PWM, which already saturates
// the 0–254 range — so the clamp mainly limits how fast the integrator can
// recover from a pressure spike.
#define PUMP_PI_INTEGRAL_MAX     50.0f

// ─── Cold Test Mode ───────────────────────────────────────────────────────────
// Uncomment to disable both SSRs completely for dry / water-flow-only testing.
// All other logic (valves, pump, sensors, serial) runs normally.
// Runtime `heatersEnabled` (default OFF, tap `HEAT` in debug row to enable)
// now provides the same safety at runtime, so this is usually left off.
// #define COLD_TEST_MODE

// ─── Scale-only debug ─────────────────────────────────────────────────────────
// Temporarily disables PT1000, ADS1115, and pot reads in updateSensors() to
// isolate NAU7802 scale noise. Comment out for normal operation.
// #define SCALE_ONLY_DEBUG

// ─── Timing Intervals (milliseconds) ─────────────────────────────────────────
#define TEMP_READ_INTERVAL      500   // Both PT1000s read every 500 ms
#define PRESSURE_READ_INTERVAL  130   // ADS1115 pressure read interval
// Scale read pacing: removed — main loop polls scale.available() and consumes
// samples as the chip produces them at NAU7802_SPS_20 (one every 50 ms).
#define TELEMETRY_INTERVAL      100   // DATA: packet send interval

// ─── Serial Communication ─────────────────────────────────────────────────────
#define SERIAL_BAUD 115200

// ─── Safety Limits ───────────────────────────────────────────────────────────
#define MAX_BREW_TEMP   105.0   // Firmware hard-limit for thermoblock
#define MAX_STEAM_TEMP  160.0   // Firmware hard-limit for steam boiler
#define MIN_TEMP         10.0   // Minimum plausible temperature (fault detect)

#endif // CONFIG_H
