#!/bin/sh
# wave4all: the 3 ways pads can share the buttons, plus the layers -> build/pads/
# Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
BIN=${BIN:-./build/wave4all.host}
OUT=${OUT:-build/pads}
mkdir -p "$OUT"
BASE="0:stick=0;0.5,0:stick=1;-0.6,0:stick=2;-0.3,0:table=0;1,0:set=osc_1_wave_frame;90"
shot() { W4_TEST=1 W4_RES=${RES:-720x720} W4_SECONDS=1 W4_SCRIPT="$BASE,$2,0.8:shot=$OUT/$1.png" "$BIN" 2>/dev/null; }
# option 1: pads in PLAY (deck), notes playing; SELECT held = knobs; START held = pad tools
shot 1a-inplay        "0:share=0,0:style=0,0.1:down=Y,0.1:down=LEFT"
shot 1b-inplay-select "0:share=0,0:style=0,0.1:down=SELECT,0.2:sel=1"
shot 1c-start-layer   "0:share=0,0:style=0,0.1:down=START"
# option 2: a PLAY style of its own (PADS), chord pads
shot 2a-style-pads    "0:share=1,0:style=3,0:notes=1,0.1:down=B"
shot 2b-style-deck    "0:share=1,0:style=0,0:sel=1"
# option 3: knobs as usual, hold L2 for pads
shot 3a-hold-l2-off   "0:share=2,0:style=0,0:sel=1"
shot 3b-hold-l2-on    "0:share=2,0:style=0,0.1:down=L2,0.2:down=A"
# arp
shot 4-arp            "0:share=0,0:style=0,0:notes=2,0.1:tap=X"
echo "pads shots in $OUT"
