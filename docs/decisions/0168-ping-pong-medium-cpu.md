# 0168: Ping Pong's CPU plays like Christmas Park's Medium; CPU-only matches finish by themselves; a smaller reach

Multiplayer version 30. From Charly's playtest of version 29. **Replaces parts of [0155](0155-ping-pong-cpus-against-people.md)** (the catch-up rule, the Easy-to-Hard form spread, "only against a person") and **[0129](0129-multiplayer-feedback-round.md)'s reach** (+12 px becomes +6). Points to win (5, 2 ahead), serves and rounds didn't change. Christmas Park's own Ping Pong (`gba/`) didn't change.

## What Charly said

"The CPU behavior is kinda weird, mine just stood in the middle and usually returned every shot. Also if you are spectating, I feel like you should be able to skip CPU vs CPU matches so you don't have to wait there. They were just standing the middle and hitting back and forth slowly."

Why it looked like that: in version 29 everyone's plain return, the CPU's too, goes to the middle of the table (`push()`), so the CPU hardly ever had to move and never made you move. It was mostly near single-player Easy (the form spread {0, 1, 1, 2, 4}), and it only attacked while it wasn't ahead and never at deuce (0155). Two CPUs pushed the ball to each other's middle until one tired.

## What Adam decided

1. **Every CPU plays like single-player Ping Pong's Medium CPU**, "with the same mechanics of how they act to your different hits": how it rates your shot, when it misses, floats, attacks or blocks a PERFECT one back, where it puts the ball, how it moves. Adam chose Medium knowing it is stronger than before. **Keep the easier settings for people** from 0129: a bigger reach, the forgiving automatic swing and its timing, the slow ball early in a rally, the floater when you return a hard ball.
2. **CPU-only matches finish by themselves.** In teams, as soon as no person plays any match still on, those matches finish at once, without anyone pressing anything.
3. **The reach is +6 px, not +12.** Adam noticed the extra reach in games ("pretty obvious"). `REACH_X` goes from 34 to 28 (Christmas Park: 22). A charged swing follows it (+6 on the strong side, -8 on the other): 34 and 20 (Christmas Park 28 and 14). Everything else of 0129 stays: `REACH_BACK` 10, walking speed, the slower ball, the hit timing. `FAST_REACH` stays 27. **This is Adam's call, to be judged by playtesting on a Miyoo**: he asked for no bot measure of the reach, because the bots don't show how real people play Ping Pong.

## How (Claude's calls; Adam can change any of them)

### The CPU (`cpu_plan()`, `cpu_table()`, `CPU_MEDIUM` in `multiplayer/park/games/pingpong.c`)

Ported from `gba/src/games/pingpong.cpp` (the line numbers are of today's file):

- **Medium's numbers** (`LEVELS[1]`, line 281): reaction 10 frames, speed 1.1, miss_from 92, weak_from 62 with a growing chance from 36, attack_below 20, perfect_return 35 (+45 when it goes close to it), smash_save 0, perfect serve returned 70% (80% of those as a floater), perfect spin serve 75%, a strong serve floated 30%, smash_dash 1.4, read_delay 12, read_shift 14.
- **The rating** (`think_cpu()`, lines 2359-2549): your shot's power + how far it must run for the time it has (it dives for power shots and smashes, line 2539) + a wobble. Then miss, floater, "a serve close to an ace: it just gets it back", a PERFECT smash blocked back now and then, otherwise attack an easy ball or any floater of yours (line 2519), otherwise a normal return. The perfect serves (lines 2551-2582). Off balance (`TIRED_MAX`, line 2547): each power shot of yours in a rally (a PERFECT counts 2) wears down its dive and its reading (`Table.strain`; the "+1 when it only just got there" is left out).
- **Where it puts the ball** (`cpu_aim_x()`, line 2152; lines 2598-2623): a normal return goes away from you half the time, otherwise anywhere, 6 to 30 px from the middle. An attack goes to the side away from you.
- **How it moves**: it stands with the ball on the side of its paddle for the shot it chose (line 2628, `CPU_HAND_OFFSET` 7); after its own shot it walks a third of the way back to the middle, later after a hard ball (`after_hit()`, line 2350, `RECOVER_FROM_POWER` 30, 60%); while you charge a power shot it drifts slowly toward where it will go (`read_wind_up()`, line 3213; `READ_SPEED` 0.4: it walks 2 frames in 9); it serves from a corner (`CPU_SERVE_CORNER_X` 34, line 1569), mostly across the table (`cpu_serve()`, line 2132), spin 1 time in 5.

Translated, because this CPU only has buttons and plays in the multiplayer game's rules:

- **Its shots are the game's shots, so the ball is no faster for you.** Its normal return is the automatic swing (its speed: 58 frames early in a rally, faster later, as for everyone). Its attack is a power shot with 20-32% of the meter (about 40 frames, Medium's attack time, translated by time as 0134 did); on a high ball (a floater of yours) a smash with 0-8% (37 frames, the slowest there is), not aimed wider. Its floater is the game's floater (64 frames, short and high).
- **It tells the game where its return goes** with buttons the game reads only on a side a CPU plays (`Table.cpu`, set every step from `Match.cpus` and from who plays for whom): `CPU_AIM_L` / `CPU_AIM_R` (L, R: the return goes 6 to 30 px to that side), `CPU_FLOAT` (X: float this easy ball), `CPU_DRIVE` (Y: return this hard ball plainly; the automatic swing would float it). A person's L, R, X and Y still do nothing, and a person's plain return still goes to the middle.
- **It still walks as fast as you and reaches as far**; what it misses comes from the rating (its own 14 px reach and speed 1.1), not from its legs. A miss is standing just out of reach, as before.
- **It still tires in a long rally**, as before (0152): after 16 hits against a person (`TIRED_PERSON`), 4 against a CPU (`TIRED_FROM`). Christmas Park's long rallies end because its ball speeds up; here every rally must end too.
- **What's gone:** the form spread (Ping Pong ignores `cpu_form`: every CPU is Medium; the Easy and Hard rows), 0155's catch-up rule (`ATTACK_LEAD`, no attacks at deuce), "only against a person" (it plays a CPU the same way), and the lob chance (it attacks every floater, like Medium).
- **A CPU that serves for a person who pressed nothing for 20 s** (0150) serves from where they stand, an ok serve aimed anywhere, no spin, as before: that is still the person's match. (With Medium's serve, `check.sh pingpong`'s room of 10 people who press nothing took 14 minutes to end; now 7.7, version 29 6.5.)

### CPU-only matches (`Pong.skip`, `people_playing()`)

After every step of the teams' matches, if matches are still on and no person plays any of them (everyone left at those tables is a CPU: the room's, someone on a break, or one playing for someone who left), `Pong.skip` and `Pong.finish` (0148's mechanism) are set and those tables run `SKIP_STEPS` (60) more steps a frame, without sounds: the same game, from the score as it is, the same rules. A whole CPU match takes about 2 seconds, one already under way less. In the rare room where everyone is a CPU from the start (everyone on a break), every table plays from 0-0 and the test measured up to 5.1 s; `test.c` allows 4 s after the people's matches end and 8 s for that case. People who still sat at those tables watch their own table; the line over the hint says "CPUs finish the last match". The boss's hold A (0148) is unchanged: it still lets CPUs finish matches people play, at the normal speed. Not in 1 v 1 (no teams).

Cost: a CPU step is about 1 microsecond on a Mac; on a Miyoo perhaps 20 times that, so 60 steps at the most tables there can be (5) is about 6 ms a frame, 1 to 2 ms at the usual 1 or 2. Lower `SKIP_STEPS` if a Miyoo stutters there.

## Numbers

`pongcpu.sh table 200` (200 matches each, button delay 2 frames). The person bots are those of 0155. **Before**: version 29, its CPU of form 0 (most CPUs are -1 to +1), reach 34. **After**: version 30, Medium, reach 28. The "after" includes the smaller reach: the bots can't tell how much of the change is the reach (see above).

| Person bot | Before: matches / points won | After: matches / points won | Match | Rally | Misses a plain ball |
|---|---|---|---|---|---|
| very weak (a small kid, never a power shot) | 96% / 60% | **19% / 37%** | 234 -> 172 s | 19.6 -> 16.7 hits | 0.1% -> 1.7% |
| beginner | 100% / 75% | 99% / 77% | 158 -> 173 s | 18.3 -> 20.4 hits | 0.0% -> 0.4% |
| Christmas Park's weak bot | 100% / 76% | 94% / 72% | 140 -> 172 s | 16.1 -> 19.3 hits | 0.0% -> 0.1% |
| normal | 100% / 86% | 100% / 86% | 112 -> 97 s | 14.1 -> 11.7 hits | 0.0% -> 0.1% |
| good | 100% / 96% | 100% / 96% | 90 -> 76 s | 12.2 -> 9.7 hits | 0.0% |
| expert | 100% / 100% | 100% / 100% | 92 -> 72 s | 13.1 -> 9.4 hits | 0.0% |

- **CPU against CPU:** 188 s a match and 16.5 hits a rally before, 125 s and 8.1 hits after. Every match ends (`pongcpu.sh table` exits 1 if one doesn't).
- Before, by form (0155): the very weak bot won 100% of matches against Easy and 91% against Hard; the beginner 100% and 96%.
- **The honest part:** for a very weak player (a small kid who reacts late and never makes a power shot) the CPU is much harder: they win 1 match in 5 instead of nearly all, and 37% of the points instead of 60%. Their matches are shorter (about 3 minutes). Everyone who makes power shots now and then (the beginner and up) still wins nearly every match, by about as many points as before.
- **Single-player for reference:** Christmas Park's weak bot against the single-player Medium CPU (mGBA harness, `SBT_PONG_BOT=1 SBT_PONG_BOT_LEVEL=1`, 40 matches): won 32 of 40 (80%), points 207-148 (58%). The same bot against this CPU: 94% and 72%. So the multiplayer Medium is a little kinder than single-player Medium for the same player, which is the easier settings for people at work.
- The how-to's player (it never misses, plain returns only) won 60 of 60 points in `check.sh pingpong`: a player who is always in the right place still beats it.

## Knobs for Adam

- CPU too strong for small kids: lower `attack` (20 in `CPU_MEDIUM`; Easy was 14) or raise `react` (10; Easy 12). Too weak for good players: Hard's numbers (attack 28, miss 102, react 8) are the other end; never stronger than single-player Hard.
- CPU-only matches too slow or a Miyoo stutters while they finish: `SKIP_STEPS`.
- Reach: `REACH_X` (28). Charged reaches follow it.

## Version

`PARK_VERSION` 30: the CPU plays differently and the reach changed, so a version 29 Miyoo would see a different game. Other PRs from the same feedback round also raise it to 30; they ship together.

## Tests

`check.sh pingpong`: `pong_attack` (the CPU attacks easy balls against a person, against a CPU and after the person left; every match ends), `pong_skip` (new: while a person plays, nothing is skipped; once only CPU matches are left they finish within 4 seconds, every match counts; also with everyone a CPU from the start), `pong_finish` (its idle person now taps Left now and then, so their match is still on when the boss holds A). `check.sh net`: 0 different. `pongcpu.sh table`: one row per person bot now (the form changes nothing).
