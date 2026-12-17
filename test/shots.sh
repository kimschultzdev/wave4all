#!/bin/sh
# wave4all layout screenshots: every screen at several screen sizes -> build/shots/<size>-<screen>.png
# Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
BIN=${BIN:-./build/wave4all.host}
OUT=${OUT:-build/shots}
mkdir -p "$OUT"
NOTES="0:note=60,0:note=64,0:note=67,0:stick=0;0.5,0:stick=1;-0.6,0:stick=2;-0.3,0:stick=3;0.2,0:table=0;1,0:set=osc_1_wave_frame;90"
shot() {   # size name script
  W4_TEST=1 W4_RES=$1 W4_SECONDS=1 W4_SCRIPT="$NOTES,$3,0.8:shot=$OUT/$1-$2.png" "$BIN" 2>/dev/null
}
for R in ${SIZES:-720x720 640x480 480x320 1280x720}; do
  shot $R 1-play-deck  "0:style=0,0:sel=1"
  shot $R 2-play-xy    "0:style=1,0:sel=2"
  shot $R 3-play-split "0:style=2,0:tab=1,0:mode=play,0:sel=3"
  shot $R 4-osc        "0:tab=0,0:sel=2"
  shot $R 5-filter     "0:tab=1,0:sel=3"
  shot $R 6-env        "0:tab=2,0:sel=1"
  shot $R 7-lfo        "0:tab=3,0:sel=3"
  shot $R 8-fx         "0:tab=4,0:unit=8,0:sel=1"
  shot $R 9-mod        "0:tab=5,0:sel=1"
  shot $R 10-settings  "0:setpage=1,0:sel=0"
  shot $R 11-padmap    "0:setpage=3,0:sel=0"
  shot $R 12-presets   "0:setpage=0,0:sel=2"
  shot $R 12-select-layer "0:tab=1,0:sel=3,0:down=SELECT"
done
echo "screenshots in $OUT"
