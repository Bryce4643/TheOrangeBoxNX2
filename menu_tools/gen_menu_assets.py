"""Generates the static art for the Orange Box style menu (tiles, labels, A badge, scaled logo)
and copies your videos / title PNGs from <src_dir> into <out_dir>/menu/.
Usage: python gen_menu_assets.py <src_dir> <out_dir>      (needs Pillow; uses the Segoe UI font on Windows)"""
import sys, shutil, os
from PIL import Image, ImageDraw, ImageFont, ImageFilter

src, out = sys.argv[1], os.path.join(sys.argv[2], "menu")
os.makedirs(out, exist_ok=True)
F = "C:/Windows/Fonts/"
def font(name, size): return ImageFont.truetype(F + name, size)
SS = 4  # supersample

def rounded(w, h, r, fill):
    im = Image.new("RGBA", (w*SS, h*SS), (0,0,0,0))
    ImageDraw.Draw(im).rounded_rectangle([0,0,w*SS-1,h*SS-1], r*SS, fill=fill)
    return im.resize((w, h), Image.LANCZOS)

TILE_W, TILE_H = 318, 367
rounded(TILE_W, TILE_H, 9, (232,142,30,190)).save(f"{out}/tile_orange.png")
rounded(TILE_W, TILE_H, 9, (200,200,200,78)).save(f"{out}/tile_gray.png")

def spaced(draw, xy, text, fnt, fill, spacing=0, anchor_center=False):
    widths = [draw.textlength(c, font=fnt) for c in text]
    total = sum(widths) + spacing*(len(text)-1)
    x, y = xy
    if anchor_center: x -= total/2
    for c, wd in zip(text, widths):
        draw.text((x, y), c, font=fnt, fill=fill)
        x += wd + spacing
    return total

def text_with_shadow(size, lines, w, h):
    """lines: list of (text, font, spacing, y_center)"""
    base = Image.new("RGBA", (w*2, h*2), (0,0,0,0))   # 2x for smoothness
    sh = Image.new("RGBA", (w*2, h*2), (0,0,0,0))
    for text, fnt, sp, yc in lines:
        for layer, col, off in ((sh,(0,0,0,200),3),(base,(255,255,255,255),0)):
            d = ImageDraw.Draw(layer)
            bb = fnt.getbbox("Hg")
            spaced(d, (w + off, yc*2 - (bb[1]+bb[3])/2 + off), text, fnt, col, sp*2, True)
    sh = sh.filter(ImageFilter.GaussianBlur(2))
    sh.alpha_composite(base)
    return sh.resize((w, h), Image.LANCZOS)

bold = lambda s: font("segoeuib.ttf", s*2)
reg  = lambda s: font("segoeui.ttf", s*2)
labels = {
  "hl2":    [("HALF-LIFE 2", bold(27), 1.5, 36)],
  "ep1":    [("HALF-LIFE 2:", bold(27), 1.5, 36), ("EPISODE ONE", bold(27), 1.5, 72)],
  "ep2":    [("HALF-LIFE 2:", bold(27), 1.5, 36), ("EPISODE TWO", bold(27), 1.5, 72)],
  "portal": [("PORTAL", bold(27), 1.5, 36), ("(Buy the Native Switch Port)", bold(20), 0.3, 74)],
  "tf2":    [("TEAM", bold(27), 1.5, 36), ("FORTRESS 2", bold(27), 1.5, 72)],
}
for k, lines in labels.items():
    text_with_shadow(0, lines, TILE_W, 110).save(f"{out}/label_{k}.png")

text_with_shadow(0, [("SELECT GAME:", bold(30), 2, 24)], 420, 48).save(f"{out}/select_game.png")

# A button badge
s = 52
b = Image.new("RGBA", (s*SS, s*SS), (0,0,0,0)); d = ImageDraw.Draw(b)
d.ellipse([3*SS,3*SS,(s-3)*SS,(s-3)*SS], fill=(20,40,20,150), outline=(110,220,90,255), width=4*SS)
fa = ImageFont.truetype(F+"segoeuib.ttf", 30*SS)
bb = d.textbbox((0,0), "A", font=fa)
d.text(((s*SS-(bb[2]-bb[0]))/2-bb[0], (s*SS-(bb[3]-bb[1]))/2-bb[1]), "A", font=fa, fill=(120,235,100,255))
b.resize((s, s), Image.LANCZOS).save(f"{out}/a_badge.png")

# logo: the user's upscaled original (transparent background), trimmed and scaled to the menu's 1920-wide layout
LOGO_W = 880
logo_path = os.path.join(src, "TheOrangeBoxLogo.png")
if not os.path.exists(logo_path):  # fall back to the copy shipped in this repo
    logo_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "TheOrangeBoxLogo.png")
lg = Image.open(logo_path).convert("RGBA")
lg = lg.crop(lg.split()[-1].getbbox())
lg = lg.resize((LOGO_W, round(lg.height * LOGO_W / lg.width)), Image.LANCZOS)
lg.save(f"{out}/logo.png")
print("logo", lg.size)

for f in os.listdir(src):
    if f.lower().endswith((".wmv", ".png")) and not f.lower().startswith(("valve_opening", "theorangeboxlogo")):
        shutil.copy2(os.path.join(src, f), os.path.join(out, f))
print(sorted(os.listdir(out)))
