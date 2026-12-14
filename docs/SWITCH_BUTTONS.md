# Optional: Switch button icons

The games run in controller mode and draw their prompts (hints, the key list, menus) from one glyph sheet, `materials/vgui/fonts/buttons_32.vtf`, which holds **Xbox 360** buttons. This add-on repaints the button cells with Switch icons. Everything else on the sheet is untouched.

Mapping (the engine's "A" is the bottom button, which is **B** on a Switch):

| Engine glyph | Switch icon |
| --- | --- |
| A / B / X / Y | B / A / Y / X |
| D-pad up/down/left/right, D-pad | D-pad with that direction lit, D-pad |
| LT / RT | ZL / ZR |
| LB / RB | L / R |
| Back / Start | − / + |
| Left / right stick | left / right stick |

It also rewrites the English key names (`A button` becomes `B button`, `START` becomes `+ button`, and so on).

## Install

1. Get the [Switch Button Icons \[Essential pack\]](https://gioele-casazza.itch.io/switch-button-icons-essential-pack) and unzip it.
2. Run (needs Python and Pillow):

   ```sh
   python tools/make_switch_buttons.py --game sdcard/switch/hl2_nx \
     --icons "Switch Button Icons [Essential pack] 0.9/Solid Duo/Dark theme" \
     --out   sdcard/switch/hl2_nx/hl2/custom/switch_buttons
   ```
3. Copy the `hl2/custom/switch_buttons` folder to `sd:/switch/hl2_nx/hl2/custom/`. HL2, Episode One and Episode Two all mount `hl2/custom`.

To remove it, delete that folder.

## Limits

- Only the English key names are rewritten.
- Mouse and keyboard key names (`W`, `SPACE`) are engine text, not glyphs, so this does not change them. With a controller attached the games show the controller prompts.
- The sheet's other glyphs (signal bars, speaker, warning and so on) keep their original look.

Icons: *Switch Button Icons [Essential pack]* by Gioele Casazza, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Nintendo Switch is a trademark of Nintendo; this project is not affiliated with Nintendo.

## Hint text (airboat "use WASD", "press E", ...)

The in-game hints are plain text with key names in it, so they need a second step:

```sh
pip install fonttools pillow skia-python opencv-python-headless numpy
python tools/make_switch_hints.py --game sdcard/switch/hl2_nx \
  --icons "Switch Button Icons [Essential pack] 0.9/Solid Duo/Dark theme" \
  --out   sdcard/switch/hl2_nx/hl2/custom/switch_buttons
```

This adds the icons to `files/dejavusans*.ttf` (originals kept as `*.orig`; copy the patched fonts to `sd:/switch/hl2_nx/files/`) and writes icon versions of the English hint files into the add-on's `resource/` folder. The hints show the port's **default** layout and do not follow rebinding. To undo, restore the original fonts and delete the add-on folder.
