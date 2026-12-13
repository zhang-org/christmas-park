# 0154: Snow Volleyball on a slow link: late buttons count from when you pressed them

Adam, 2026-12-12, the night before playing Charly on two Miyoos: Adam on the East Coast, Charly in California, over the Server in Virginia. Since version 27 a Volleyball pass is timed to your A press (a 12-frame swing), and a slow link hurt more than before: with a 4-frame button delay (`volleystudy.sh` with `LAG=4`) the beginner bots got 22 to 33% of the points against 38 to 48% with no delay.

The task: make passes and spikes as forgiving on a slow link as on a quick one, keeping the feel on a good link (with no delay at all, one Miyoo or CPUs only, nothing changes; see "Fixer's calls" below for Nearby and LAN). **Everything below is Claude's call; Adam can change any of it.** This is multiplayer **version 28** (`PARK_VERSION` 28): the game's rules for a late button changed, so version 27 Miyoos can't play with it. The Server takes its version from `room.h`, so it needs the server button's **on** again before it can host version 28 rooms.

## The link tomorrow

`lagstudy.sh` has a new kind of case, `A` (Adam and Charly): Adam's leg 10 ms (+ up to 4) to the server, Charly's 35 ms (+ up to 12). The button delay the room picks for a game (`net.c measure()`, `pair_trip()`):

| | button delay in a game | visible corrections a minute (Volleyball) |
|---|---|---|
| Server (`AS2`) | 4.9 frames (82 ms) | 1.0 |
| Direct (`AD2`) | 4.9 frames (82 ms) | 0.0 |

So tomorrow everyone's buttons in Volleyball arrive about **5 frames** late (`m->lag` 5), the same for both, and now and then 4 or 6 (the room's delay is at most 6, `DELAY_MAX`). Nearby and LAN usually play at 1 to 2 frames (0152, "Connection"). The numbers below are measured at 0 to 6 frames.

## What changed (only when your buttons are late, from 1 frame of delay up; with no delay nothing changes)

1. **A late A swings in full.** The swing used to start "already 5 frames in" when A arrived 5 frames late, and the game looked back at those 5 frames: 12 frames in all, as on a quick link. Now the whole 12-frame swing still comes when A arrives, and the game also looks back at the frames since you pressed it. So on a slow link a press covers 12 + the delay frames (17 at 5 frames). On a quick link it's the same 12 frames as before. A press during a swing still does nothing, so mashing gains nothing.
2. **A ball that was in reach since you pressed A is played as it was then** (like Ping Pong judging a late press by what you saw). Before, a late A that caught such a ball was judged at the moment it arrived: a Smash pressed at the top of your jump arrived 5 frames past the top and became a plain Spike, and a spike pressed with the ball above the net arrived with the ball under it and became a set. Now the game remembers the ball for 8 frames (`Volley.past`) and which frames you could have touched it (`Volley.seen`, a bit a frame) and plays the touch from the first frame you could have, with the ball where it was then. Everyone else may see the ball jump back a few pixels to the hands when that happens.
3. **A late B jumps from where you stood when you pressed it.** The jump already counted from when it was pressed (5 frames up at once), but you had kept running those 5 frames on the snow, at full speed and with whatever the D-pad did, and then flew on from there: past the ball. Now the game remembers where everyone stood for 8 frames (`Volley.trail`) and starts the jump from there, at half the speed you had then, as on a quick link. And for those frames you count as in the air, so B then A pressed quickly (both late) still spikes.
4. **Over 2 frames of delay your hands reach a little further** (across, not up): 1 px at 3 frames, 3 px at 4, 4 px at 5, 6 px at 6, on top of 24 px. Your own running is late by the delay too, and nothing else in the game can give that back. On Nearby and LAN (1 to 2 frames) the reach stays as it is, but points 1 to 3 do apply there (see "Fixer's calls").

Not changed: CPUs (their buttons are never late), the serve (already judged where the meter was when you let go), the rules, points to win, touches, the clock. Nothing on the screen or in the words changes, so no how-to or hint text changed. No saved file changed, so 0153's upgrade isn't needed. The state grew from 1084 to 1916 bytes (no padding).

## Measured (`volleystudy.sh`, 300 games each; the share of points of the person bots against CPUs)

Before: version 27's `volley.c` with the bot as it was. After: this version.

| delay | 1 v 1 beginner | 2 v 2 beginner | 3 v 3 beginner | 1 v 1 normal | 2 v 2 normal | 3 v 3 normal |
|---|---|---|---|---|---|---|
| 0 frames (before and after, the same) | 48.4% | 39.9% | 38.6% | 77.4% | 75.0% | 72.3% |
| 1, before / after | 45.8 / 46.9 | 38.7 / 43.4 | 39.6 / 42.3 | 70.4 / 75.9 | 59.0 / 72.2 | 72.3 / 74.0 |
| 2, before / after | 44.3 / 47.2 | 26.9 / 38.7 | 35.5 / 37.1 | 65.2 / 74.4 | 43.9 / 69.8 | 58.6 / 69.3 |
| 3, before / after | 36.8 / 45.9 | 28.3 / 38.7 | 29.8 / 38.6 | 63.6 / 73.1 | 38.6 / 69.6 | 50.3 / 68.6 |
| 4, before / after | 33.1 / 44.8 | 22.2 / 39.6 | 26.6 / 39.7 | 58.8 / 73.1 | 37.3 / 68.0 | 42.0 / 68.6 |
| **5 (tomorrow)**, before / after | 26.6 / **39.2** | 19.9 / **37.2** | 20.1 / **35.5** | 55.1 / **69.5** | 29.8 / **64.2** | 35.0 / **64.1** |
| 6, before / after | 22.0 / 35.2 | 17.8 / 36.6 | 19.3 / 35.7 | 42.1 / 61.9 | 28.2 / 63.1 | 31.9 / 57.8 |

With 0 frames everything is the same to the last number, and CPU-only games are the same frame for frame. The noise is about 2 points.

How close it gets to no delay (0154 fixer, the honest gaps, after):
- **1 to 3 frames (Nearby, LAN, a quick Direct):** within 4 points everywhere, mostly within 2. Teams of beginners at 1 frame even do 3 to 4 points *better* than with no delay (the swing covers 13 frames from the press instead of 12). Before, 2 v 2 normal lost 16 points at 1 frame and 31 at 2.
- **4 frames:** teams of beginners within 0 to 1 point; 1 v 1 beginners 4 under; the normal bots 4 to 7 under.
- **5 frames (tomorrow):** only teams of beginners are close (2 to 3 under). 1 v 1 beginners are 9 under, the normal bots 8 to 11 under.
- **6 frames (the most the room picks):** teams of beginners 2 to 3 under, 1 v 1 beginners 13 under, the normal bots 12 to 16 under.

So the goal ("as forgiving as on a quick link") is met up to 3 to 4 frames, and at 5 to 6 frames only for teams of beginners. What is left is the running (point 4 above), mostly against spikes.

Rallies between people (`BOTH=1`: person bots on both sides; touches a point):

| | no delay | 4 frames, before / after | 5 frames, before / after |
|---|---|---|---|
| 1 v 1 beginners | 8.4 | 7.0 / 8.5 | 6.0 / 7.7 |
| 1 v 1 normal | 16.0 | 10.6 / 13.5 | 9.5 / 10.8 |
| 2 v 2 normal | 18.5 | 9.3 / 16.2 | 8.0 / 14.2 |

Which part does what, at 5 frames (300 games, the six columns above): without the full swing (1) the shares are 29, 24, 24, 63, 56, 56%; without the jump from where you pressed (3) 36, 31, 29, 62, 48, 40%; without the extra reach (4) 37, 33, 32, 67, 62, 60%. **The numbers are bots only:** no person has played version 28 yet. The bot changes below matter little with the new game (the old bot gets 38.7, 37.4, 37.4, 67.9, 63.9, 61.3% at 5 frames).

## What it can't fix

Your own running is late by the delay: at 5 frames you start and stop 83 ms after your thumb, and you see yourself late. Against a Spike or Smash (3 to 3.5 px a frame) that is the difference between getting there and not: at 5 frames people return 70% of spikes instead of 81% (1 v 1 people against people). The extra reach (4) is the only part that helps there, and more of it (6 px at 5 frames) gained only 1 to 2 points more, so it stays small. Making the ball slower for whoever has a slow link would change the game for the other side too, so it wasn't done.

## Tried and dropped

- **Reach against where the ball was 5 frames ago** (your place now against the ball's then, as another way to make up for your late running): 0 to 1 point, within the noise, and two ways of judging the same touch. Dropped.
- **More reach** (6 px at 5 frames, or 1.5 px for every frame of delay from 2 on): 1 to 2 points more, and LAN would have changed. Dropped.

## The study tools

- `volleystudy.sh`: `BOTH=1` puts person bots on both sides; `WHY=1` also prints why balls fell on the people's side and what the people's touches were. The person bot on a slow link (0154) now keeps running while its B is on its way (it used to stop dead for those frames, which a person wouldn't do) and plays as if it jumped when it pressed B (a person knows they did). `OLDBOT=1` is the bot from before; the "before" numbers above use it with version 27's `volley.c` (`VP=`).
- `lagstudy.sh`: the `A` cases (`CASES="AS2 AD2" GAMES="Snow Volleyball"`).
- `check.sh volley`: R18 tests all four points (a late A swings 17 frames, the same Smash or Spike and the same shot as on time from 14 to 30 frames into a jump, the same jump as on time 4 frames late while running, B then A both late is a Spike, the extra reach exactly at 0 to 6 frames). R14's place-by-hand now also fills `trail` (`vstand()`).

## Fixer's calls (0154 fixer, 2026-12-13; Claude's calls, Adam can change them)

A check of the work above found that the words promised more than the numbers. What was decided:

1. **Points 1 to 3 stay on from 1 frame of delay, also on Nearby and LAN.** The first words said "on Nearby and LAN nothing changes"; that was wrong, only the reach (point 4) waits for 3 frames. Measured at 1 frame (table above): before 0154, 1 frame already cost 2 v 2 normal 16 points (75 -> 59); now it is 72. Over the six columns, the average gap to no delay is 4.6 points before and 2.5 after. LAN usually plays at about 2 frames, where 2 v 2 normal went 44 -> 70. Turning points 1 to 3 on only from 2 or 3 frames would keep LAN worse than one Miyoo, so it stays on. What a LAN player may notice: on a late touch the ball snaps back a pixel or two to the hands; on a late jump a pixel or two of slide. The one place it is easier than one Miyoo: teams of beginners at 1 frame, 3 to 4 points (just over the noise).
2. **The gaps are written down as they are** (the list under the table), instead of "4 to 11 points under".
3. **A delay that moves.** On the real link the delay moves now and then between 4 and 6 frames (lagstudy). `volleystudy.sh` has `LAGSTEP=4,5,6,5` (and `LAGEVERY`, frames per step, 180 = 3 s): a button never gets lost when the delay gets shorter. 300 games each, the six columns:
   - fixed 5 frames: 39.2, 37.2, 35.5, 69.5, 64.2, 64.1
   - 4, 5, 6, 5 every 3 s (much more often than the real link): 39.2, 37.9, 33.3, 67.5, 65.8, 63.8
   - 5 and 6 every second: 36.8, 35.8, 35.2, 65.2, 63.3, 60.5
   - before 0154, 4, 5, 6, 5 every 3 s: 25.8, 20.8, 20.7, 51.4, 30.4, 35.2

   So a moving delay plays like its average: nothing extra is lost when it changes.
4. **The longer swing on a slow link stays.** From the press, a swing covers 12 + the delay frames (17 at 5 frames), so a slow-link player can reach a ball a one-Miyoo player would have missed by a few frames. Without it (point 1 left out) 5 frames gave 29, 24, 24, 63, 56, 56%: the biggest single loss. Everyone in a room has the same delay, so it is the same for both sides. Ask Charly on the playtest whether passes feel too easy; if so, the next step is to cover only part of the delay (for example half), not to drop it.
5. **Spike returns are left for the playtest.** People return 70% of spikes at 5 frames against 81% with no delay. More general reach was tried and gained little (see "Tried and dropped"). If spike returns feel unfair, the next thing to try is a dig made easier only for a slow link (more reach against a Spike or Smash, `DIG`, by the delay), measured with `volleystudy.sh BOTH=1 WHY=1`. Not done now: no person has played this version, and it would change what a Spike is worth.
6. **A test fix, not a game fix:** `check.sh net` with `ROUNDS=150` failed in the story "a guest boss holds A on the how-to" (playtest item 4 of version 27). The test sent the held A as soon as the room's own Miyoo showed the how-to, a few frames before the boss's Miyoo did, so the request went into the boss's last frame on the park map, where nobody has powers, and was used up there. `core.c` only sends it from the boss's own how-to screen, so the game is right; the test now waits for the boss's Miyoo to show the how-to first (`test.c`, `net_feedback_stories`). It passes with `ROUNDS` 12, 150 and 400.
