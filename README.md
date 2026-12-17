# wave4all

A wavetable synth for Linux handhelds (PortMaster), made for the R36 Ultra (720x720).
Its sound engine is the engine of **Vital** by Matt Tytel (GPL-3.0-or-later), built without
JUCE; the handheld interface is new. wave4all is not Vital and is not made or endorsed by
Matt Tytel / Vital Audio. It does not include or use Vital's factory presets.

By **Kim Schultz · @kimschultz.jpg · kimschultz.com.br** -- bug reports on Instagram @kimschultz.jpg.
Licence: GPL-3.0-or-later (see LICENSE). Vital's engine: `engine/vital/` (see ORIGIN.txt).

Status: 0.1-dev -- engine port + CPU benchmark only, no interface yet.

```
make render    # build/render.host: play notes through the engine -> WAV, prints CPU use
make bench     # CPU use of the test patches on this machine
make aarch64   # build/render.aarch64 for the handheld (zig)
```
