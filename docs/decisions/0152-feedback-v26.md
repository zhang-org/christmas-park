# 0152: Feedback on version 26: hold A to start, cabinet hand-off, Ping Pong, Volleyball rebuilt

Adam, 2026-12-12 evening, after playing version 26 with Charly on two Miyoos (Direct and Park server). This becomes multiplayer **version 27** (the rules and the room change, so v26 Miyoos can't play with it). It is built on top of saved Wi-Fi (0151, PR #197).

## What Adam decided

**Park and lobby**
- **Hold A to start.** On a game's how-to page (not the teams ready page) the boss holds A to start the game. Everyone keeps full control: nobody who didn't press A is turned into a CPU, and not everyone has to press A. Anyone who wants a CPU to play for them picks it in their START menu.
- **Party Mode teams** are a menu item like "Setup", and open the same team menu, instead of being hidden behind the games.
- **Taking a break** no longer shows the cloud icon over the person. (The benches stay as 0148 made them: 3 benches, one person each; when all are taken, the next person sits on the snow where they are.)
- **Cabinet hand-off.** When the picker walks away from the cabinet and someone else takes over, the cabinet shows the new picker's face, and the new picker is told they are picking. The new picker keeps it: the old picker walking back does **not** take it back (Claude's call; Adam can change it).
- **Renames:** "Park server" becomes **Server**, "Home Wi-Fi" becomes **LAN**, everywhere in the game and its help.

**Games**
- **Tug of War** is one round. (Adam's own rule change, so it's allowed; see the rule about not changing points or rounds when tuning.)
- **Snowball Dodge's blizzard** gives the dash enough time to recharge: it should be hard, but not unfair.
- **Reindeer Race splits** with uneven teams: every run is listed on its own, in the order it was run, instead of adding up one person's runs. So the fastest isn't always on top, and runs can be compared.
- **Ping Pong:** no 3-2-1 countdown before choosing teams. The multiplayer CPUs stay inside the single-player range: the Hard CPU is at most as good as the single-player Hard CPU, and the Easy CPU at least as good as the single-player Easy one.
- **Ping Pong's connection** felt better on Direct than on the Server, and the ball sometimes looked like a miss and was then returned. **Measure, then fix:** play pretend matches with Direct-like and Server-like delays, measure where the guess goes wrong and why the Server feels worse, then fix it in this round, with the numbers in HANDOFF.md.
- **Snow Volleyball is rebuilt** (Adam: "Full rebuild now"). It must keep Adam's points:
  - The serve works like Ping Pong's: hold to fill the power meter, let go to serve.
  - Two players can never hit the ball right after each other while it is still going up (spamming bump).
  - A spike is allowed on the 2nd hit of a side, never the 1st.
  - The perfect spike is much slower than now: hard to return, not impossible.
  - Overall it must stop feeling clunky: clear who hits next, readable ball height and landing spot, and controls that do what you expect. It follows the multiplayer chill rule (the crowd is the challenge, CPUs are weak) and keeps the points to win and the rounds as they are.

## For the agents

- Build on branch `adam/mp-feedback-0152` (on top of `adam/saved-wifi`). `PARK_VERSION` goes to 27.
- Rollback-safe as always: state is whole numbers, stepped only from state plus the room's rows; drawing and sound never write state.
- Every change also updates the how-tos, hints, `multiplayer/HANDOFF.md` and `multiplayer/PLAYTEST.md` ("New in version 27").
- Design questions that come up while building are Claude's calls, written at the end of this file under "Claude's calls", for Adam to change.
