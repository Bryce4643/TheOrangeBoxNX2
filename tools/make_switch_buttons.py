#!/usr/bin/env python3
"""Build the optional "Switch button icons" pack for the HL2 games.

The game draws controller prompts (hints, key list, menus) from a 256x256 glyph
sheet, materials/vgui/fonts/buttons_32.vtf, whose glyphs are Xbox 360 buttons.
This script takes that sheet out of YOUR copy of the game, paints the Switch
button icons over the button cells (keeping every other glyph) and writes the
result as a loose-file addon, plus a gameui_english.txt whose key names use
Switch wording.  Nothing in the game files is modified.

  python tools/make_switch_buttons.py --game sdcard/switch/hl2_nx \
      --icons "Switch Button Icons [Essential pack] 0.9/Solid Duo/Dark theme" \
      --out   sdcard/switch/hl2_nx/hl2/custom/switch_buttons

Delete the output folder to go back to the stock prompts.
Icons: "Switch Button Icons [Essential pack]" by Gioele Casazza, CC BY 4.0.
"""
import argparse, os, struct, sys
from PIL import Image

# --- minimal VPK reader -------------------------------------------------
def vpk_read(dirfile, want):
    d = open(dirfile, 'rb').read()
    _, ver, tsize = struct.unpack('<III', d[:12])
    hs = 12 if ver == 1 else 28
    p = hs
    def cs():
        nonlocal p
        e = d.index(b'\0', p); s = d[p:e].decode('latin1'); p = e + 1; return s
    while True:
        ext = cs()
        if not ext: break
        while True:
            path = cs()
            if not path: break
            while True:
                name = cs()
                if not name: break
                _, pre, ai, eo, el = struct.unpack('<IHHII', d[p:p+16]); p += 18
                pd = d[p:p+pre]; p += pre
                full = (path + '/' + name + '.' + ext).strip(' /')
                if full == want:
                    if ai == 0x7fff:
                        return pd + d[hs+tsize+eo: hs+tsize+eo+el]
                    part = dirfile.replace('_dir.vpk', '_%03d.vpk' % ai)
                    with open(part, 'rb') as f:
                        f.seek(eo); return pd + f.read(el)
    raise SystemExit('not found in %s: %s' % (dirfile, want))

# --- cell -> (Switch icon, cell width) -------------------------------------
# Keys are the characters the game uses (#GameUI_Icons_*): the sheet is a
# 32px grid.  SDL/Xbox "A" is the SOUTH button = Switch B, and so on.
CELLS = {
    # char: (x, y, w, icon)
    'A': (0,   0, 32, 'B_Button'),
    'B': (32,  0, 32, 'A_Button'),
    'X': (64,  0, 32, 'Y_Button'),
    'Y': (96,  0, 32, 'X_Button'),
    'U': (128, 0, 32, 'PlusControlPad_Up'),
    'D': (160, 0, 32, 'PlusControlPad_Down'),
    'L': (192, 0, 32, 'PlusControlPad_Left'),
    'R': (224, 0, 32, 'PlusControlPad_Right'),
    'C': (0,  32, 32, 'PlusControlPad_Default'),
    '0': (32, 32, 32, 'ZL_Button'),
    '1': (64, 32, 32, 'ZR_Button'),
    '2': (96, 32, 64, 'L_Button'),
    '3': (160, 32, 64, 'R_Button'),
    '4': (224, 32, 32, 'Minus_Button'),
    '5': (0,  64, 32, 'Plus_Button'),
    '6': (32, 64, 32, 'LeftStick_Default_CORE'),
    '7': (64, 64, 32, 'RightStick_Default_CORE'),
}

def build_sheet(vtf, icons):
    w = h = 256
    sizes = [(w >> i) * (h >> i) * 4 for i in range(9)]
    hdr = struct.unpack('<I', vtf[12:16])[0]
    assert vtf[:4] == b'VTF\0' and struct.unpack('<i', vtf[52:56])[0] == 12 and vtf[56] == 9, 'unexpected sheet format'
    low = struct.unpack('<BB', vtf[61:63]); lowbytes = (low[0] // 4) * (low[1] // 4) * 8
    base = hdr + lowbytes
    off0 = base + sum(sizes[1:])
    img = Image.frombuffer('RGBA', (w, h), vtf[off0:off0+sizes[0]], 'raw', 'BGRA', 0, 1).copy()
    for ch, (x, y, cw, name) in CELLS.items():
        icon = Image.open(os.path.join(icons, name + '.png')).convert('RGBA')
        scale = min(30 / icon.height, (cw - 2) / icon.width)
        if cw > 32: scale = 30 / icon.height * 1.15      # shoulder buttons: a bit bigger
        icon = icon.resize((max(1, round(icon.width*scale)), max(1, round(icon.height*scale))), Image.LANCZOS)
        img.paste((0, 0, 0, 0), (x, y, x + cw, y + 32))   # clear the Xbox glyph
        img.alpha_composite(icon, (x + (cw - icon.width)//2, y + (32 - icon.height)//2))
    mips = [img]
    for i in range(1, 9):
        mips.append(img.resize((max(1, w >> i), max(1, h >> i)), Image.BOX))
    out = bytearray(vtf[:base])
    for m in reversed(mips):
        out += m.tobytes('raw', 'BGRA')
    return bytes(out), img

# --- key names ---------------------------------------------------------------
RENAME = {   # GameUI_KeyNames_* : Switch wording (SDL A_BUTTON is the Switch B button, etc.)
    'A_BUTTON': 'B button', 'B_BUTTON': 'A button', 'X_BUTTON': 'Y button', 'Y_BUTTON': 'X button',
    'START': '+ button', 'BACK': '- button',
    'L_SHOULDER': 'L button', 'R_SHOULDER': 'R button',
    'L_TRIGGER': 'ZL button', 'R_TRIGGER': 'ZR button',
    'STICK1': 'left stick click', 'STICK2': 'right stick click',
}
def patch_names(txt):
    import re
    out = []
    for line in txt.split('\r\n'):
        m = re.match(r'(\s*"GameUI_KeyNames_([A-Z0-9_]+)"\s*)"[^"]*"(.*)$', line)
        if m and m.group(2) in RENAME:
            line = '%s"%s"%s' % (m.group(1), RENAME[m.group(2)], m.group(3))
        elif re.match(r'\s*"GameUI_(A|B|X|Y)_BUTTON"', line):
            k = re.match(r'\s*"GameUI_(\w)_BUTTON"', line).group(1)
            line = re.sub(r'"[^"]*"\s*$', '"%s Button"' % {'A': 'B', 'B': 'A', 'X': 'Y', 'Y': 'X'}[k], line)
        out.append(line)
    return '\r\n'.join(out)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--game', required=True, help='the hl2_nx folder on your SD card staging dir')
    ap.add_argument('--icons', required=True, help='Solid Duo/Dark theme folder of the icon pack')
    ap.add_argument('--out', required=True)
    a = ap.parse_args()
    vtf = vpk_read(os.path.join(a.game, 'hl2', 'hl2_textures_dir.vpk'), 'materials/vgui/fonts/buttons_32.vtf')
    new, img = build_sheet(vtf, a.icons)
    d = os.path.join(a.out, 'materials', 'vgui', 'fonts'); os.makedirs(d, exist_ok=True)
    open(os.path.join(d, 'buttons_32.vtf'), 'wb').write(new)
    prev = Image.new('RGBA', img.size, (50, 50, 50, 255)); prev.alpha_composite(img)
    prev.save(os.path.join(a.out, 'preview_sheet.png'))
    src = os.path.join(a.game, 'hl2', 'resource', 'gameui_english.txt')
    t = open(src, 'rb').read().decode('utf-16')
    r = os.path.join(a.out, 'resource'); os.makedirs(r, exist_ok=True)
    open(os.path.join(r, 'gameui_english.txt'), 'wb').write(patch_names(t).encode('utf-16'))
    open(os.path.join(a.out, 'README.txt'), 'w').write(
        'Switch button icons add-on. Delete this folder to restore the stock prompts.\n'
        'Icons: Switch Button Icons [Essential pack] by Gioele Casazza, CC BY 4.0.\n')
    print('wrote', a.out)

if __name__ == '__main__':
    main()
