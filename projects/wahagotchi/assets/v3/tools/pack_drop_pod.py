#!/usr/bin/env python3
"""T-0058: упаковка ассета дроп-пода visual/extra_assets/drop_pod.png
в отдельный ассет эмулятора assets/v3/assets_v3_drop_pod_data.c/.h.

Не трогает assets_v3_data.c (42 спрайта T-0055) и
assets_v3_extra_data.c/.h (декор T-0057) и manifest_v3.json.
Формат WahV3Image тот же: 4bpp indexed, 16 цветов RGB565, индекс 0 —
прозрачный. Палитра своя (median-cut, 15 цветов по непрозрачным пикселям):
дроп-под красно-серый, общей 16-цветной палитры v3 ему не хватает.
Уменьшение до экранного размера 140x193 — majority/nearest без сглаживания
(как pack_extra_assets.py), CXL на правом борту остаётся читаемым.

Запуск (из корня проекта):
  python assets/v3/tools/pack_drop_pod.py
Результат: assets/v3/assets_v3_drop_pod_data.c/.h,
           assets/v3/preview_drop_pod.png (420x579, x3 nearest).
"""
import os
import warnings

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
V3 = os.path.dirname(HERE)
PROJECT = os.path.dirname(os.path.dirname(V3))

SRC = os.path.join(PROJECT, "visual", "extra_assets", "drop_pod.png")
OUT_C = os.path.join(V3, "assets_v3_drop_pod_data.c")
OUT_H = os.path.join(V3, "assets_v3_drop_pod_data.h")
OUT_PREVIEW = os.path.join(V3, "preview_drop_pod.png")

DW, DH = 140, 193  # экранный размер на 240x240: 50 + 140 + 50 = 240, 23 сверху / 24 снизу


def read_quant(path):
    """RGBA -> (w, h, индексы 1..15, палитра 15 (r,g,b)); 0 — прозрачный."""
    im = Image.open(path).convert("RGBA")
    sw, sh = im.size
    with warnings.catch_warnings():
        warnings.simplefilter("ignore")
        px = list(im.getdata())
    opaque_rgb = [(r, g, b) for (r, g, b, a) in px if a >= 128]
    strip = Image.new("RGB", (len(opaque_rgb), 1))
    strip.putdata(opaque_rgb)
    q = strip.quantize(colors=15, method=Image.MEDIANCUT, dither=Image.NONE)
    flat = q.getpalette()[:45]
    pal = [(flat[i * 3], flat[i * 3 + 1], flat[i * 3 + 2]) for i in range(15)]
    with warnings.catch_warnings():
        warnings.simplefilter("ignore")
        qidx = list(q.getdata())
    out = bytearray(sw * sh)
    k = 0
    for i, (r, g, b, a) in enumerate(px):
        if a >= 128:
            out[i] = min(15, qidx[k] + 1)
            k += 1
    return sw, sh, out, pal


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
    sw, sh, src, pal = read_quant(SRC)
    px = majority_scale(src, sw, sh, DW, DH)
    packed = pack4(px)
    pal565 = [0x0000] + [rgb565(c) for c in pal]

    c = []
    c.append("/* Сгенерировано assets/v3/tools/pack_drop_pod.py (T-0058). Руками не править. */\n")
    c.append('#include "assets_v3_drop_pod_data.h"\n\n')
    c.append("/* %s %dx%d -> %dx%d, 4bpp, 16 цветов (0 — прозрачный), своя палитра. */\n"
             % (os.path.basename(SRC), sw, sh, DW, DH))
    c.append("static const uint16_t pal_drop_pod[16] = {%s};\n"
             % ", ".join("0x%04X" % v for v in pal565))
    c.append(fmt_bytes("px_drop_pod", packed))
    c.append("\nconst WahV3Image wah_v3_drop_pod = { %d, %d, 0x00, pal_drop_pod, px_drop_pod };\n"
             % (DW, DH))
    with open(OUT_C, "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(c))

    h = []
    h.append("#ifndef WAH_ASSETS_V3_DROP_POD_DATA_H\n#define WAH_ASSETS_V3_DROP_POD_DATA_H\n\n")
    h.append("#include <stdint.h>\n\n")
    h.append('#include "assets_v3_data.h"\n\n')
    h.append("/* Сгенерировано assets/v3/tools/pack_drop_pod.py (T-0058). Руками не править.\n")
    h.append(" * Дроп-под (visual/extra_assets/drop_pod.png) для заставки «ВЫСАДКА»;\n")
    h.append(" * отдельно от 42 спрайтов T-0055 и декора T-0057. */\n")
    h.append("#define WAH_V3_DROP_POD_W %d\n" % DW)
    h.append("#define WAH_V3_DROP_POD_H %d\n\n" % DH)
    h.append("extern const WahV3Image wah_v3_drop_pod;\n\n")
    h.append("#endif /* WAH_ASSETS_V3_DROP_POD_DATA_H */\n")
    with open(OUT_H, "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(h))

    # Превью 1:1 палитры в PNG (x3 nearest) — для глаза, в эмуляторе не участвует.
    img = Image.new("RGB", (DW, DH), (0, 0, 0))
    dst = img.load()
    full = [(0, 0, 0)] + pal
    for y in range(DH):
        for x in range(DW):
            v = px[y * DW + x]
            if v:
                dst[x, y] = full[v]
    img.resize((DW * 3, DH * 3), Image.NEAREST).save(OUT_PREVIEW)

    print("%s %dx%d -> %dx%d, 15 цветов, пикселей %d (4bpp %d Б)"
          % (os.path.basename(SRC), sw, sh, DW, DH, DW * DH, len(packed)))
    print("wrote %s (%d B), %s (%d B), %s (%d B)"
          % (os.path.basename(OUT_C), os.path.getsize(OUT_C),
             os.path.basename(OUT_H), os.path.getsize(OUT_H),
             os.path.basename(OUT_PREVIEW), os.path.getsize(OUT_PREVIEW)))


if __name__ == "__main__":
    main()
