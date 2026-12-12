# Dealer firmware (ESP32)

Turns the dealing turret to each seat and feeds one card at a time. Commands arrive as
plain text over Bluetooth LE (Nordic UART Service) or USB serial, as described in
[`docs/protocol.md`](../docs/protocol.md).

**Status:** prototype, not yet run on hardware. Pins, gear ratio, speeds and timings are
placeholders marked `[GUESS]` in [`src/config.h`](src/config.h). Parts and pin map:
[`docs/wiring.md`](../docs/wiring.md).

## What it does

* `LAYOUT CIRCLE <p>`: up to 15 seats evenly around 360°.
* `LAYOUT ARC <p> <span>`: up to 8 seats spread across an arc in front of the dealer.
* `DEAL <n> [start]`: deals round by round, one card per seat, and reports `CARD <seat> <count>` after each one.
* `ONE <seat>`: one card to one seat.
* An IR sensor at the exit slot confirms each card. No card in time gives `ERR E5` (out of cards), a card stuck in the slot gives `ERR E4` (jam).
* Homes automatically before the first deal using a hall sensor.
* Without a slip ring the turret stays within one turn either way of home, so the feed motor wires can't wind up. With a slip ring, set `TURRET_WIND_LIMIT_DEG` to `0`.
* `SHUFFLE` answers `ERR E1` until the shuffler exists.

## Build and flash

Install [PlatformIO](https://platformio.org/install) (the VS Code extension is easiest), then:

```
cd firmware
pio run -t upload       # build and flash the ESP32
pio device monitor      # watch replies and type commands
```

Before the app is ready you can test with **nRF Connect** (free, iPhone and Android):
connect to `CardDealer`, open the UART service and send `HOME`, `LAYOUT CIRCLE 4`, `DEAL 2`.

## Logic tests

Seat angles, turret path planning and command parsing are plain C++ and run on any PC:

```
cd firmware
g++ -std=c++17 -Isrc src/dealer_logic.cpp host_test/test_dealer_logic.cpp -o t && ./t
```
