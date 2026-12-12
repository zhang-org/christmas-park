# 0150: Only the boss pauses for everyone; START never flickers

Adam, 2026-12-12, after playing version 25 on two Miyoos on one weak hotspot: pressing START in a game made "Back" and "Keep playing" flicker over each other, the menu closed by itself, and the game never paused for anyone else.

## What Adam decided

- **START from anyone else** opens their own menu (Back, Take a break, Settings, Leave, ...) and the game **goes on** for everyone. While it is open their character does nothing (a CPU only if they choose "Take a break"). It stays open until they close it: it never closes by itself and never flickers.
- **The boss** (who started the game: the picker of 0145, with the host's powers) **pauses for everyone** with START, like before, and only the boss (or the one who takes over from an idle boss, 0148) lets it go on.
- **The boss sees everyone's connection:** who has a bad or lost connection, not only their own. Everyone else keeps seeing only their own.

## Why it went wrong (for the agents)

The host drops buttons that arrive too late (net.c, `LATE`), and core.c sent the pause (and every command: breaks, wishes, orders, take-overs) for only 12 frames. On a weak connection all 12 can be dropped: the Miyoo's own guess showed its pause, the host's rows didn't have it, so the menu's text flipped, and core.c closed a menu "without a pause" after 20 frames. Requests must arrive however bad the connection is, and a menu must be drawn from what this Miyoo chose, not from a guess that can be rolled back.

## Adam's answers to the audit (2026-12-12)

- **Taps outside a game are never lost.** Outside a running game (park map, cabinet, how-to, teams, results, podium, Party pages), a press that reaches the room late still counts, a moment later. In a running game late buttons are still skipped, as before, so it stays fair.
- **The boss keeps the role through bad moments.** It moves only after about 10 seconds without a connection, or when the boss really leaves. A boss back from a break in the same game takes it back. The news line says it every time it moves ("Charly is the boss now").
- **Leftover menus close when a new game starts** (from the map into a how-to, or a new round after Play again). Inside one game a menu still never closes by itself.
- **The boss's connection list measures the Miyoo running the room too** (on Direct, Home Wi-Fi and Nearby), from how late its packets reach everyone, instead of always showing it as good.
- **In a running game, someone else's START menu says "The game goes on"** as its title, and its first line is "Back to the game".

## Adam's answers to the second audit (2026-12-12)

- **Ping Pong never waits forever:** after 20 seconds without a serve (or a pick on the pick screen) a CPU does it for them, and the other player's hint says "Charly has the menu open". 20 s, not 10, so a short connection problem doesn't hand the serve over. Points and win-by-2 don't change.
- **Two Miyoos only:** the room's own Miyoo keeps full bars when its one guest is slow; only the guest's bars drop.
- **Party wins count** for someone who took a break and had a CPU play some games for them. The podium shows a small "CPU helped" note.
- **Someone leaving never changes the results.** Places and team wins come from the whole game, everyone who played counts, and the results page stays as it was when the game ended: the person who left stays on it (marked as gone). Leaving only changes who is in the room: Play again, the teams, the park map and everything after. (If that turns out to be too much, fall back to: scores as they stood, leavers just not shown.)
- **A mid-party joiner replaces the extra CPU:** they join the side with fewer people and take that side's extra CPU's place.
- **Late taps never spill into the next screen:** taps that were waiting when the screen changes are dropped.

## Claude's calls on the Park server (2026-12-12, Adam can change them)

- **A Park server room comes back after the server restarts** (a Fly.io move or crash): the Miyoo that opened the room keeps its opener ticket, and the room code service can give the opener a fresh one for the same code (it proves it with the room's secret). The others rejoin as usual.
- **A Park server room lives as long as the server keeps it (6 hours),** so the room code and the tickets last 6 hours too, not 4. When a room is too old: "This room is too old. Leave and open a new one."
