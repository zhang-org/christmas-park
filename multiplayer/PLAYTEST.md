# Playtest sheet

For Adam and Charly. Bots found what was broken or unfair; only you can tell if it's fun. Write one word per game: **keep**, **fix** or **drop**, and what bothered you.

Only the checks for every version and the newest version's list live here. The lists for older versions ("New in version 8" to "New in version 28") are in [history/playtest-history.md](history/playtest-history.md), newest first.

## First: does it connect?

1. **Nearby** (both in one room): one opens a room, the other joins. Nothing needs Wi-Fi.
2. **Direct** (each at home; called "Far away" before version 25): both Miyoos on Wi-Fi first (Settings, then Wi-Fi, in Multi-player; or Onion's Settings). Whoever opens the room picks Direct and reads out the code.
3. **Server** (each at home, only when the server is on; called "Park server" before version 27): like Direct, but the room is on our server. See "New in version 25" in [history/playtest-history.md](history/playtest-history.md).
4. Back on the park map, press A at the game cabinet and play **Party Mode** with 3 games.
5. Press START in a room, and leave. Then join again.
6. Short press on POWER in a room: tell Claude what happens. It probably ends the room.

## Alone, with CPUs

Open a room, press A at the game cabinet in front of the tree, choose CPUs and press A on some characters. Then Start.

- Is it clear how to add a CPU, without reading this?
- Which CPUs are too good, too bad or odd? Since version 12 a first-time player should beat a CPU about half the time.
- Now someone else joins and chooses a CPU's character. Does that feel right?

## With two people

| Game | What to judge |
|---|---|
| Ping Pong | Can you return a perfect A serve now? Is it fun when both are good? Is a match to 5 about 1.5 to 2 minutes? Version 30 ([0168](../docs/decisions/0168-ping-pong-medium-cpu.md)): does the CPU now feel like single-player Ping Pong on Medium (it runs to the ball, places its returns, attacks your easy balls, floats your hard ones)? Can a small kid still win sometimes? Is the reach (+6 px, was +12) still kind enough, and no longer obvious? In teams (3 or more), once only CPU matches are left, do they finish by themselves within a few seconds? (Teams since version 24: see "New in version 24" in [history/playtest-history.md](history/playtest-history.md).) |
| Snow Fort | Do the dots that show your throw help, or make it too easy? Does the blizzard come too early? |
| Stop the Clock | A game show since version 23 (0144). Tense or dull? Does seeing someone else's podium light up tempt you to stop too soon? Is the reveal, closest last, fun to watch? |
| Red Light, Santa | Running against sneaking: is either always better? Is the bell fun? |
| Snowball Dodge | Are the rounds long enough? |
| Hot Present | Do you throw it, or only chase and touch? |
| Paint the Snow | Walking only since version 15 (no throwing). Is it still fun with 2? |
| Ice Bumpers | Dash is 70% as strong now. Too soft? People who are out float in their tube: funny or confusing? |
| Cookie Grab | Every cookie is 1 point, coal -1. Is landing on a head (they drop one) worth doing? |
| Sled Race | No snowballs or flips now. Does holding A for a higher jump feel different enough from a tap? Try it with up to 10 too. |
| Ice Hockey | Passing against shooting. Can you follow the puck (the orange bubble is over whoever has it)? |
| Snow Volleyball | Does a Smash (B, then A at the top of the jump, when the ball glows gold) feel clearly better than a plain Spike? Can you block a CPU's spike (B by the net as they spike)? Do the CPUs still block too often? |
| Present Stack | The 7 classic shapes now, goals 10 rows (1-2 people) and 12 (3-4). Too easy or too hard? |

## Later, with four or more

- Can everyone find themselves at once, and say why they were hit?
- How long do the first ones out wait? Do they keep playing (snowballs, clouds), or look away?
- Teams: are 2 against 1 and 3 against 2 fair?
- Hand it to someone who never played, and say nothing. Where do they get stuck?

## New in version 29: Adam's v2.7.0 feedback (0157)

Version 28 Miyoos can't join version 29 rooms.
1. **Volleyball, late A:** let the ball go just past your head, then press A. It should still bump or set (up to about 0.13 s late). The ball may snap back a little to your hands.
2. **Volleyball, mashing:** mash A the whole rally. After two misses in a row you can't swing for 1/3 s, so mashing should lose to pressing on time. One early press and a quick second press should still work.
3. **Volleyball, gold:** jump by the net. The ball should glow gold while you're at the top of your jump, and A then gives "Smash!".
4. **Stop the Clock:** the last digit on the board should run (.01, .03, .05, ...), not stay at 0.
5. **Curling, Setup:** pick Curling at the cabinet and open Setup. Choose 4 or 8 stones a team (4 is the default, and Party Mode always plays 4). With 8, an end has 16 stones.
6. **Curling, teams:** with 2 people and 2 CPUs, Setup lets you choose the teams: both of you against the CPUs, or each with a CPU. Chosen teams are always 2 v 2.
7. **Curling, start of each end:** the "End 1 of 2" box comes up, and nobody's turn or clock starts until it's gone ("Get ready!").
8. **Curling, house and timer:** the rings are bigger (about 20%), and a turn is skipped after 20 s instead of 12.

## New in version 30: from Charly's playtest (0166, 0167, 0168)

Version 29 Miyoos can't join version 30 rooms.

**Ornament Attack:** hold A while you walk: a snowball goes up each time the last one is gone. Tapping still works.

**Ping Pong:** does the CPU run to the ball, place its returns and attack easy ones, like single-player Medium? Is the reach (+6 px now) still kind enough? In teams, finish your match: once only CPU-vs-CPU matches are left they finish within a few seconds.

**Snow Volleyball:** play 1 v 2 or 2 v 2 against CPUs.
1. **CPU blocks:** spike a lot, also straight across without moving the crosshair. A CPU should only now and then get a "Block!" (before, about 1 in 40 spikes, and nearly every CPU that tried got it; now about 1 in 200 or fewer). Tell us if it still feels like they block too much.
2. **Smash:** jump by the net and press A when the ball glows gold. You should see a flash and rays at your hands, a gold trail, a big "Smash!" and hear a ring on top of the hit. The ball dives down fast, clearly faster than a plain "Spike!" (pale trail, small word). Can the other side still dig a Smash now and then?
3. **Power serve:** hold A and let go in the red box. "Power serve!" should be big, ring, and the ball should cross in about 2/3 of a second (it took a full second before).
4. **CPU spikes:** the CPUs spike a little more often (still mostly plain, slow-ish ones), so you can practise blocking: when one jumps by the net, your line says "They spike! B by the net: Block". Jump by the net in front of them.
5. **How-to:** the 3 lines now say A hits and serves, B jumps (then A spikes), and B blocks. The little Miyoo shows you blocking a spike on the 3rd line.

## Listen

Nobody has heard the new songs and sounds yet. Which ones are too loud, ugly or annoying? Least sure: the crowd's cheer and "aww", and the rumbles.
