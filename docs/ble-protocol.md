# Bluetooth protocol

The dealer advertises as **CardDealer** with one custom BLE service. Everything is plain
UTF-8 text, so you can also drive it by hand with a free BLE tool such as **nRF Connect**
(Android and iPhone) before the app is built.

| What | UUID | Properties |
|---|---|---|
| Service | `415296a3-932f-4c93-9121-587a403b78af` | |
| Command (phone to dealer) | `1f76101a-2e74-451f-a517-d5d93c265bc6` | write |
| Status (dealer to phone) | `38b95b54-ca7d-4e08-aff1-f9611d934641` | read, notify |

## Commands

Send one command per write. Case does not matter.

| Command | Meaning |
|---|---|
| `MODE CIRCLE` | Seats evenly spaced around 360°, up to 15 players |
| `MODE ARC` | Seats spread across an arc in front of the dealer, up to 8 players |
| `PLAYERS n` | Number of players (1–15 circle, 1–8 arc) |
| `ARC deg` | Arc width in degrees, 60–270 (arc mode only) |
| `CARDS n` | Cards per player for `DEAL`, 1–52 |
| `DEAL` | Deal `CARDS` rounds, one card per seat per round, starting at seat 1 |
| `ONE n` | Deal a single card to seat `n` |
| `HOME` | Find the home sensor again |
| `STOP` | Stop everything right away |
| `STATUS` | Ask for a `STATE` line |
| `ROTATE deg` | Jog the turret by -360..360 degrees (setup and testing) |

Settings can only change while the dealer is idle. The app sends `MODE`, `PLAYERS`, `ARC`
and `CARDS` before every `DEAL`, so the dealer always uses what the screen shows.

## Replies (status notifications)

```
STATE FEEDING dealt=7/20 seat=3 mode=CIRCLE players=4 arc=180 cards=5 homed=1
ERR card jammed in slot
```

States: `IDLE`, `HOMING`, `MOVING`, `FEEDING`, `DONE`, `STOPPED`, `ERROR`.
A `STATE` line is sent whenever the state changes, after every card, and after a setting changes.

## Seat layout

Seat 1 is the direction the turret faces after homing (adjust `HOME_OFFSET_DEG`).

* **Circle:** seat *i* is at `360 × (i−1) / players`, going clockwise.
* **Arc:** seats are spread evenly from `−arc/2` (left) to `+arc/2` (right), centred on home. With one player the seat is straight ahead.

Without a slip ring the turret never turns more than one full turn either way from home,
so the wires to the feed motor can't wind up. When it reaches that limit it swings back the
other way. If you add a slip ring, set `TURRET_WIND_LIMIT_DEG` to `0` and it always takes
the shortest path.
