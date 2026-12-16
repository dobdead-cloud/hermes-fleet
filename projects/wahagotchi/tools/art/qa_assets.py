"""Этап 6: QA ассетов «Вахагочи» — палитра 4bpp/16 цветов, альфа (tRNS),
якоря, размеры, шрифт с кириллицей, партитуры звука, лимит ассетов ≤ 8 МБ."""
import json
import os
import re
import struct
import sys
import zlib

ROOT = "C:/Users/dobde/projects/wahagotchi"
A = os.path.join(ROOT, "assets")


def png_info(path):
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("not png")
    pos = 8
    info = {"plte": None, "trns": None, "idat": b"", "w": 0, "h": 0, "depth": 0, "ct": 0}
    while pos < len(data):
        ln = struct.unpack(">I", data[pos:pos + 4])[0]
        tag = data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + ln]
        pos += 12 + ln
        if tag == b"IHDR":
            info["w"], info["h"], info["depth"], info["ct"] = struct.unpack(">IIBB", body[:10])
        elif tag == b"PLTE":
            info["plte"] = body
        elif tag == b"tRNS":
            info["trns"] = body
        elif tag == b"IDAT":
            info["idat"] += body
        elif tag == b"IEND":
            break
    return info


def check_png(path, w, h, want_alpha, errors):
    try:
        inf = png_info(path)
    except Exception as exc:
        errors.append("%s: %s" % (path, exc))
        return
    if (inf["w"], inf["h"]) != (w, h):
        errors.append("%s: размер %dx%d, ждём %dx%d" % (path, inf["w"], inf["h"], w, h))
    if inf["depth"] != 4 or inf["ct"] != 3:
        errors.append("%s: не 4bpp indexed (depth=%d ct=%d)" % (path, inf["depth"], inf["ct"]))
    pal = inf["plte"] or b""
    if len(pal) != 48:
        errors.append("%s: палитра %d цветов, ждём 16" % (path, len(pal) // 3))
    if want_alpha:
        if not inf["trns"] or inf["trns"][0] != 0:
            errors.append("%s: нет tRNS с прозрачным индексом 0" % path)
    # распаковка: индексы в пределах палитры
    try:
        raw = zlib.decompress(inf["idat"])
        stride = (inf["w"] + 1) // 2
        need = (stride + 1) * inf["h"]
        if len(raw) < need:
            errors.append("%s: мало данных IDAT" % path)
        else:
            for y in range(0, inf["h"], max(1, inf["h"] // 12)):
                off = y * (stride + 1)
                if raw[off] != 0:
                    errors.append("%s: фильтр строки %d != 0" % (path, raw[off]))
                    break
                row = raw[off + 1:off + 1 + stride]
                for b in row:
                    if (b >> 4) > 15 or (b & 0x0F) > 15:
                        errors.append("%s: индекс >15" % path)
                        break
    except Exception as exc:
        errors.append("%s: idat: %s" % (path, exc))


def main():
    errors = []
    man_path = os.path.join(A, "manifest.json")
    if not os.path.exists(man_path):
        print("FAIL: нет assets/manifest.json")
        return 1
    man = json.load(open(man_path, encoding="utf-8"))

    # спрайты
    sprites = man.get("sprites", [])
    if len(sprites) < 50:
        errors.append("спрайтов %d < 50" % len(sprites))
    seen = set()
    for s in sprites:
        rel = s.get("file", "")
        if rel in seen:
            errors.append("дубль в манифесте: %s" % rel)
        seen.add(rel)
        p = os.path.join(A, rel)
        if not os.path.exists(p):
            errors.append("нет файла %s" % rel)
            continue
        check_png(p, 96, 96, True, errors)
        ax, ay = s.get("anchor", [-1, -1])
        if not (0 <= ax < 96 and 0 <= ay < 96):
            errors.append("%s: якорь вне спрайта (%s,%s)" % (rel, ax, ay))
        if ay < 72:
            errors.append("%s: якорь не у ног (y=%s)" % (rel, ay))
        if s.get("skin") not in ("blood_angels", "flesh_tearers", "angels_vermillion", "lamenters"):
            errors.append("%s: неизвестный скин %s" % (rel, s.get("skin")))
    on_disk = set("sprites/" + f for f in os.listdir(os.path.join(A, "sprites")) if f.endswith(".png"))
    if on_disk != seen:
        errors.append("спрайты на диске != манифест (%d vs %d)" % (len(on_disk), len(seen)))

    # иконки
    icons = man.get("icons", [])
    if len(icons) != 16:
        errors.append("иконок %d, ждём 16" % len(icons))
    ic_names = set()
    for ic in icons:
        p = os.path.join(A, ic["file"])
        if not os.path.exists(p):
            errors.append("нет иконки %s" % ic["file"])
            continue
        check_png(p, 16, 16, True, errors)
        ic_names.add(ic["name"])
    for need in ("order", "mission", "feed", "heal", "art", "chalice", "train", "unit_card",
                 "reliquary", "chronicle", "settings", "back", "equip_bolter", "equip_flamer",
                 "equip_hammer", "blip"):
        if need not in ic_names:
            errors.append("нет иконки %s" % need)

    # фоны
    bgs = man.get("backgrounds", [])
    if len(bgs) != 6:
        errors.append("фонов %d, ждём 6" % len(bgs))
    sectors = set()
    for b in bgs:
        p = os.path.join(A, b["file"])
        if not os.path.exists(p):
            errors.append("нет фона %s" % b["file"])
            continue
        check_png(p, 240, 240, False, errors)
        sectors.add(b.get("sector"))
    if sectors != {"reactor", "hive", "cathedral", "flooded", "bridge", "warp"}:
        errors.append("фоны не по 6 отсекам: %s" % sorted(sectors))

    # шрифт с кириллицей (свой, tools/emu/font6x8.c)
    font_path = os.path.join(ROOT, "tools/emu/font6x8.c")
    font_txt = open(font_path, encoding="utf-8", errors="ignore").read()
    cps = set(int(m, 16) for m in re.findall(r"\{\s*0x([0-9A-Fa-f]{4}),\s*\{", font_txt))
    cyr = [cp for cp in range(0x0410, 0x0450) if cp in cps]
    if len(cyr) < 32:
        errors.append("в шрифте кириллицы %d < 32 (заглавные А-Я; строчные приводятся к заглавным)" % len(cyr))
    if 0x0401 not in cps:
        errors.append("в шрифте нет Ё")
    glyph_count = len(cps)

    # звук: партитуры
    j = json.load(open(os.path.join(A, "audio/jingles.json"), encoding="utf-8"))
    s = json.load(open(os.path.join(A, "audio/sfx.json"), encoding="utf-8"))
    if not (8 <= len(j["jingles"]) <= 12):
        errors.append("джинглов %d, ждём 8–12" % len(j["jingles"]))
    if not (6 <= len(s["sfx"]) <= 8):
        errors.append("SFX %d, ждём 6–8" % len(s["sfx"]))
    names = set()
    for group, arr in (("jingle", j["jingles"]), ("sfx", s["sfx"])):
        for x in arr:
            if x["name"] in names:
                errors.append("дубль имени партитуры: %s" % x["name"])
            names.add(x["name"])
            segs = x.get("segments", [])
            if not (1 <= len(segs) <= 10):
                errors.append("%s: сегментов %d" % (x["name"], len(segs)))
            for sg in segs:
                if not (30 <= sg["f0"] <= 8000 and 30 <= sg["f1"] <= 8000):
                    errors.append("%s: частота вне 30..8000" % x["name"])
                if not (10 <= sg["ms"] <= 1000):
                    errors.append("%s: длительность вне 10..1000" % x["name"])
                if not (0 <= sg["amp"] <= 8000):
                    errors.append("%s: амплитуда вне 0..8000" % x["name"])
    for need in ("ping", "ambush"):
        if need not in names:
            errors.append("нет обязательного джингла %s" % need)

    # суммарный размер ассетов
    total = 0
    for d, _, files in os.walk(A):
        for f in files:
            total += os.path.getsize(os.path.join(d, f))
    limit = 8 * 1024 * 1024
    if total > limit:
        errors.append("ассеты %d > 8 МБ" % total)

    if errors:
        print("QA FAIL (%d):" % len(errors))
        for e in errors[:40]:
            print(" -", e)
        return 1
    print("QA OK: sprites=%d (96x96 4bpp/16 цветов, tRNS, якоря), icons=%d (16x16), "
          "backgrounds=%d (240x240), glyphs=%d (кириллица %d+Ё), "
          "jingles=%d sfx=%d, assets=%d байт (%.1f%% лимита 8 МБ)" % (
              len(sprites), len(icons), len(bgs), glyph_count, len(cyr),
              len(j["jingles"]), len(s["sfx"]), total, total * 100.0 / limit))
    return 0


if __name__ == "__main__":
    sys.exit(main())
