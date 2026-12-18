#!/usr/bin/env python3
"""T-0050: QA ассетов v3 «Вахагочи».

Проверяет: валидность PNG (сигнатура, CRC каждого чанка, zlib-поток, фильтры
строк), индексированность 4bpp/16 цветов (IHDR depth=4, color type=3, PLTE
48 байт), равенство палитры зафиксированной в README, tRNS с индексом 0,
размеры, полноту набора (42 спрайта = 7 рангов x 6 состояний, 24 иконки,
2 эмблемы), уникальность спрайтов, непустоту и лимит ассетов <= 8 МБ.
Код возврата 0 — чисто.
"""
import json
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
V3 = os.path.dirname(HERE)

SPRITE_W, SPRITE_H = 96, 112
ICON_SIZE = 16
EMBLEM_SIZES = (64, 96)
LIMIT_BYTES = 8 * 1024 * 1024

RANKS = ["scout", "devastator", "stormtrooper", "tactical",
         "sergeant", "terminator", "sanguinary"]
STATES = ["calm", "repair", "pray", "thirst", "rage", "wounded"]
ICONS = ["skull", "heart", "shield", "drop", "flame", "star", "coin", "relic",
         "clock", "mark", "missed", "damage", "order", "sleep", "lock",
         "trophy", "memorial", "page_bridge", "page_sortie", "page_ritual",
         "page_dossier", "page_reliquary", "page_chronicle", "page_cogitator"]

PALETTE = [
    (0, 0, 0), (10, 31, 13), (22, 26, 32), (52, 60, 72),
    (46, 94, 154), (152, 164, 178), (232, 238, 240), (74, 12, 18),
    (142, 20, 28), (210, 36, 44), (255, 90, 90), (110, 82, 22),
    (200, 154, 52), (255, 224, 122), (0, 255, 65), (0, 122, 44),
]


def parse_png(path):
    """Строгий разбор PNG: сигнатура, CRC чанков, IHDR/PLTE/tRNS/IDAT/IEND."""
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("сигнатура PNG не совпадает")
    pos = 8
    chunks = []
    info = {"plte": None, "trns": None, "idat": b"", "w": 0, "h": 0,
            "depth": 0, "ct": 0, "ihdr": None}
    while pos < len(data):
        if pos + 8 > len(data):
            raise ValueError("обрезанный чанк")
        ln = struct.unpack(">I", data[pos:pos + 4])[0]
        tag = data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + ln]
        crc = struct.unpack(">I", data[pos + 8 + ln:pos + 12 + ln])[0]
        if zlib.crc32(tag + body) & 0xFFFFFFFF != crc:
            raise ValueError("CRC чанка %s неверна" % tag.decode("ascii", "replace"))
        chunks.append(tag)
        pos += 12 + ln
        if tag == b"IHDR":
            info["ihdr"] = body
            info["w"], info["h"], info["depth"], info["ct"] = struct.unpack(">IIBB", body[:10])
        elif tag == b"PLTE":
            info["plte"] = body
        elif tag == b"tRNS":
            info["trns"] = body
        elif tag == b"IDAT":
            info["idat"] += body
        elif tag == b"IEND":
            break
    if chunks[0] != b"IHDR" or chunks[-1] != b"IEND":
        raise ValueError("порядок чанков")
    if not info["idat"]:
        raise ValueError("нет IDAT")
    return info


def decode_pixels(info):
    w, h = info["w"], info["h"]
    raw = zlib.decompress(info["idat"])
    stride = (w + 1) // 2
    if len(raw) != (stride + 1) * h:
        raise ValueError("размер распакованных данных %d, ждём %d" % (len(raw), (stride + 1) * h))
    px = bytearray(w * h)
    for y in range(h):
        base = y * (stride + 1)
        if raw[base] != 0:
            raise ValueError("фильтр строки %d = %d (ждём 0)" % (y, raw[base]))
        line = raw[base + 1:base + 1 + stride]
        for x in range(w):
            b = line[x // 2]
            px[y * w + x] = (b >> 4) if x % 2 == 0 else (b & 0x0F)
    return px


def check_image(rel, want_w, want_h, errors, need_alpha=True):
    path = os.path.join(V3, rel)
    if not os.path.isfile(path):
        errors.append("%s: файла нет" % rel)
        return None, None
    try:
        info = parse_png(path)
    except Exception as exc:
        errors.append("%s: %s" % (rel, exc))
        return None, None
    if (info["w"], info["h"]) != (want_w, want_h):
        errors.append("%s: размер %dx%d, ждём %dx%d" % (rel, info["w"], info["h"], want_w, want_h))
    if info["depth"] != 4 or info["ct"] != 3:
        errors.append("%s: не indexed 4bpp (depth=%d, color type=%d)" % (rel, info["depth"], info["ct"]))
    if info["ihdr"][10:13] != b"\x00\x00\x00":
        errors.append("%s: интерлейс не 0" % rel)
    pal = info["plte"] or b""
    if len(pal) != 48:
        errors.append("%s: палитра %d байт, ждём 48 (16 цветов)" % (rel, len(pal)))
    else:
        got = [(pal[i * 3], pal[i * 3 + 1], pal[i * 3 + 2]) for i in range(16)]
        if got != PALETTE:
            errors.append("%s: палитра не совпадает с зафиксированной" % rel)
    if need_alpha:
        if not info["trns"] or len(info["trns"]) != 16 or info["trns"][0] != 0 \
                or any(a != 255 for a in info["trns"][1:]):
            errors.append("%s: tRNS должен быть [0,255x15]" % rel)
    else:
        if info["trns"] is not None:
            errors.append("%s: лишний tRNS у непрозрачного превью" % rel)
    try:
        px = decode_pixels(info)
    except Exception as exc:
        errors.append("%s: %s" % (rel, exc))
        return info, None
    if any(v > 15 for v in px):
        errors.append("%s: индекс вне палитры" % rel)
    return info, px


def main():
    errors = []
    total_bytes = 0
    stats = {"sprites": 0, "icons": 0, "emblems": 0, "previews": 0, "extras": 0}

    # --- extras из манифеста (T-0055: Дредноут — отдельный спрайт 96x112)
    with open(os.path.join(V3, "manifest_v3.json"), encoding="utf-8") as f:
        man = json.load(f)
    extras = man.get("extras", [])

    # --- спрайты
    sprite_hashes = {}
    for rank in RANKS:
        for state in STATES:
            rel = "sprites/sp_%s_%s.png" % (rank, state)
            info, px = check_image(rel, SPRITE_W, SPRITE_H, errors)
            if px is None:
                continue
            stats["sprites"] += 1
            total_bytes += os.path.getsize(os.path.join(V3, rel))
            opaque = sum(1 for v in px if v != 0)
            if opaque < 1500:
                errors.append("%s: слишком мало непрозрачных пикселей (%d)" % (rel, opaque))
            if opaque > SPRITE_W * SPRITE_H * 0.9:
                errors.append("%s: почти нет прозрачности (%d)" % (rel, opaque))
            if px[0] != 0 or px[-1] != 0:
                errors.append("%s: углы должны быть прозрачны" % rel)
            # якорь ног: в строках 98..110 должна быть фигура около центра
            feet = sum(1 for y in range(98, 110) for x in range(20, 76) if px[y * SPRITE_W + x] != 0)
            if feet < 30:
                errors.append("%s: нет фигуры в зоне ног (якорь 48,106)" % rel)
            # край спрайта не должен быть срезан
            edge = sum(1 for y in range(SPRITE_H) if px[y * SPRITE_W + SPRITE_W - 1] != 0)
            if edge > 0:
                errors.append("%s: фигура срезана правым краем (%d пикс.)" % (rel, edge))
            h = zlib.crc32(px) & 0xFFFFFFFF
            if h in sprite_hashes:
                errors.append("%s: совпадает с %s" % (rel, sprite_hashes[h]))
            sprite_hashes[h] = rel

    # --- extras: те же требования, что к спрайтам
    for e in extras:
        rel = e["file"]
        info, px = check_image(rel, SPRITE_W, SPRITE_H, errors)
        if px is None:
            continue
        stats["sprites"] += 1
        total_bytes += os.path.getsize(os.path.join(V3, rel))
        opaque = sum(1 for v in px if v != 0)
        if opaque < 1500:
            errors.append("%s: слишком мало непрозрачных пикселей (%d)" % (rel, opaque))
        if opaque > SPRITE_W * SPRITE_H * 0.9:
            errors.append("%s: почти нет прозрачности (%d)" % (rel, opaque))
        if px[0] != 0 or px[-1] != 0:
            errors.append("%s: углы должны быть прозрачны" % rel)
        edge = sum(1 for y in range(SPRITE_H) if px[y * SPRITE_W + SPRITE_W - 1] != 0)
        if edge > 0:
            errors.append("%s: фигура срезана правым краем (%d пикс.)" % (rel, edge))
        h = zlib.crc32(px) & 0xFFFFFFFF
        if h in sprite_hashes:
            errors.append("%s: совпадает с %s" % (rel, sprite_hashes[h]))
        sprite_hashes[h] = rel
        if e.get("w") != SPRITE_W or e.get("h") != SPRITE_H:
            errors.append("%s: размер в манифесте != %dx%d" % (rel, SPRITE_W, SPRITE_H))

    # --- иконки
    for name in ICONS:
        rel = "icons/ic_%s.png" % name
        info, px = check_image(rel, ICON_SIZE, ICON_SIZE, errors)
        if px is None:
            continue
        stats["icons"] += 1
        total_bytes += os.path.getsize(os.path.join(V3, rel))
        opaque = sum(1 for v in px if v != 0)
        if opaque < 40:
            errors.append("%s: слишком мало непрозрачных пикселей (%d)" % (rel, opaque))
        if px[0] != 0:
            errors.append("%s: угол должен быть прозрачен" % rel)

    # --- эмблема
    for size in EMBLEM_SIZES:
        rel = "emblem/emblem_ba_%d.png" % size
        info, px = check_image(rel, size, size, errors)
        if px is None:
            continue
        stats["emblems"] += 1
        total_bytes += os.path.getsize(os.path.join(V3, rel))
        opaque = sum(1 for v in px if v != 0)
        if opaque < size * size * 0.20:
            errors.append("%s: эмблема слишком пустая (%d)" % (rel, opaque))
        if px[0] != 0 or px[-1] != 0:
            errors.append("%s: углы должны быть прозрачны" % rel)

    # --- превью (RGB/индексированные, без альфы)
    for rel, w, h in (("preview_sheet.png", SPRITE_W * len(RANKS), SPRITE_H * len(STATES)),
                      ("preview_icons.png", ICON_SIZE * 2 * len(ICONS), ICON_SIZE * 2),
                      ("preview_dreadnought.png", SPRITE_W, SPRITE_H)):
        path = os.path.join(V3, rel)
        if not os.path.isfile(path):
            errors.append("%s: файла нет" % rel)
            continue
        try:
            info = parse_png(path)
        except Exception as exc:
            errors.append("%s: %s" % (rel, exc))
            continue
        if (info["w"], info["h"]) != (w, h):
            errors.append("%s: размер %dx%d, ждём %dx%d" % (rel, info["w"], info["h"], w, h))
        if info["trns"] is not None:
            errors.append("%s: лишний tRNS" % rel)
        stats["previews"] += 1
        total_bytes += os.path.getsize(path)

    # --- лишние файлы в каталогах ассетов
    extra_files = sum(1 for e in extras if e["file"].startswith("sprites/"))
    for sub, want in (("sprites", len(RANKS) * len(STATES) + extra_files), ("icons", len(ICONS)),
                      ("emblem", len(EMBLEM_SIZES))):
        files = [f for f in os.listdir(os.path.join(V3, sub)) if f.endswith(".png")]
        if len(files) != want:
            errors.append("%s/: %d PNG, ждём %d" % (sub, len(files), want))

    if total_bytes > LIMIT_BYTES:
        errors.append("ассеты %d Б > лимита 8 МБ" % total_bytes)

    print("спрайты=%d иконки=%d эмблемы=%d превью=%d; байт=%d (%.1f КБ, лимит 8 МБ)"
          % (stats["sprites"], stats["icons"], stats["emblems"], stats["previews"],
             total_bytes, total_bytes / 1024.0))
    if errors:
        print("FAIL: %d ошибок" % len(errors))
        for e in errors:
            print("  - " + e)
        return 1
    print("PASS: палитра 16 цветов/4bpp, tRNS[0], размеры, CRC, набор полный")
    return 0


if __name__ == "__main__":
    sys.exit(main())
