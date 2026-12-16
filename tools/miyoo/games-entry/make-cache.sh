#!/bin/sh
# Makes Roms/ChristmasPark/ChristmasPark_cache6.db: Onion's game list for Christmas Park's Games entry, matching
# miyoogamelist.xml ("Christmas Park"). Onion's own format (as Roms/GBA/GBA_cache6.db was), so the first open shows the
# right name; "Refresh roms" rebuilds it from miyoogamelist.xml. Only whoever changes the entry runs this (needs sqlite3,
# Mac); the .db is committed. Kit plan stage F: keep it until a real Miyoo shows Onion builds it from the gamelist alone.
cd "$(dirname "$0")/Roms/ChristmasPark" || exit 1
rm -f ChristmasPark_cache6.db
E=/mnt/SDCARD/Emu/ChristmasPark/../../Roms/ChristmasPark
sqlite3 ChristmasPark_cache6.db <<SQL || exit 1
CREATE TABLE ChristmasPark_roms (id INTEGER PRIMARY KEY AUTOINCREMENT,disp TEXT NOT NULL,path TEXT NOT NULL,imgpath TEXT NOT NULL,type INTEGER DEFAULT 0,ppath TEXT NOT NULL,pinyin TEXT NOT NULL,cpinyin TEXT NOT NULL);
INSERT INTO ChristmasPark_roms (disp,path,imgpath,type,ppath,pinyin,cpinyin)
  VALUES ('Christmas Park','$E/christmas_park.gba','$E/Imgs/christmas_park.png',0,'.','Christmas Park','Christmas Park');
SQL
sqlite3 ChristmasPark_cache6.db 'select disp, path from ChristmasPark_roms'
