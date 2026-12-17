# Third-party components

| Component | Used for | Where | Licence |
|--|--|--|--|
| [Vital](https://github.com/mtytel/vital) by Matt Tytel | the synthesis engine | `engine/vital/`, changes marked `wave4all:` | GPL-3.0-or-later |
| pffft | FFT (NEON on the R36) | `third_party/pffft/` | BSD-like, see its files |
| Ableton Link | tempo sync | `third_party/link/` | GPL-2.0-or-later |
| asio | networking for Link | `third_party/asio/` | Boost Software License 1.0 |
| SDL2 (Sam Lantinga and contributors) | window, audio, gamepads | system SDL2; aarch64 library to link against in `cross/` | zlib licence (`cross/LICENSE-SDL2.txt`) |
| stb_truetype, stb_image_write (Sean Barrett) | fonts, screenshots | `third_party/` | public domain or MIT |
| Barlow font (Jeremy Tribby) | text | `port/wave4all/LICENSE.font-barlow.txt` | SIL Open Font License 1.1 |

wave4all is not Vital and is not made or endorsed by Matt Tytel / Vital Audio. It does not
include Vital's factory presets. "Vital" is not used as a name for this project.
