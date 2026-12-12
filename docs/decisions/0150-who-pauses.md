# 0150: Only the boss pauses for everyone; START never flickers

Adam, 2026-12-12, after playing version 25 on two Miyoos on one weak hotspot: pressing START in a game made "Back" and "Keep playing" flicker over each other, the menu closed by itself, and the game never paused for anyone else.

## What Adam decided

- **START from anyone else** opens their own menu (Back, Take a break, Settings, Leave, ...) and the game **goes on** for everyone. While it is open their character does nothing (a CPU only if they choose "Take a break"). It stays open until they close it: it never closes by itself and never flickers.
- **The boss** (who started the game: the picker of 0145, with the host's powers) **pauses for everyone** with START, like before, and only the boss (or the one who takes over from an idle boss, 0148) lets it go on.
- **The boss sees everyone's connection:** who has a bad or lost connection, not only their own. Everyone else keeps seeing only their own.

## Why it went wrong (for the agents)

The host drops buttons that arrive too late (net.c, `LATE`), and core.c sent the pause (and every command: breaks, wishes, orders, take-overs) for only 12 frames. On a weak connection all 12 can be dropped: the Miyoo's own guess showed its pause, the host's rows didn't have it, so the menu's text flipped, and core.c closed a menu "without a pause" after 20 frames. Requests must arrive however bad the connection is, and a menu must be drawn from what this Miyoo chose, not from a guess that can be rolled back.
