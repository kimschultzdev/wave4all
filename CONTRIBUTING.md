# Contributing to wave4all

Thank you for wanting to help! Bug reports, ideas, fixes and ports to new
devices are all welcome.

## Reporting a bug
Open an [issue](https://github.com/kimschultzdev/wave4all/issues), or send a message on
Instagram to **@kimschultz.jpg** (Kim Schultz, [kimschultz.com.br](https://kimschultz.com.br)).
Please say:

- which device or computer you're on,
- what you were doing when it happened,
- and, if you can, the log or a short recording.

## Changing the code
1. Build and test: `make app` (desktop) and `make aarch64` (handheld).
2. Keep the code light: it has to run on a Cortex-A35 handheld (R36 Ultra).
3. Update `docs/CHANGELOG.md`. Vital's code in `engine/vital/` keeps its copyright notices; mark changes with `wave4all:` when you change something people will notice.
4. Open a pull request that says what changed and how you tested it.

By contributing you agree that your work is published under the project's licence,
GPL-3.0-or-later.

Be kind to each other. This is a project made for the love of making music
on small devices.
