#!/bin/sh
# wave4all: build the STARTER presets -- our own sounds in the spirit of famous classic patches
# (Reese, Hoover, supersaw, chorus pads, FM e-piano, house organ, acid ...). Vital's factory presets
# are never shipped. Each one starts from wave4all's start patch, so the sticks keep working:
# L X cutoff, L Y resonance, R X wave frame, R Y unison detune.
# Raw Vital values: envelope times = seconds^(1/4) (0.18 = 1 ms, 0.27 = 5 ms, 0.42 = 30 ms, 0.56 = 0.1 s,
# 0.67 = 0.2 s, 0.84 = 0.5 s, 1.0 = 1 s, 1.19 = 2 s, 1.41 = 4 s); cutoff in semitones (60 = 262 Hz,
# 80 = 830 Hz, 100 = 2.6 kHz, 120 = 8.4 kHz); mod amounts are a share of the target's whole range
# (cutoff 128 st, transpose 96 st). Tables: 0 init saw, 1 shapes (frame 0 sine, 85 tri, 171 saw,
# 256 square), 2 harmonics, 3 pulse width, 4 sync, 5 FM, 6 fold. LFO shapes: 0 sine 1 tri 2 saw up
# 3 saw down 4 square. Tempo index: 6 = 1/1, 7 = 1/2, 8 = 1/4, 9 = 1/8, 10 = 1/16.
# CPU: the heaviest pads keep 5-6 voices (8 notes would pass 100 % of an R36 core).
# Usage: sh test/starters.sh [build/wave4all.host] [out dir]
# Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- GPL-3.0-or-later
APP=${1:-build/wave4all.host}
OUT=${2:-port/wave4all/presets}
mkdir -p "$OUT" "${TMPDIR:-/tmp}/w4starters"
LEVELS=${LEVELS:-$(dirname "$0")/starter-levels.txt}
mk() {   # name, category, script; the volume trim (dB) comes from starter-levels.txt
  t=$(awk -F'|' -v n="$1" '$1 == n { print $2 }' "$LEVELS" 2>/dev/null)
  vol=$(awk -v t="${t:-0}" 'BEGIN { printf "%.1f", (73.98 + t) ^ 2 }')   # Vital volume = (dB + 80)^2, default -6 dB
  W4_DATA="${TMPDIR:-/tmp}/w4starters" W4_TEST=1 W4_SECONDS=1 W4_SCRIPT="0:cat=$2,$3,0:set=volume;$vol,0.5:save=$OUT/$1.w4p" "$APP" > /dev/null 2>&1 || echo "failed: $1"
  [ -f "$OUT/$1.w4p" ] && echo "$2	$1"
}
MONO="0:set=polyphony;1,0:set=legato;1"
DRY="0:set=osc_1_unison_voices;1"

# ---------------------------------------------------------------- TEMPLATE
mk "INIT" Template "0:mode=play"

# ---------------------------------------------------------------- BASS
mk "SUB BASS" Bass "0:table=0;1,$DRY,0:set=osc_1_wave_frame;60,0:set=osc_1_transpose;-12,$MONO,0:set=portamento_time;-6,\
0:set=filter_1_cutoff;80,0:set=filter_1_resonance;0.15,0:set=env_1_attack;0.27,0:set=env_1_release;0.5,0:set=distortion_on;1,0:set=distortion_drive;6"

mk "REESE BASS" Bass "0:set=osc_1_unison_voices;2,0:set=osc_1_unison_detune;1.6,0:set=osc_1_transpose;-12,0:set=osc_2_on;1,\
0:set=osc_2_unison_voices;2,0:set=osc_2_unison_detune;3,0:set=osc_2_transpose;-12,0:set=osc_2_level;0.6,$MONO,\
0:set=filter_1_model;2,0:set=filter_1_style;1,0:set=filter_1_cutoff;84,0:set=filter_1_resonance;0.25,0:set=env_1_attack;0.3,\
0:set=env_1_release;0.55,0:set=distortion_on;1,0:set=distortion_drive;8,0:mod=lfo_2;filter_1_cutoff;0.04,0:set=lfo_2_tempo;6"

mk "ACID LINE" Bass "$DRY,$MONO,0:set=portamento_time;-5,0:set=filter_1_model;4,0:set=filter_1_cutoff;58,0:set=filter_1_resonance;0.82,\
0:set=env_2_attack;0.2,0:set=env_2_decay;0.6,0:set=env_2_sustain;0,0:mod=env_2;filter_1_cutoff;0.33,0:set=env_1_attack;0.25,\
0:set=env_1_decay;0.8,0:set=env_1_sustain;0.6,0:set=env_1_release;0.45,0:set=distortion_on;1,0:set=distortion_drive;14"

mk "LADDER BASS" Bass "$DRY,0:set=osc_1_transpose;-12,0:set=osc_2_on;1,0:table=1;1,0:set=osc_2_wave_frame;256,0:set=osc_2_transpose;-24,\
0:set=osc_2_level;0.55,$MONO,0:set=portamento_time;-4.5,0:set=filter_1_model;2,0:set=filter_1_style;1,0:set=filter_1_cutoff;66,\
0:set=filter_1_resonance;0.35,0:set=env_2_attack;0.2,0:set=env_2_decay;0.7,0:set=env_2_sustain;0.1,0:mod=env_2;filter_1_cutoff;0.27,\
0:set=env_1_attack;0.25,0:set=env_1_release;0.5"

mk "808 BOOM" Bass "0:table=0;1,$DRY,0:set=osc_1_wave_frame;0,$MONO,0:set=filter_1_on;0,0:set=env_2_attack;0,0:set=env_2_decay;0.5,\
0:set=env_2_sustain;0,0:mod=env_2;osc_1_transpose;0.12,0:set=env_1_attack;0.2,0:set=env_1_decay;1.1,0:set=env_1_sustain;0,\
0:set=env_1_release;0.7,0:set=distortion_on;1,0:set=distortion_drive;9"

mk "HOUSE ORGAN BASS" Bass "0:table=0;1,$DRY,0:set=osc_1_wave_frame;0,0:set=osc_2_on;1,0:table=1;1,0:set=osc_2_wave_frame;0,\
0:set=osc_2_transpose;12,0:set=osc_2_level;0.5,0:set=osc_3_on;1,0:table=2;1,0:set=osc_3_wave_frame;0,0:set=osc_3_transpose;19,\
0:set=osc_3_level;0.3,0:set=filter_1_cutoff;118,0:set=env_1_attack;0.22,0:set=env_1_decay;0.75,0:set=env_1_sustain;0.35,0:set=env_1_release;0.4"

mk "DONK" Bass "0:table=0;3,$DRY,0:set=osc_1_wave_frame;130,$MONO,0:set=filter_1_cutoff;62,0:set=filter_1_resonance;0.72,\
0:set=env_2_attack;0,0:set=env_2_decay;0.5,0:set=env_2_sustain;0,0:mod=env_2;filter_1_cutoff;0.35,0:set=env_1_attack;0.18,\
0:set=env_1_decay;0.62,0:set=env_1_sustain;0,0:set=env_1_release;0.5"

mk "FM GROWL" Bass "0:table=0;5,$DRY,0:set=osc_1_transpose;-12,$MONO,0:set=osc_1_wave_frame;90,0:set=lfo_1_tempo;9,\
0:mod=lfo_1;osc_1_wave_frame;0.3,0:set=filter_1_cutoff;96,0:set=filter_1_resonance;0.3,0:set=distortion_on;1,0:set=distortion_drive;12,\
0:set=env_1_attack;0.25,0:set=env_1_release;0.5"

mk "WOBBLE" Bass "0:set=osc_1_unison_voices;3,0:set=osc_1_transpose;-12,0:set=filter_1_cutoff;58,0:set=filter_1_resonance;0.55,\
0:set=lfo_1_tempo;9,0:mod=lfo_1;filter_1_cutoff;0.4,0:set=distortion_on;1,0:set=distortion_drive;14,0:set=env_1_attack;0.27,0:set=env_1_release;0.6"

# ---------------------------------------------------------------- LEAD
mk "SUPERSAW" Lead "0:set=osc_1_unison_voices;7,0:set=osc_1_unison_detune;5,0:set=filter_1_cutoff;118,\
0:set=filter_1_resonance;0.2,0:set=env_1_attack;0.3,0:set=env_1_release;0.85,0:set=chorus_on;1,0:set=chorus_dry_wet;0.35"

mk "HOOVER" Lead "0:set=osc_1_unison_voices;7,0:set=osc_1_unison_detune;7,0:set=osc_1_stack_style;3,0:set=portamento_time;-3,\
0:set=env_2_attack;0,0:set=env_2_decay;0.75,0:set=env_2_sustain;0,0:mod=env_2;osc_1_transpose;-0.07,0:set=filter_1_cutoff;112,\
0:set=chorus_on;1,0:set=chorus_dry_wet;0.6,0:set=distortion_on;1,0:set=distortion_drive;5,0:set=env_1_attack;0.3,0:set=env_1_release;0.7"

mk "FAT MONO LEAD" Lead "$DRY,0:set=osc_2_on;1,0:set=osc_2_unison_voices;1,0:set=osc_2_tune;0.12,0:set=osc_3_on;1,0:table=2;1,\
0:set=osc_3_wave_frame;256,0:set=osc_3_transpose;-12,0:set=osc_3_level;0.5,$MONO,0:set=portamento_time;-3.3,0:set=filter_1_model;2,\
0:set=filter_1_style;1,0:set=filter_1_cutoff;100,0:set=filter_1_resonance;0.25,0:set=env_1_attack;0.25,0:set=env_1_release;0.55,\
0:set=delay_on;1,0:set=delay_dry_wet;0.15"

mk "SYNC LEAD" Lead "$DRY,0:set=osc_1_distortion_type;1,0:set=osc_1_distortion_amount;0.2,0:set=env_2_attack;0.2,0:set=env_2_decay;0.9,\
0:set=env_2_sustain;0.2,0:mod=env_2;osc_1_distortion_amount;0.6,0:set=filter_1_cutoff;116,0:set=env_1_attack;0.25,0:set=env_1_release;0.55,\
0:set=delay_on;1,0:set=delay_dry_wet;0.2"

mk "CHIP LEAD" Lead "0:table=0;3,$DRY,0:set=osc_1_wave_frame;0,0:set=filter_1_on;0,0:set=env_1_attack;0.18,0:set=env_1_release;0.35,\
0:set=lfo_2_tempo;10,0:mod=lfo_2;osc_1_tune;0.04,0:set=polyphony;1"

mk "GLIDE LEAD" Lead "0:table=0;1,$DRY,0:set=osc_1_wave_frame;60,$MONO,0:set=portamento_time;-2,0:set=filter_1_cutoff;110,\
0:set=env_1_attack;0.35,0:set=env_1_release;0.7,0:set=delay_on;1,0:set=delay_dry_wet;0.25,0:set=reverb_on;1,0:set=reverb_dry_wet;0.2"

mk "SCREAMER" Lead "0:set=osc_1_unison_voices;3,0:set=osc_1_unison_detune;2,0:set=filter_1_model;1,0:set=filter_1_cutoff;94,\
0:set=filter_1_resonance;0.7,0:set=filter_1_drive;12,0:set=distortion_on;1,0:set=distortion_drive;18,0:set=env_1_attack;0.27,\
0:set=env_1_release;0.5,$MONO"

mk "WHISTLE" Lead "0:table=0;1,$DRY,0:set=osc_1_wave_frame;0,0:set=filter_1_on;0,0:set=env_1_attack;0.5,0:set=env_1_release;0.7,\
0:set=lfo_2_tempo;10,0:mod=lfo_2;osc_1_tune;0.05,0:set=portamento_time;-4,0:set=reverb_on;1,0:set=reverb_dry_wet;0.3,$MONO"

# ---------------------------------------------------------------- PAD
mk "WARM PAD" Pad "0:table=1;1,0:set=osc_1_unison_voices;3,0:set=osc_2_on;1,0:set=osc_2_wave_frame;100,\
0:set=osc_2_unison_voices;3,0:set=osc_2_transpose;12,0:set=osc_2_level;0.5,0:set=filter_1_cutoff;84,\
0:set=filter_1_resonance;0.25,0:set=env_1_attack;0.95,0:set=env_1_release;1.19,0:set=chorus_on;1,\
0:set=reverb_on;1,0:set=reverb_dry_wet;0.35,0:mod=lfo_1;filter_1_cutoff;0.08,0:set=polyphony;5"

mk "CHORUS PWM PAD" Pad "0:table=0;3,0:set=osc_1_unison_voices;2,0:set=osc_1_unison_detune;1.5,0:set=osc_1_wave_frame;60,\
0:set=lfo_2_tempo;5,0:mod=lfo_2;osc_1_wave_frame;0.25,0:set=filter_1_cutoff;92,0:set=filter_1_resonance;0.3,0:set=env_1_attack;0.8,\
0:set=env_1_release;1.1,0:set=chorus_on;1,0:set=chorus_dry_wet;0.7,0:set=chorus_voices;2"

mk "STRING MACHINE" Pad "0:set=osc_1_unison_voices;4,0:set=osc_1_unison_detune;3,0:set=osc_2_on;1,0:set=osc_2_transpose;12,\
0:set=osc_2_unison_voices;2,0:set=osc_2_level;0.45,0:set=filter_1_cutoff;104,0:set=env_1_attack;0.75,0:set=env_1_release;1.05,\
0:set=chorus_on;1,0:set=chorus_dry_wet;0.6,0:set=phaser_on;1,0:set=phaser_dry_wet;0.3,0:set=polyphony;5"

mk "TRANCE PAD" Pad "0:set=osc_1_unison_voices;7,0:set=osc_1_unison_detune;4,0:set=filter_1_cutoff;100,0:set=env_1_attack;0.95,\
0:set=env_1_release;1.25,0:set=reverb_on;1,0:set=reverb_dry_wet;0.4,0:set=reverb_decay_time;1.5"

mk "GLASS PAD" Pad "0:table=0;2,0:set=osc_1_unison_voices;3,0:set=osc_1_unison_detune;1.5,0:set=osc_1_wave_frame;150,\
0:set=lfo_2_tempo;4,0:mod=lfo_2;osc_1_wave_frame;0.3,0:set=filter_1_cutoff;120,0:set=env_1_attack;1,0:set=env_1_release;1.25,\
0:set=reverb_on;1,0:set=reverb_dry_wet;0.45,0:set=reverb_decay_time;1.5"

mk "DARK DRONE" Pad "0:set=osc_1_unison_voices;3,0:set=osc_1_transpose;-12,0:set=osc_2_on;1,0:set=osc_2_transpose;-5,0:set=osc_2_level;0.5,\
0:set=filter_1_cutoff;64,0:set=filter_1_resonance;0.35,0:set=lfo_2_tempo;3,0:mod=lfo_2;filter_1_cutoff;0.1,0:set=env_1_attack;1.1,\
0:set=env_1_release;1.4,0:set=reverb_on;1,0:set=reverb_dry_wet;0.45,0:set=reverb_decay_time;2,0:set=polyphony;6"

# ---------------------------------------------------------------- KEYS
mk "TINE E-PIANO" Keys "0:table=0;5,$DRY,0:set=osc_1_wave_frame;20,0:set=filter_1_cutoff;116,0:set=env_2_attack;0,0:set=env_2_decay;0.75,\
0:set=env_2_sustain;0,0:mod=env_2;osc_1_wave_frame;0.3,0:set=env_1_attack;0.2,0:set=env_1_decay;1.15,0:set=env_1_sustain;0.25,\
0:set=env_1_release;0.75,0:set=chorus_on;1,0:set=chorus_dry_wet;0.25,0:set=lfo_2_tempo;8,0:mod=lfo_2;osc_1_level;0.08"

mk "FM KEYS" Keys "0:table=0;5,$DRY,0:set=osc_1_wave_frame;70,0:set=filter_1_cutoff;112,\
0:set=env_2_decay;0.8,0:set=env_2_sustain;0,0:mod=env_2;osc_1_wave_frame;0.35,0:set=env_1_attack;0.25,\
0:set=env_1_decay;0.95,0:set=env_1_sustain;0.2,0:set=env_1_release;0.8,0:set=chorus_on;1,0:set=chorus_dry_wet;0.25"

mk "HOUSE ORGAN" Keys "0:table=0;1,$DRY,0:set=osc_1_wave_frame;0,0:set=osc_2_on;1,0:table=1;1,0:set=osc_2_wave_frame;0,\
0:set=osc_2_transpose;12,0:set=osc_2_level;0.55,0:set=osc_3_on;1,0:table=2;1,0:set=osc_3_wave_frame;0,0:set=osc_3_transpose;19,\
0:set=osc_3_level;0.35,0:set=filter_1_on;0,0:set=env_1_attack;0.2,0:set=env_1_release;0.35,0:set=reverb_on;1,0:set=reverb_dry_wet;0.15"

mk "POLY BRASS" Keys "0:set=osc_1_unison_voices;2,0:set=osc_1_unison_detune;2,0:set=osc_2_on;1,0:set=osc_2_tune;0.1,0:set=osc_2_level;0.5,\
0:set=filter_1_cutoff;70,0:set=filter_1_resonance;0.15,0:set=env_2_attack;0.5,0:set=env_2_decay;0.8,0:set=env_2_sustain;0.45,\
0:mod=env_2;filter_1_cutoff;0.28,0:set=env_1_attack;0.42,0:set=env_1_release;0.65"

mk "RAVE STAB" Keys "0:set=osc_1_unison_voices;5,0:set=osc_1_unison_detune;4,0:set=osc_1_stack_style;3,0:set=filter_1_cutoff;76,\
0:set=filter_1_resonance;0.35,0:set=env_2_attack;0,0:set=env_2_decay;0.62,0:set=env_2_sustain;0,0:mod=env_2;filter_1_cutoff;0.3,\
0:set=env_1_attack;0.2,0:set=env_1_decay;0.75,0:set=env_1_sustain;0,0:set=env_1_release;0.6,0:set=reverb_on;1,0:set=reverb_dry_wet;0.25"

mk "FUNK CLAV" Keys "0:table=0;3,$DRY,0:set=osc_1_wave_frame;200,0:set=filter_1_cutoff;80,0:set=filter_1_resonance;0.45,\
0:set=env_2_attack;0,0:set=env_2_decay;0.5,0:set=env_2_sustain;0,0:mod=env_2;filter_1_cutoff;0.3,0:set=env_1_attack;0.18,\
0:set=env_1_decay;0.7,0:set=env_1_sustain;0.1,0:set=env_1_release;0.4,0:set=phaser_on;1,0:set=phaser_dry_wet;0.4"

mk "GLASS BELL" Keys "0:table=0;2,0:set=osc_1_unison_voices;2,0:set=osc_1_unison_detune;1.5,0:set=osc_1_wave_frame;180,\
0:set=filter_1_cutoff;124,0:set=env_1_attack;0.25,0:set=env_1_decay;1.1,0:set=env_1_sustain;0,0:set=env_1_release;1.1,\
0:set=reverb_on;1,0:set=reverb_dry_wet;0.3,0:set=delay_on;1,0:set=delay_dry_wet;0.2"

# ---------------------------------------------------------------- PLUCK
mk "ACID PLUCK" Pluck "0:set=osc_1_unison_voices;1,0:set=filter_1_cutoff;62,0:set=filter_1_resonance;0.72,\
0:set=env_2_attack;0.2,0:set=env_2_decay;0.62,0:set=env_2_sustain;0,0:set=env_2_release;0.6,\
0:mod=env_2;filter_1_cutoff;0.38,0:set=env_1_decay;0.75,0:set=env_1_sustain;0.25,0:set=env_1_release;0.55,\
0:set=distortion_on;1,0:set=distortion_drive;12,0:set=delay_on;1,0:set=delay_dry_wet;0.18"

mk "FUTURE PLUCK" Pluck "0:set=osc_1_unison_voices;5,0:set=osc_1_unison_detune;3.5,0:set=filter_1_cutoff;72,0:set=env_2_attack;0,\
0:set=env_2_decay;0.66,0:set=env_2_sustain;0,0:mod=env_2;filter_1_cutoff;0.35,0:set=env_1_attack;0.2,0:set=env_1_decay;0.8,\
0:set=env_1_sustain;0,0:set=env_1_release;0.65,0:set=reverb_on;1,0:set=reverb_dry_wet;0.3,0:set=delay_on;1,0:set=delay_dry_wet;0.2"

mk "MARIMBA" Pluck "0:table=0;5,$DRY,0:set=osc_1_wave_frame;35,0:set=filter_1_cutoff;110,0:set=env_2_attack;0,0:set=env_2_decay;0.45,\
0:set=env_2_sustain;0,0:mod=env_2;osc_1_wave_frame;0.25,0:set=env_1_attack;0.18,0:set=env_1_decay;0.8,0:set=env_1_sustain;0,\
0:set=env_1_release;0.7,0:set=reverb_on;1,0:set=reverb_dry_wet;0.2"

mk "KALIMBA" Pluck "0:table=0;2,$DRY,0:set=osc_1_wave_frame;40,0:set=filter_1_cutoff;112,0:set=env_1_attack;0.18,0:set=env_1_decay;0.85,\
0:set=env_1_sustain;0,0:set=env_1_release;0.75,0:set=env_2_attack;0,0:set=env_2_decay;0.35,0:set=env_2_sustain;0,\
0:mod=env_2;osc_1_wave_frame;0.4,0:set=delay_on;1,0:set=delay_dry_wet;0.2"

mk "NYLON PLUCK" Pluck "$DRY,0:set=filter_1_cutoff;70,0:set=filter_1_resonance;0.2,0:set=env_2_attack;0,0:set=env_2_decay;0.8,\
0:set=env_2_sustain;0,0:mod=env_2;filter_1_cutoff;0.3,0:set=env_1_attack;0.18,0:set=env_1_decay;1.05,0:set=env_1_sustain;0,\
0:set=env_1_release;0.75,0:set=chorus_on;1,0:set=chorus_dry_wet;0.2"

mk "DEEP HOUSE PLUCK" Pluck "0:set=osc_1_unison_voices;2,0:set=osc_1_unison_detune;2,0:set=osc_2_on;1,0:table=1;3,0:set=osc_2_wave_frame;40,\
0:set=osc_2_level;0.5,0:set=filter_1_cutoff;66,0:set=filter_1_resonance;0.3,0:set=env_2_attack;0,0:set=env_2_decay;0.6,\
0:set=env_2_sustain;0,0:mod=env_2;filter_1_cutoff;0.28,0:set=env_1_attack;0.2,0:set=env_1_decay;0.75,0:set=env_1_sustain;0,\
0:set=env_1_release;0.55,0:set=reverb_on;1,0:set=reverb_dry_wet;0.25"

# ---------------------------------------------------------------- SEQUENCE (good with the arp pads)
mk "ARP SPARKLE" Sequence "0:set=osc_1_unison_voices;3,0:set=osc_1_unison_detune;2.5,0:set=filter_1_cutoff;90,0:set=env_2_attack;0,\
0:set=env_2_decay;0.55,0:set=env_2_sustain;0,0:mod=env_2;filter_1_cutoff;0.25,0:set=env_1_attack;0.18,0:set=env_1_decay;0.62,\
0:set=env_1_sustain;0,0:set=env_1_release;0.5,0:set=delay_on;1,0:set=delay_dry_wet;0.3,0:set=delay_sync;2,0:set=delay_tempo;9,\
0:set=delay_feedback;0.45"

mk "BERLIN SEQ" Sequence "$DRY,0:set=osc_1_transpose;-12,0:set=filter_1_model;2,0:set=filter_1_style;1,0:set=filter_1_cutoff;68,\
0:set=filter_1_resonance;0.55,0:set=env_2_attack;0,0:set=env_2_decay;0.52,0:set=env_2_sustain;0,0:mod=env_2;filter_1_cutoff;0.25,\
0:set=lfo_2_tempo;5,0:mod=lfo_2;filter_1_cutoff;0.08,0:set=env_1_attack;0.18,0:set=env_1_decay;0.6,0:set=env_1_sustain;0.2,\
0:set=env_1_release;0.4,0:set=delay_on;1,0:set=delay_dry_wet;0.22,0:set=delay_tempo;9"

mk "TECHNO STAB" Sequence "0:table=0;3,0:set=osc_1_unison_voices;2,0:set=osc_1_wave_frame;100,0:set=filter_1_model;1,0:set=filter_1_cutoff;74,\
0:set=filter_1_resonance;0.5,0:mod=random_1;filter_1_cutoff;0.12,0:set=env_1_attack;0.18,0:set=env_1_decay;0.66,0:set=env_1_sustain;0,\
0:set=env_1_release;0.5,0:set=delay_on;1,0:set=delay_dry_wet;0.25,0:set=delay_sync;2,0:set=reverb_on;1,0:set=reverb_dry_wet;0.2"

# ---------------------------------------------------------------- PERCUSSION (play low: C1-C2 for kicks)
mk "SINE KICK" Percussion "0:table=0;1,$DRY,0:set=osc_1_wave_frame;0,0:set=polyphony;1,0:set=filter_1_on;0,0:set=env_2_attack;0,\
0:set=env_2_decay;0.45,0:set=env_2_sustain;0,0:mod=env_2;osc_1_transpose;0.4,0:set=env_1_attack;0.18,0:set=env_1_decay;0.72,\
0:set=env_1_sustain;0,0:set=env_1_release;0.55,0:set=distortion_on;1,0:set=distortion_drive;8"

mk "ZAP TOM" Percussion "0:table=0;1,$DRY,0:set=osc_1_wave_frame;30,0:set=filter_1_on;0,0:set=env_2_attack;0,0:set=env_2_decay;0.6,\
0:set=env_2_sustain;0,0:mod=env_2;osc_1_transpose;0.25,0:set=env_1_attack;0.18,0:set=env_1_decay;0.7,0:set=env_1_sustain;0,\
0:set=env_1_release;0.55"

mk "NOISE HAT" Percussion "0:set=osc_1_on;0,0:set=sample_on;1,0:set=sample_level;0.8,0:set=filter_1_blend;2,0:set=filter_1_cutoff;112,\
0:set=filter_1_resonance;0.2,0:set=env_1_attack;0.18,0:set=env_1_decay;0.48,0:set=env_1_sustain;0,0:set=env_1_release;0.45"

mk "NOISE SNARE" Percussion "0:table=0;1,$DRY,0:set=osc_1_wave_frame;0,0:set=osc_1_level;0.6,0:set=sample_on;1,0:set=sample_level;0.7,\
0:set=filter_1_blend;1,0:set=filter_1_cutoff;96,0:set=filter_1_resonance;0.1,0:set=env_2_attack;0,0:set=env_2_decay;0.4,\
0:set=env_2_sustain;0,0:mod=env_2;osc_1_transpose;0.1,0:set=env_1_attack;0.18,0:set=env_1_decay;0.6,0:set=env_1_sustain;0,\
0:set=env_1_release;0.5,0:set=reverb_on;1,0:set=reverb_dry_wet;0.15"

# ---------------------------------------------------------------- SFX
mk "NOISE RISER" SFX "0:set=sample_on;1,0:set=sample_level;0.6,0:set=osc_1_unison_voices;5,0:set=filter_1_blend;1,0:set=filter_1_cutoff;50,\
0:set=env_2_attack;1.45,0:set=env_2_sustain;1,0:mod=env_2;filter_1_cutoff;0.55,0:mod=env_2;osc_1_transpose;0.12,\
0:set=env_1_attack;1.2,0:set=env_1_release;0.9,0:set=reverb_on;1,0:set=reverb_dry_wet;0.35"

mk "DOWNLIFTER" SFX "0:set=osc_1_unison_voices;5,0:set=osc_1_unison_detune;5,0:set=sample_on;1,0:set=sample_level;0.3,\
0:set=env_2_attack;0,0:set=env_2_decay;1.35,0:set=env_2_sustain;0,0:mod=env_2;osc_1_transpose;0.25,0:mod=env_2;filter_1_cutoff;0.4,\
0:set=filter_1_cutoff;60,0:set=env_1_attack;0.2,0:set=env_1_decay;1.4,0:set=env_1_sustain;0,0:set=env_1_release;1,\
0:set=reverb_on;1,0:set=reverb_dry_wet;0.4"

mk "DUB SIREN" SFX "0:table=0;1,$DRY,0:set=osc_1_wave_frame;85,0:set=polyphony;1,0:set=filter_1_cutoff;110,0:set=lfo_1_sync;0,\
0:set=lfo_1_frequency;1.2,0:mod=lfo_1;osc_1_transpose;0.06,0:set=env_1_attack;0.2,0:set=env_1_release;0.6,0:set=delay_on;1,\
0:set=delay_dry_wet;0.4,0:set=delay_feedback;0.6,0:set=delay_sync;2,0:set=reverb_on;1,0:set=reverb_dry_wet;0.25"

mk "LASER ZAP" SFX "0:table=0;1,$DRY,0:set=osc_1_wave_frame;171,0:set=filter_1_on;0,0:set=env_2_attack;0,0:set=env_2_decay;0.6,\
0:set=env_2_sustain;0,0:mod=env_2;osc_1_transpose;0.5,0:set=env_1_attack;0.18,0:set=env_1_decay;0.66,0:set=env_1_sustain;0,\
0:set=env_1_release;0.5,0:set=delay_on;1,0:set=delay_dry_wet;0.3"

# ---------------------------------------------------------------- EXPERIMENT
mk "SPECTRAL DRIFT" Experiment "0:table=0;2,0:set=osc_1_wave_frame;120,0:set=osc_1_spectral_morph_type;4,0:set=osc_1_spectral_morph_amount;0.3,\
0:set=lfo_2_tempo;5,0:mod=lfo_2;osc_1_spectral_morph_amount;0.25,0:set=filter_1_cutoff;110,0:set=env_1_attack;0.7,0:set=env_1_release;1.1,\
0:set=reverb_on;1,0:set=reverb_dry_wet;0.35,0:set=polyphony;5"

mk "METAL COMB" Experiment "0:set=osc_1_unison_voices;1,0:set=filter_1_model;6,0:set=filter_1_cutoff;72,0:set=filter_1_resonance;0.8,\
0:set=lfo_2_tempo;7,0:mod=lfo_2;filter_1_cutoff;0.1,0:set=env_1_attack;0.2,0:set=env_1_decay;0.95,0:set=env_1_sustain;0.3,\
0:set=env_1_release;0.8,0:set=reverb_on;1,0:set=reverb_dry_wet;0.25"

mk "FOLD BEAST" Experiment "0:table=0;6,$DRY,0:set=osc_1_wave_frame;60,0:set=lfo_2_tempo;8,0:mod=lfo_2;osc_1_wave_frame;0.35,\
0:set=filter_1_cutoff;104,0:set=distortion_on;1,0:set=distortion_type;3,0:set=distortion_drive;6,0:set=env_1_attack;0.25,\
0:set=env_1_release;0.55,$MONO"
