# Card Shuffler & Dealer

A 3D printed machine that shuffles a deck, rotates to face each player, and deals cards, all controlled from a phone app.

> Items marked **(guess)** are first-pass assumptions to be confirmed before buying parts or writing code.

## Repo layout

| Folder | What goes there |
| --- | --- |
| `cad/source/` | Editable CAD files (Fusion 360 / FreeCAD / OnShape exports) |
| `cad/stl/` | Printable STL/3MF files, one per part |
| `firmware/` | Microcontroller code (PlatformIO project, ESP32 + Arduino framework **(guess: framework)**) |
| `app/` | Phone app for Android and iPhone that talks to the machine over Bluetooth LE |
| `docs/` | Protocol spec, wiring diagram, assembly notes |

## How it works (planned)

1. **Shuffle:** two input bins feed cards with rubber rollers into a shared tray, alternating randomly (riffle-style).
2. **Rotate:** the dealer head sits on a turntable driven by a stepper, so it can point at any seat. Seats are spread around a full circle (up to 15 players) or across an arc in front of the machine (up to 8 players).
3. **Deal:** a single feed roller pushes one card out of the bottom of the stack; a sensor confirms each card left.

## Bill of materials (first pass)

| # | Part | Qty | Purpose | Approx. cost (USD) | Notes |
| --- | --- | --- | --- | --- | --- |
| 1 | ESP32 dev board (ESP32-WROOM-32 / DevKitC) | 1 | Brain + Bluetooth LE + Wi-Fi | 6–10 | Confirmed |
| 2 | NEMA 17 stepper motor | 1 | Turntable rotation | 10–15 | **(guess)** 28BYJ-48 is a cheaper, slower option |
| 3 | A4988 or TMC2208 stepper driver | 1 | Drives the NEMA 17 | 3–8 | TMC2208 is quieter |
| 4 | N20 geared DC motor (≈100–300 RPM) | 3 | Two shuffle feeders + one deal roller | 4–6 each | **(guess)** RPM to be tuned |
| 5 | TB6612FNG dual motor driver | 2 | Drives the N20 motors | 3–5 each | |
| 6 | Rubber feed tires / O-rings (≈20 mm) | 3–4 | Grip cards on rollers | 5 (pack) | |
| 7 | IR break-beam or TCRT5000 sensor | 2 | Count dealt cards, detect empty tray | 2–4 each | |
| 8 | Hall sensor (A3144) + small magnet | 1 | Turntable home position | 2 | **(guess)** limit switch also works |
| 9 | 608 bearing or lazy-susan bearing (~100 mm) | 1 | Turntable | 3–8 | |
| 10 | 12 V 2 A power supply + DC barrel jack | 1 | Power for steppers/motors | 8–12 | **(guess)** voltage depends on motors |
| 11 | Buck converter (12 V → 5 V) | 1 | Power the ESP32 | 2–4 | |
| 12 | M3 screws, nuts, heat-set inserts | kit | Assembly | 10 | |
| 13 | PLA or PETG filament | ~500 g | Printed parts | 10–15 | |
| 14 | Wires, JST connectors, perfboard | — | Wiring | 5–10 | |

**Estimated total:** roughly 90–140 USD **(guess)**, excluding the printer.

## Command protocol

See [`docs/protocol.md`](docs/protocol.md). Short version: the app sends short text commands like `SHUFFLE`, `DEAL 5 4`, `ROTATE 90`, and the machine replies with `OK`, `ERR ...` or progress events.

## Status

Planning stage. No parts bought yet, nothing printed or wired.

**Decided:** ESP32, Bluetooth LE, app for Android and iPhone, up to 15 players in a full circle, or up to 8 players in an arc.
**Still open:** card size, motor choices, app framework.
