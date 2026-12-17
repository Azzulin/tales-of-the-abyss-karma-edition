"""Makes the "Karma Edition" logo from the HD pack's, for our title screen (src/title_scene.cpp, TOA_TITLE_LOGO_PACK).

usage: python tools/karma_logo.py FONT.ttf [PACK] [OUTPUT]

PACK is the HD pack's folder (its replacements/), OUTPUT the new one (<game folder>/textures/karma, which the game uses
with any packs or none). The words "HD REMASTER" go: the medal behind them is the same after half a turn, so the other side fills the gap.
FONT: a heavy slab serif; Rokkitt (Open Font License) was used. Nothing it writes may be committed.
"""
import sys
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
NAME = "9af4a7dec519f701-55189ba74c9dac15-00006653"
CENTER = (1023, 592)               # the medal's, in the 2048 pixel picture
OLD_WORDS = (880, 896, 2010, 1046)
TEXT, RIGHT, TOP, CAPS, WEIGHT, SPACE = "KARMA EDITION", 1985, 905, 122, 680, 9


def grown(mask, pixels):
    disc = range(-pixels, pixels + 1)
    out = mask
    for x in disc:
        y = int((pixels * pixels - x * x) ** 0.5)
        for step in (-y, y):
            out = ImageChops.lighter(out, ImageChops.offset(mask, x, step))
    return out.filter(ImageFilter.GaussianBlur(1.2))


def main():
    font_file = sys.argv[1]
    pack = Path(sys.argv[2]) if len(sys.argv) > 2 else ROOT / "textures/SLUS-21386"
    out = Path(sys.argv[3]) if len(sys.argv) > 3 else ROOT / "build/clang/bin/textures/karma"
    logo = Image.open(next(pack.rglob(NAME + ".dds"))).convert("RGBA")
    red, green, blue, alpha = logo.split()
    logo = Image.merge("RGBA", (red, green, blue, alpha.point(lambda v: min(255, v * 2))))  # 0x80 is opaque on the console

    left, top, right, bottom = OLD_WORDS
    other = logo.crop((2 * CENTER[0] - right, 2 * CENTER[1] - bottom, 2 * CENTER[0] - left, 2 * CENTER[1] - top))
    logo.paste(other.rotate(180), (left, top))

    font = ImageFont.truetype(font_file, 100)
    try:
        font.set_variation_by_axes([WEIGHT])
    except OSError:
        pass
    box = font.getbbox("E")
    font = font.font_variant(size=round(100 * CAPS / (box[3] - box[1])))
    try:
        font.set_variation_by_axes([WEIGHT])
    except OSError:
        pass
    mask = Image.new("L", logo.size)
    draw = ImageDraw.Draw(mask)
    width = sum(font.getlength(c) + SPACE for c in TEXT) - SPACE
    x = RIGHT - width
    for c in TEXT:
        draw.text((x, TOP - font.getbbox("E")[1]), c, fill=255, font=font)
        x += font.getlength(c) + SPACE
    for pixels, color in ((16, (12, 14, 16)), (9, (74, 72, 70)), (4, (150, 148, 146))):
        logo.paste(Image.new("RGBA", logo.size, color + (255,)), (0, 0), grown(mask, pixels))
    # White, a little darker at the lower edge of each stroke.
    face = Image.new("RGBA", logo.size, (240, 240, 241, 255))
    edge = ImageChops.subtract(mask, ImageChops.offset(mask, 0, -8)).filter(ImageFilter.GaussianBlur(3))
    face.paste(Image.new("RGBA", logo.size, (196, 196, 200, 255)), (0, 0), edge)
    logo.paste(face, (0, 0), mask)

    red, green, blue, alpha = logo.split()
    folder = out / "SLUS-21386/replacements"
    folder.mkdir(parents=True, exist_ok=True)
    Image.merge("RGBA", (red, green, blue, alpha.point(lambda v: (v + 1) // 2))).save(folder / (NAME + ".png"))
    print("wrote", folder / (NAME + ".png"))


main()
