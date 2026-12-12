# Wiring and parts (first guesses)

No parts have been bought yet. Everything here is a **suggested starting point**, picked
because it is cheap, common and easy to use with an ESP32. Change `firmware/src/config.h`
if you choose differently.

The parts list in the main README is the shopping list. Drop-in swaps that need no code changes: an A4988 or TMC2208 instead of the TMC2209, and a TB6612FNG instead of the DRV8833 (tie its PWMA and STBY pins high and use AIN1/AIN2 as below).

## Suggested parts

| Job | Part (guess) | Why |
|---|---|---|
| Brain | ESP32 DevKit V1 (38 pin) | Bluetooth LE built in, works with Arduino and PlatformIO |
| Turret rotation | NEMA 17 stepper, 1.8° | Strong and precise enough to point at 15 seats |
| Stepper driver | TMC2209 module (STEP/DIR mode) | Very quiet; an A4988 also works with the same pins |
| Turret gearing | Printed 15T pinion on the motor, 60T ring on the turret (1:4, from the design spec) | More torque and finer positioning |
| Card feed | N20 geared DC motor, 6 V, ~300 rpm, with a rubber tyre | Small enough to ride on the turret |
| Feed driver | DRV8833 dual H-bridge module | Runs the N20 both ways (reverse pulse stops double-feeds) |
| Card sensor | IR break-beam pair (3 mm or 5 mm) across the exit slot | Confirms each card actually left, catches jams and an empty deck |
| Home sensor | A3144 hall sensor + 6×2 mm magnet | Tells the turret where seat 1 is at power-up |
| Power | 12 V 2 A supply + LM2596 or MP1584 buck converter to 5 V | 12 V for the stepper, 5 V for ESP32 and feed motor |
| Wires to turret | Slip ring (optional, 6 wire) | Lets the turret spin forever. Without it the firmware limits travel to one turn each way |

## Pin map (ESP32 DevKit)

| ESP32 pin | Goes to | Notes |
|---|---|---|
| GPIO26 | TMC2209 STEP | |
| GPIO27 | TMC2209 DIR | |
| GPIO25 | TMC2209 EN | LOW = motor on |
| GPIO32 | DRV8833 AIN1 | PWM |
| GPIO33 | DRV8833 AIN2 | PWM |
| GPIO14 | IR receiver output | internal pull-up, LOW = beam blocked |
| GPIO13 | A3144 output | internal pull-up, LOW = magnet present |
| GPIO2 | on-board LED | lit while a phone is connected |
| 5V / VIN | buck converter 5 V out | also DRV8833 VM and IR emitter (with resistor) |
| GND | common ground | all modules share ground |

TMC2209: VM to 12 V, VIO to 3.3 V. Set the current limit (Vref) for your motor before running.
Microstepping is assumed to be 1/16 (`MICROSTEPS` in `config.h`).

## Things to check once the parts arrive

1. Send `HOME` then `ROTATE 90` from nRF Connect and measure: if the turret turns a different
   amount, fix `TURRET_GEAR_RATIO` or `MICROSTEPS`.
2. Point seat 1 where you want it and set `HOME_OFFSET_DEG`.
3. Feed single cards and tune `FEED_PWM_FORWARD` and the `FEED_*` timings until you get
   exactly one card every time.
