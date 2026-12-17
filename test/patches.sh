#!/bin/sh
# wave4all sound check: renders a fixed set of test patches with one render binary into a folder.
# Used to prove an optimisation does not change the sound: render before + after, then
# test/compare.py old/ new/.   Usage: sh test/patches.sh build/render.host outdir
R=$1; D=$2; mkdir -p "$D"
r() { n=$1; shift; "$R" -s 2 -o "$D/$n.wav" "$@" > /dev/null || echo "FAIL $n"; }
r init
r chord8 -n 48,52,55,60,64,67,72,76
r supersaw -n 48,55,60,64 osc_1_unison_voices=16
r shapes   -t 1 osc_1_wave_frame=100
r pad      -n 48,55,60,64,67,72 osc_1_unison_voices=4 osc_2_on=1 osc_2_unison_voices=4 filter_1_on=1 chorus_on=1 reverb_on=1
r heavy    -n 48,55,60,64 osc_1_unison_voices=8 osc_2_on=1 osc_3_on=1 filter_1_on=1 filter_2_on=1 chorus_on=1 reverb_on=1 delay_on=1 distortion_on=1 phaser_on=1 flanger_on=1 compressor_on=1 eq_on=1
r os2      -n 48,60 oversampling=1 filter_1_on=1
i=1; while [ $i -le 11 ]; do r morph$i -t 1 osc_1_wave_frame=128 osc_1_spectral_morph_type=$i osc_1_spectral_morph_amount=0.6; i=$((i+1)); done
i=1; while [ $i -le 13 ]; do r dist$i  -t 1 osc_1_wave_frame=64 osc_1_distortion_type=$i osc_1_distortion_amount=0.6; i=$((i+1)); done
