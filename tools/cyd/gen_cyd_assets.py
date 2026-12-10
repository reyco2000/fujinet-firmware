#!/usr/bin/env python3
"""Generate lib/display/cyd_assets.h: 4-bit anti-aliased fonts and icons for
the CYD status UI. Needs Pillow and the DejaVu fonts (fonts-dejavu-core).

    python3 tools/cyd/gen_cyd_assets.py > lib/display/cyd_assets.h
"""

import math
from PIL import Image, ImageDraw, ImageFont

FONT_DIR = "/usr/share/fonts/truetype/dejavu/"
FONTS = [
    # name, file, pixel size
    ("small", "DejaVuSans.ttf", 11),
    ("body", "DejaVuSans.ttf", 14),
    ("bold", "DejaVuSans-Bold.ttf", 14),
    ("title", "DejaVuSans-Bold.ttf", 18),
]
FIRST, LAST = 0x20, 0x7E
SS = 4  # icon supersampling


def pack4(img):
    """Pack an 'L' image into 4-bit alpha, two pixels per byte, high nibble first."""
    px = [(v * 15 + 127) // 255 for v in img.tobytes()]
    if len(px) % 2:
        px.append(0)
    return bytes((px[i] << 4) | px[i + 1] for i in range(0, len(px), 2))


def hexlines(data, indent="    "):
    out = []
    for i in range(0, len(data), 16):
        out.append(indent + ", ".join(f"0x{b:02x}" for b in data[i:i + 16]) + ",")
    return "\n".join(out)


def gen_font(name, file, size):
    font = ImageFont.truetype(FONT_DIR + file, size)
    ascent, descent = font.getmetrics()
    bitmap = bytearray()
    glyphs = []
    for code in range(FIRST, LAST + 1):
        ch = chr(code)
        adv = round(font.getlength(ch))
        box = font.getbbox(ch)  # relative to the top of the ascent
        w, h = box[2] - box[0], box[3] - box[1]
        off = len(bitmap)
        if w > 0 and h > 0:
            img = Image.new("L", (w, h), 0)
            ImageDraw.Draw(img).text((-box[0], -box[1]), ch, font=font, fill=255)
            bitmap += pack4(img)
        else:
            w = h = 0
        glyphs.append((off, w, h, box[0], box[1], adv))

    out = [f"static const uint8_t cyd_font_{name}_bits[] = {{", hexlines(bitmap), "};"]
    out.append(f"static const cyd_glyph cyd_font_{name}_glyphs[] = {{")
    for code, g in zip(range(FIRST, LAST + 1), glyphs):
        out.append(f"    {{{g[0]}, {g[1]}, {g[2]}, {g[3]}, {g[4]}, {g[5]}}}, // {chr(code)!r}")
    out.append("};")
    out.append(f"static const cyd_font cyd_font_{name} = {{cyd_font_{name}_glyphs, "
               f"cyd_font_{name}_bits, {ascent + descent}}};")
    return "\n".join(out)


# ---- Icons: drawn on an s*SS canvas, 255 = ink ----

def floppy(d, s):
    u = s / 20
    d.polygon([(2 * u, 2 * u), (15 * u, 2 * u), (18 * u, 5 * u), (18 * u, 18 * u),
               (2 * u, 18 * u)], fill=255)                            # clipped corner
    d.rounded_rectangle([6 * u, 2 * u, 13.5 * u, 7.5 * u], radius=0.8 * u, fill=0)  # shutter
    d.rectangle([10.5 * u, 3.2 * u, 12.2 * u, 6.3 * u], fill=255)     # shutter window
    d.rounded_rectangle([5 * u, 10.5 * u, 15 * u, 16.3 * u], radius=1 * u, fill=0)  # label


def folder(d, s):
    u = s / 20
    d.rounded_rectangle([2 * u, 4 * u, 9 * u, 8 * u], radius=1.2 * u, fill=255)
    d.rounded_rectangle([2 * u, 6 * u, 18 * u, 17 * u], radius=1.8 * u, fill=255)


def folder_up(d, s):
    folder(d, s)
    u = s / 20
    d.polygon([(10 * u, 8.5 * u), (13.5 * u, 12 * u), (6.5 * u, 12 * u)], fill=0)
    d.rectangle([9 * u, 11 * u, 11 * u, 15 * u], fill=0)


def chevron(d, s, direction):
    u = s / 20
    w = 2.4 * u
    pts = [(7.5 * u, 4 * u), (13 * u, 10 * u), (7.5 * u, 16 * u)]
    if direction == "left":
        pts = [(s - x, y) for x, y in pts]
    d.line(pts, fill=255, width=round(w), joint="curve")
    for x, y in (pts[0], pts[2]):
        d.ellipse([x - w / 2, y - w / 2, x + w / 2, y + w / 2], fill=255)


def eject(d, s):
    u = s / 20
    d.polygon([(10 * u, 3 * u), (17 * u, 11 * u), (3 * u, 11 * u)], fill=255)
    d.rounded_rectangle([3 * u, 13.5 * u, 17 * u, 16.5 * u], radius=0.8 * u, fill=255)


def wifi_part(level):
    def draw(d, s):
        u = s / 20
        cx, cy = 10 * u, 16.5 * u
        if level == 0:
            r = 1.8 * u
            d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=255)
            return
        r = (2.2 + level * 4.2) * u
        d.arc([cx - r, cy - r, cx + r, cy + r], 225, 315, fill=255, width=round(2.4 * u))
    return draw


def computer(d, s):
    u = s / 20
    d.rounded_rectangle([2 * u, 3 * u, 18 * u, 14 * u], radius=1.5 * u, fill=255)
    d.rectangle([4 * u, 5 * u, 16 * u, 12 * u], fill=0)
    d.rectangle([8.5 * u, 14 * u, 11.5 * u, 16 * u], fill=255)
    d.rounded_rectangle([5.5 * u, 16 * u, 14.5 * u, 17.8 * u], radius=0.8 * u, fill=255)


def lock(d, s):
    u = s / 20
    d.arc([6 * u, 2.5 * u, 14 * u, 12 * u], 180, 360, fill=255, width=round(2.2 * u))
    d.rectangle([6 * u, 7 * u, 8.2 * u, 9.5 * u], fill=255)
    d.rectangle([11.8 * u, 7 * u, 14 * u, 9.5 * u], fill=255)
    d.rounded_rectangle([4 * u, 9 * u, 16 * u, 18 * u], radius=1.8 * u, fill=255)
    d.ellipse([8.8 * u, 12 * u, 11.2 * u, 14.4 * u], fill=0)
    d.rectangle([9.5 * u, 13.5 * u, 10.5 * u, 15.8 * u], fill=0)


def pencil(d, s):
    u = s / 20
    c, sn = math.cos(math.radians(45)), math.sin(math.radians(45))

    def rot(x, y):  # pencil drawn horizontally, then rotated about the centre
        return ((10 + x * c + y * sn) * u, (10 - x * sn + y * c) * u)
    body = [rot(-5, -2.2), rot(6, -2.2), rot(6, 2.2), rot(-5, 2.2)]
    tip = [rot(-5, -2.2), rot(-9, 0), rot(-5, 2.2)]
    cap = [rot(7, -2.2), rot(9, -2.2), rot(9, 2.2), rot(7, 2.2)]
    d.polygon(body, fill=255)
    d.polygon(tip, fill=255)
    d.polygon(cap, fill=255)


def check_circle(d, s):
    u = s / 20
    d.ellipse([1 * u, 1 * u, 19 * u, 19 * u], fill=255)
    d.line([(5.8 * u, 10.2 * u), (8.8 * u, 13.2 * u), (14.4 * u, 7.2 * u)], fill=0,
           width=round(2.2 * u), joint="curve")


def alert_circle(d, s):
    u = s / 20
    d.ellipse([1 * u, 1 * u, 19 * u, 19 * u], fill=255)
    d.rounded_rectangle([9 * u, 5 * u, 11 * u, 11.8 * u], radius=1 * u, fill=0)
    d.ellipse([8.9 * u, 13.2 * u, 11.1 * u, 15.4 * u], fill=0)


def sdcard(d, s):
    u = s / 20
    d.polygon([(7 * u, 2 * u), (16 * u, 2 * u), (16 * u, 18 * u), (4 * u, 18 * u),
               (4 * u, 5 * u)], fill=255)
    for i in range(3):
        x = (7.5 + i * 2.6) * u
        d.rectangle([x, 4 * u, x + 1.3 * u, 7 * u], fill=0)


ICONS = [
    ("floppy", 20, floppy),
    ("floppy_lg", 32, floppy),
    ("folder", 20, folder),
    ("folder_up", 20, folder_up),
    ("chevron_right", 16, lambda d, s: chevron(d, s, "right")),
    ("chevron_left", 20, lambda d, s: chevron(d, s, "left")),
    ("chevron_right_btn", 20, lambda d, s: chevron(d, s, "right")),
    ("eject", 20, eject),
    ("wifi0", 20, wifi_part(0)),
    ("wifi1", 20, wifi_part(1)),
    ("wifi2", 20, wifi_part(2)),
    ("wifi3", 20, wifi_part(3)),
    ("computer", 20, computer),
    ("lock", 18, lock),
    ("pencil", 18, pencil),
    ("check_lg", 32, check_circle),
    ("alert_lg", 32, alert_circle),
    ("sdcard", 14, sdcard),
]


def gen_icon(name, size, draw):
    big = Image.new("L", (size * SS, size * SS), 0)
    draw(ImageDraw.Draw(big), size * SS)
    img = big.resize((size, size), Image.BOX)
    return (f"static const uint8_t cyd_icon_{name}_bits[] = {{\n{hexlines(pack4(img))}\n}};\n"
            f"static const cyd_icon cyd_icon_{name} = {{{size}, {size}, cyd_icon_{name}_bits}};")


def main():
    print("// Generated by tools/cyd/gen_cyd_assets.py -- do not edit.")
    print("// Fonts rendered from DejaVu Sans (Bitstream Vera licence).")
    print("#ifndef CYD_ASSETS_H\n#define CYD_ASSETS_H\n")
    print('#include "cyd_gfx.h"\n')
    for f in FONTS:
        print(gen_font(*f))
        print()
    for icon in ICONS:
        print(gen_icon(*icon))
        print()
    print("#endif // CYD_ASSETS_H")


if __name__ == "__main__":
    main()
