# 0157: Feedback on version 28 (v2.7.0)

## Curling

2026-12-13, Adam played v2.7.0 (multiplayer version 28).

- **Choosing teams.** "Curling doesn't let me choose teams when I had 2 real people and 2 CPUs." Curling had `.even` (0134): always random teams, so the cabinet had no teams button. Now, with 3 or 4 in the room (CPUs count), the Teams row of Curling's Setup (below) switches between random teams and choosing by hand. Chosen teams stay even: at most 2 on a team (the teams screen says "At most 2 on a team!" and won't start), and CPUs fill the smaller team to 2 v 2, the same as `.add_up` games (0142, 0143). So both people can play together against 2 CPUs, or each with a CPU; 3 people against 1 is never possible. 2 people alone stay plain 1 v 1 with no teams screen. "Play again" with chosen teams keeps them (a CPU fills in for someone who left) instead of going back to the park. Random teams, Team Party and the scoring are unchanged.
- **The first turn under the box.** "The first person's turn starts while the menu is still up." Each end starts with a box ("End 1 of 2", who throws last, in 2 v 2 the order), shown for 2 s (1 v 1) or 3.3 s (2 v 2), but the first turn and its 12 s clock started under it, and A already worked after 15 frames. Now the turn waits for the box: no aiming, no power and no clock until it is gone (the thrower's line says "Get ready!"). This happens at the start of every end, not only the first. The how-to skips the box.

Adam's decisions the same day:
- **Setup: stones per team per end.** Curling gets a Setup button at the cabinet, like Party Mode's, with two rows: Stones (4 a team or 8 a team) and, with 3 or 4 in the room, Teams. 4 is the default and today's game. 8 is real curling: 16 stones on the ice an end; 1 v 1 each throws all 8, 2 v 2 each throws 4, still 2 in a row, the teams taking turns. Both have 2 ends. Party Mode always plays 4, for quick games. The choice is part of the room, which every Miyoo runs the same (`Room.setup`, copied to `Match.setup` at the start), and it goes back to 4 when another game is picked. The skip, the scoring and the last-stone rule are the same for both.
- **A bigger house.** The rings are about 20% bigger: the blue ring is 36 px (was 30), the red 23 (19), the yellow 10 (8). The middle moved 6 px toward the thrower (`TEE` 182) so the back line still sits 4 px behind the blue ring. A stone touching the blue ring still counts. The close look at the points zooms 5/3 instead of 2, so the rings fit as before.
- **20 s a turn.** A turn nobody plays is skipped after 20 s (was 12), for 4 and 8 stones, because the game got a little more to think about. The last 5 s still count down. A game where nobody plays ends after about 5.5 minutes with 4 stones, 11 with 8.

All of this changes what happens in the game and the room, so the multiplayer version goes to 29.

## Snow Volleyball

2026-12-13, Adam played v2.7.0.

- **A late press still plays the ball.** "The set/bump timing window is too short, it should let you click it even after it's gone past your head." A person's A now also plays a ball that was in reach up to 8 frames (about 0.13 s) before the press, as it was then. The ball may snap back a few pixels to your hands, the same way the slow-link fix (0154) does it. CPUs don't get this, because of the chill rule (0128).
- **No mashing A.** "Don't let users spam A, there should be a slight cooldown." Before, an A pressed in the 5-frame rest after a swing waited and then swung (0152 fixer), so mashing A swung all the time. Now:
  - An A pressed during a swing or its rest does nothing.
  - A first miss keeps the plain 5-frame rest, so one early press and a quick retry still work.
  - A second miss within 30 frames of the first (mashing) rests 20 frames (1/3 s).
  - A ball that passes during a swing or its rest can't be played late.
  - **Claude's call, measured:** the first try gave every miss the 1/3 s rest. That dropped the beginner bots from 48% to 34% of points (1 v 1, no delay), because a beginner who presses early and retries lost the retry. With "only a second miss", the bots' shares match version 28 within noise:

    | | 1 v 1 beginner | 2 v 2 beginner | 1 v 1 normal | 2 v 2 normal |
    |---|---|---|---|---|
    | Version 28, no delay | 48.4 | 39.9 | 77.4 | 75.0 |
    | Now, no delay | 47.3 | 40.8 | 76.8 | 74.2 |
    | Version 28, 5 frames | 39.2 | 37.2 | 69.5 | 64.2 |
    | Now, 5 frames | 39.2 | 37.2 | 69.5 | 64.1 |

    The bots press on time, so they don't show what the extra 8 frames give a person. Only the playtest shows that.
- **The gold glow means the top of your jump.** "The spiking apex when it turns gold shouldn't be when the ball is at its own apex, it should be when you're at the top of your jump." The ball used to glow gold at the top of its own flight. It now glows while someone who could spike is at the top of their jump. That's when an A is a "Smash!", the same test `hit()` uses (|vz| <= PERFECT, about 6 frames).

## Stop the Clock

- **The hundredths stayed at 0.** "The countdown clock hundredths place stays at 0." The board rounded the time to tenths (`now / 6 * 6`), so the last digit was always 0. It now shows every hundredth.

## Server vs Direct

- Adam: "Direct was definitely better than Server for Snow Brawl on good internet, but don't do anything about that, I think." This matches the California-Virginia study from the night of 12-13 December: the Server path is longer and lost packets reach the far Miyoo late. No change. The ideas from that study (resend the newest rows to a far Miyoo, hold the delay steady during a game) stay unbuilt.
