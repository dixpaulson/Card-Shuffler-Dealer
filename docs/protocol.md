# Command protocol (v0, draft)

Plain-text, one command per line, ending in `\n`. Easy to type by hand over a serial monitor for testing, and the same strings are sent by the app.

**Transport:** Bluetooth LE using the Nordic UART Service (NUS) pattern: the app writes commands to an RX characteristic and subscribes to a TX characteristic for replies. USB serial at 115200 baud accepts the same commands for debugging.

## Commands (app → machine)

| Command | Meaning | Example |
| --- | --- | --- |
| `SHUFFLE [passes]` | Riffle-shuffle the deck. `passes` defaults to 3 **(guess)**, max 10. Replies `ERR E1` until the shuffler hardware exists. | `SHUFFLE 4` |
| `LAYOUT CIRCLE <p>` | Set `p` seats spread evenly around a full circle. `p` = 2–15. | `LAYOUT CIRCLE 6` |
| `LAYOUT ARC <p> <span>` | Set `p` seats spread evenly across an arc of `span` degrees centered on the front of the machine. `p` = 2–8, `span` = 30–270. | `LAYOUT ARC 5 180` |
| `DEAL <n> [start]` | Deal `n` cards to each seat in the current layout, round-robin, starting at seat `start` (default 1). Refused if `n × seats` is more than the cards left. | `DEAL 5` |
| `ONE <seat>` | Rotate to `seat` in the current layout and deal a single card there. | `ONE 3` |
| `ROTATE <deg>` | Turn the dealer head to an absolute angle, 0–359 degrees. 0 = home. | `ROTATE 90` |
| `HOME` | Find the home position with the hall sensor and reset angle to 0. | `HOME` |
| `STOP` | Stop every motor at once and cancel the current job. | `STOP` |
| `STATUS` | Ask for the current state. | `STATUS` |

Seat angles (0° = straight ahead, clockwise positive):
- **Circle:** seat `k` is at `(k-1) * 360 / p`.
- **Arc:** seat `k` is at `-span/2 + (k-1) * span / (p-1)`, so the end seats sit at the edges of the arc.

The layout stays set until changed. The default after power-on is `LAYOUT CIRCLE 4` **(guess)**. A later version could let the app set custom seat angles.

## Replies (machine → app)

| Reply | When |
| --- | --- |
| `OK <command>` | Command accepted and started. |
| `DONE <command>` | Command finished. |
| `ERR <code> <text>` | Command refused or failed. |
| `CARD <seat> <count>` | Sent after each card is dealt, so the app can show progress. |
| `STATE <idle\|shuffling\|dealing\|rotating> LAYOUT <CIRCLE\|ARC> <p> [SPAN <deg>] ANGLE <deg> CARDS <dealt>` | Reply to `STATUS`. `SPAN` appears only when the layout is `ARC`. |

## Error codes

| Code | Meaning |
| --- | --- |
| `E1` | Unknown command |
| `E2` | Bad or missing argument |
| `E3` | Busy (another job is running; send `STOP` first) |
| `E4` | Jam: card did not leave within the timeout |
| `E5` | Out of cards |
| `E6` | Not homed |
| `E7` | Not enough cards for this deal |

## Example session

```
> HOME
< OK HOME
< DONE HOME
> SHUFFLE
< OK SHUFFLE
< DONE SHUFFLE
> LAYOUT CIRCLE 3
< OK LAYOUT
< DONE LAYOUT
> DEAL 2
< OK DEAL
< CARD 1 1
< CARD 2 1
< CARD 3 1
< CARD 1 2
< CARD 2 2
< CARD 3 2
< DONE DEAL
```
