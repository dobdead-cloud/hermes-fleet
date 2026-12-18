#!/usr/bin/env python3
"""T-0059: упаковка свечей-алтаря visual/extra_assets/candles_cluster.png
(204x256) и candle_single.png (175x420) в отдельные ассеты эмулятора
assets/v3/assets_v3_candles_data.c/.h.

Не трогает assets_v3_data.c (42 спрайта T-0055), assets_v3_extra_data.c/.h
(декор T-0057) и assets_v3_drop_pod_data.c/.h (T-0058).
Формат WahV3Image тот же: 4bpp indexed, 16 цветов RGB565, индекс 0 —
прозрачный. Палитра своя на каждый ассет (median-cut, 15 цветов по
непрозрачным пикселям: общая 16-цветная палитра v3 искажает кремовый воск).
Уменьшение до экранного размера majority/nearest без сглаживания:
  candles_cluster.png 204x256 -> 38x48 (справа внизу рамки 3/7 РИТУАЛ)
  candle_single.png   175x420 -> 24x58 (слева внизу рамки 3/7 РИТУАЛ)

Запуск (из корня проекта):
  python assets/v3/tools/pack_candles.py
Результат: assets/v3/assets_v3_candles_data.c/.h,
           assets/v3/preview_candles.png (оба ассета x3 nearest).
"""
import os
import warnings

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
V3 = os.path.dirname(HERE)
PROJECT = os.path.dirname(os.path.dirname(V3))

EXTRA_DIR = os.path.join(PROJECT, "visual", "extra_assets")
OUT_C = os.path.join(V3, "assets_v3_candles_data.c")
OUT_H = os.path.join(V3, "assets_v3_candles_data.h")
OUT_PREVIEW = os.path.join(V3, "preview_candles.png")

ITEMS = [
    # (имя, файл, (dw, dh) экранный размер)
    ("candles_cluster", "candles_cluster.png", (38, 48)),
    ("candle_single", "candle_single.png", (24, 58)),
]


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
    flat = list(q.getpalette() or [])
    npal = len(flat) // 3
    pal = [(flat[i * 3], flat[i * 3 + 1], flat[i * 3 + 2]) if i < npal
           else (0, 0, 0) for i in range(15)]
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
    c = []
    c.append("/* Сгенерировано assets/v3/tools/pack_candles.py (T-0059). Руками не править. */\n")
    c.append('#include "assets_v3_candles_data.h"\n\n')

    renders = []
    for key, fname, (dw, dh) in ITEMS:
        path = os.path.join(EXTRA_DIR, fname)
        sw, sh, src, pal = read_quant(path)
        px = majority_scale(src, sw, sh, dw, dh)
        packed = pack4(px)
        pal565 = [0x0000] + [rgb565(col) for col in pal]
        c.append("/* %s %dx%d -> %dx%d, 4bpp, 16 цветов (0 — прозрачный), своя палитра. */\n"
                 % (fname, sw, sh, dw, dh))
        c.append("static const uint16_t pal_%s[16] = {%s};\n"
                 % (key, ", ".join("0x%04X" % v for v in pal565)))
        c.append(fmt_bytes("px_" + key, packed))
        c.append("\nconst WahV3Image wah_v3_%s = { %d, %d, 0x00, pal_%s, px_%s };\n\n"
                 % (key, dw, dh, key, key))
        renders.append((dw, dh, px, [None] + pal))
        print("%-16s %dx%d -> %dx%d, пикселей %d (4bpp %d Б)"
              % (key, sw, sh, dw, dh, dw * dh, len(packed)))

    with open(OUT_C, "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(c))

    h = []
    h.append("#ifndef WAH_ASSETS_V3_CANDLES_DATA_H\n#define WAH_ASSETS_V3_CANDLES_DATA_H\n\n")
    h.append("#include <stdint.h>\n\n")
    h.append('#include "assets_v3_data.h"\n\n')
    h.append("/* Сгенерировано assets/v3/tools/pack_candles.py (T-0059). Руками не править.\n")
    h.append(" * Свечи-алтарь (visual/extra_assets/candles_cluster.png, candle_single.png)\n")
    h.append(" * для 3/7 РИТУАЛ («МОЛИТВА»); отдельно от 42 спрайтов T-0055, декора T-0057\n")
    h.append(" * и дроп-пода T-0058. */\n")
    h.append("#define WAH_V3_CANDLES_CLUSTER_W %d\n" % ITEMS[0][2][0])
    h.append("#define WAH_V3_CANDLES_CLUSTER_H %d\n" % ITEMS[0][2][1])
    h.append("#define WAH_V3_CANDLE_SINGLE_W %d\n" % ITEMS[1][2][0])
    h.append("#define WAH_V3_CANDLE_SINGLE_H %d\n\n" % ITEMS[1][2][1])
    h.append("extern const WahV3Image wah_v3_candles_cluster;\n")
    h.append("extern const WahV3Image wah_v3_candle_single;\n\n")
    h.append("#endif /* WAH_ASSETS_V3_CANDLES_DATA_H */\n")
    with open(OUT_H, "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(h))

    # Превью x3 nearest: оба ассета на тёмном фоне рядом.
    scale = 3
    pad = 8
    total_w = sum(dw for dw, _, _, _ in renders) * scale + pad * (len(renders) + 1)
    total_h = max(dh for _, dh, _, _ in renders) * scale + pad * 2
    img = Image.new("RGB", (total_w, total_h), (0, 0, 0))
    dst = img.load()
    ox = pad
    for dw, dh, px, pal in renders:
        for y in range(dh):
            for x in range(dw):
                v = px[y * dw + x]
                if v:
                    col = pal[v]
                    for sy in range(scale):
                        for sx in range(scale):
                            dst[ox + x * scale + sx, pad + y * scale + sy] = col
        ox += dw * scale + pad
    img.save(OUT_PREVIEW)

    print("wrote %s (%d B), %s (%d B), %s (%d B)"
          % (os.path.basename(OUT_C), os.path.getsize(OUT_C),
             os.path.basename(OUT_H), os.path.getsize(OUT_H),
             os.path.basename(OUT_PREVIEW), os.path.getsize(OUT_PREVIEW)))


if __name__ == "__main__":
    main()
