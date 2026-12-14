# Credits and licences

## People and projects this builds on

| Project | Who | What it is here | Licence |
|---|---|---|---|
| [hl2_nx](https://github.com/NaGaa95/hl2_nx) | **NaGaa95** | The Half-Life 2 Switch / Switch 2 port this repository is a fork of (`hl2_nx/`) | MIT: see `hl2_nx/LICENSE` (Copyright (C) 2021 Andy Nguyen, fgsfds) |
| [tf2_nx](https://github.com/NaGaa95/tf2_nx) | **NaGaa95** | The Team Fortress 2 port that the Team Fortress 2 tile starts | MIT (unless stated otherwise in the repository) |
| [Mesa Horizon SDKs](https://github.com/NaGaa95/nagaa95.github.io/releases) | **NaGaa95** | Mesa for Switch 2, needed to build | Mesa is MIT; see the SDK's `THIRD-PARTY-NOTICES.zip` |
| [source-engine](https://github.com/nillerusr/source-engine) | **nillerusr** | The Source engine for Android that the ports load and run | See the repository's licence (Source SDK terms) |
| so-loader lineage | **[TheOfficialFloW](https://github.com/TheOfficialFloW)** (Andy Nguyen) and **[fgsfds](https://github.com/fgsfds)** | The technique/code for loading Android `.so` libraries on a console | See their repositories; the upstream MIT notice above |
| hl2_picker | **[Masagrator](https://github.com/masagrator)** | The original game picker that the launcher grew from | See upstream |
| kaiHEN / ns2jb | The kaiHEN authors | Switch 2 homebrew environment and `libkaihen` | ISC (headers carry SPDX-License-Identifier: ISC); see the [GBAtemp announcement](https://gbatemp.net/news/686964/) |
| libounce / ounce-devkit | The ounce-devkit authors | Switch 2 runtime library the NRO links against | ISC |
| [devkitPro](https://devkitpro.org/) | WinterMute and contributors | devkitA64, libnx, portlibs | libnx: ISC; toolchains: GPL with runtime exceptions |
| [SDL2](https://libsdl.org/), SDL2_image | The SDL project | Window, input, audio, rendering | zlib |
| [FFmpeg](https://ffmpeg.org/) | The FFmpeg project | Decodes the menu videos and audio | LGPL 2.1+ (as built by devkitPro; check your build) |
| [Mesa](https://www.mesa3d.org/) | The Mesa project | OpenGL ES / EGL | MIT |

The Switch 2 homebrew tool-chain and SDKs are third-party; follow their licences and terms when you redistribute a built NRO. In particular FFmpeg is linked into the NRO: if you share a binary, include FFmpeg's licence text and make its source available as the LGPL requires.

## Additions in this repository

* `hl2_nx/source/picker.c` (the Orange Box menu), `hl2_nx/source/menu_video.c` / `.h` (menu video + audio), `menu_tools/`, `tools/`, and the documentation: MIT, see `LICENSE`.

## Trademarks and artwork

*Half-Life*, *Half-Life 2*, *Portal*, *Team Fortress*, *The Orange Box*, *Source*, the Valve logo and the lambda symbol are trademarks and/or registered trademarks of Valve Corporation. Games, characters, music and videos belong to Valve. *The Orange Box* menu design this project imitates is Valve's. This project is unofficial and unaffiliated; it is for people who own the games.

*Nintendo Switch* is a trademark of Nintendo. This project does not use or distribute any Nintendo code or firmware.

## Switch button icons

- **Switch Button Icons [Essential pack]** by Gioele Casazza, licensed [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/): https://gioele-casazza.itch.io/switch-button-icons-essential-pack (used by the optional add-on in [SWITCH_BUTTONS.md](SWITCH_BUTTONS.md); not redistributed in this repo).
