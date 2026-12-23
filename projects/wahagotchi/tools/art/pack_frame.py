"""T-0110: упаковка рамки-когитатора (assets/ui/frame_gothic_a_240.png) в C.

PNG RGBA 240x240, альфа бинарная (0/255): бордюр непрозрачный, окно 31..209
прозрачное. Квантуем цвета бордюра до 15 цветов (RGB565), 16-й индекс —
прозрачный. Пиксели (4bpp, 240*240 = 57600 нибблов) жмём RLE: пары
(count 1..255, nibble index). Так ассет весит килобайты, а не 28 КБ.

Выход: assets/v3/assets_v3_frame_data.h/.c (руками не править).
Запуск из корня проекта: python3 tools/art/pack_frame.py
"""
import os
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "assets", "ui", "frame_gothic_a_240.png")
OUT_H = os.path.join(ROOT, "assets", "v3", "assets_v3_frame_data.h")
OUT_C = os.path.join(ROOT, "assets", "v3", "assets_v3_frame_data.c")

NAME = "wah_frame_gothic_a"
COLORS = 15
TRANSPARENT = 15


def rgb565(c):
    r, g, b = c
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def c_array_u8(name, data):
    lines = ["const uint8_t %s[%d] = {" % (name, len(data))]
    for i in range(0, len(data), 24):
        chunk = data[i:i + 24]
        lines.append("    " + ",".join("0x%02X" % b for b in chunk) + ",")
    lines.append("};")
    return "\n".join(lines)


def main():
    im = Image.open(SRC).convert("RGBA")
    w, h = im.size
    assert (w, h) == (240, 240), (w, h)
    src = im.load()

    # квантуем только непрозрачные пиксели: 15 цветов + прозрачный индекс 15
    opaque_mask = Image.new("L", (w, h), 0)
    rgb = Image.new("RGB", (w, h), (0, 0, 0))
    om = opaque_mask.load()
    rp = rgb.load()
    semi = 0
    for y in range(h):
        for x in range(w):
            r, g, b, a = src[x, y]
            if a == 0:
                continue
            if a != 255:
                semi += 1
            om[x, y] = 255
            rp[x, y] = (r, g, b)
    assert semi == 0, "ожидалась бинарная альфа, полупрозрачных %d" % semi
    q = rgb.quantize(colors=COLORS, method=Image.MAXCOVERAGE, dither=Image.NONE)
    pal = q.getpalette()[:COLORS * 3]
    idxs = q.load()
    # индексы вне COLORS (если палитра короче) — на 0
    nib = bytearray(w * h)
    used = set()
    for y in range(h):
        for x in range(w):
            if om[x, y]:
                v = idxs[x, y]
                if v >= COLORS:
                    v = 0
                nib[y * w + x] = v
                used.add(v)
            else:
                nib[y * w + x] = TRANSPARENT

    pal_rgb = [(pal[i * 3], pal[i * 3 + 1], pal[i * 3 + 2]) for i in range(COLORS)]
    pal565 = [rgb565(c) for c in pal_rgb] + [0]

    # RLE: пары (count, idx), count 1..255
    rle = bytearray()
    i = 0
    n = w * h
    while i < n:
        v = nib[i]
        run = 1
        while i + run < n and nib[i + run] == v and run < 255:
            run += 1
        rle.append(run)
        rle.append(v)
        i += run

    opaque_px = sum(1 for v in nib if v != TRANSPARENT)
    print("colors used: %d/%d, opaque px %d, rle bytes %d (nonzero %d)" % (
        len(used), COLORS, opaque_px, len(rle),
        sum(1 for k in range(0, len(rle), 2) if rle[k + 1] != TRANSPARENT)))

    guard = "WAH_ASSETS_V3_FRAME_DATA_H"
    htxt = """#ifndef %(g)s
#define %(g)s

#include <stdint.h>

/* T-0110: рамка-когитатор (вариант A) для экрана миссии, 240x240 RGBA.
 * Сгенерировано tools/art/pack_frame.py из assets/ui/frame_gothic_a_240.png —
 * руками не править.
 *
 * Альфа в исходнике бинарная (0/255): окно 31..209 прозрачное, бордюр непрозрачный.
 * Палитра — %(colors)d цветов RGB565 (медианное квантование), индекс %(trans)d —
 * прозрачный. Пиксели 4bpp (240*240), сжаты RLE: пары (count 1..255, индекс),
 * развёртка построчно слева-направо. Вес в C: %(rle)d байт RLE + 32 байта палитры. */
#define WAH_FRAME_GOTHIC_A_W 240
#define WAH_FRAME_GOTHIC_A_H 240
#define WAH_FRAME_GOTHIC_A_TRANSPARENT %(trans)d
#define WAH_FRAME_GOTHIC_A_RLE_LEN %(rle)d

typedef struct {
    uint16_t w;
    uint16_t h;
    uint8_t transparent;
    uint16_t rle_len;
    const uint16_t *palette; /* 16 цветов RGB565 */
    const uint8_t *rle;      /* пары (count, индекс 4bpp) */
} WahFrameImage;

extern const WahFrameImage %(name)s;
extern const uint16_t %(name)s_palette[16];
extern const uint8_t %(name)s_rle[%(rle)d];

#endif /* %(g)s */
""" % {"g": guard, "colors": COLORS, "trans": TRANSPARENT, "rle": len(rle), "name": NAME}

    ctxt = """/* Сгенерировано tools/art/pack_frame.py из assets/ui/frame_gothic_a_240.png — руками не править. */
#include "assets_v3_frame_data.h"

%(paldef)s

%(rle)s

const WahFrameImage %(name)s = {
    WAH_FRAME_GOTHIC_A_W,
    WAH_FRAME_GOTHIC_A_H,
    WAH_FRAME_GOTHIC_A_TRANSPARENT,
    WAH_FRAME_GOTHIC_A_RLE_LEN,
    %(name)s_palette,
    %(name)s_rle
};
""" % {
        "name": NAME,
        "paldef": "const uint16_t %s_palette[16] = { %s };" % (
            NAME, ", ".join("0x%04X" % c for c in pal565)),
        "rle": c_array_u8(NAME + "_rle", bytes(rle)),
    }
    open(OUT_H, "w", encoding="utf-8", newline="\n").write(htxt)
    open(OUT_C, "w", encoding="utf-8", newline="\n").write(ctxt)
    print("ok:", OUT_H, OUT_C)


if __name__ == "__main__":
    main()
