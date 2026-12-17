#!/usr/bin/env python3
"""T-0050: упаковка PNG v3 (assets/v3/) -> assets/v3/assets_v3_data.h/.c.

Формат тот же, что у v1 (tools/art/pack_assets.py): палитра 16 цветов RGB565
+ упакованные нибблы 4bpp (старший ниббл — левый пиксель). В сборку v3 НЕ
подключён: T-0048 (эмулятор v3) решит, подключать ли файл или генерировать
таблицы на месте. Порядок спрайтов: rank * 6 + state (RANKS x STATES).
"""
import os
import struct
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
V3 = os.path.dirname(HERE)

RANKS = ["scout", "devastator", "stormtrooper", "tactical",
         "sergeant", "terminator", "sanguinary"]
STATES = ["calm", "repair", "pray", "thirst", "rage", "wounded"]
ICONS = ["skull", "heart", "shield", "drop", "flame", "star", "coin", "relic",
         "clock", "mark", "missed", "damage", "order", "sleep", "lock",
         "trophy", "memorial", "page_bridge", "page_sortie", "page_ritual",
         "page_dossier", "page_reliquary", "page_chronicle", "page_cogitator"]
EMBLEM_SIZES = (64, 96)


def read_png(path):
    data = open(path, "rb").read()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", path
    pos = 8
    w = h = depth = ct = 0
    plte = b""
    trns = None
    idat = b""
    while pos < len(data):
        ln = struct.unpack(">I", data[pos:pos + 4])[0]
        tag = data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + ln]
        pos += 12 + ln
        if tag == b"IHDR":
            w, h, depth, ct, _, _, _ = struct.unpack(">IIBBBBB", body)
        elif tag == b"PLTE":
            plte = body
        elif tag == b"tRNS":
            trns = body
        elif tag == b"IDAT":
            idat += body
        elif tag == b"IEND":
            break
    assert depth == 4 and ct == 3, (path, depth, ct)
    raw = zlib.decompress(idat)
    stride = (w + 1) // 2
    px = bytearray(w * h)
    for y in range(h):
        base = y * (stride + 1)
        assert raw[base] == 0, (path, "filter")
        line = raw[base + 1:base + 1 + stride]
        for x in range(w):
            b = line[x // 2]
            px[y * w + x] = (b >> 4) if x % 2 == 0 else (b & 0x0F)
    pal = [(plte[k * 3], plte[k * 3 + 1], plte[k * 3 + 2]) for k in range(len(plte) // 3)]
    while len(pal) < 16:
        pal.append((0, 0, 0))
    trans = 0xFF
    if trns is not None:
        for k, a in enumerate(trns):
            if a == 0:
                trans = k
                break
    return w, h, pal[:16], px, trans


def rgb565(c):
    r, g, b = c
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def pack4(px):
    out = bytearray()
    for i in range(0, len(px), 2):
        hi = px[i] & 0x0F
        lo = (px[i + 1] & 0x0F) if i + 1 < len(px) else 0
        out.append((hi << 4) | lo)
    return out


def fmt_bytes(name, data):
    lines = []
    for i in range(0, len(data), 16):
        lines.append("    " + ",".join("0x%02X" % b for b in data[i:i + 16]) + ",")
    return "static const uint8_t %s[%d] = {\n%s\n};\n" % (name, len(data), "\n".join(lines))


def fmt_pal(name, pal):
    vals = ",".join("0x%04X" % rgb565(c) for c in pal)
    return "static const uint16_t %s[16] = {%s};\n" % (name, vals)


def main():
    entries = []  # (prefix, array_name, path, list_name)
    sprites = []
    for rank in RANKS:
        for state in STATES:
            sprites.append(("%s_%s" % (rank, state),
                            "sprites/sp_%s_%s.png" % (rank, state)))
    icons = [(n, "icons/ic_%s.png" % n) for n in ICONS]
    emblems = [("emblem_%d" % s, "emblem/emblem_ba_%d.png" % s) for s in EMBLEM_SIZES]

    c_parts = []
    c_parts.append("/* Сгенерировано assets/v3/tools/pack_assets_v3.py (T-0050). Руками не править. */\n")
    c_parts.append('#include "assets_v3_data.h"\n\n')

    decls = []
    for group, items in (("sprites", sprites), ("icons", icons), ("emblems", emblems)):
        table = []
        for key, rel in items:
            w, h, pal, px, trans = read_png(os.path.join(V3, rel))
            c_parts.append(fmt_pal("pal_v3_%s" % key, pal))
            c_parts.append(fmt_bytes("px_v3_%s" % key, pack4(px)))
            table.append('    /* %s */ { %d, %d, 0x%02X, pal_v3_%s, px_v3_%s }'
                         % (key, w, h, trans, key, key))
        n = len(items)
        c_parts.append("const WahV3Image wah_v3_%s[%d] = {\n%s\n};\n\n"
                       % (group, n, ",\n".join(table)))
        names = ", ".join('"%s"' % key for key, _ in items)
        c_parts.append('const char *const wah_v3_%s_names[%d] = {%s};\n\n'
                       % (group, n, names))
        decls.append((group, n, items))

    c_path = os.path.join(V3, "assets_v3_data.c")
    with open(c_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(c_parts))

    h = []
    h.append("#ifndef WAH_ASSETS_V3_DATA_H\n#define WAH_ASSETS_V3_DATA_H\n\n")
    h.append("#include <stdint.h>\n\n")
    h.append("/* Сгенерировано assets/v3/tools/pack_assets_v3.py (T-0050). Руками не править.\n")
    h.append(" * В сборку v3 не подключён: решает T-0048 (эмулятор v3). */\n")
    h.append("#define WAH_V3_SPRITES_COUNT %d\n" % len(sprites))
    h.append("#define WAH_V3_SPRITE_RANKS 7\n")
    h.append("#define WAH_V3_SPRITE_STATES 6\n")
    h.append("#define WAH_V3_ICONS_COUNT %d\n" % len(icons))
    h.append("#define WAH_V3_EMBLEMS_COUNT %d\n\n" % len(emblems))
    h.append("typedef struct {\n")
    h.append("    uint8_t w;\n")
    h.append("    uint8_t h;\n")
    h.append("    uint8_t transparent;      /* индекс прозрачного цвета, 0xFF — нет */\n")
    h.append("    const uint16_t *palette;  /* 16 цветов RGB565 */\n")
    h.append("    const uint8_t *pixels;    /* 4bpp, построчно, старший ниббл — левый пиксель */\n")
    h.append("} WahV3Image;\n\n")
    for group, n, _ in decls:
        h.append("extern const WahV3Image wah_v3_%s[%d];\n" % (group, n))
        h.append("extern const char *const wah_v3_%s_names[%d];\n" % (group, n))
    h.append("\n/* Порядок спрайтов: rank * WAH_V3_SPRITE_STATES + state.\n")
    h.append(" * Ранги: %s.\n" % ", ".join(RANKS))
    h.append(" * Состояния: %s. */\n\n" % ", ".join(STATES))
    h.append("#endif /* WAH_ASSETS_V3_DATA_H */\n")
    h_path = os.path.join(V3, "assets_v3_data.h")
    with open(h_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(h))
    print("wrote %s (%d B), %s (%d B)"
          % (os.path.basename(c_path), os.path.getsize(c_path),
             os.path.basename(h_path), os.path.getsize(h_path)))


if __name__ == "__main__":
    main()
