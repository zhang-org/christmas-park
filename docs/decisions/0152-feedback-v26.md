# 0152: Feedback on version 26: hold A to start, cabinet hand-off, Ping Pong, Volleyball rebuilt

Adam, 2026-12-12 evening, after playing version 26 with Charly on two Miyoos (Direct and Park server). This becomes multiplayer **version 27** (the rules and the room change, so v26 Miyoos can't play with it). It is built on top of saved Wi-Fi (0151, PR #197).

## What Adam decided

**Park and lobby**
- **Hold A to start.** On a game's how-to page (not the teams ready page) the boss holds A to start the game. Everyone keeps full control: nobody who didn't press A is turned into a CPU, and not everyone has to press A. Anyone who wants a CPU to play for them picks it in their START menu.
- **Party Mode teams** are a menu item like "Setup", and open the same team menu, instead of being hidden behind the games.
- **Taking a break** no longer shows the cloud icon over the person. (The benches stay as 0148 made them: 3 benches, one person each; when all are taken, the next person sits on the snow where they are.)
- **Cabinet hand-off.** When the picker walks away from the cabinet and someone else takes over, the cabinet shows the new picker's face, and the new picker is told they are picking. The new picker keeps it: the old picker walking back does **not** take it back (Claude's call; Adam can change it).
- **Renames:** "Park server" becomes **Server**, "Home Wi-Fi" becomes **LAN**, everywhere in the game and its help.
- **People drawn in the wrong order on the park map** (Adam, added during the build): CPUs in the lobby are drawn over each other incorrectly again. Whoever stands lower on the screen must always be drawn in front, CPUs included. Likely cause, for the agents: `draw_map` in `room.c` sorts by feet, but then draws in two passes (people whose feet are in an object's box via `behind()` before the top layer and the tree, everyone else after, the cabinet always after), so a person in the second pass is drawn over a nearer person from the first. Check people round the cabinet (`ring_up`), people on benches and on the snow, and ties (same feet row: keep a fixed order so nobody flickers). Add a screen with a crowd round the cabinet and look at it.

**Games**
- **Tug of War** is one round. (Adam's own rule change, so it's allowed; see the rule about not changing points or rounds when tuning.)
- **Snowball Dodge's blizzard** gives the dash enough time to recharge: it should be hard, but not unfair.
- **Reindeer Race splits** with uneven teams: every run is listed on its own, in the order it was run, instead of adding up one person's runs. So the fastest isn't always on top, and runs can be compared.
- **Stop the Clock's CPUs always press** (Adam, added during the build): some CPUs never pressed in 3 rounds. A CPU should press every round, mostly a little early (up to about a second), and only now and then go over. Today `cpu()` in `games/clock.c` aims at 0.00 plus or minus up to 1.5 s, so about half its presses come too late and count as no press. Keep it weak by being early, not by missing.
- **Stop the Clock's total time without the +5** (Adam: a miss adding 5 s to your total time doesn't make sense, "idk what should replace that"). Claude's call: the results show each round's time, or "Over" for a round that went over. The total line counts only the rounds you stopped in time ("2 of 3 stopped, 0.84 s off"). Equal points are settled first by more rounds stopped in time, then by less time off. The points per round and the 3 rounds don't change.
- **Ping Pong:** no 3-2-1 countdown before choosing teams. The multiplayer CPUs stay inside the single-player range: the Hard CPU is at most as good as the single-player Hard CPU, and the Easy CPU at least as good as the single-player Easy one.
- **Ping Pong's connection** felt better on Direct than on the Server, and the ball sometimes looked like a miss and was then returned. **Measure, then fix:** play pretend matches with Direct-like and Server-like delays, measure where the guess goes wrong and why the Server feels worse, then fix it in this round, with the numbers in HANDOFF.md.
- **Snow Volleyball is rebuilt** (Adam: "Full rebuild now"). It must keep Adam's points:
  - The serve works like Ping Pong's: hold to fill the power meter, let go to serve.
  - Two players can never hit the ball right after each other while it is still going up (spamming bump).
  - A spike is allowed on the 2nd hit of a side, never the 1st.
  - The perfect spike is much slower than now: hard to return, not impossible.
  - Overall it must stop feeling clunky: clear who hits next, readable ball height and landing spot, and controls that do what you expect. It follows the multiplayer chill rule (the crowd is the challenge, CPUs are weak) and keeps the points to win and the rounds as they are.
- **Adam on the first rebuild (2026-12-12, during the review):** it still doesn't feel right ("something about all the mechanics is wrong or feels weird"); the bar is the Mario Party volleyball minigame he finds really good (borrow its mechanics and feel, never its art, names or code).
  - **Not only one person "up" at a time.** Anyone on the side may play the ball. The only touch rule is that **nobody hits it twice in a row**.
  - **Games taking long is not a problem right now:** don't speed up points or change the clock for that.
  - The fixer of this round fixes only clear bugs in Volleyball (and the "only one up" rule above). The feel is redone in a separate Volleyball round with Adam.
  - **The reference is Beach Volley Folly** (Mario Party 4, also in Superstars). Adam: it's not that ours doesn't work, it's that everything should be redone to feel like that one: the pacing, how the CPUs act, how you hit, how you know where the ball will go, and more. The Volleyball round studies that game's mechanics closely (movement, hit timing, where a hit sends the ball, the landing marker, jump and spike at the net, dives, serve, CPU teammates and opponents, pace of a rally) and rebuilds ours to match the feel, with our own art and code.

## Added: the connection for every game (a separate step after this round's workflow)

Adam, after a study of why Ice Bumpers never lags and Ping Pong always does (2026-12-12). Reviewers and the fixer of this round's workflow: **skip this section**, it is built in its own step afterwards, on top of what Builder 2 did for Ping Pong.

- **Direct gets enough button delay during games.** Today `net.c measure()` sets the in-game delay one frame below the measured trip (`worst - 1`). In the study, one frame more took the visible jumps to about 0 in all 26 games with two people on Direct.
- **Find and fix why a longer delay doesn't help on the Server.** Ping Pong's study points at the way out: the server only sends rows up to its own frame (`if (n->server) n->filled = f;`), so every Miyoo always guesses the other player for the whole server-to-Miyoo trip.
- **Adam's conditions:** every change must be backed by how other games solve the same problem (our own games that already hide lag well, and established netcode such as GGPO-style rollback with input delay, fighting games, and relay servers). It must be shown with before/after numbers to fix the problem we actually have (jumps, "looked like a miss then returned", Server worse than Direct), and it must change the feel as little as possible, preferably not at all. A change that costs feel (for example a frame more delay on your own buttons) is only kept where the numbers show it's worth it, and the reasons are written here.

## For the agents

- Build on branch `adam/mp-feedback-0152` (on top of `adam/saved-wifi`). `PARK_VERSION` goes to 27.
- Rollback-safe as always: state is whole numbers, stepped only from state plus the room's rows; drawing and sound never write state.
- Every change also updates the how-tos, hints, `multiplayer/HANDOFF.md` and `multiplayer/PLAYTEST.md` ("New in version 27").
- Design questions that come up while building are Claude's calls, written at the end of this file under "Claude's calls", for Adam to change.

## Claude's calls

Lobby and small games (Adam can change any of these):
- **Who may start on the how-to:** the boss holds A (after half a second on the page), ready or not. If everyone is ready it still starts at once, without holding. If the boss hasn't pressed anything for 30 s, anyone in the game may hold A ("Hold A to start"). Starting never puts in a CPU for anyone, also not from the boss's START menu, whose line says "Start the game". The teams page keeps its old rules.
- **The break line** in the START menu reads "Take a break: a CPU plays", so it is clear that this is how you get a CPU.
- **Party Mode's 4th button** is labelled "Setup" and opens "Party Mode setup" (the number of games and the teams); its hint says what is set now, like "A: Setup: 5 games, no teams".
- **Cabinet hand-off:** whoever pressed A at the cabinet while someone else was picking is watching. When the picker leaves the cabinet, the first watcher by seat after them who still stands at the cabinet becomes the picker and the boss ("You pick the game now!" for them, "Charly picks the game now" for the others). Walking away from the cabinet ends watching; closing the view with B but staying in front of it doesn't. The old picker who comes back is a watcher like anyone else. No hand-off while the game is already starting.
- **The cloud:** it was the puff of snow from sitting down, which never faded while sitting. It now fades in half a second. Benches stay as 0148 made them.
- **Draw order on the map:** one pass, lowest feet in front, ties by seat. The tree and the top layer are drawn first and put back over anyone who stands behind them.
- **Tug of War:** a draw in its one round stays a draw. The results' unit is "wins", and there are no round dots.
- **Snowball Dodge's blizzard:** the walls come in gusts of 3, 116 frames apart (the roll needs 90), with a longer pause between gusts while the last wall crosses. The number of hearts and how many walls hit don't change.
- **Reindeer Relay:** the reindeer's legs aren't listed (it's not a person). A person's own number, and their record, is their fastest leg, so an old record that added up several legs can be bigger than new ones.
- **Stop the Clock's CPUs:** they press 0 to 1 s early (about 0.6 s on average) and go over in about 1 round in 7; a good CPU form makes them a little closer, a bad one a little looser.
- **Stop the Clock's times:** the end of round 3 shows your own three rounds at the bottom ("Yours: 0.40  Over  0.12"). The results with 6 or more people say "3 pts, 0.52 s" (time off only in rounds stopped in time), or "0 pts, all over"; "2 of 3 stopped" didn't fit in the two columns (it was 117 px, there are about 92). Ties: more rounds stopped in time, then less time off, as above. With 5 or fewer only the points fit, as before. Stop the Clock has no saved records, so 0153's upgrade isn't needed.
- **Names:** only words on screen changed (LAN, Server). Inside the code the ways are still `LAN`, `FAR` and `SRV`, and the server's scripts keep their names.

Ping Pong (Adam can change any of these):
- **No 3-2-1 before picking:** when the teams need the pick screen (a side with other than exactly one person), the room goes straight from the countdown phase to the pick screen with no digit, sound or "GO!". The "get ready" before the first serve stays; that is the countdown before a serve.
- **CPU levels:** the CPU uses single-player Ping Pong's Easy and Hard numbers (reaction, speed, when it misses, perfect returns, saving smashes). The CPU form picks a level between them in quarters, {0, 1, 1, 2, 4} for forms -2..+2: form -2 is exactly Easy, +2 exactly Hard, and the middle leans towards Easy (chill rule). Points to win, serves and rounds didn't change.
- **Two things single-player doesn't have,** because here CPUs play each other: a CPU only attacks (a charged smash) when it gets a lob, with Easy 20% and Hard 60%; and from the 5th hit of a rally each hit adds 6 to its difficulty (it gets tired). Without them two Hard CPUs never finished a point. (The fixer: it tires that early only against another CPU; see below.)
- **The CPU serves** with spin 0% (Easy) to 45% (Hard) of the time and never perfectly; it charges its power shots to 0-15% (Easy) or 40-50% (Hard).
- **Server delay:** on the server the delay is 2 x the measured one-way age - 2 frames, because a row travels Miyoo -> server -> Miyoo. 2 x - 1 was tried and added delay with no fewer guesses.
- **Relay:** the server passes a row on at once only with 4 or fewer people, at most once a frame per Miyoo; with more it keeps the timed sends, so a full room costs about what it did.
- **Drawing:** the drawn ball slides 2/3 of the way to its true place each frame after a rollback, the other player at most 4 px a frame; over 40 px, a new point or a score change snaps at once. While you hold for a power shot after the ball bounced on your side, the drawn ball waits at your paddle for up to 9 frames (`LAG_MAX` + 3), then catches up in 4 (the fixer: on your own Miyoo only when your buttons have a delay). All of this is drawing only; the game state is the same on every Miyoo.
- **Saved files:** none changed, so 0153's upgrade isn't needed for Ping Pong.

Volleyball (Adam can change any of these):
- **Who hits next:** only the person who is "up" can touch the ball: the one nearest the landing spot (10 px hysteresis so it doesn't flicker), never the last toucher on a team of more than one. A blinking ring (and an arrow for you) shows who it is. This is what stops spam bumping and keeps it clear who hits next.
- **Passes aren't timed:** A stays ready for 40 frames and touches as soon as the ball comes down to you. Standing in the right place is the skill for passes; the spike's timing is the only timing skill.
- **A spike needs no second button:** jump (B); if the ball meets your hands in the air on the 2nd or 3rd hit, within 40 px of the net and above it, it's a Spike. The D-pad at that moment picks where it goes. On the 1st hit a jump makes a bump, and the hint line says "No spike on the 1st hit".
- **No steering in the air:** the D-pad in the air only aims; the jump keeps half the speed you had before pressing B (the fixer: the whole speed drifted about 40 px past the ball). Steering in the air made jumps drift off the ball.
- **The Smash:** the ball glows at the top of a bump or set you can spike; a jump that meets it there (about 3 frames either side) is a Smash. Smash 2.5 px/frame (was about 4.5), Spike 1.75 px/frame. Long rallies make both a few frames quicker.
- **The serve can't be a fault:** it's always in and over. Letting go in the red box is a power serve, near it a good lob, earlier a soft lob towards the middle. "Too slow" means let go and try again. The server can't walk while serving. On your own serve the hint line at the bottom explains it, in place of a banner.
- **The set goes to the friend nearest the net,** for CPUs and people alike (the game can't tell who is a person on the other Miyoo).
- **CPUs** never spike on the 1st or 2nd hit; on the 3rd by the net about 1 in 4, and about 1 in 5 of those wait for the glow. They miss balls from the other side by chance (Spikes 26%, Smashes and power serves 54%, more on a bigger team, more when they're ahead, more as a rally goes on), and a miss means standing just beside the ball's path, not running the wrong way. They never miss their own team's passes (3 in 100 slips on a normal ball). After 8 overs, or once the clock ran out, their overs go into the gap with no aim, so no rally goes on forever.
- **Looks:** a small burst for a Smash instead of shaking the screen; the hint line sits on a dark band; the top bar shows each team's name at the outer edge, the score, and 3 touch pips.
- **Max stays 6** (3 v 3, as 0142 says); the spots for 5 a side are kept. **No blocks** at the net.
- **The fun line** shows the most smashes when someone made 3 or more, otherwise the longest rally (7 hits or more).
- **Saved files:** no records change, so 0153's upgrade isn't needed for Volleyball.
- **Feel targets missed** (numbers in HANDOFF.md): points last 17-22 s with people (the target was 12 s), 1 v 1 is easier for a beginner than in version 26 (68% of points against 51%), and CPUs return 93% of normal balls (target 97%). Shortening rallies only for CPUs made the CPUs weaker still, so it was left for Adam's playtest.

Fixer (after the review of all three parts; Adam can change any of these):
- **Two tap bugs on a stalling hotspot, fixed** (`check.sh net` and `check.sh hotspot` failed on most dice, also with version 26's `net.c`): a Miyoo dropped taps it was still holding when its guess showed the next screen for a moment after a copy of the game, and a boss whose taps all came through lost the powers after 10 s of being marked silent between copies. Now only the certain game drops waiting taps, and a press that reaches the room means the boss isn't gone. The checks pass with the default dice; `tap_sweep()` tries 16 more.
- **Ping Pong's tiring:** against a person the CPU plays exactly the single-player level for the first 16 hits of a rally (`TIRED_PERSON`), then tires (+6 a hit); against another CPU from the 5th hit as before. Without any tiring a rally against a CPU that never misses a plain ball made 6-minute matches. The games learn who is a CPU from the new `Match.cpus`. The person bot now wins much less (9% for a beginner against Easy, was 79%; HANDOFF.md has the table), but it never makes a power shot, which is how people win points: Adam's playtest decides whether 16 is right.
- **Ping Pong's pin:** for the one who holds, only when their buttons have a delay; on their own Miyoo without one a real miss shows at once. The other player and watchers keep it: that is where "it looked like a miss, then it came back" was seen.
- **The server's relay:** no empty packets to a Miyoo that has every row, and the timed packets' rhythm is left alone. The doubled delay on the server (`2 x worst - 2`) stays for every game for now: the "connection for every game" step after this round measures every game and decides (Adam's conditions there apply).
- **The cabinet when the picker drops:** as in version 26, a picker silent for 2 s (DROP) loses the cabinet; now it goes to a watcher if there is one. Waiting 10 s like the boss was tried, but then a dropped picker blocks the cabinet for everyone for 10 s, and version 26's own test (a picker gone for 4 s frees it) says otherwise.
- **Reindeer Relay's old bests:** a saved best from before (several legs added up) is bigger than a single leg, so any new run beats it and it leaves the top 5 within a few games. Nothing is lost and the file's layout is the same, so there is no 0153 upgrade.
- **Snow Volleyball, an idle server:** after 20 s without a press from the server a CPU serves for them, like Ping Pong (0150); everyone's line says "A CPU serves for Charly". Any press makes it theirs again.
- **Snow Volleyball, a friend's ball:** pressing A while a friend is up shows "Charly plays this one" on your line, instead of nothing.
- **Snow Volleyball's long points** (17-22 s with people, games ending on the clock): not changed. Shortening rallies for everyone changes the feel of every rally, so Adam's playtest comes first (PLAYTEST.md asks).
- **Snow Volleyball in the net check:** it is now one of the four games of `check.sh net` (chaos rounds and Party Mode), and `until_()` waits up to 20 minutes.
- **Checks (the fixer):** every `check.sh NAME`, `ROUNDS=400 check.sh net` (0 different), `check.sh hotspot`, `check.sh lagtest`, `screens.sh`, `build.sh`, `nets-test.sh` and `multiplayer/server/test.sh`, all with the default dice.

