# 0159: Dialogue that fits the family, and text-fit fixes

Date: 2026-12-14 · Status: accepted (Adam picked every quoted line) · Adds to [0111](0111-banter-and-tips.md) and [0112](0112-dialogue-audit-fixes.md)

Two read-only audits on 2026-12-14 found lines that don't fit how the family is related, and text that runs into other text. Adam picked the fixes below.

## Who is who (for future lines)

- Adam and Charly are brothers, and they made the game.
- Billy and Lillian are siblings. Lillian has heard about the King of the Pond all her life.
- Cheng is Bo's big brother.
- Easton is Adam's old cat. He lives with the Wangs now (Aiden, Ella and Alyssa).

## Dialogue (gba/src/world_map.cpp)

- **Adam and Charly to each other:** when you play as one of them, the other one is the only guide. He's deadpan all the way, not only in his opening line. The hints and explanations keep the same game info. Only the personal framing changes. Adam's picks:
  - Intro: "Oh. It's you. Fine. / Welcome to Christmas Park." (no "Hi Adam!").
  - After the ending: "You made this game. / Why are you playing it?" replaces "Thanks for playing our game! / We hope you liked it!".
  - Claude wrote the other deadpan lines (intro, handovers, hints, "How am I doing?", greetings, the photo again, the ending start, all presents found). They're listed in the PR so Adam can review them. They're only said when the player is Adam or Charly (`playing_a_guide()`).
- **A guide's own record:** when a game's record belongs to Adam or Charly and you're not him, that guide says "That's MY record. / Good luck. Really." in place of "Go for it! We won't tell them you're coming." and the other "their record" lines. If the guide who read out the record isn't the holder, the holder says it, so "MY" is always true.
- **Billy to Lillian at the igloo:** before her Ice Fishing Gold, "You've heard me. The King / of the Pond is REAL." replaces "Shh! Something HUGE swims..." and "I call him the King of the Pond..." (so there's no second "Shh!" after his own "Shh! Lillian! The fish!"). When he gives her the King bait, "Stop laughing. He's real. / Take my golden bait." replaces "Something lives under this ice...", "I've fished here all my life..." and "So I want you to have this...". Everyone else keeps today's lines.
- **Bo to Cheng, Ma Long's news:** the first line is "YOU won on Hard, Cheng?! / ...Okay. Fine. Good job." The rest is unchanged.
- **Cheng to Bo:** "Mom said share the paddle!" only until Bo has the golden paddle (`say_when::BEFORE_PADDLE`, `progress::malong_cheered()`).
- **Most played, as Bo:** "Most played: Ping Pong! / Cheng's still in shock." (everyone else: "Bo is so proud.").
- **Aiden, as Adam or Charly:** "Your old cat watched! He / says it needs whiskers." (his sisters keep "Our cat Easton watched!").
- **Alyssa:** "I'm telling Mom!" (capital M).
- **Kept as they are:** Cheng's "I'm telling Mom, Bo." and Adam's and Charly's snowball lines.

## Text fit

- **Snow Dash Endless:** "New high score!" moves to x=20 (it spans -37..77), so it clears "Score 10007" on the left and the hearts on the right.
- **Winter Derby cross-country:** its "New high score!" moves up to y=-62, off the message plate at y=-40 ("Pole down!").
- **Gingerbread Jump how-to:** "Cracked 1 jump" (was "Cracked 1 jump only", which touched the border).
- **Ice Fishing how-to pictures:** "Let go" (was "Let go: stop") and "Shadow..." (was "Its shadow..."). The 72 px screen is too narrow for the old words.
- **Ice Fishing hint:** "Shark shadow! It's coming" (was "A shark's shadow! It's coming", which ran into the music "Off" notice).
- **Ornament screen:** a best record too wide for the panel drops its mode's name. So Winter Derby shows the cross-country score alone ("999"), and 4 or 5 digits fit too. The other games' records already fit and are unchanged.
