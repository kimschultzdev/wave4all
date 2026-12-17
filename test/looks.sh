#!/bin/sh
# wave4all look alternatives: every theme x (PLAY deck, OSC page) at 720x720, plus BIG knobs -> build/looks/
# Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
BIN=${BIN:-./build/wave4all.host}
OUT=${OUT:-build/looks}
mkdir -p "$OUT"
NOTES="0:note=60,0:note=64,0:note=67,0:stick=0;0.5,0:stick=1;-0.6,0:stick=2;-0.3,0:stick=3;0.2,0:table=0;1,0:set=osc_1_wave_frame;90"
shot() { W4_TEST=1 W4_RES=${RES:-720x720} W4_SECONDS=1 W4_SCRIPT="$NOTES,$2,0.8:shot=$OUT/$1.png" "$BIN" 2>/dev/null; }
for T in 0 1 2 3; do
  shot t$T-1-play  "0:theme=$T,0:style=0,0:sel=1"
  shot t$T-2-osc   "0:theme=$T,0:tab=0,0:sel=2"
  shot t$T-3-mod   "0:theme=$T,0:tab=5,0:sel=1"
  shot t$T-4-big   "0:theme=$T,0:big=1,0:tab=1,0:sel=3"
done
echo "looks in $OUT"
