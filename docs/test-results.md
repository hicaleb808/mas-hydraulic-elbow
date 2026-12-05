# Test results

All data comes from the Mega's own Serial log, a CSV line every ~105 ms, recorded with the `phase1_test` firmware. Raw data: [`data/full_test_run.csv`](../data/full_test_run.csv). Analysis: [`data/plot_test_run.py`](../data/plot_test_run.py).

## Setup

- Both muscles connected, filled with water and bled of air.
- 60 psi software pump cutoff. In test mode the pump comes back on below 50 psi while an inlet valve is open.
- Relief valve set at about 62 psi as a mechanical backup. Over-pressure fault at 80 psi.
- Pressure transducers auto-zeroed at startup (flex 0.527 V, extend 0.459 V at 0 psi).
- Valves and pump switched by hand from the Serial Monitor (keys `0`–`3`, `p`).

## Procedure

1. **Three flex cycles:** open the flex inlet, run the pump until the cutoff, hold ~5 s, open the flex exhaust.
2. **Three extend cycles:** same, on the extend muscle.
3. **Flex hold:** fill, then hold ~77 s without the pump.
4. **Extend hold:** fill, then hold ~70 s with the inlet open, so the firmware refills whenever pressure drops below 50 psi.

## Full run

![Full test run](../media/graphs/full_test_run.png)

## Repeatability

The three cycles of each muscle overlaid, aligned at the moment the pump starts:

![Repeatability](../media/graphs/repeatability.png)

| Cycle | Flex peak | Extend peak |
|---|---|---|
| 1 | 57.3 psi | 58.3 psi |
| 2 | 59.4 psi | 63.8 psi |
| 3 | 61.4 psi | 59.4 psi |

The peaks above 60 psi are the pump coasting for one log interval after the cutoff. All stayed well under the 80 psi fault limit.

## Pressure hold

![Pressure hold](../media/graphs/pressure_hold.png)

| | Flex | Extend |
|---|---|---|
| Decay rate (linear fit) | −0.023 psi/s | −0.338 psi/s |
| Behavior | 58 → 51.7 psi over 77 s, no refill | Fell from ~60 to 50 psi in ~25–30 s; the firmware refilled it twice |

**Finding:** the extend branch has a slow leak, about 15× the flex branch. The two branches are built the same way, so the extend exhaust valve, which is pilot-operated, or a fitting on that branch is the likely cause.

**Cross-talk:** after one muscle exhausts, the other reads 3–10 psi. Both exhausts share one return line, and pilot-operated valves don't seal against back-pressure. Planned fix: separate return lines, or a "relax" step that opens both exhausts.

## Muscle stroke

Muscle #1, 254 mm (10 in) working length, tip-to-tip length vs. pressure:

| Pressure | Length | Contraction |
|---|---|---|
| 0 psi | 355.6 mm (14 in) | 0 |
| 20 psi | 346.1 mm | 9.5 mm |
| 40 psi | 330.2 mm | 25.4 mm |
| 60 psi | 323.9 mm | 31.7 mm (~12.5% of working length) |

At 60 psi the diameter measured 19.43 mm, up from 13 mm relaxed. Every muscle built stopped at 19.4–19.7 mm. That is the braided sleeve's maximum expansion, so it caps the contraction regardless of pressure or length. A larger (3/4") sleeve is the next-version fix.

## Shoulder actuator

- PA-01, 3 in stroke. Position pot reads 0 (retracted) to ~610 (extended) on A3.
- Full stroke in about 7 s (~0.43 in/s) at full PWM. The internal limit switches stop it at both ends.
- Moves only while UP or DOWN is held, only in the RUNNING state, and never while the pump runs.
