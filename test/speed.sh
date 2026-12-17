#!/bin/sh
# wave4all: precise timing (20 s of audio, 1x oversampling) of 4 reference patches.
# Usage: sh test/speed.sh build/render.host   -> % of one core per patch
R=${1:-build/render.host}
t() { n=$1; shift; printf "%-10s %6s %%\n" "$n" "$("$R" -q -s 20 oversampling=0 "$@")"; }
t 1note
t 4notes  -n 48,55,60,64
t pad     -n 48,55,60,64,67,72 osc_1_unison_voices=4 osc_2_on=1 osc_2_unison_voices=4 filter_1_on=1 chorus_on=1 reverb_on=1
t heavy   -n 48,52,55,60,64,67,72,76 osc_1_unison_voices=8 osc_2_on=1 osc_2_unison_voices=8 osc_3_on=1 osc_3_unison_voices=8 filter_1_on=1 filter_2_on=1 chorus_on=1 reverb_on=1 delay_on=1 distortion_on=1 phaser_on=1 flanger_on=1 compressor_on=1 eq_on=1
