# Decisions index

One file per decision, `NNNN-short-title.md`. This page sorts them by topic and says which ones to read first. It was written on 2026-12-14 ([0158](0158-cleanup-and-archive.md)).

**Rules**
- A decision file is never edited (CLAUDE.md). To change a decision, add a new file that names the old one and the part it replaces.
- A newer file only replaces the parts it names. Everything else in the older file still applies.
- **When you add a decision, add a line for it here**, under its topic, and mark what it replaces.
- "Status: proposed" on 0032 to 0120 doesn't mean "not decided": every one of them was built and shipped. Some files (0003, 0004, 0007, 0010, 0046, 0070, 0105, 0109, 0129 and later) have no status line; they are decided too.
- The numbers 0015, 0038, 0106 and 0107 were never used. Don't create them; take the next free number.
- Old names in old files: Snowberry is now Christmas Park ([0105](0105-christmas-park.md)), and many games and places were renamed ([0092](0092-new-game-and-place-names.md), table at the end of this page).

In each topic the list goes oldest to newest. **Read first** names the files that describe how it works today; read the older ones only for the parts the newer ones don't name.

## Workflow and releases

- [0001](0001-agent-workflow.md) How the two agents work together. CLAUDE.md is the live copy.
- [0008](0008-game-redesigns.md) The big run: five game redesigns, the post-game, who owns which file. History now; its game parts were replaced game by game (see each game below).
- [0012](0012-releases.md) Releases track the game's versions: the steps. File names replaced by 0105, numbers from v1.0 on by 0118.
- [0105](0105-christmas-park.md) The game is called Christmas Park; ROM and release file names `christmas_park-vX.gba`.
- [0118](0118-multiplayer.md) Multiplayer (see below); replaces 0012's version numbers from v1.0 on (v2.x since multiplayer).
- [0158](0158-cleanup-and-archive.md) The `archive/` folder, history files, and this index.

**Read first:** 0012 (steps) + 0105 (file names) + 0118 (numbers), and 0158.

## Dev ROM and testing

- [0007](0007-dev-sram-area.md) The dev ROM's save area (its SRAM map was later replaced by 0089).
- [0068](0068-dev-rom-simplified.md) One grouped dev menu, one naming pattern for test switches; changes 0007's menu and switch names.

**Read first:** 0068, and DEVELOPMENT_NOTES.md sections 10 and 11.

## Saves (GBA game)

- SRAM map: [0003](0003-sram-map.md) -> [0007](0007-dev-sram-area.md) (replaces 0003, adds dev ranges) -> [0089](0089-save-files-and-top-5.md) (three save files; replaces 0007's SRAM map).
- Record slots: [0002](0002-record-slots.md) -> [0004](0004-record-slots.md) (replaces 0002) -> [0009](0009-record-slots.md) (replaces 0004) -> [0017](0017-record-slots.md) (replaces 0009). Later additions: [0005](0005-ornament-progress.md) (slots 21-22), [0013](0013-win-tallies.md) (win tallies), [0018](0018-howto-wording-king-bait-stand-ins.md) (King of the Pond slot), [0023](0023-sled-hearts-levels.md) (slots 3-5), [0040](0040-ping-pong-ma-long.md) (Ma Long), [0065](0065-skiing-gateless-levels-hidden-endless.md) (skis), [0066](0066-save-converter.md) (50 slots), [0073](0073-easton.md) (Easton), [0082](0082-star-climb-1000-m.md) (Crumb), [0113](0113-saving-crashes-jingle-bells.md) (jingle bells).
- Converting old saves: [0066](0066-save-converter.md) (save version 8; replaces "older saves are not converted" in 0009, 0013 and 0017).
- Saving safely: [0113](0113-saving-crashes-jingle-bells.md) (survives a dead battery).
- Ornament progress: [0005](0005-ornament-progress.md); Jingle Flap's numbers replaced by [0076](0076-jingle-flap-gold-75.md).
- High scores: [0013](0013-win-tallies.md) -> [0090](0090-high-scores-top-5.md) (top 5 everywhere) -> [0104](0104-simpler-high-scores.md) (simpler, no Team 3v3; changes 0090) -> [0110](0110-snow-fort-roll-maps-heart.md) (every mode shown; changes 0090) -> [0160](0160-high-scores-derby-name.md) (Winter Derby's row shows who got it, without "Cross-country").

**Read first:** 0089, 0017 with its additions, 0066, 0113, 0005, 0090 + 0104 + 0110.

## Story, ending, settings and menus

- [0006](0006-story-and-town.md) Story structure and the town map.
- [0016](0016-mode-menu-one-list.md) The mode picker is one list (replaces "Mode picker" in 0008).
- [0036](0036-pause-change-level.md) "Change level" in the pause menu, the title screen tree.
- [0064](0064-settings-credits-save-reset-story.md) Settings: Credits, Title screen, Save & exit, Reset story (replaces the Settings part of 0008).
- [0089](0089-save-files-and-top-5.md) Three save files (changes 0064).
- [0105](0105-christmas-park.md) The name Christmas Park, the golden star ending (v0.7).
- [0109](0109-settings-splats-presents.md) Settings order (replaces 0064's), splats, presents' draw order.
- [0113](0113-saving-crashes-jingle-bells.md) Save & Exit text, no dead ends (changes 0064).
- How-to pages and wording: [0018](0018-howto-wording-king-bait-stand-ins.md), [0071](0071-bo-news-and-howto-a-b.md) (how-to pages with A and B only), [0095](0095-info-box-own-lines.md) (the doormat's info box; changes 0092).

**Read first:** 0006, 0105, 0109, 0113, 0089.

## Town map

- [0011](0011-family-house-signs.md) Family houses and signs -> [0022](0022-town-map-stage3.md) (stage 3; replaces the Chen deck and house sizes) -> [0026](0026-town-map-stage4.md) (stage 4; no signs, replaces 0011's sign part) -> [0031](0031-town-map-polish-5.md) (polish 5; replaces parts of 0026) -> [0037](0037-king-story-on-the-map-and-ice-puzzle.md) (King story, ice puzzle) -> [0045](0045-town-map-round-7.md) (round 7) -> [0047](0047-town-map-round-8.md) (round 8; Star Tower, Reindeer Roost) -> [0057](0057-town-map-round9-decorations-driveways.md) (round 9: Christmas on every house, driveways; replaces 0031's Rec Hall depth) -> [0083](0083-rec-hall.md) (taller Rec Hall; replaces 0057's) -> [0094](0094-gingerbread-tower.md) (the Star Tower becomes a gingerbread tower; changes 0047's look).
- Also: [0072](0072-town-reacts.md) (the town reacts when you can press A), [0084](0084-walk-up-sounds.md) (walk-up sounds), [0099](0099-audit-fixes.md) (v0.6.3 audit fixes).

**Read first:** 0057, 0083, 0094, 0072, then the older ones for parts not replaced.

## Living town, characters and dialogue

- Living town: [0039](0039-living-town.md) -> [0048](0048-living-town-2.md) (replaces parts of 0039) -> [0051](0051-living-town-3.md) (replaces parts of 0048) -> [0052](0052-riding-things-and-prints.md) -> [0074](0074-family-idles.md) (family idles) -> [0075](0075-everyone-stays-home.md) (everyone stays home; replaces 0018's stand-in table) -> [0080](0080-walking-speed-handheld-no-friend-counter.md) (walking speed, handheld, no friend counter) -> [0085](0085-walk-run-speed-and-pony.md) (walk 1.5, run 2.8; replaces 0080's speeds).
- Dialogue: [0071](0071-bo-news-and-howto-a-b.md) (Bo's lines; replaces 0048's) -> [0111](0111-banter-and-tips.md) (banter, tips in their own box; replaces 0048's townsfolk lines) -> [0112](0112-dialogue-audit-fixes.md) (fixes) -> [0159](0159-relationship-dialogue-and-text-fit.md) (lines that fit the family, deadpan brother guide; plus text-fit fixes in four games and the ornament screen).
- Cats: [0049](0049-begonia-torbie.md) (Begonia; replaces 0045's), [0073](0073-easton.md) (Easton) -> [0079](0079-cats-round-2.md) (changes 0073) -> [0087](0087-arm-pats-easton-front-quit-scores.md) (changes 0079).
- Looks: [0028](0028-sprites-from-photos.md) (sprites from photos) -> [0044](0044-cherry-hair-and-glasses.md) (Cherry's hair and glasses) -> [0058](0058-cherry-santa-hat.md) (Cherry's Santa hat; replaces Cheng's hat in 0028) -> [0091](0091-cherry-gives-hats.md) (Cherry gives everyone hats; changes 0058).
- Character select: [0078](0078-character-select-order.md).
- Crumb in town: [0102](0102-crumb-in-town-and-ornament.md).

**Read first:** 0075, 0085, 0111, 0112, 0159, 0087, 0091, 0078.

## Mini games (single player)

### Jingle Flap
- [0070](0070-jingle-flap-cities.md) City skylines -> [0076](0076-jingle-flap-gold-75.md) (Gold at 75; replaces 0005's numbers).

**Read first:** 0076, 0070.

### Ping Pong and Ma Long
- [0040](0040-ping-pong-ma-long.md) Ma Long and the golden paddle -> [0050](0050-ma-long-easier.md) (easier; replaces 0040's speeds and kill) -> [0053](0053-ma-long-hits-like-hard.md) (replaces 0040's shots) -> [0054](0054-ma-long-perfect-smash-returns.md) -> [0055](0055-ma-long-fast-returns.md) -> [0059](0059-ma-long-arena-and-menu.md) (arena, one medal, menu; replaces "Unlocking him" in 0040) -> [0088](0088-v062-feedback.md) (v0.6.2 feedback) -> [0096](0096-dragon-smash-is-a-surprise.md) (changes 0088) -> [0097](0097-dragon-smash-animation.md) (changes 0088) -> [0098](0098-bo-cheers-and-crumb-polish.md) (Bo cheers) -> [0100](0100-dragon-and-hole.md) (changes 0097) -> [0103](0103-dragon-smash-punishes-auto-hits.md) (changes 0096) -> [0108](0108-golden-paddle-and-camera.md) (you give Bo the golden paddle; replaces 0098's cheer).

**Read first:** 0059, 0103, 0100, 0108, then 0053 to 0055.

### Ice Fishing
- [0010](0010-ice-fishing-bait-and-obstacles.md) Bait and obstacles -> [0019](0019-ice-fishing-casts.md) (three casts, power meter, King of the Pond; replaces 0008's Ice Fishing parts) -> [0029](0029-king-of-the-pond-polish.md) (replaces parts of 0019) -> [0033](0033-ice-fishing-shark.md) (the Ice Shark) -> [0042](0042-ice-fishing-catch-strip-new-fish.md) (catch strip, new fish; replaces parts of 0019 and 0029) -> [0061](0061-ice-fishing-shark-side-to-side.md) (shark side to side; replaces parts of 0033).
- The King story on the map: [0037](0037-king-story-on-the-map-and-ice-puzzle.md).

**Read first:** 0061, 0042, 0029, 0019.

### Winter Derby (was Pony Gallop, then Show Jumping)
- [0020](0020-show-jumping-auto-run.md) Auto-run with real fences (replaces 0008's Show Jumping) -> [0025](0025-show-jumping-simple.md) (tap and hold, count the poles; replaces parts of 0020) -> [0032](0032-show-jumping-rings-and-garlands.md) (rings and garlands; replaces 0025's Cross-country fences) -> [0043](0043-horse-duck-speed.md) (duck dash, spacing) -> [0060](0060-show-jumping-garland-depth-crouch-smoke-score.md) (replaces 0025's Cross-country scoring) -> [0087](0087-arm-pats-easton-front-quit-scores.md) (Cross-country saved on quit) -> [0113](0113-saving-crashes-jingle-bells.md) (Ella's jingle bells harness).

**Read first:** 0060, 0032, 0025, 0113.

### Snow Dash (was Sled Dash) and skiing
- [0023](0023-sled-hearts-levels.md) 3-heart levels -> [0030](0030-sled-level-scoring-removed.md) (no score in levels; replaces parts of 0023) -> [0034](0034-sled-missed-gates-and-family.md) (missed gate costs a heart, the family pushes) -> [0063](0063-sled-cherry-three-pushers.md) (replaces 0034's Cherry row) -> [0065](0065-skiing-gateless-levels-hidden-endless.md) (skis from Cherry, hidden Endless; replaces parts of 0034) -> [0067](0067-skiing-round-2.md) (gates back; replaces parts of 0065) -> [0069](0069-big-hill-round-3.md) (forest banks, tricks together) -> [0086](0086-hill-pop-in-and-ski-friends.md) (nothing pops up, ski friends only on skis) -> [0088](0088-v062-feedback.md) (Hard sled).

**Read first:** 0069, 0067, 0086, 0065.

### Gingerbread Jump (was Gift Tower, then Star Climb)
- [0021](0021-star-climb.md) Star Climb (replaces Gift Tower in 0008) -> [0027](0027-star-climb-camera-and-feel.md) (camera and feel; replaces parts of 0021) -> [0035](0035-star-climb-higher-bounce.md) (replaces 0027's bounce) -> [0041](0041-star-climb-round-7.md) (clouds, zones; changes 0027) -> [0046](0046-star-climb-no-family-windows.md) (replaces section 4 of 0041) -> [0056](0056-star-climb-slower-movers.md) (replaces 0027's mover speed) -> [0062](0062-star-climb-200m-places.md) (200 m places; replaces 0041's zone heights) -> [0077](0077-star-climb-clouds.md) (replaces 0062's cookie rates) -> [0081](0081-star-climb-blocks-and-sizes.md) (blocks, sizes; replaces parts of 0062) -> [0082](0082-star-climb-1000-m.md) (the 1000 m moment; replaces 0062's places list) -> [0088](0088-v062-feedback.md) (changes 0081) -> [0093](0093-gingerbread-climb.md) (gingerbread house and Crumb; changes 0082's look) -> [0098](0098-bo-cheers-and-crumb-polish.md) (Crumb's scenes; changes 0093) -> [0101](0101-gingerbread-rocket.md) (gingerbread rocket; changes 0041's look).

**Read first:** 0093, 0101, 0082, 0062, 0077, 0081.

### Snowball Fight (Snow Fort)
- [0014](0014-snowball-fight-stage2.md) Stage 2 (changes 0008) -> [0024](0024-snowball-ab-throws-wall-hits.md) (A throws, B charges, wall hits; changes 0014) -> [0110](0110-snow-fort-roll-maps-heart.md) (A throws and charges, B rolls, new maps, Endless heart; replaces 0024's controls) -> [0114](0114-snow-fort-endless-types.md) (Endless: four ways to move; changes 0014's Endless).

**Read first:** 0110, 0114, 0024 (wall hits).

## Onion OS and the Miyoo cards

- [0113](0113-saving-crashes-jingle-bells.md) Power-cut safe saving, the save guard.
- [0115](0115-boot-to-main-menu.md) Gift cards start in Onion's main menu.
- [0116](0116-menu-button-refresh-roms.md) MENU on Onion's screens opens the options.
- [0117](0117-start-at-title-screen.md) Christmas Park always starts at its title screen.
- [0121](0121-settings-visible.md) Settings visible (replaces "Recents tab on" in 0115) -> [0126](0126-main-menu-scroll-bar.md) (all five icons with a scroll bar; replaces 0121).
- [0131](0131-gift-settings-per-miyoo.md) The gift's settings win once per Miyoo and card version -> [0135](0135-loading-keeps-wifi-and-ssh.md) (loading keeps Wi-Fi and SSH; changes one detail of 0131).
- [0151](0151-saved-wifi.md) The Miyoo remembers Wi-Fi networks.
- [0161](0161-load-over-wifi-same-as-sd-card.md) Gift Miyoos keep Wi-Fi and SSH on; loading over Wi-Fi (`reset-miyoo.sh`) gives the same Miyoo as an SD card made with `make-card --ssh`.
- [0162](0162-miyoo-tools-use-miyoo-kit.md) The Miyoo tools run miyoo-kit: Christmas Park is a pack (`tools/miyoo/pack.txt`), `make-card`, `reset-miyoo`, `setup-card` and `deploy.sh` are wrappers, the old scripts are `*-legacy`; `reset-miyoo.sh` takes the setup folder (changes 0161's image), `setup-card.sh` does the full repair.
- [0163](0163-saves-move-forward.md) Saves move forward: no update overwrites a save (each new version converts old saves and keeps a backup); a build never contains a save; a new save format changes its `save-versions` line in `pack.txt`; the Miyoo tools touch saves only to reset, after a backup. Adds to 0153, 0156, 0162.
- [0164](0164-card-files-cleanup-waits.md) The cleanup of `tools/miyoo/card-files/` (plan B3, "stage C" in #219) waits until the wrapper scripts have run on a real Miyoo and the `*-legacy` scripts are retired. Adds to 0162.
- [0165](0165-updates-keep-settings.md) An update (a miyoo-kit update ZIP or `kit ssh update`) keeps the Miyoo's own settings: it sets the theme and what Christmas Park needs, never touches Wi-Fi, keeps the rest. `pack.txt` names the stamps with `hook update-keeps-settings`. A fresh card still does 0131's full reset. Adds to 0131.
- [0166](0166-ornament-attack-hold-a.md) Ornament Attack (multiplayer): holding A keeps throwing, still one snowball in the air each. Charly's playtest, version 30.
- [0167](0167-volleyball-charly-feedback.md) Snow Volleyball from Charly's playtest (multiplayer version 30): CPU blocks are a late guess (they blocked 80 to 95% of their tries), a Smash dives in 1.5 times as fast as a Spike with a flash, ring and gold trail, a faster power serve, CPUs spike a bit more (still weak), a how-to line for blocking. Adds to 0152, 0154, 0157.
- [0168](0168-ping-pong-medium-cpu.md) Ping Pong (multiplayer): every CPU plays like Christmas Park's Medium, people's side reach is +6 px (28) instead of +12, and CPU-only team matches finish by themselves. Charly's playtest, version 30. Replaces 0155's catch-up rule and form spread.

**Read first:** all of these except 0121 still apply. The how-to is [docs/miyoo-setup.md](../miyoo-setup.md).

## Multiplayer

- Foundation: [0118](0118-multiplayer.md) (multiplayer, the game list, Party Mode, v2.x numbers) -> [0119](0119-multiplayer-connection.md) (how it connects and opens) -> [0120](0120-multiplayer-other-networks.md) (home Wi-Fi, other houses) -> [0122](0122-multiplayer-games-and-menus.md) (18 games, teams, menus) -> [0123](0123-party-mode-for-ten.md) (Party Mode holds 10; replaces 0118's limit of 4) -> [0124](0124-cpu-players-and-lobby.md) (CPU players; replaces "real people only").
- Connection and menus: [0125](0125-endless-tabs-connection.md) (Endless games, tabs, Multi-player in Settings) -> [0127](0127-waiting-pausing-records.md) (waiting, pausing, records; replaces 0119's timers and menu) -> [0128](0128-far-away-hotspot.md) (far away over a hotspot) -> [0133](0133-multiplayer-note-never-repeats.md) (replaces 0125's note format) -> [0138](0138-join-tabs-and-wifi-names.md) (Join tabs, Wi-Fi names) -> [0150](0150-who-pauses.md) (only the boss pauses) -> [0151](0151-saved-wifi.md) (saved Wi-Fi).
- The Park server: [0147](0147-server-rooms.md) (server rooms) -> [0149](0149-park-server-virginia.md) (northern Virginia; replaces 0147's region). Setup: [docs/park-server-setup.md](../park-server-setup.md).
- Lobby and roles: [0145](0145-park-map-lobby.md) (the park map is the lobby, version 24) -> [0148](0148-away-and-roles.md) (people who step away, the picker, the room opener).
- Teams: [0142](0142-team-party-mode.md) (Team Party Mode) -> [0143](0143-team-rules-picks.md) (changes 0142) -> [0146](0146-ping-pong-teams.md) (Ping Pong in teams) -> [0155](0155-ping-pong-cpus-against-people.md) (Ping Pong's CPUs against people; its catch-up rule, form spread and "only against a person" replaced by 0168) -> [0168](0168-ping-pong-medium-cpu.md) (version 30: every Ping Pong CPU plays like Christmas Park's Medium, CPU-only matches finish by themselves, the reach is +6 px instead of 0129's +12).
- Saves: [0153](0153-save-upgrades.md) (updates never lose saves) -> [0156](0156-save-upgrades-built.md) (built; the table of every saved file) -> [0163](0163-saves-move-forward.md) (the rule for every update and every Miyoo tool).
- Feedback rounds. Each one is the spec for one version; where two cover the same point, the newer wins: [0129](0129-multiplayer-feedback-round.md) (version 12; replaces what it contradicts in 0118, 0122, 0124) -> [0130](0130-multiplayer-second-feedback.md) (13) -> [0132](0132-multiplayer-third-feedback.md) (14) -> [0134](0134-multiplayer-fourth-feedback.md) (15) -> [0136](0136-multiplayer-fifth-feedback.md) (16) -> [0137](0137-multiplayer-audit-answers.md) (version 16 audit answers) -> [0139](0139-multiplayer-sixth-feedback.md) -> [0140](0140-multiplayer-seventh-feedback.md) -> [0141](0141-multiplayer-eighth-feedback.md) (19) -> [0144](0144-multiplayer-ninth-feedback.md) (23) -> [0152](0152-feedback-v26.md) (27; Volleyball rebuilt) -> [0154](0154-volleyball-slow-links.md) (28; Volleyball on slow links) -> [0157](0157-feedback-v28.md) (29) -> [0167](0167-volleyball-charly-feedback.md) (30, Volleyball).

**Read first:** 0157, the file for the game you touch, 0156, 0149, 0150, 0148, 0145. The rules every game must follow are in [multiplayer/HANDOFF.md](../../multiplayer/HANDOFF.md).

## Repo housekeeping

- [0158](0158-cleanup-and-archive.md) The `archive/` folder, `multiplayer/history/`, and keeping this index up to date.

## Names then and now

| Old name | Name today | Changed in |
|---|---|---|
| Snowberry | Christmas Park | [0105](0105-christmas-park.md) (v0.7) |
| Ping Pong Pals (GBA) | Ping Pong | [0092](0092-new-game-and-place-names.md) |
| Sled Dash | Snow Dash | [0092](0092-new-game-and-place-names.md) |
| Big Hill | Cascade Mountain | [0092](0092-new-game-and-place-names.md) |
| Gift Tower, then Star Climb | Gingerbread Jump | [0021](0021-star-climb.md), [0092](0092-new-game-and-place-names.md) |
| Star Tower | Gingerbread Tower | [0092](0092-new-game-and-place-names.md), [0094](0094-gingerbread-tower.md) |
| Pony Gallop, then Show Jumping | Winter Derby | [0004](0004-record-slots.md), [0092](0092-new-game-and-place-names.md) |
| Far away (multiplayer) | Direct | version 25 |
| Home Wi-Fi, Park server (multiplayer) | LAN, Server | version 27 |
