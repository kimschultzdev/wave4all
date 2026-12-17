# wave4all controls (test build)

Kim Schultz · @kimschultz.jpg · kimschultz.com.br -- bugs: Instagram @kimschultz.jpg
Sound engine: Vital by Matt Tytel (GPL-3.0-or-later). wave4all is not Vital and is not endorsed by its authors.
Ableton Link: Ableton AG (GPL-2.0-or-later). "Ableton Link" is Ableton's trademark.

## PLAY (the instrument)
- D-pad + Y B X A: 8 note pads in the key and scale (top of the pad area: A MINOR · 8A)
- Sticks: shape the sound (change what they do in EDIT > MOD, rows "STICK L X" ...)
- Hold SELECT: knobs instead of pads -- D-pad picks, right stick turns, A opens it in EDIT
- Hold START: UP / DOWN octave, LEFT / RIGHT key, L2 scale, L3 scale / chord / arp pads, R2 hold, B panic,
  L1 / R1 previous / next preset, Y save, A presets
- L1 / R1: PLAY style (DECK, BIG XY, SPLIT, PADS)
- Tap SELECT: EDIT   ·   Tap START: presets (tap START again: back to playing)

## Presets (SET > PRESETS)
- UP / DOWN pick, A loads   ·   Y / X load the next / previous one right away (browse while you play)
- Categories: BASS LEAD PAD KEYS PLUCK SEQUENCE PERCUSSION SFX EXPERIMENT TEMPLATE (the same as Vital's,
  so .vital files sort themselves). The list is grouped by category.
- L2 / R2 (or Y / X on the SHOW row): show one category only -- then Y / X browse only that kind of sound
- CATEGORY OF THIS SOUND: Y / X or A picks the category your sound is saved with
- 51 STARTER sounds made for wave4all (Reese, hoover, supersaw, acid, organ, e-piano, string machine,
  808, risers ...). Kicks / toms: play them low (octave down with START + DOWN).
- SAVE: overwrites your preset (a STARTER gets a new name)   ·   SAVE AS NEW: name keyboard
- Name keyboard: D-pad move, A type, B delete, X space, Y save
- SELECT + B on one of your presets: delete (press twice)
- Your presets: `ports/wave4all/data/presets/` (.w4p). Your own .vital files can go there too
  (custom wavetables in them are not read yet: those oscillators play the init saw).
- "*" after the name = changed since it was loaded or saved. wave4all starts with the last preset.

## EDIT (Vital's sections as tabs)
- L1 / R1: tab (OSC FILTER ENV LFO FX MOD SET)   ·   L2 / R2: unit (OSC 1-3, ENV 1-6, LFO 1-8 ...)
- D-pad: pick a knob   ·   right stick: turn it (or Y / X, see GENERAL)   ·   R3: default   ·   L3: modulate it
- SET > GENERAL: look, knob size, how knobs turn, pad modes, key, tempo
- SET > AUDIO: sample rate 32 / 44.1 kHz (restart), polyphony, volume
- SET > MIDI: USB MIDI / WiFi MIDI on-off, Ableton Link on-off, MIDI devices

## Ableton Link
SET > MIDI > Ableton Link: ON. Same WiFi as the computer, LINK on in Ableton. The tempo (arp,
tempo-synced LFOs and delay) follows the session, and the arp plays on Link's beat grid.
Changing the tempo in wave4all changes it for everyone. "LINK n" in the top bar = n other apps.

## Quit
Hold SELECT + START for one second.

Every button is mappable: `data/mapping.conf` (layer.BUTTON = ACTION, layers plain / select / start).
