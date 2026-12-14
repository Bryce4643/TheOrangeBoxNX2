#!/usr/bin/env python3
"""Switch button icons inside the in-game hint text ("USE WASD TO DRIVE" etc.).

The hint strings are plain text with %+use% style key names, and on PC they
show keyboard keys.  This script
  1. adds Switch button icons to the game's fallback font (files/dejavusans*.ttf)
     as private-use characters U+E000..U+E015, traced from the icon pack's SVGs;
  2. writes copies of the English hint files with each key name replaced by the
     matching icon for the port's default controller layout.

  python tools/make_switch_hints.py --game sdcard/switch/hl2_nx \
     --icons "Switch Button Icons [Essential pack] 0.9/Solid Duo/Dark theme" \
     --out   sdcard/switch/hl2_nx/hl2/custom/switch_buttons

Needs: pip install fonttools pillow skia-python opencv-python-headless numpy
The original fonts are kept next to the patched ones as *.orig.
Hints show the DEFAULT layout; if you rebind buttons the text will not follow.
Icons: "Switch Button Icons [Essential pack]" by Gioele Casazza, CC BY 4.0.
"""
import argparse, os, re, shutil, struct, sys
import numpy as np, cv2, skia
from fontTools.ttLib import TTFont
from fontTools.pens.ttGlyphPen import TTGlyphPen

# name: (codepoint, [svg layers])
STICK = 'LeftStick_Default_CORE'
GLYPHS = {
 'A': (0xE000, ['A_Button']), 'B': (0xE001, ['B_Button']),
 'X': (0xE002, ['X_Button']), 'Y': (0xE003, ['Y_Button']),
 'DUP': (0xE004, ['PlusControlPad_Up']), 'DDOWN': (0xE005, ['PlusControlPad_Down']),
 'DLEFT': (0xE006, ['PlusControlPad_Left']), 'DRIGHT': (0xE007, ['PlusControlPad_Right']),
 'L': (0xE008, ['L_Button']), 'R': (0xE009, ['R_Button']),
 'ZL': (0xE00A, ['ZL_Button']), 'ZR': (0xE00B, ['ZR_Button']),
 'MINUS': (0xE00C, ['Minus_Button']), 'PLUS': (0xE00D, ['Plus_Button']),
 'LSTICK': (0xE00E, ['LeftStick_Default_CORE']), 'RSTICK': (0xE00F, ['RightStick_Default_CORE']),
 'LCLICK': (0xE010, ['LeftStick_Button_CORE']), 'RCLICK': (0xE011, ['RightStick_Button_CORE']),
 'LUP': (0xE012, ['LeftStick_Default_CORE', 'Stick_Up_EXTENSION']),
 'LDOWN': (0xE013, ['LeftStick_Default_CORE', 'Stick_Down_EXTENSION']),
 'LLEFT': (0xE014, ['LeftStick_Default_CORE', 'Stick_Left_EXTENSION']),
 'LRIGHT': (0xE015, ['LeftStick_Default_CORE', 'Stick_Right_EXTENSION']),
}
# Default layout of this port (see hl2_nx/source/controller_defaults.c).
TOKENS = {
 '+forward': 'LUP', '+back': 'LDOWN', '+moveleft': 'LLEFT', '+moveright': 'LRIGHT',
 '+jump': 'B', '+reload': 'A', '+use': 'Y', '+speed': 'L', 'phys_swap': 'R',
 '+attack': 'ZR', '+attack2': 'ZL', '+duck': 'LCLICK', '+zoom': 'RCLICK',
 'slot1': 'DUP', 'slot2': 'DRIGHT', 'slot3': 'DDOWN', 'slot4': 'DLEFT',
 'xmove': 'LSTICK', 'xlook': 'RSTICK',
}
FONTS = ['dejavusans.ttf', 'dejavusans-bold.ttf', 'dejavusans-oblique.ttf', 'dejavusans-boldoblique.ttf']
R = 512  # raster size used for tracing

def render_mask(icons, layers):
    """Returns (mask, units): the picture is `units` SVG units wide (32 normally, 64 for stick directions)."""
    big = any(n.endswith('_EXTENSION') for n in layers)
    units = 64 if big else 32
    mask = np.zeros((R, R), np.uint8)
    for n in layers:
        dom = skia.SVGDOM.MakeFromStream(skia.Stream.MakeFromFile(os.path.join(icons, n + '.svg')))
        size = 64 if n.endswith('_EXTENSION') else 32
        dom.setContainerSize(skia.Size(size, size))
        s = skia.Surface(R, R); c = s.getCanvas(); c.clear(skia.ColorTRANSPARENT)
        c.scale(R / float(units), R / float(units))
        if big and size == 32: c.translate(16, 16)       # core sits in the middle of the 64 unit canvas
        dom.render(c)
        a = s.makeImageSnapshot().toarray()          # RGBA
        lum = a[..., :3].astype(int).sum(2) // 3
        m = ((a[..., 3] > 128) & (lum > 128)).astype(np.uint8) * 255   # light parts only; dark letters become holes
        if n.endswith('_EXTENSION'):                     # the direction marks are tiny: make them readable
            m = cv2.dilate(m, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (11, 11)))
        mask |= m
    return mask, units

def add_glyphs(path_in, path_out, masks):
    f = TTFont(path_in)
    upm = f['head'].unitsPerEm
    order = list(f.getGlyphOrder()); glyf = f['glyf']; hmtx = f['hmtx']
    for name, (cp, _) in GLYPHS.items():
        gname = 'switch_' + name.lower()
        mask, units = masks[name]
        scale = 1.1 / 32 * (1.0 if units == 32 else 0.95) * units * upm / R   # 32 icon units = 1.1 em
        cy = 0.43 * upm
        ys, xs = np.nonzero(mask)
        x0, x1 = xs.min() - 8, xs.max() + 9
        cnts, hier = cv2.findContours(mask, cv2.RETR_CCOMP, cv2.CHAIN_APPROX_NONE)
        pen = TTGlyphPen(None)
        for i, cn in enumerate(cnts):
            cn = cv2.approxPolyDP(cn, 0.9, True)[:, 0, :]
            if len(cn) < 3: continue
            pts = [(int(round((x - x0) * scale)), int(round(cy + (R / 2.0 - y) * scale))) for x, y in cn]
            area = sum(pts[k][0]*pts[(k+1) % len(pts)][1] - pts[(k+1) % len(pts)][0]*pts[k][1] for k in range(len(pts)))
            is_hole = hier[0][i][3] != -1
            if (area > 0) != is_hole: pts.reverse()  # outer: clockwise (negative area), holes: counter-clockwise
            pen.moveTo(pts[0])
            for p in pts[1:]: pen.lineTo(p)
            pen.closePath()
        g = pen.glyph()
        order.append(gname)
        f.setGlyphOrder(order); glyf.glyphOrder = order
        glyf.glyphs[gname] = g
        adv = int(round((x1 - x0) * scale))
        hmtx.metrics[gname] = (adv, 0)
        for t in f['cmap'].tables:
            if t.isUnicode() and (cp < 0x10000 or t.format in (12, 13)):
                t.cmap[cp] = gname
    f.setGlyphOrder(order)
    f['maxp'].numGlyphs = len(order)
    f['post'].formatType = 3.0
    for t in ('hdmx', 'LTSH', 'VDMX', 'DSIG', 'gasp'):
        if t in f: del f[t]
    f.save(path_out)

def patch_text(txt):
    out = []
    pat = re.compile(r'%([+A-Za-z0-9_]+)%(?=([A-Za-z]?))')
    def rep(m):
        g = TOKENS.get(m.group(1).lower())
        return (chr(GLYPHS[g][0]) + (' ' if m.group(2) else '')) if g else m.group(0)
    for line in txt.split('\r\n'):
        if '[$X360]' in line or '[$DECK]' in line:
            out.append(line)
        else:
            out.append(pat.sub(rep, line))
    return '\r\n'.join(out)

def vpk_read(dirfile, want):
    d = open(dirfile, 'rb').read(); _, ver, tsize = struct.unpack('<III', d[:12]); hs = 12 if ver == 1 else 28; p = hs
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
                if (path + '/' + name + '.' + ext).strip(' /') == want:
                    if ai == 0x7fff: return pd + d[hs+tsize+eo: hs+tsize+eo+el]
                    with open(dirfile.replace('_dir.vpk', '_%03d.vpk' % ai), 'rb') as fh:
                        fh.seek(eo); return pd + fh.read(el)
    raise SystemExit('missing ' + want)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--game', required=True); ap.add_argument('--icons', required=True); ap.add_argument('--out', required=True)
    a = ap.parse_args()
    masks = {n: render_mask(a.icons, l) for n, (_, l) in GLYPHS.items()}
    fdir = os.path.join(a.game, 'files')
    for fn in FONTS:
        p = os.path.join(fdir, fn); orig = p + '.orig'
        if not os.path.exists(orig): shutil.copy(p, orig)
        add_glyphs(orig, p, masks)
        print('patched', p)
    res = os.path.join(a.out, 'resource'); os.makedirs(res, exist_ok=True)
    srcs = {'valve_english.txt': os.path.join(a.game, 'hl2', 'resource', 'valve_english.txt'),
            'episodic_english.txt': os.path.join(a.game, 'episodic', 'resource', 'episodic_english.txt')}
    for name, src in srcs.items():
        t = open(src, 'rb').read().decode('utf-16')
        open(os.path.join(res, name), 'wb').write(patch_text(t).encode('utf-16'))
    ep2 = vpk_read(os.path.join(a.game, 'ep2', 'ep2_pak_dir.vpk'), 'resource/ep2_english.txt')
    t = ep2.decode('utf-16') if ep2[:2] in (b'\xff\xfe', b'\xfe\xff') else ep2.decode('utf-8')
    if '%' in t and re.search(r'%[+\w]+%', t):
        open(os.path.join(res, 'ep2_english.txt'), 'wb').write(patch_text(t).encode('utf-16'))
    print('wrote text to', res)

if __name__ == '__main__':
    main()
