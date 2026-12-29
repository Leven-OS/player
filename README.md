# Player

Video and music player. Part of [Leven OS](https://github.com/Leven-OS).

![Player](docs/screenshot.png)

## What it does
- Video and music with a queue, shuffle and repeat
- Subtitles and sound tracks, playback speed
- Continues where you stopped; media keys through MPRIS

## Layout
| Folder | Contents |
|---|---|
| `qml/` | video and music views, controls, queue |
| `src/` | playback, MPRIS, sleep inhibition |
| `core/` | Rust: queue, folder, remembered positions |

Translations are in `translations/` folders; texts in code are English.

## Depends on
[design](https://github.com/Leven-OS/design) (elements and colours), [platform](https://github.com/Leven-OS/platform) (build recipes).

## Install
Ubuntu 26.04. Download `leven-player` from [Releases](https://github.com/Leven-OS/player/releases) and `leven-design` from [design](https://github.com/Leven-OS/design/releases), then:

```bash
sudo apt install ./leven-design_*.deb ./leven-player_*.deb
```

Flatpak: not yet: it would work, but libmpv and its codecs are not in the Flatpak runtime and are not bundled yet.

## Build and test
Ubuntu 26.04 with Qt 6 and KF6.

```bash
cmake -S . -B build -G Ninja && ninja -C build && ctest --test-dir build
```
The shared parts are downloaded from Leven-OS. To use local copies, add `-DPARTS=<folder with design and platform>`.
Click tests that need the whole system are in [leven](https://github.com/Leven-OS/leven).

## Before you change it
Look and behaviour: [9. Design language of the apps](https://github.com/Leven-OS/docs/blob/main/docs/specification/09-app-language.md). Shared elements belong to `design`, no private copies here.

Licence: GPL-3.0-or-later.
