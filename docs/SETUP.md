# Setup guide

This walks through everything needed to play Half-Life 2, Episode One, Episode Two and Team Fortress 2 from **The Orange Box** menu on a Switch 2.

> Short version: gather the files in step 1, run `tools/make_sdcard.ps1` (step 3), copy the resulting `switch` folder to your SD card. The sections below explain each piece and what the final result must look like.

## 1. Gather what you need

| # | What | Where it comes from |
|---|---|---|
| 1 | Half-Life 2, Episode One, Episode Two (PC) | Your Steam library. Install all three. |
| 2 | **Source Engine for Android APK**, v1.17.0025 (`source-engine-v1.17.0025.apk`) | [arumoon.github.io/source-engine-download](https://arumoon.github.io/source-engine-download/) |
| 3 | **Episodic APK** (`episodic-1.06_96.apk`) | The link in the [`hl2_nx` README](https://github.com/NaGaa95/hl2_nx#how-to-install) |
| 4 | `hl2_nx2.nro` | Build it ([BUILDING.md](BUILDING.md)) |
| 5 | Menu videos and pictures | Included: the `menu/` folder of this repository ([MENU_ASSETS.md](MENU_ASSETS.md)) |
| 6 | *(optional)* Team Fortress 2 | See [Team Fortress 2](#team-fortress-2) below |

### Steam: use the `steam_legacy` branch

The port's engine is built for the older game data, so **each game must be on the `steam_legacy` beta branch**:

1. In Steam, right-click the game → **Properties** → **Betas**.
2. Choose **`steam_legacy`** from the drop-down, and let Steam finish updating.
3. Do this for **Half-Life 2**, **Half-Life 2: Episode One** and **Half-Life 2: Episode Two**.

All three games install into the same folder, `…\steamapps\common\Half-Life 2\`, which holds the `hl2`, `platform`, `episodic` and `ep2` folders you need. Wait until Steam says all three are up to date before copying.

If the menu later says **WRONG VERSION**, a game is still on the current (Anniversary Update) data. Switch it to `steam_legacy` and copy it again.

## 2. Extract the APKs

An APK is an ordinary ZIP file. You need the 64-bit (`arm64-v8a`) libraries and a few assets from each one. [EXTRACT_APK.md](EXTRACT_APK.md) shows how by hand on Windows, macOS and Linux. The helper script does it for you.

## 3. Build the SD card layout

```powershell
.\tools\make_sdcard.ps1 -OutDir D:\sd `
    -EngineApk   .\source-engine-v1.17.0025.apk `
    -EpisodicApk .\episodic-1.06_96.apk `
    -SteamHl2Dir "C:\Program Files (x86)\Steam\steamapps\common\Half-Life 2" `
    -NroDir      .\out `
    -MenuDir     .\menu
```

Add `-Tf2Apk` and `-Tf2DataDir` for Team Fortress 2, or `-SkipGameData` to only extract the libraries. Run `Get-Help .\tools\make_sdcard.ps1 -Full` for every option.

Copy the finished `D:\sd\switch` folder to the **root of your SD card** (merge with any existing `switch` folder).

## 4. The final layout

```
/switch/hl2_nx/
    hl2_nx2.nro               <- The Orange Box (the launcher + Half-Life 2 port)
    config.txt                <- created on first run
    lib/                      <- 27 .so files from the engine APK (lib/arm64-v8a)
    lib/episodic/             <- libclient.so + libserver.so from the episodic APK
    assets/extras_dir.vpk     <- from the engine APK's assets/
    files/                    <- 5 fonts from the engine APK's assets/
    hl2/                      <- Steam "hl2" folder
    platform/                 <- Steam "platform" folder
    episodic/                 <- Steam "episodic" folder   (Episode One)
    ep2/                      <- Steam "ep2" folder        (Episode Two)
    menu/                     <- the menu videos and pictures (the repo's menu/ folder)

/switch/tf2_nx/               <- only for Team Fortress 2
    tf2_nx2.nro
    lib/                      <- 29 .so files from the TF2 APK
    assets/extras_dir.vpk
    files/                    <- the same 5 fonts
    hl2/  platform/  tf2legacy/   <- from the TF2 cache data
```

Sizes: Half-Life 2 + both Episodes are roughly 8–9 GB; Team Fortress 2 is about 18 GB.

The five fonts are `dejavusans.ttf`, `dejavusans-bold.ttf`, `DroidSansFallback.ttf`, `LiberationMono-Regular.ttf` and `Itim-Regular.otf`.

## 5. Run it

1. Insert the SD card and boot the Switch 2 with kaiHEN.
2. Open the **Homebrew Menu** (hold **R** while launching a game: pick a game to override, as the kaiHEN docs describe).
3. Start **The Orange Box**. **Do not** run it from the album or applet mode: it needs the full application memory pool.
4. Move between tiles with the D-pad / left stick and press **A** to launch.

On first run a `config.txt` is created next to the NRO: see the [`hl2_nx` README](../hl2_nx/README.md) for its options (resolution, language, extra Source command-line arguments, gyro). Each game keeps its own settings in `hl2/cfg/config.cfg`, `episodic/cfg/config.cfg` and `ep2/cfg/config.cfg`; use the in-game **Quit** so they are saved.

## Team Fortress 2

Team Fortress 2 is a separate port by NaGaa95, [`tf2_nx`](https://github.com/NaGaa95/tf2_nx), which runs the **Android** *Team Fortress 2 Legacy* (ReClassic) game, **v1.0.0**. It is *not* the PC game, and it is not older Android "TF2 2008"-style ports (32-bit builds with a `tf2` folder do **not** work: you need the 64-bit one with a `tf2legacy` folder).

1. Get the TF2 Legacy Android v1.0.0 **APK** and its **cache data** (a folder containing `hl2`, `platform` and `tf2legacy`).
2. Get `tf2_nx2.nro` from the [`tf2_nx` releases](https://github.com/NaGaa95/tf2_nx/releases) (the `1.0.3` release has the Switch 2 build).
3. Run `make_sdcard.ps1` with `-Tf2Apk` and `-Tf2DataDir`, or lay out `/switch/tf2_nx/` by hand as above (29 libraries from `lib/arm64-v8a/`).
4. In the menu, the **Team Fortress 2** tile now starts `tf2_nx2.nro`. If `/switch/tf2_nx/tf2_nx2.nro` is missing, the tile says **NOT INSTALLED**.

If the tile doesn't start TF2 on your setup (the hand-off between two NROs depends on kaiHEN's loader), launch `tf2_nx2.nro` directly from the Homebrew Menu.

## Troubleshooting

| Menu says… | Meaning / fix |
|---|---|
| **PORT FILES MISSING** | `lib/`, `assets/extras_dir.vpk` or `files/` is incomplete: redo [step 2](#2-extract-the-apks). |
| **NOT INSTALLED** | The game's data folder (`hl2`, `episodic`, `ep2`) or, for TF2, `tf2_nx2.nro` is missing. |
| **WRONG VERSION** | The game isn't on `steam_legacy`: see [step 1](#steam-use-the-steam_legacy-branch). |
| **INCOMPLETE DATA** / **COPY ALL … VPK PARTS** | Some `*_000.vpk`, `*_001.vpk`… archive parts didn't copy. Copy the whole folder again. |
| **NEED EPISODIC DLLS** / **PORT FILES WRONG** | `lib/episodic/libclient.so` and `libserver.so` are missing: take them from the episodic APK's `lib/arm64-v8a/`. |
| **EP1 REQUIRED** | Episode Two needs Episode One installed too. |
| **20TH ANNIV** warning | You copied the 2024 Anniversary Update data. Use `steam_legacy`. |
| Black background, plain tiles | The `menu/` folder is missing or incomplete: copy this repository's `menu/` folder to `/switch/hl2_nx/menu/` ([MENU_ASSETS.md](MENU_ASSETS.md)). The games still work. |
| Crash on launch | Make sure you started it from the Homebrew Menu (not the album/applet), and that the SD card has the layout above. |
