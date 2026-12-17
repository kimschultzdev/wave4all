# wave4all

A wavetable synth for Linux handhelds (PortMaster), made for the R36 Ultra (720x720).
Its sound engine is the engine of **Vital** by Matt Tytel (GPL-3.0-or-later), built without
JUCE; the handheld interface is new. wave4all is not Vital and is not made or endorsed by
Matt Tytel / Vital Audio. It does not include or use Vital's factory presets.

By **Kim Schultz · @kimschultz.jpg · kimschultz.com.br** -- bug reports on Instagram @kimschultz.jpg.
Licence: GPL-3.0-or-later (see LICENSE). Vital's engine: `engine/vital/` (see ORIGIN.txt).

Status: **0.1, in development** (not released yet).

```
make render    # build/render.host: play notes through the engine -> WAV, prints CPU use
make bench     # CPU use of the test patches on this machine
make aarch64   # build/render.aarch64 for the handheld (zig)
```

## The 4all family

| Project | What it is |
|--|--|
| [decks4all](https://github.com/kimschultzdev/decks4all) | DJ app |
| [daw4all](https://github.com/kimschultzdev/daw4all) | DAW, with the three engines below built in |
| [seq4all](https://github.com/kimschultzdev/seq4all) | MIDI sequencer engine and app (GEN in daw4all) |
| [wave4all](https://github.com/kimschultzdev/wave4all) | wavetable synth engine and app (WAVE in daw4all) |
| [sample4all](https://github.com/kimschultzdev/sample4all) | sampler engine (drum kits and instruments in daw4all) |

daw4all builds in a copy of this engine. A new version reaches daw4all users with the next
daw4all release (`make sync` in daw4all copies it).

Contributions: [CONTRIBUTING.md](CONTRIBUTING.md) · third-party code: [THIRD_PARTY.md](THIRD_PARTY.md)
