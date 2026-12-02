#!/usr/bin/env python3
"""Cemu's GamePad pictures, from Cemu's own logo (src/resource/cemu.icns, its largest image, cropped to the logo).
Run it again if the logo changes (needs Pillow: /usr/bin/python3 or python3.12 on macOS).

  gamepad/cemu_logo.h    the logo, 192 x 192 over black, RGB565: the GamePad app's waiting screen (waiting.h)
  gamepad/icon.png       the logo, 64 x 64, its blue filling the square: the app's icon in the Homebrew Menu
  src/input/api/WiiUGamePad/WiiUGamePadSplash.h
                         what Cemu shows on the GamePad while no game runs (854 x 480, PNG): the same logo and two
                         lines under it, laid out exactly as the app's waiting screen, in the same font (Inter
                         SemiBold 32: libwup's font_title, fonts/ in wup-homebrew's libwup)"""
import os, sys
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
LIBWUP_FONTS = os.environ.get('LIBWUP_FONTS', os.path.join(ROOT, '..', 'libwup', 'fonts'))
LOGO = 192                                    # the logo's size on the GamePad (melonDS's app uses the same)
GAP, LINE, ASCENT = 28, 39, 31                # font_title: 32 px, ascent 31, line 39 (libwup's font_aa.h)
W, H = 854, 480

icns = Image.open(os.path.join(ROOT, 'src', 'resource', 'cemu.icns'))
best = max(icns.info['sizes'], key=lambda s: s[0] * s[2])   # (the largest image in the .icns: width, height, scale)
icns.size = best[:2]
icns.load(best[2])
logo = icns.convert('RGBA')
logo = logo.crop(logo.getchannel('A').getbbox())
side = max(logo.size)                         # (square, the logo centred)
sq = Image.new('RGBA', (side, side), (0, 0, 0, 0))
sq.alpha_composite(logo, ((side - logo.width) // 2, (side - logo.height) // 2))
logo = sq


def over(bg, size):
    im = Image.new('RGBA', (size, size), bg)
    im.alpha_composite(logo.resize((size, size), Image.LANCZOS))
    return im.convert('RGB')


# the waiting screen's logo, RGB565
px = [(r >> 3) << 11 | (g >> 2) << 5 | (b >> 3) for r, g, b in over((0, 0, 0, 255), LOGO).getdata()]
out = ["/* Cemu's logo (src/resource/cemu.icns), %d x %d over black, RGB565: mkassets.py made it */" % (LOGO, LOGO),
       "#define CEMU_LOGO_SIZE %d" % LOGO, "static const unsigned short cemu_logo[] = {"]
for i in range(0, len(px), 16): out.append("    " + ", ".join("0x%04x" % v for v in px[i:i + 16]) + ",")
out.append("};")
open(os.path.join(HERE, 'cemu_logo.h'), 'w').write("\n".join(out) + "\n")

# the icon: the logo's blue to the edges, cropped inside its own rounded corners (from 71 px in of 844 they are fully
# opaque; 76 for its smoothed edge). The menu rounds an icon's corners itself (WUP_ICON_RADIUS): the logo's corners on
# white showed white there.
inset = round(side * 76 / 844)
logo.crop((inset, inset, side - inset, side - inset)).resize((64, 64), Image.LANCZOS).convert('RGB').save(os.path.join(HERE, 'icon.png'))

# Cemu's picture on the GamePad while no game runs
top = (H - (LOGO + GAP + 2 * LINE)) // 2
splash = Image.new('RGB', (W, H), (0, 0, 0))
splash.paste(over((0, 0, 0, 255), LOGO), ((W - LOGO) // 2, top))
font = ImageFont.truetype(os.path.join(LIBWUP_FONTS, 'Inter-SemiBold.ttf'), 32)
d = ImageDraw.Draw(splash)
for i, text in enumerate(("File > Load...", "to get started")):
    d.text((W // 2, top + LOGO + GAP + ASCENT + i * LINE), text, font=font, fill=(255, 255, 255), anchor='ms')
import io
buf = io.BytesIO(); splash.save(buf, 'PNG', optimize=True); data = buf.getvalue()
out = ["// Cemu on the Wii U GamePad while no game runs: 854 x 480 PNG (gamepad/mkassets.py made it)",
       "#pragma once", "", "static const unsigned char g_wiiUGamePadSplashPng[] = {"]
for i in range(0, len(data), 24): out.append("\t" + ", ".join("0x%02x" % v for v in data[i:i + 24]) + ",")
out.append("};")
dst = os.path.join(ROOT, 'src', 'input', 'api', 'WiiUGamePad', 'WiiUGamePadSplash.h')
os.makedirs(os.path.dirname(dst), exist_ok=True)
open(dst, 'w').write("\n".join(out) + "\n")
if '--preview' in sys.argv: splash.save(sys.argv[sys.argv.index('--preview') + 1])
print("cemu_logo.h, icon.png, WiiUGamePadSplash.h (%d bytes of PNG)" % len(data))
