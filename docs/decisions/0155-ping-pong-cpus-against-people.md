# 0155: Ping Pong's CPUs against people: honest person bots, and the CPU attacks easy balls while it isn't ahead

The next multiplayer version (28 on this branch; see "Version" below). Built overnight after v2.6.0 (version 27), for Adam to look at after the playtest. **Everything below is Claude's call; Adam can change any of it.** Points to win (5, 2 ahead), serves and rounds didn't change.

## Why

In version 27 the multiplayer CPU uses single-player Ping Pong's Easy and Hard numbers (0152). Its person bot (`pongcpu.sh`, the how-to's player seeing the game 24 frames late, never a power shot) won only 9% against Easy, which looked like it broke the chill rule. That bot didn't play like a person: it saw everything 24 frames late all the time (also its own paddle), so it missed 6% of plain balls, and it never made a power shot, which is how people win points.

## The measure (`pongcpu.sh`)

- **Person bots, modeled on Christmas Park's test bots** (`gba/src/games/pingpong.cpp`, `SBT_PONG_BOT`): they start moving after a reaction time (a new delay each ball), guess where the ball goes (wrong at first, better as it comes), walk there, and on some balls hold A or B for a power shot (more often on a high floater), let go a few frames early or late, and some aim away from the CPU. Now and then they look away (a slow start). They serve with the bar, a few pixels off. Their buttons reach the game 2 frames late (the button delay on Direct or the Server on a good link; `LAG=n` changes it), and the game judges their let-go by what they saw, as on a Miyoo.

  | | reaction | off at the end | power shots (floaters) | let-go off by | aims | serve off by | looks away |
  |---|---|---|---|---|---|---|---|
  | beginner | 15-22 frames | 10 px | 20% (40%) | 9 frames | no | 9 px | 1 ball in 15 |
  | normal | 12-16 | 6 px | 45% (75%) | 5 | yes | 6 px | 1 in 30 |
  | good | 9-12 | 3 px | 75% (95%) | 3 | yes | 3 px | 1 in 60 |
  | very weak (fixer) | 25-35 | 15 px | never | - | no | 12 px | 1 in 8 |
  | expert (fixer) | 7-9 | 2 px | 90% (100%) | 2 | yes | 2 px | 1 in 100 |

- **Christmas Park's own bots against its own CPU** (the GBA game, `SBT_PONG_BOT`, 40 matches each, run in the mGBA harness for this decision):

  | Single-player | Easy | Hard |
  |---|---|---|
  | weak bot (14 frames, 8 px, 20% smashes) | won 40 of 40, points 200-7 | won 0 of 40, points 4-200 |
  | average bot | won 40 of 40, 200-0 | won 40 of 40, 200-6 |
  | human-like bot | won 40 of 40, 200-0 | won 40 of 40, 200-3 |

  So in single-player a beginner always beats Easy and almost never Hard, and a good player beats both every time. That is the range the multiplayer CPU must stay inside.

## What we found

With honest bots the version 27 CPU never wins: every bot won every match against every level, also Hard (the beginner took 91% of the points against Hard). Christmas Park's weak bot, with its exact numbers, took 100% of the points against the multiplayer Easy CPU (against single-player Easy: 97%) and 98% against Hard (single-player Hard: 2%). So the multiplayer Easy CPU was **weaker than single-player Easy**, against Adam's rule (0152: "the Easy CPU at least as good as the single-player Easy one").

The reason: single-player's CPU attacks every easy ball of yours (a plain return it needn't run far for: its `attack_below`, 14 on Easy, 28 on Hard). The multiplayer copy only attacked lobs, so it only ever pushed the ball back and won a point only when you missed. The comment over `cpu_plan()` already said it attacks easy balls; the code didn't.

## Decision

- **The CPU attacks easy balls like single-player's CPU** (`Level.attack`, Easy 14, Hard 28, in between by form as before): a ball of yours whose difficulty (power + running + luck, as before) is under it gets a power shot, never a PERFECT one, with the level's meter (Easy 0-15%, Hard 40-50%). Lobs are still attacked as before.
- **Only while it isn't ahead, and never at deuce** (`ATTACK_LEAD` 1, added by the fixer). Before deuce it attacks while the score is level or it is behind; when it leads, and at 4-4 and after, it only pushes the ball back (it still smashes lobs). Why: with attacks always on, a very weak player (a new bot: a small kid who reacts late and only pushes the ball back) lost every match to every CPU but Easy, and the beginner lost 3 of 4 to Hard, against the chill rule. Attacking at deuce too (or only when behind at deuce) made close matches drag on for 13 minutes, and some never ended. This is a catch-up rule, as in many party games: a person who leads always meets the attacks, one who falls behind gets easy balls back, and the end of a close match is theirs to win.
- **Only against a person.** Against another CPU (`Match.cpus`) nothing changed: the same CPU-against-CPU matches, point for point. A person who leaves in the middle of a match (a CPU plays for them), or the boss letting CPUs finish, makes it CPU against CPU from that moment: the other CPU stops attacking easy balls. That is deliberate (the same on every Miyoo, so no desync) and tested. A CPU serving for an idle person changes nothing here: that is only during the serve.
- **Hard stays much weaker than single-player Hard, on purpose.** Christmas Park's weak bot never beats single-player Hard, but wins every match against the multiplayer Hard (66% of the points). In single-player, Hard is a challenge you choose; in a park room the CPUs fill seats for the family, and the chill rule says the crowd is the challenge. No bot, not even an expert one, loses to Hard: nobody good will lose to a CPU in a room. Adam's rule from 0152 (Easy at least as good as single-player Easy, Hard never stronger than single-player Hard) holds: Easy takes 10% of the weak bot's points (single-player Easy 3%).
- **The form spread stays** (`CPU_STEP` {0, 1, 1, 2, 4}), and `TIRED_PERSON` stays 16: with the catch-up rule the middle forms no longer beat a beginner (100% of matches against forms -1 to +1).

## Version

`PARK_VERSION` is 28 on this branch: the CPU plays differently, so a version 27 Miyoo would see a different game. Other branches built the same night (0154 Volleyball, 0156 save upgrades) may change the rules too. When they are merged, raise the version **once**, in one place, to one above what main has then, so two different rule sets never share a number.

## Numbers (`pongcpu.sh table 200`, 200 matches each, button delay 2 frames; matches won / points won by the person)

Version 27: every bot won 100% of matches and 91-100% of points against every form.

Builder's first version (attacks always against a person; not kept):

| CPU form | very weak | beginner | normal | good | expert |
|---|---|---|---|---|---|
| -2 (Easy) | 73% / 59% | 100% / 91% | 100% / 94% | 100% / 99% | 100% / 100% |
| -1 | 0% / 17% | 96% / 73% | 100% / 87% | 100% / 96% | 100% / 100% |
| 0 | 0% / 15% | 98% / 74% | 100% / 84% | 100% / 97% | 100% / 100% |
| +1 | 0% / 6% | 82% / 63% | 96% / 76% | 100% / 92% | 100% / 98% |
| +2 (Hard) | 0% / 2% | 26% / 41% | 94% / 70% | 100% / 86% | 100% / 97% |

Kept (attacks only while not ahead, never at deuce):

| CPU form | very weak | beginner | normal | good | expert | match (normal) | rally (normal) |
|---|---|---|---|---|---|---|---|
| -2 (Easy) | 100% / 68% | 100% / 91% | 100% / 95% | 100% / 98% | 100% / 100% | 101 s | 14.0 hits |
| -1 | 98% / 60% | 100% / 78% | 100% / 86% | 100% / 96% | 100% / 100% | 113 s | 14.3 hits |
| 0 | 96% / 60% | 100% / 75% | 100% / 86% | 100% / 96% | 100% / 100% | 112 s | 14.1 hits |
| +1 | 98% / 59% | 100% / 70% | 100% / 80% | 100% / 91% | 100% / 99% | 120 s | 14.3 hits |
| +2 (Hard) | 91% / 58% | 96% / 61% | 100% / 74% | 100% / 88% | 100% / 97% | 149 s | 16.9 hits |

The bots (`pongcpu.c`, `PEOPLE`): very weak reacts after 25-35 frames, ends up to 15 px off, never a power shot, looks away 1 ball in 8; expert 7-9 frames, 2 px, power shots on 90% (all floaters), 2 frames off on the let-go. The other three as in the table above.

- **Button delay:** with 6 frames (`LAG=6`, the most the game allows) the very weak bot wins 92-100% of matches and the beginner 90% against Hard; with 0 frames 92-100% and 95%. The first version was much more sensitive (very weak against forms -1 and 0: 56% of matches at 2 frames, 24% at 6).
- Christmas Park's weak bot (its exact numbers, `pongcpu.sh 0 FORM 200 3`): Easy 100% / 90% (single-player Easy 100 / 97), form 0 100% / 76%, Hard 100% / 66% (single-player Hard 0 / 2).
- A very weak player's match lasts about 4 minutes (about 2.5 in version 27); the beginner's about 2.5 to 3.7.
- **CPU against CPU** is unchanged and every point ends: 182 s a match and 15.5 hits a rally (Easy) to 206 s and 18.2 hits (Hard).
- The old person bot's table (0152, HANDOFF.md) said 9% for a beginner against Easy; that came from the bot, not the CPU.

## What a family member should notice

The CPU now sometimes answers an easy return with a fast power shot of its own, so it wins points by itself and a match against it is a real game. When it leads, and at 4-4 and after, it goes back to pushing the ball back, so you can always catch up. Everyone, even a small kid, should still win nearly every match against every CPU, just not every point.

## Knobs for Adam

- CPUs too easy now: raise `ATTACK_LEAD` to 2 (it also attacks when 1 ahead: the very weak bot then wins only 0-2% against forms -1 to +2) or let it attack at deuce too (then deuce must stay finite: test with `pongcpu.sh table`, which exits 1 when a match never ends).
- Easy CPUs too strong for a small kid: lower Easy's `attack` (the 14 in `CPU_EASY`).
- The best CPU too weak for good players: raise Hard's 28 (never above single-player Hard), or `TIRED_PERSON`.
- Take the catch-up rule out: `ATTACK_LEAD` 99 and remove `!deuce(g)` in `cpu_plan()`: the builder's first table above.

## Tests

`check.sh pingpong`: `pong_attack()` (a CPU of 12 forms against the how-to's player: it holds A or B for power shots against a person, never against a CPU, and never after the person left; every match ends). `pongcpu.sh table` exits 1 if a match never ends (that is how the deuce stall was found).
