# Building `hl2_nx2.nro`

You only need to build if you want to change the code. The build runs on devkitPro with the Switch 2 toolchain (libounce + kaiHEN).

## What's required

* **devkitA64**, **libnx** and **libounce** (the "ounce-devkit"), plus the Switch portlibs: `switch-sdl2`, `switch-sdl2_image`, `switch-mesa`, `switch-libdrm_nouveau`, `switch-zlib`, `switch-ffmpeg`. An Ubuntu/Docker image that already contains devkitPro with libounce is the easiest route.
* The **Mesa 20.1.0-rc3 Switch 2 Horizon SDK**, from NaGaa95's releases:
  [`mesa-20.1.0-rc3-switch2-horizon-sdk.zip`](https://github.com/NaGaa95/nagaa95.github.io/releases/download/mesa-sdk-20.1.0-rc3/mesa-20.1.0-rc3-switch2-horizon-sdk.zip)
  (a [SHA256SUMS.txt](https://github.com/NaGaa95/nagaa95.github.io/releases/tag/mesa-sdk-20.1.0-rc3) sits next to it). Unzip it; the folder you need is `opt/devkitpro/portlibs/switch2`, which contains `lib/libmesa_egl.a`. The Makefile checks for that file.

  > The newer `mesa-26.3.1-…` zip on the same page is a different Mesa version. The Makefile and upstream README ask for 20.1.0-rc3.

## Build

The output name comes from the **folder name**: a folder called `hl2_nx` builds `hl2_nx2.nro`.

```sh
cd hl2_nx
export DEVKITPRO=/opt/devkitpro DEVKITA64=/opt/devkitpro/devkitA64
make SWITCH2=1 SWITCH2_MESA=/path/to/opt/devkitpro/portlibs/switch2 -j8
```

`make SWITCH2=1 clean` cleans; omit `SWITCH2=1` for the original Switch build (`hl2_nx.nro`).

### With Docker

If you have a devkitPro image with libounce (called `ounce-devkit` here):

```sh
docker run --rm \
  -v "$PWD/hl2_nx:/src:ro" \
  -v "$PWD/mesa/opt/devkitpro/portlibs/switch2:/mesa:ro" \
  -v "$PWD/out:/out" \
  --entrypoint bash ounce-devkit:latest -c '
    set -e
    mkdir -p /work && cp -r /src /work/hl2_nx && cd /work/hl2_nx
    export DEVKITPRO=/opt/devkitpro DEVKITA64=/opt/devkitpro/devkitA64
    make SWITCH2=1 SWITCH2_MESA=/mesa -j8
    cp hl2_nx2.nro /out/'
```

(On Git Bash for Windows, prefix with `MSYS_NO_PATHCONV=1` and use `$(pwd -W)` for host paths.)

The icon is `hl2_nx/icon.jpg` (256×256 JPEG) and the Homebrew Menu title is `APP_TITLE` in the Makefile.

## Testing the menu on a PC (no Switch needed)

`menu_tools/test/` holds a harness that compiles the **real** `picker.c` and `menu_video.c` against stand-in libnx headers, runs a scripted sequence of button presses with a software renderer, and saves screenshots. It's how the menu timing, the video playback and the Team Fortress 2 hand-off were checked.

```sh
# Debian/Ubuntu
sudo apt install gcc libsdl2-dev libsdl2-image-dev libavformat-dev libavcodec-dev \
                 libswscale-dev libavutil-dev libswresample-dev

gcc -O1 -D__SWITCH2__ -Imenu_tools/test/stubs -o picker_test menu_tools/test/picker_harness.c \
    hl2_nx/source/menu_video.c $(pkg-config --cflags --libs sdl2 SDL2_image libavformat libavcodec libswscale libavutil libswresample) -lpthread -lm

# run it with an SD-card-style folder as the working directory (it expects ./menu, ./lib, ./hl2 … and
# ../tf2_nx/tf2_nx2.nro); screenshots are written to /shots
mkdir -p /shots
cd sd/switch/hl2_nx
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=/shots/audio.raw /path/to/picker_test
```

`mv_test.c` plays a few videos back to back and reports the frame rate. The audio capture `audio.raw` is signed 16-bit, 48 kHz, stereo: `ffplay -f s16le -ar 48000 -ac 2 audio.raw`.
