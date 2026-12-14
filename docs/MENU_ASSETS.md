# Menu artwork and videos

The Orange Box menu reads its pictures and videos from a `menu/` folder next to the NRO (`/switch/hl2_nx/menu/`). They are loaded at run time, so they're not baked into the NRO and you can swap them freely.

**Everything the menu needs is already in this repository's [`menu/`](../menu/) folder**: copy it to `/switch/hl2_nx/menu/` (`make_sdcard.ps1 -MenuDir .\menu` does that). The videos and title pictures are recreations made for this project. Without the folder the menu still works (plain tiles, black background, no sound).

The rest of this page is for replacing the media or regenerating the artwork.

## What goes in `menu/`

| File | What it is | Suggested size |
|---|---|---|
| `background_hl2.wmv`, `background_episodic.wmv`, `background_ep2.wmv`, `background_portal.wmv`, `background_tf.wmv` | Full-screen video (with sound) that plays behind the menu while that game is highlighted | 1280×720, 24 fps |
| `thumb_hl2.wmv`, `thumb_episodic.wmv`, `thumb_ep2.wmv`, `thumb_portal.wmv`, `thumb_tf.wmv` | The trailer shown inside the tile (with sound) | 480×270 |
| `hl2-title.png`, `hl2e1-title.png`, `hl2e2-title.png`, `portal-title.png`, `tf2-title.png` | The picture shown in each tile before its trailer starts | about 354×199 (16:9) |
| `tile_orange.png`, `tile_gray.png`, `a_badge.png`, `select_game.png`, `logo.png`, `label_hl2.png`, `label_ep1.png`, `label_ep2.png`, `label_portal.png`, `label_tf2.png` | The tiles, button badge, heading, logo and game names | generated for you, below |

The file *names* matter; the container is flexible. Any video FFmpeg can decode works (WMV/WMA was tested; H.264 + AAC in an `.mp4` renamed to the same file name also works). Videos loop. A video without an audio track is simply silent.

## Generating the artwork

The last row of the table (tiles, labels, logo…) is produced by a script so it always matches the layout in `picker.c`. You only need this if you change the media, names or layout:

```sh
pip install pillow
python menu_tools/gen_menu_assets.py  <folder with your videos + title PNGs>  <output folder>
```

For example `python menu_tools/gen_menu_assets.py my_media sd/switch/hl2_nx` creates `sd/switch/hl2_nx/menu/` with the generated art and copies your `.wmv` and `*-title.png` files into it.

* The script uses the **Segoe UI** font (present on Windows). On another OS, edit the font paths at the top of the script.
* `logo.png` is made from `assets/TheOrangeBoxLogo.png` (a transparent logo, trimmed and scaled to 880 px wide). Put a `TheOrangeBoxLogo.png` in your media folder to use your own instead.
* To change the game names (for example the Portal and Team Fortress 2 captions), edit the `labels` table in the script and run it again.

## Timing

How the menu behaves (constants at the top of `hl2_nx/source/picker.c`):

| Moment | What happens |
|---|---|
| You move to a tile | The highlight moves at once; the **previous** game's background keeps playing |
| 2.5 s later | The tile's trailer starts decoding, hidden |
| 3 s | The trailer is revealed: the title picture fades out over 1 s, the trailer's sound fades in (the background music ducks), and the background **fades through black** to the new game's video |

Change `BG_FADE_OUT`, `BG_FADE_IN`, `THUMB_PRELOAD`, `THUMB_SHOW` and `THUMB_FADE` to taste, then rebuild.
