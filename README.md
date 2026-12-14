<div align="center">

<img src="assets/TheOrangeBoxLogo.png" alt="The Orange Box" width="60%">

# The Orange Box NX2

**Half-Life 2, Episode One, Episode Two and Team Fortress 2 on the Nintendo Switch 2, behind an Orange Box style game-select menu.**

</div>

This project is a fork of [NaGaa95's `hl2_nx`](https://github.com/NaGaa95/hl2_nx) (the Half-Life 2 port for Switch / Switch 2) with the plain launcher replaced by a menu modelled on the Xbox 360 *The Orange Box* main menu:

* Five tiles: **Half-Life 2**, **Episode One**, **Episode Two**, **Portal** and **Team Fortress 2**.
* Hover a game and its **live background video and music** play behind the menu.
* After 3 seconds on a tile, its **trailer plays inside the tile**, fading in over the title picture, with the background fading through black to the new game.
* Half-Life 2 and the episodes start right inside this app. **Team Fortress 2** hands over to NaGaa95's [`tf2_nx`](https://github.com/NaGaa95/tf2_nx) port.
* **Portal** is a placeholder tile: *"Portal (Buy the Native Switch Port)"*.
* The NRO shows up as **The Orange Box** in the Homebrew Menu.

The original launcher options (language, gyro aiming, Joy-Con mouse) are still there behind the **OPTIONS** button.

> **Status.** The project builds, and the menu, video, audio and Team Fortress 2 hand-off were exercised in a desktop test harness (`menu_tools/test`) against real files. How it behaves on real hardware (frame rate, load times, kaiHEN's NRO-to-NRO hand-off) has had little testing: please open an issue with what you see.

https://github.com/user-attachments/assets/366483c9-abf6-4f62-b000-7b2e51b83d9d

## What you need

You must own the games. **This repository contains no game files and no APKs.** It does include the menu's own artwork and videos in [`menu/`](menu/) (recreations made for this project: see [Legal](#legal)).

| | |
|---|---|
| Console | Nintendo Switch 2 running [kaiHEN](https://gbatemp.net/news/686964/) homebrew (start NROs from the Homebrew Menu: hold **R** while launching a game). The code also builds for the original Switch, but this project is aimed at the Switch 2. |
| Half-Life 2, Episode One, Episode Two | The Steam PC versions, each switched to the **`steam_legacy`** beta branch |
| Engine APK | The Source Engine for Android APK (v1.17.0025), from the [Source Engine for Android download page](https://arumoon.github.io/source-engine-download/) |
| Episodic APK | `episodic-1.06_96.apk` (for Episode One / Two), linked from the [`hl2_nx` README](https://github.com/NaGaa95/hl2_nx#how-to-install) |
| Team Fortress 2 (optional) | The *Team Fortress 2 Legacy / ReClassic* **Android** v1.0.0 APK and its cache data (see [`tf2_nx`](https://github.com/NaGaa95/tf2_nx)) |
| Menu media | Already in this repo: the [`menu/`](menu/) folder (copy it to `/switch/hl2_nx/menu/`). See [docs/MENU_ASSETS.md](docs/MENU_ASSETS.md) to replace or regenerate it |

## Quick start

1. **Get the files** listed above.
2. **Pull the libraries out of the APKs and lay out the SD card**: the script does it for you ([or do it by hand](docs/EXTRACT_APK.md)):

   ```powershell
   .\tools\make_sdcard.ps1 -OutDir D:\sd `
       -EngineApk   .\source-engine-v1.17.0025.apk `
       -EpisodicApk .\episodic-1.06_96.apk `
       -SteamHl2Dir "C:\Program Files (x86)\Steam\steamapps\common\Half-Life 2" `
       -Tf2Apk      .\tf2legacy-v1.0.0.apk `
       -Tf2DataDir  D:\tf2-cache `
       -NroDir      .\out `
       -MenuDir     .\menu
   ```
3. **Copy** `D:\sd\switch` to the root of your SD card.
4. **Launch** *The Orange Box* from kaiHEN's Homebrew Menu (hold **R** while starting a game).

Full details, the final folder tree, and troubleshooting: **[docs/SETUP.md](docs/SETUP.md)**.

## Documentation

| | |
|---|---|
| [docs/SETUP.md](docs/SETUP.md) | Complete install guide: every game, folder layout, Steam branches, Team Fortress 2 |
| [docs/EXTRACT_APK.md](docs/EXTRACT_APK.md) | How to open an APK and pull out the exact files needed (Windows, macOS, Linux) |
| [docs/MENU_ASSETS.md](docs/MENU_ASSETS.md) | The menu's artwork and videos, and how to generate/replace them |
| [docs/BUILDING.md](docs/BUILDING.md) | Building `hl2_nx2.nro` from source |
| [docs/CREDITS.md](docs/CREDITS.md) | Credits and third-party licences |

## Downloads

Prebuilt files are on the [Releases page](../../releases): `hl2_nx2.nro` (the launcher + engine build, for Switch 2 / kaiHEN) and `TheOrangeBoxNX2-menu.zip` (the menu videos and images, to unzip into `sd:/switch/hl2_nx/`). Game data and APK libraries are **not** included; follow [docs/SETUP.md](docs/SETUP.md). `tf2_nx2.nro` comes from the upstream [tf2_nx releases](https://github.com/NaGaa95/tf2_nx/releases).

## Controls

Same as upstream `hl2_nx`: the D-pad or left stick moves between tiles, **A** starts the highlighted game, **B** or **+** quits. The **OPTIONS** button (press D-pad up, then **A**) holds the language, gyro and Joy-Con-mouse settings. Touch also works. In-game controls are the same as upstream; see the [`hl2_nx` README](hl2_nx/README.md#controller-defaults).

**Menu stick cursor (new, untested on hardware):** in the games' own main menu and pause menu, the left stick moves a pointer and **A** clicks, so the touch screen isn't needed. Pressing the D-pad or touching the screen goes back to normal menu navigation. Turn it off with **OPTIONS → MENU STICK CURSOR**.

**Switch button icons (optional, untested on hardware):** see [docs/SWITCH_BUTTONS.md](docs/SWITCH_BUTTONS.md).

## How it differs from upstream `hl2_nx`

All changes are in `hl2_nx/`:

| File | Change |
|---|---|
| `source/picker.c` | New five-tile Orange Box menu; background-video fade logic; Team Fortress 2 hand-off via `envSetNextLoad` |
| `source/menu_video.c`, `source/menu_video.h` | **New.** FFmpeg-based looping video and audio player for the menu (separate video/audio threads, a small mixer on one SDL audio device) |
| `Makefile` | App title changed to *The Orange Box* |
| `icon.jpg` | Unchanged from upstream: drop in your own 256×256 JPEG to change the Homebrew Menu icon |

## Legal

* This is an unofficial fan project. **It is not affiliated with, endorsed by, or sponsored by Valve Corporation or Nintendo.**
* *Half-Life*, *Portal*, *Team Fortress*, *The Orange Box*, *Source*, the Valve logo and the lambda are trademarks and/or registered trademarks of Valve Corporation. The Orange Box logo in `assets/` is included only to identify what this menu imitates; it remains Valve's. If you are a rights-holder and want it removed, open an issue and it will be.
* No game data or game code is distributed here. You supply your own legally obtained copies of the games and the Android APKs. **Do not ask for, or share, game files in the issues.** The menu includes footage of games, characters and scenes and those that they depict are Valve's property, and they are included on the same unofficial, fan-project basis as the logo.
* The source code in this repository is released under the **MIT licence** (see [LICENSE](LICENSE)); `hl2_nx/` keeps its upstream MIT licence and copyright notice ([hl2_nx/LICENSE](hl2_nx/LICENSE)). The built NRO also links third-party libraries under their own licences (FFmpeg, SDL2, Mesa, libnx, libounce, …): see [docs/CREDITS.md](docs/CREDITS.md).

## Credits

This would not exist without other people's work:

* **[NaGaa95](https://github.com/NaGaa95)**: the [`hl2_nx`](https://github.com/NaGaa95/hl2_nx) and [`tf2_nx`](https://github.com/NaGaa95/tf2_nx) ports this is built on, and the [Mesa Horizon SDKs](https://github.com/NaGaa95/nagaa95.github.io/releases) needed to build for the Switch 2. If you enjoy this, please [support their work](https://ko-fi.com/D1D1P2MOG).
* **[nillerusr](https://github.com/nillerusr/source-engine)**: the Source engine port for Android that all of this wraps.
* **[TheOfficialFloW](https://github.com/TheOfficialFloW)** and **[fgsfds](https://github.com/fgsfds)**: the *so-loader* lineage that loads Android libraries on consoles.
* **[Masagrator](https://github.com/masagrator)**: the original `hl2_picker`.
* **kaiHEN** and **libounce** authors, for Switch 2 homebrew: see the [GBAtemp announcement](https://gbatemp.net/news/686964/).
* **[devkitPro](https://devkitpro.org/)** (devkitA64, libnx) and the SDL2, FFmpeg and Mesa projects.
* **Valve Corporation**, for *Half-Life 2*, the Episodes, *Portal*, *Team Fortress 2* and *The Orange Box* itself.

Full list with licences: [docs/CREDITS.md](docs/CREDITS.md).
