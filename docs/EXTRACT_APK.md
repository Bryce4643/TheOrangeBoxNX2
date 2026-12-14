# How to extract the files you need from an APK

An **APK is just a ZIP file**. Nothing special is needed to open one. From each APK you take three kinds of files:

| What | Where inside the APK | Where it goes on the SD card |
|---|---|---|
| The game's **64-bit libraries** (`*.so`) | `lib/arm64-v8a/` | `lib/` |
| `extras_dir.vpk` | `assets/` | `assets/` |
| The five **fonts** | `assets/` | `files/` |

> **Use `arm64-v8a`, never `armeabi-v7a`.** APKs usually carry both. The `armeabi-v7a` folder is the old 32-bit build and will not work.

The libraries are always the same *file names*, so a file count tells you quickly whether you grabbed the right APK:

| APK | Take | Expected |
|---|---|---|
| Source Engine for Android (`source-engine-v1.17.0025.apk`) | all of `lib/arm64-v8a/*.so` → `/switch/hl2_nx/lib/` | **27** `.so` files |
| Episodic (`episodic-1.06_96.apk`) | only `libclient.so` and `libserver.so` from `lib/arm64-v8a/` → `/switch/hl2_nx/lib/episodic/` | **2** files |
| Team Fortress 2 Legacy (`tf2legacy-v1.0.0.apk`) | all of `lib/arm64-v8a/*.so` → `/switch/tf2_nx/lib/` | **29** `.so` files |

From the **engine** and **TF2** APKs also take, from `assets/`:

* `extras_dir.vpk` → `assets/extras_dir.vpk`
* `dejavusans.ttf`, `dejavusans-bold.ttf`, `DroidSansFallback.ttf`, `LiberationMono-Regular.ttf`, `Itim-Regular.otf` → `files/`

Don't take the other files in `assets/` (the `.mp4`, other fonts, per-game config folders). The port doesn't use them.

---

## Windows

### Easiest: let the script do it

`tools/make_sdcard.ps1` does everything in this page: see the [setup guide](SETUP.md#3-build-the-sd-card-layout).

### By hand with 7-Zip

1. Install [7-Zip](https://www.7-zip.org/).
2. Right-click the `.apk` → **7-Zip → Extract to "name\\"**.
3. Open the new folder and copy the files from the table above.

### By hand with PowerShell (no extra software)

`Expand-Archive` only accepts `.zip`, so copy the APK to a `.zip` name first:

```powershell
Copy-Item source-engine-v1.17.0025.apk engine.zip
Expand-Archive engine.zip -DestinationPath engine

New-Item -ItemType Directory -Force sd\switch\hl2_nx\lib, sd\switch\hl2_nx\assets, sd\switch\hl2_nx\files | Out-Null
Copy-Item engine\lib\arm64-v8a\*.so        sd\switch\hl2_nx\lib\
Copy-Item engine\assets\extras_dir.vpk     sd\switch\hl2_nx\assets\
Copy-Item engine\assets\dejavusans.ttf, engine\assets\dejavusans-bold.ttf, engine\assets\DroidSansFallback.ttf, `
          engine\assets\LiberationMono-Regular.ttf, engine\assets\Itim-Regular.otf   sd\switch\hl2_nx\files\
```

For the episodic APK:

```powershell
Copy-Item episodic-1.06_96.apk episodic.zip
Expand-Archive episodic.zip -DestinationPath episodic
New-Item -ItemType Directory -Force sd\switch\hl2_nx\lib\episodic | Out-Null
Copy-Item episodic\lib\arm64-v8a\libclient.so, episodic\lib\arm64-v8a\libserver.so sd\switch\hl2_nx\lib\episodic\
```

## macOS / Linux

```sh
# engine APK
unzip -j source-engine-v1.17.0025.apk 'lib/arm64-v8a/*.so' -d sd/switch/hl2_nx/lib
unzip -j source-engine-v1.17.0025.apk 'assets/extras_dir.vpk' -d sd/switch/hl2_nx/assets
unzip -j source-engine-v1.17.0025.apk \
  assets/dejavusans.ttf assets/dejavusans-bold.ttf assets/DroidSansFallback.ttf \
  assets/LiberationMono-Regular.ttf assets/Itim-Regular.otf -d sd/switch/hl2_nx/files

# episodic APK (only two files)
unzip -j episodic-1.06_96.apk lib/arm64-v8a/libclient.so lib/arm64-v8a/libserver.so \
  -d sd/switch/hl2_nx/lib/episodic

# Team Fortress 2 APK
unzip -j tf2legacy-v1.0.0.apk 'lib/arm64-v8a/*.so' -d sd/switch/tf2_nx/lib
unzip -j tf2legacy-v1.0.0.apk assets/extras_dir.vpk -d sd/switch/tf2_nx/assets
unzip -j tf2legacy-v1.0.0.apk \
  assets/dejavusans.ttf assets/dejavusans-bold.ttf assets/DroidSansFallback.ttf \
  assets/LiberationMono-Regular.ttf assets/Itim-Regular.otf -d sd/switch/tf2_nx/files
```

(`-j` drops the folder names so everything lands flat in the target folder.)

## Check your work

```sh
ls sd/switch/hl2_nx/lib/*.so | wc -l            # 27
ls sd/switch/hl2_nx/lib/episodic | wc -l        # 2
ls sd/switch/tf2_nx/lib/*.so | wc -l            # 29
```

If the count is different, you most likely took the wrong ABI folder or the wrong APK.

## Game *data* is not in the APK

The APKs only contain the engine. The game content (maps, models, sounds…) comes from:

* **Half-Life 2 / Episode One / Episode Two:** your Steam install (`steam_legacy` branch): the `hl2`, `platform`, `episodic` and `ep2` folders.
* **Team Fortress 2 Legacy:** the Android game's **cache/OBB data** folder (`hl2`, `platform`, `tf2legacy`).

On Android the cache data normally sits in `Android/obb/<package>/` or `Android/data/<package>/files/` and is copied off the phone with a USB cable. If the data is an `.obb` file, it is also a ZIP and can be opened exactly like an APK.
