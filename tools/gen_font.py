#!/usr/bin/env python3
# Generate an embedded 8x16 bitmap font (ASCII 32..126) as a C header.
# Rendered from DejaVu Sans Mono at build-prep time; the resulting header is
# part of the NOVA OS source tree and is compiled into the kernel.
from PIL import Image, ImageDraw, ImageFont

FONT_PATH = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf"
W, H = 8, 16
font = ImageFont.truetype(FONT_PATH, 13)

rows_all = []
for code in range(32, 127):
    ch = chr(code)
    img = Image.new("L", (W, H), 0)
    d = ImageDraw.Draw(img)
    # DejaVu Sans Mono advance at 13px is ~7.8px; draw at x=0, y=1
    d.text((0, 1), ch, fill=255, font=font)
    px = img.load()
    glyph = []
    for y in range(H):
        bits = 0
        for x in range(W):
            if px[x, y] > 100:
                bits |= (0x80 >> x)
        glyph.append(bits)
    rows_all.append(glyph)

with open("src/font.h", "w") as f:
    f.write("/* NOVA OS embedded bitmap font: 8x16, ASCII 32..126. */\n")
    f.write("#ifndef NOVA_FONT_H\n#define NOVA_FONT_H\n")
    f.write("static const unsigned char font8x16[95][16] = {\n")
    for i, glyph in enumerate(rows_all):
        f.write("  { " + ", ".join(f"0x{b:02x}" for b in glyph) + f" }}, /* {32+i} '{chr(32+i)}' */\n")
    f.write("};\n#endif\n")
print("wrote src/font.h")
