"""Этап 6: pack assets/*.png (4bpp indexed) -> tools/emu/assets_data.h/.c.

Генерирует C-таблицы: палитры RGB565 + упакованные нибблы 4bpp.
Порядок спрайтов: skin*14 + variant, variant = (stage-1)*3 + state (0..11),
12 = Рота Смерти (dc), 13 = дредноут. Скины в порядке WAH_SKIN_* (model.h).
"""
import json
import os
import struct
import zlib

ROOT = "C:/Users/dobde/projects/wahagotchi"
A = os.path.join(ROOT, "assets")
OUT_H = os.path.join(ROOT, "tools/emu/assets_data.h")
OUT_C = os.path.join(ROOT, "tools/emu/assets_data.c")
SKINS = ["blood_angels", "flesh_tearers", "angels_vermillion", "lamenters"]
VARIANTS = ["stage1", "stage2", "stage3", "stage4", "dc", "dread"]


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
    y = 0
    row = 0
    i = 0
    while y < h:
        flt = raw[i]
        assert flt == 0, (path, "filter", flt)
        line = raw[i + 1:i + 1 + stride]
        i += 1 + stride
        for x in range(w):
            b = line[x // 2]
            px[row * w + x] = (b >> 4) if (x % 2 == 0) else (b & 0x0F)
        y += 1
        row += 1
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
    return bytes(out)


def c_array(name, data, hexbytes=True):
    lines = []
    lines.append("static const uint8_t %s[%d] = {" % (name, len(data)))
    for i in range(0, len(data), 24):
        chunk = data[i:i + 24]
        lines.append("    " + ",".join("0x%02X" % b for b in chunk) + ",")
    lines.append("};")
    return "\n".join(lines)


def c_pal(name, pal):
    vals = ["0x%04X" % rgb565(c) for c in pal]
    return "static const uint16_t %s[16] = { %s };" % (name, ", ".join(vals))


def main():
    man = json.load(open(os.path.join(A, "manifest.json"), encoding="utf-8"))
    sprites = {s["file"]: s for s in man["sprites"]}
    # порядок спрайтов
    order = []
    for skin in SKINS:
        for var in VARIANTS:
            if var in ("stage1", "stage2", "stage3", "stage4"):
                for st in range(3):
                    fn = "sprites/sp_%s_%s_%d.png" % (skin, var, st)
                    order.append((fn, "%s_%s_s%d" % (skin, var, st), skin, var, st))
            elif var == "dc":
                order.append(("sprites/sp_%s_dc.png" % skin, "%s_dc" % skin, skin, var, 2))
            else:
                order.append(("sprites/sp_%s_dread.png" % skin, "%s_dread" % skin, skin, var, 0))
    assert len(order) == 56
    cparts = []
    hparts = []
    hparts.append("""#ifndef WAH_ASSETS_DATA_H
#define WAH_ASSETS_DATA_H

#include <stdint.h>

/* Сгенерировано tools/art/pack_assets.py из assets/ (этап 6). Руками не править. */
#define WAH_SPRITES_COUNT 56
#define WAH_SPRITE_VARIANTS 14
#define WAH_ICONS_COUNT 16
#define WAH_BG_COUNT 6

typedef struct {
    uint8_t w;
    uint8_t h;
    uint8_t transparent;      /* индекс прозрачного цвета, 0xFF — нет */
    const uint16_t *palette;  /* 16 цветов RGB565 */
    const uint8_t *pixels;    /* 4bpp, построчно, старший ниббл — левый пиксель */
} WahAssetImage;

extern const WahAssetImage wah_assets_sprites[WAH_SPRITES_COUNT];
extern const char *const wah_asset_sprite_names[WAH_SPRITES_COUNT];
extern const WahAssetImage wah_assets_icons[WAH_ICONS_COUNT];
extern const WahAssetImage wah_assets_backgrounds[WAH_BG_COUNT];

#endif /* WAH_ASSETS_DATA_H */
""")
    cparts.append('/* Сгенерировано tools/art/pack_assets.py из assets/ — руками не править. */')
    cparts.append('#include "assets_data.h"')
    cparts.append("")

    sp_entries = []
    sp_names = []
    for fn, name, skin, var, st in order:
        w, h, pal, px, trans = read_png(os.path.join(A, fn))
        assert (w, h) == (96, 96), fn
        pal_name = "PAL_%s" % name
        pix_name = "PIX_%s" % name
        cparts.append(c_pal(pal_name, pal))
        cparts.append(c_array(pix_name, pack4(px)))
        sp_entries.append("    { %d, %d, %d, %s, %s }" % (w, h, trans, pal_name, pix_name))
        sp_names.append('    "%s"' % name)
    cparts.append("const WahAssetImage wah_assets_sprites[WAH_SPRITES_COUNT] = {")
    cparts.append(",\n".join(sp_entries))
    cparts.append("};")
    cparts.append("const char *const wah_asset_sprite_names[WAH_SPRITES_COUNT] = {")
    cparts.append(",\n".join(sp_names))
    cparts.append("};")
    cparts.append("")

    ic_entries = []
    for ic in man["icons"]:
        name = os.path.splitext(os.path.basename(ic["file"]))[0]
        w, h, pal, px, trans = read_png(os.path.join(A, ic["file"]))
        assert (w, h) == (16, 16), ic["file"]
        pal_name = "PAL_%s" % name
        pix_name = "PIX_%s" % name
        cparts.append(c_pal(pal_name, pal))
        cparts.append(c_array(pix_name, pack4(px)))
        ic_entries.append("    { %d, %d, %d, %s, %s }" % (w, h, trans, pal_name, pix_name))
    cparts.append("const WahAssetImage wah_assets_icons[WAH_ICONS_COUNT] = {")
    cparts.append(",\n".join(ic_entries))
    cparts.append("};")
    cparts.append("")

    bg_entries = []
    bg_sec = ["reactor", "hive", "cathedral", "flooded", "bridge", "warp"]
    bg_by_sector = {b["sector"]: b for b in man["backgrounds"]}
    for sector in bg_sec:
        b = bg_by_sector[sector]
        w, h, pal, px, trans = read_png(os.path.join(A, b["file"]))
        assert (w, h) == (240, 240), b["file"]
        pal_name = "PAL_bg_%s" % sector
        pix_name = "PIX_bg_%s" % sector
        cparts.append(c_pal(pal_name, pal))
        cparts.append(c_array(pix_name, pack4(px)))
        bg_entries.append("    { %d, %d, %d, %s, %s }" % (w, h, trans, pal_name, pix_name))
    cparts.append("const WahAssetImage wah_assets_backgrounds[WAH_BG_COUNT] = {")
    cparts.append(",\n".join(bg_entries))
    cparts.append("};")
    cparts.append("")

    with open(OUT_H, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(hparts))
    with open(OUT_C, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(cparts) + "\n")
    print("OK: assets_data.h (%d B), assets_data.c (%d B), sprites=%d icons=%d bgs=%d" % (
        os.path.getsize(OUT_H), os.path.getsize(OUT_C), len(sp_entries), len(ic_entries),
        len(bg_entries)))


if __name__ == "__main__":
    main()
