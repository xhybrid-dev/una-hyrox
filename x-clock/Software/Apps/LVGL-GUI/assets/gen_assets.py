#!/usr/bin/env python3
"""Regenerate Hybrid Clock's brand fonts and the X image (the committed files under fonts/ and images/).

The brand is HybridX's (hybridx-link/Tools/Brand/README.md): Space Grotesk for headlines and lines, Anton for the one big
uppercase phrase, and the blade X. The watch needs them as LVGL fonts and an LVGL image, so:

Fonts   The brand's SpaceGrotesk-Variable.ttf ships with the Light weight as its default, so fontTools cuts the static
        Medium (500) and Bold (700) first (into .cache/, not committed). Then lv_font_conv, run through npx so Node is the
        only other prerequisite, as X Run's gen_assets.py does: 2 bits a pixel (the panel has four levels a channel) and
        uncompressed (lv_conf.h builds LVGL without the decompressor). Each face carries only the glyphs the face prints.
        Space Grotesk and Anton are under the SIL Open Font License 1.1 (the licences sit beside the fonts in the brand folder).
Image   The brand's blade X (hybridx-link/Tools/Brand/assets/x-mark.png, Jon's) as an A8 alpha-only image, tinted at draw time.

The generated files are committed, so building the app needs none of this. Run it only after changing a face, a size or a
glyph range. Needs: python3 with Pillow, fonttools, pypng and lz4 (pip install pillow fonttools pypng lz4), Node.js (npx),
and $UNA_SDK (LVGL's own LVGLImage.py is used for the image).

    python3 gen_assets.py
"""

import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GUI = os.path.abspath(os.path.join(HERE, ".."))
ROOT = os.path.abspath(os.path.join(HERE, *([".."] * 5)))
BRAND = os.path.join(ROOT, "hybridx-link", "Tools", "Brand")
CACHE = os.path.join(HERE, ".cache")
FONTS_OUT = os.path.join(HERE, "fonts")
IMAGES_OUT = os.path.join(HERE, "images")

# Pinned: a different converter release could lay the tables out differently, and the committed files
# must regenerate byte for byte (X Run's gen_assets.py does the same).
LV_FONT_CONV_VERSION = "1.5.3"

ASCII = "0x20-0x7E,0x2026"                       # printable ASCII and the ellipsis that ends cut text
TIME = "0x20,0x2D,0x30-0x3A"                     # the clock: space, hyphen (the "--:--" before the first reading), digits and the colon
UPPER = "0x20-0x2F,0x30-0x3A,0x41-0x5A"          # the headline: space, punctuation, digits, colon and capitals

# The time's size is set by the text-fit audit (docs/experiments/audit.sh): the widest time with the X between its
# digits ("00" and "03") must stay inside the disc, clear of the rim, and 56 px did not.
TIME_PX = 52
# The headline is a word beside the time, not a rival to it (Jon, 2 December: the 32 px one distracted from the time).
HEAD_PX = 24

# (face file, name, pixel size, glyph range). Sizes are tuned on the simulator's captures.
FONTS = [
    ("SpaceGrotesk-Bold",   "sg_time",      TIME_PX, TIME),
    ("SpaceGrotesk-Bold",   "sg_bold_20",   20, ASCII),
    ("SpaceGrotesk-Medium", "sg_medium_16", 16, ASCII),
    ("SpaceGrotesk-Medium", "sg_medium_14", 14, ASCII),
    ("Anton-Regular",       "anton_head",   HEAD_PX, UPPER),
]

# (name, source: the brand mark scaled to this height in px)
IMAGES = [("img_xmark_26", 26)]


def run(cmd, cwd=None):
    subprocess.run(cmd, check=True, cwd=cwd)


def weights():
    """Static Medium and Bold from the variable font, into the cache."""
    from fontTools.ttLib import TTFont
    from fontTools.varLib import instancer

    os.makedirs(CACHE, exist_ok=True)
    var = os.path.join(BRAND, "fonts", "SpaceGrotesk-Variable.ttf")
    for name, wght in (("SpaceGrotesk-Medium", 500), ("SpaceGrotesk-Bold", 700)):
        out = os.path.join(CACHE, name + ".ttf")
        font = TTFont(var)
        inst = instancer.instantiateVariableFont(font, {"wght": wght})
        inst.save(out)
        print(f"cut   {name} (wght {wght})")
    anton = os.path.join(CACHE, "Anton-Regular.ttf")
    shutil.copyfile(os.path.join(BRAND, "fonts", "Anton-Regular.ttf"), anton)


def normalise_newlines(directory):
    for name in os.listdir(directory):
        if name.endswith(".c"):
            path = os.path.join(directory, name)
            with open(path, "rb") as f:
                data = f.read()
            fixed = data.replace(b"\r\n", b"\n")
            if fixed != data:
                with open(path, "wb") as f:
                    f.write(fixed)


def main():
    sdk = os.environ.get("UNA_SDK")
    if not sdk:
        sys.exit("UNA_SDK is not set: LVGLImage.py comes from the SDK's LVGL")
    npx = shutil.which("npx") or shutil.which("npx.cmd")
    if not npx:
        sys.exit("npx not found: install Node.js to convert fonts")
    os.makedirs(FONTS_OUT, exist_ok=True)
    os.makedirs(IMAGES_OUT, exist_ok=True)

    weights()
    for face, name, size, rng in FONTS:
        print(f"font  {name}")
        # lv_font_conv records its arguments in the file header; run it from the GUI folder with relative paths so
        # that header is reproducible.
        run([npx, "--yes", f"lv_font_conv@{LV_FONT_CONV_VERSION}",
             "--font", os.path.relpath(os.path.join(CACHE, face + ".ttf"), GUI), "--size", str(size), "--bpp", "2",
             "--format", "lvgl", "--no-compress", "-r", rng,
             "-o", os.path.relpath(os.path.join(FONTS_OUT, name + ".c"), GUI)], cwd=GUI)

    sys.path.insert(0, BRAND)
    import brand   # noqa: E402  (the brand's own helpers: the X mark as an alpha image)

    script = os.path.join(sdk, "ThirdParty", "lvgl", "scripts", "LVGLImage.py")
    for name, height in IMAGES:
        x = brand.xmark(height, (255, 255, 255))
        png = os.path.join(CACHE, name + ".png")
        x.save(png)
        print(f"image {name} ({x.width} x {x.height}, A8)")
        run([sys.executable, script, "--ofmt", "C", "--cf", "A8", "--name", name, "-o", IMAGES_OUT, png])

    normalise_newlines(FONTS_OUT)
    normalise_newlines(IMAGES_OUT)
    print(f"done: {len(os.listdir(FONTS_OUT))} fonts, {len(os.listdir(IMAGES_OUT))} images")


if __name__ == "__main__":
    main()
