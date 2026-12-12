// Hardware configuration.
//
// Nothing has been bought yet, so EVERY value marked [GUESS] is a placeholder
// chosen for a typical ESP32 DevKit (38-pin) build. Change them to match the
// parts you actually wire up. See docs/wiring.md for the reasoning.
#pragma once

// ---------------- BLE ----------------
#define BLE_DEVICE_NAME "CardDealer"
// Nordic UART Service (NUS) UUIDs, as in docs/protocol.md. The phone app uses the
// same values (app/lib/protocol.dart). nRF Connect's UART screen also works with these.
#define BLE_SERVICE_UUID "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define BLE_RX_UUID      "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"  // phone -> dealer, write
#define BLE_TX_UUID      "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"  // dealer -> phone, notify

// ---------------- Turret stepper ----------------
// [GUESS] NEMA 17 stepper on a TMC2209 driver in STEP/DIR mode (quiet, cheap).
#define PIN_TURRET_STEP   26
#define PIN_TURRET_DIR    27
#define PIN_TURRET_ENABLE 25   // active LOW on TMC2209 / A4988
#define TURRET_INVERT_DIR false

#define MOTOR_FULL_STEPS_PER_REV 200   // [GUESS] standard 1.8 degree NEMA 17
#define MICROSTEPS               16    // [GUESS] set by MS1/MS2 pins on the driver
#define TURRET_GEAR_RATIO        4.0f  // 1:4 per the design spec, e.g. printed 15T pinion driving a 60T ring gear
#define STEPS_PER_TURRET_REV (MOTOR_FULL_STEPS_PER_REV * MICROSTEPS * TURRET_GEAR_RATIO)

#define TURRET_MAX_SPEED_DEG_S  270.0f  // [GUESS] 9600 steps/s, near AccelStepper's comfortable limit
#define TURRET_ACCEL_DEG_S2    1440.0f  // [GUESS]
#define TURRET_HOMING_DEG_S      90.0f

// Wires to the feed motor on the turret twist as it turns. Without a slip ring,
// keep the turret within this many degrees either side of home.
// Set to 0 if you fit a slip ring (then it always takes the shortest way).
#define TURRET_WIND_LIMIT_DEG 360.0f   // [GUESS] assumes enough slack for one turn each way

// ---------------- Home sensor ----------------
// [GUESS] A3144 hall sensor on the base, small magnet on the turret. Reads LOW at home.
#define PIN_HOME_SENSOR  13
#define HOME_ACTIVE_LEVEL LOW
#define HOME_OFFSET_DEG  0.0f   // angle from the sensor to "seat 1 / straight ahead"

// ---------------- Card feed ----------------
// [GUESS] N20 geared DC motor (6 V, ~300 rpm) with a rubber wheel, driven by a DRV8833.
#define PIN_FEED_IN1 32
#define PIN_FEED_IN2 33
#define FEED_PWM_FORWARD 230   // 0-255  [GUESS]
#define FEED_PWM_REVERSE 160   // brief reverse pulse to hold back the next card

// [GUESS] IR break-beam (or TCRT5000) across the card exit slot. Reads LOW when blocked.
#define FEED_SENSOR_ENABLED   true
#define PIN_CARD_SENSOR       14
#define CARD_SENSOR_BLOCKED   LOW

// Timings in milliseconds [GUESS] - tune with real cards.
#define FEED_LEADING_TIMEOUT_MS  1500  // no card seen this long -> deck empty or stuck
#define FEED_TRAILING_TIMEOUT_MS 1000  // card still in the slot this long -> jam
#define FEED_REVERSE_MS            60
#define FEED_SETTLE_MS            120
#define FEED_BLIND_RUN_MS         300  // used only when FEED_SENSOR_ENABLED is false

// ---------------- Misc ----------------
#define PIN_STATUS_LED 2   // on-board LED on most DevKits
