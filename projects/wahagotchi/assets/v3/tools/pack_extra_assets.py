#!/usr/bin/env python3
"""T-0057: упаковка атмосферного декора visual/extra_assets/*.png
в отдельные ассеты эмулятора assets/v3/assets_v3_extra_data.c/.h.

Не трогает assets_v3_data.c (42 спрайта T-0055) и manifest_v3.json.
Формат WahV3Image тот же: 4bpp indexed, 16 цветов RGB565, индекс 0 —
прозрачный. Палитра — общая v3 (как T-0050/T-0053/T-0055), квантование
alpha>=128 -> ближайший цвет палитры; уменьшение до экранного размера
голосованием по ячейке (majority/nearest, без сглаживания, как T-0055).
drop_pod.png (T-0058) пропускается.

Запуск (из корня проекта):
  python assets/v3/tools/pack_extra_assets.py
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
V3 = os.path.dirname(HERE)
PROJECT = os.path.dirname(os.path.dirname(V3))
sys.path.insert(0, HERE)

from gen_assets_v3_ref import PALETTE, quant  # noqa: E402

EXTRA_DIR = os.path.join(PROJECT, "visual", "extra_assets")
OUT_C = os.path.join(V3, "assets_v3_extra_data.c")
OUT_H = os.path.join(V3, "assets_v3_extra_data.h")

# (имя ассета, файл, целевой размер на экране 240x240)
ITEMS = [
    ("emblem_ba", "emblem_ba.png", (72, 72)),
    ("banner_left", "banner_left.png", (32, 55)),
    ("banner_right", "banner_right.png", (32, 55)),
    ("servo_arm", "servo_arm.png", (68, 128)),
    ("servo_arm_mirror", "servo_arm_mirror.png", (68, 128)),
    ("servitor_human", "servitor_human.png", (40, 47)),
    ("servitor_fly_a", "servitor_fly_a.png", (22, 53)),
    ("servitor_fly_b", "servitor_fly_b.png", (34, 28)),
    ("servitor_fly_c", "servitor_fly_c.png", (30, 33)),
]


def read_quant(path):
    from PIL import Image
    im = Image.open(path).convert("RGBA")
    w, h = im.size
    px = bytearray(w * h)
    for i, (r, g, b, a) in enumerate(im.getdata()):
        if a >= 128:
            px[i] = quant((r, g, b))
    return w, h, px


def majority_scale(src, sw, sh, dw, dh):
    """Уменьшение без сглаживания: большинство непрозрачных пикселей ячейки."""
    out = bytearray(dw * dh)
    for y in range(dh):
        y0 = y * sh // dh
        y1 = max(y0 + 1, (y + 1) * sh // dh)
        for x in range(dw):
            x0 = x * sw // dw
            x1 = max(x0 + 1, (x + 1) * sw // dw)
            counts = [0] * 16
            total = 0
            opaque = 0
            for sy in range(y0, y1):
                row = sy * sw
                for sx in range(x0, x1):
                    total += 1
                    v = src[row + sx]
                    if v:
                        opaque += 1
                        counts[v] += 1
            if total == 0 or opaque * 100 < total * 40:
                continue
            best = 0
            bestn = -1
            for i in range(1, 16):
                if counts[i] > bestn:
                    best = i
                    bestn = counts[i]
            out[y * dw + x] = best
    return out


def rgb565(c):
    r, g, b = c
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def pack4(px):
    out = bytearray()
    for i in range(0, len(px), 2):
        hi = px[i] & 0x0F
        lo = px[i + 1] & 0x0F if i + 1 < len(px) else 0
        out.append((hi << 4) | lo)
    return out


def fmt_bytes(name, data):
    lines = []
    for i in range(0, len(data), 16):
        lines.append("    " + ",".join("0x%02X" % b for b in data[i:i + 16]) + ",")
    return "static const uint8_t %s[%d] = {\n%s\n};\n" % (
        name, len(data), "\n".join(lines))


def main():
    c_parts = []
    c_parts.append("/* Сгенерировано assets/v3/tools/pack_extra_assets.py (T-0057). Руками не править. */\n")
    c_parts.append('#include "assets_v3_extra_data.h"\n\n')

    table = []
    total = 0
    for key, fname, (dw, dh) in ITEMS:
        path = os.path.join(EXTRA_DIR, fname)
        sw, sh, src = read_quant(path)
        px = majority_scale(src, sw, sh, dw, dh)
        packed = pack4(px)
        pal = ", ".join("0x%04X" % rgb565(c) for c in PALETTE[:16])
        c_parts.append("static const uint16_t pal_ex_%s[16] = {%s};\n" % (key, pal))
        c_parts.append(fmt_bytes("px_ex_%s" % key, packed))
        table.append("    /* %s: %s %dx%d -> %dx%d */ { %d, %d, 0x00, pal_ex_%s, px_ex_%s }"
                     % (key, fname, sw, sh, dw, dh, dw, dh, key, key))
        total += len(packed)
        print("%-18s %3dx%-3d -> %2dx%-2d bytes=%d" % (key, sw, sh, dw, dh, len(packed)))

    n = len(ITEMS)
    c_parts.append("const WahV3Image wah_v3_extra[%d] = {\n%s\n};\n\n" % (n, ",\n".join(table)))
    names = ", ".join('"%s"' % key for key, _, _ in ITEMS)
    c_parts.append("const char *const wah_v3_extra_names[%d] = {%s};\n" % (n, names))

    with open(OUT_C, "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(c_parts))

    h = []
    h.append("#ifndef WAH_ASSETS_V3_EXTRA_DATA_H\n#define WAH_ASSETS_V3_EXTRA_DATA_H\n\n")
    h.append("#include <stdint.h>\n\n")
    h.append('#include "assets_v3_data.h"\n\n')
    h.append("/* Сгенерировано assets/v3/tools/pack_extra_assets.py (T-0057). Руками не править.\n")
    h.append(" * Атмосферный декор (visual/extra_assets), отдельно от 42 спрайтов T-0055. */\n")
    h.append("#define WAH_V3_EXTRA_COUNT %d\n\n" % n)
    h.append("enum {\n")
    for i, (key, _, _) in enumerate(ITEMS):
        h.append("    WAH_V3_EXTRA_%s = %d%s\n" % (key.upper(), i, "," if i + 1 < n else ""))
    h.append("};\n\n")
    h.append("extern const WahV3Image wah_v3_extra[%d];\n" % n)
    h.append("extern const char *const wah_v3_extra_names[%d];\n\n" % n)
    h.append("#endif /* WAH_ASSETS_V3_EXTRA_DATA_H */\n")
    with open(OUT_H, "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(h))

    print("wrote %s (%d B), %s (%d B), pixels %d B"
          % (os.path.basename(OUT_C), os.path.getsize(OUT_C),
             os.path.basename(OUT_H), os.path.getsize(OUT_H), total))


if __name__ == "__main__":
    main()
