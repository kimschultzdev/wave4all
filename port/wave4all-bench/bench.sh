#!/bin/sh
# wave4all CPU benchmark: share of ONE core each test patch uses (lower is better).
# Usage: sh test/bench.sh path/to/render-binary
# On the handheld: ./render.aarch64 is copied next to this script and run the same way.
R=${1:-./build/render.host}
run() { # name, notes, params...
  name=$1; notes=$2; shift 2
  os0=$($R -q -s 3 -n $notes oversampling=0 "$@")
  os1=$($R -q -s 3 -n $notes oversampling=1 "$@")
  printf "%-34s %7s %%   %7s %%\n" "$name" "$os0" "$os1"
}
printf "%-34s %9s   %9s\n" "patch (notes held)" "1x" "2x (Vital default)"
run "init saw, 1 note"            60
run "init saw, 4 notes"           48,55,60,64
run "init saw, 8 notes"           48,52,55,60,64,67,72,76
run "supersaw 8 unison, 4 notes"  48,55,60,64 osc_1_unison_voices=8
run "supersaw 16 unison, 4 notes" 48,55,60,64 osc_1_unison_voices=16
run "2 osc + filter, 4 notes"     48,55,60,64 osc_2_on=1 filter_1_on=1
run "pad: 2 osc x4 uni + filter + chorus + reverb, 6 notes" 48,55,60,64,67,72 osc_1_unison_voices=4 osc_2_on=1 osc_2_unison_voices=4 filter_1_on=1 chorus_on=1 reverb_on=1
run "bass: 3 osc + filter + dist, mono"  36 osc_2_on=1 osc_3_on=1 filter_1_on=1 distortion_on=1
run "lead: 2 osc x4 uni + delay, 1 note" 72 osc_1_unison_voices=4 osc_2_on=1 osc_2_unison_voices=4 delay_on=1
run "heavy: 3 osc x8 + 2 filters + all FX, 8 notes" 48,52,55,60,64,67,72,76 osc_1_unison_voices=8 osc_2_on=1 osc_2_unison_voices=8 osc_3_on=1 osc_3_unison_voices=8 filter_1_on=1 filter_2_on=1 chorus_on=1 reverb_on=1 delay_on=1 distortion_on=1 phaser_on=1 flanger_on=1 compressor_on=1 eq_on=1
run "fx only (reverb+delay+chorus), 1 note" 60 reverb_on=1 delay_on=1 chorus_on=1
