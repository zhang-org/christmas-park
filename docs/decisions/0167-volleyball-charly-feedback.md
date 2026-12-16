# 0167: Snow Volleyball, from Charly's playtest (multiplayer version 30)

2026-12-16. Charly played Snow Volleyball against CPUs on v2.8.4 (multiplayer version 29). Adam approved the plan below the same day. Other games' fixes from the same playtest have their own decision files and also raise `PARK_VERSION` to 30; they ship together.

## What Charly said

- "The bots are kinda too good at blocking, idk how to get around it."
- "It's not clear when is optimal and when I get a good spike since it doesn't seem much faster."

Adam added: CPUs should spike "a bit more, still weak" (they still react late) so people can practise blocking; a good (power) serve should be faster; the how-to should explain blocking and say that B jumps.

## What was measured, and why

All numbers come from `multiplayer/park/volleystudy.sh` (600 games a row, person bots against CPUs). It now also prints the people's spikes that CPUs blocked and why the CPU was in the air, CPU spikes a point, how fast spikes, smashes and power serves really fly, and how high spikes cross the net. `STRAIGHT=1` makes the person bots never slide the crosshair, the way someone new spikes.

- **Blocks.** Every CPU block came from its block plan (`CPUBLOCK`, 8 in 100). None came from a CPU that happened to be in the air by the net, and `block()`'s reach (`BLOCKX`, `BLOCKW`, `BLOCKLO`, `BLOCKHI`) was not the cause. The cause: once a CPU decided to block, it ran to the net the moment the spiker left the snow, stood exactly in front of them, and jumped on the spiker's 3rd frame. So **80 to 95% of its block jumps blocked**, and aiming elsewhere hardly helped, because a spike crosses the net close to where the spiker stands. Blocks were rare overall (1 to 3% of spikes), but when one came there was nothing you could do about it.
- **Speeds.** The ball never flew as fast as the numbers in the code said. A flat shot from the net has to clear the net, so `fire()` slowed it until it did. Spikes really took 35 frames (2.0 px a frame), Smashes 31 (2.1). That's why a Smash didn't feel faster. The power serve took 61 frames, a plain serve about 74.

## What changed

- **CPU blocks are a late guess.** A CPU that decides to block (still 8 in 100) only starts for the net 5 to 24 frames into the spiker's jump (`BLOCKWAIT`, `BLOCKLATE`), and stands up to 13 px to one side of them (`BLOCKOFF`). People block exactly as before: the block rules didn't change.
- **A Smash is clearly faster and looks and sounds different.** The ball got a `dive`: extra pull down for a fast ball. `fire()` lets a Smash rise at most 8 px (`LIFT`) and then dive, with `SMASHV` 4.5 px a frame (was 3.5) and at least 10 frames (`SMASHT`). A Smash rings (`SFX_PERFECT` on top of the hit), flashes and bursts at the hands for 14 frames (`BOOM`, was 6), leaves a long gold trail (a plain Spike keeps its short pale one), and "Smash!" is twice as big. Reach (`DIG`) is unchanged, and a Smash can still be dug: the person bots return 59 to 62% (beginner) and 76 to 90% (normal) of CPU Smashes and power serves (before 55 to 60% and 83 to 90%), the CPUs 51% of the people's (was 58%).
- **A power serve is faster.** `SERVET` 40 frames (was 60), with a little dive (`SERVEDIVE`). It rings, bursts and trails like a Smash, and "Power serve!" is twice as big.
- **CPUs spike a bit more, still weak.** `CPUSPIKE` 20 in 100 of their 3rd touches (was 15). `CPUTIMED` 10 (was 20): fewer of those are Smashes, so the CPUs don't win more. They still never spike a 1st or 2nd touch, still react late, and still run to where the crosshair was 20 frames ago.
- **How-to.** The 3 lines are now "A: Hit. Tap A: Serve. Hold: Power", "B: Jump. In the air, A: Spike!", "B: Block! Jump as they spike". The little Miyoo shows you blocking a spike on the 3rd line; the 1st line's serves are power serves. While someone of the other side aims a spike, your hint line says "They spike! B by the net: Block". All lines fit (`test.c` checks 190 px).
- No change to points to win, the clock, touches or any other rule.

## Before and after

People's spikes that CPUs blocked (normal person bots; `STRAIGHT`: they never move the crosshair):

| | 1 v 2 | 2 v 2 | 1 v 3 | 3 v 3 |
|---|---|---|---|---|
| Before | 1.6% | 1.1% | 1.3% | 2.1% |
| After | 0.3% | 0.2% | 0.3% | 0.4% |
| Before, `STRAIGHT` | 2.0% | 3.6% | 2.0% | 3.5% |
| After, `STRAIGHT` | 0.3% | 0.9% | 0.4% | 0.7% |

How fast they really fly (2 v 2, frames from the hit to the snow):

| | Spike | Smash | Power serve |
|---|---|---|---|
| Before | 35 frames (2.0 px a frame) | 31 (2.1) | 61 (1.9) |
| After | 33 (2.1) | 21 (3.2) | 41 (2.8) |

CPU spikes a point and the people's share of points (beginner / normal person bots):

| | CPU spikes a point, before | after | points, before | after |
|---|---|---|---|---|
| 1 v 1 | 0.31 / 0.42 | 0.36 / 0.46 | 47.9 / 77.4 | 50.7 / 80.4 |
| 1 v 2 | 0.30 / 0.39 | 0.38 / 0.44 | 48.7 / 77.8 | 49.1 / 79.4 |
| 2 v 2 | 0.31 / 0.38 | 0.39 / 0.50 | 39.7 / 74.0 | 42.1 / 74.2 |
| 1 v 3 | 0.33 / 0.41 | 0.41 / 0.49 | 44.5 / 77.2 | 47.2 / 77.6 |
| 3 v 3 | 0.34 / 0.46 | 0.44 / 0.59 | 38.7 / 71.1 | 37.7 / 70.9 |

Games won by the people, before and after: beginner 45/46/28/36/24% and 52/47/31/41/23%; normal 97/98/93/97/91% and 98/98/93/98/90%. CPUs win no more than before (3 v 3 is within noise). A CPU-only 2 v 2 now spikes 20% of 3rd touches (was 15%), a quarter of them Smashes (was a third), and blocks 1.8% of spikes (was 3.3%).

The bots can't say whether a Smash *feels* better, or whether a person can now see what to do against a CPU's spike. Only the playtest can (PLAYTEST.md, "New in version 30").
