# Card Shuffler & Dealer

A 3D printed machine that shuffles a deck, rotates to face each player, and deals cards, all controlled from a phone app.

> Items marked **(guess)** are first-pass assumptions to be confirmed before buying parts or writing code.

## Repo layout

| Folder | What goes there |
| --- | --- |
| `cad/source/` | Editable CAD files (Fusion 360 / FreeCAD / OnShape exports) |
| `cad/stl/` | Printable STL/3MF files, one per part |
| `firmware/` | ESP32 firmware (Arduino framework) |
| `app/` | Flutter phone app for Android and iPhone, talks to the machine over Bluetooth LE |
| `docs/` | Protocol spec (`protocol.md`), wiring (`wiring.md`), assembly notes |

## How it works (planned)

The full design is in the [design spec](https://claude.ai/artifact/WnUG9TPTJNSawfJu4AZDf3).

1. **Shuffle (random-slot carousel):** one input bin feeds cards one at a time into a rotating drum with 52 slots. Before each card, the ESP32 picks a random empty slot and turns the drum there, so one pass gives a fully random order.
2. **Rotate:** the dealer turret sits on a bearing and is turned by a stepper through a printed gear, so it can face any seat. Seats are spread around a full circle (up to 15 players) or across an arc in front of the machine (up to 8 players).
3. **Deal:** a feed roller pushes one card from the drum into a pair of fast spinning wheels that throw it to the seat. A break-beam sensor confirms each card left.

## Shopping list (first pass)

Prices are USD and checked on 2026-12-13 where a source is linked; the rest are **approximate** typical prices for generic parts from Amazon or AliExpress. Nothing is bought yet. Part choices follow the design spec and are still **(guess)** unless marked confirmed.

| # | Part | Qty | Job | Price range (USD, line total) | Notes |
| --- | --- | --- | --- | --- | --- |
| 1 | ESP32 DevKitC (ESP32-WROOM-32) | 1 | Brain, Bluetooth LE, random numbers | 8–15 | Confirmed. A 2-pack gives a spare |
| 2 | NEMA 17 stepper motor | 2 | Carousel drum, dealer turret | 26–54 | [SparkFun](https://www.sparkfun.com/stepper-motor-with-cable.html) $26.95 each; generic 2-packs are cheaper |
| 3 | TMC2209 stepper driver | 2 | Quiet, precise stepper control | 15–30 | [5-pack ~$30](https://ebay.com/itm/283968986977); 5-packs are the common unit |
| 4 | N20 6 V gear motor (~100–300 RPM) | 2 | Pull a card from the input bin; push a card out of its slot | 10–15 | Sold in packs of 2–10 |
| 5 | DRV8833 dual motor driver | 1 | Drives both N20 motors | 3–6 | |
| 6 | 130-size DC motor + MOSFET module | 1 each | Card-throwing wheels | 5–8 | |
| 7 | Rubber tires / O-rings (~20 mm) | 1 pack | Grip on feed and throw wheels | 5–8 | |
| 8 | IR break-beam sensor pair, 3 mm | 4 | Card present, card passed, jam detect | 11.80 | [Adafruit 2167](https://www.adafruit.com/products/2167) $2.95 each |
| 9 | Hall sensor (A3144) + small magnets | 2 | Home position for drum and turret | 6–8 | |
| 10 | 12 V 3 A wall adapter + barrel jack | 1 | Main power | 10–22 | [Pololu 1774](https://pololu.com/product/1774) $21.95; generic ~$10 |
| 11 | Buck converter, 12 V to 5 V | 1 | Powers the ESP32 | 3–6 | |
| 12 | Push button + LED | 1 each | Start/stop without a phone | 2 | |
| 13 | Bearings: ~100 mm lazy-susan + 608 bearings | 1 + 2 | Turret and drum | 8–12 | |
| 14 | M3 screws, nuts, heat-set inserts | 1 kit | Assembly | 12–20 | |
| 15 | PLA or PETG filament | 1 kg | Printed parts (drum is the biggest, ~20 cm) | 15–25 | Needs a printer bed of at least 220 mm |
| 16 | Wires, JST/Dupont connectors, perfboard, 100 µF capacitors | — | Wiring | 10–15 | |

**Estimated total: about $150 to $260.** A budget of **about $200** covers a mostly generic build, plus 10–15% for spares and the parts that break during testing. Choosing name-brand parts (SparkFun, Pololu, Adafruit) puts it near the top of the range.

**Not included:** the 3D printer, tools (soldering iron, multimeter), and a slip ring (not needed if the turret turns less than one full circle).

## Command protocol

See [`docs/protocol.md`](docs/protocol.md). Short version: the app sends short text commands like `LAYOUT CIRCLE 4`, `DEAL 5`, `ROTATE 90`, and the machine replies with `OK`, `ERR ...` or progress events.

## Status

Planning stage. No parts bought yet, nothing printed or wired.

**Decided:** ESP32, Bluetooth LE, app for Android and iPhone (Flutter), up to 15 players in a full circle, or up to 8 players in an arc.
**Decided:** random-slot carousel shuffle, one 52-card deck, mostly poker.\n**Still open:** card size (poker 63 × 88 mm assumed), exact motor choices, printer bed size, budget.
