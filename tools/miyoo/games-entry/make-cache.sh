#!/bin/sh
# Makes Roms/ChristmasPark/ChristmasPark_cache6.db: Onion's game list for Christmas Park's Games entry, matching
# miyoogamelist.xml ("Christmas Park"). Onion's own format (as Roms/GBA/GBA_cache6.db was), so the first open shows the
# right name; "Refresh roms" rebuilds it from miyoogamelist.xml. Only whoever changes the entry runs this; the .db is
# committed. Kit plan stage F: keep it until a real Miyoo shows Onion builds it from the gamelist alone.
# Python's sqlite3, not the Mac's sqlite3 program: that one reserves 12 bytes in every page, which Onion's files don't.
cd "$(dirname "$0")/Roms/ChristmasPark" || exit 1
rm -f ChristmasPark_cache6.db
python3 -I - <<'PY' || exit 1
import sqlite3
E = "/mnt/SDCARD/Emu/ChristmasPark/../../Roms/ChristmasPark"
c = sqlite3.connect("ChristmasPark_cache6.db")
c.execute("CREATE TABLE ChristmasPark_roms (id INTEGER PRIMARY KEY AUTOINCREMENT,disp TEXT NOT NULL,path TEXT NOT NULL,"
          "imgpath TEXT NOT NULL,type INTEGER DEFAULT 0,ppath TEXT NOT NULL,pinyin TEXT NOT NULL,cpinyin TEXT NOT NULL)")
c.execute("INSERT INTO ChristmasPark_roms (disp,path,imgpath,type,ppath,pinyin,cpinyin) VALUES (?,?,?,0,'.',?,?)",
          ("Christmas Park", E + "/christmas_park.gba", E + "/Imgs/christmas_park.png", "Christmas Park", "Christmas Park"))
c.commit()
for row in c.execute("SELECT disp, path FROM ChristmasPark_roms"):
    print("|".join(row))
c.close()
PY
