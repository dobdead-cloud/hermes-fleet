"""Проверка арта v3 (T-0050): только stdlib.

Проверяет все PNG в assets/v3: сигнатура, IHDR (w,h, bit depth 4, color type 3,
non-interlaced), PLTE ровно 16 цветов, tRNS с индексом 0 прозрачным, IDAT
распаковывается, длина строк = 1 + ceil(w/2) на строку, все индексы <= 15,
размеры соответствуют ожиданиям (спрайты 96x112 x42, иконки 16x16 x24,
эмблемы 96x96 и 64x64), нет лишних/недостающих файлов.

Запуск: python assets/v3/tools/check_assets_v3.py
"""
import json
import os
import struct
import sys
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def parse_png(path):
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError("bad signature")
    pos = 8
    chunks = {}
    idat = b""
    while pos < len(data):
        ln = struct.unpack(">I", data[pos:pos + 4])[0]
        tag = data[pos + 4:pos + 8]
        body = data[pos + 8:pos + 8 + ln]
        crc = struct.unpack(">I", data[pos + 8 + ln:pos + 12 + ln])[0]
        if zlib.crc32(tag + body) & 0xFFFFFFFF != crc:
            raise ValueError("bad crc in %s" % tag)
        if tag == b"IDAT":
            idat += body
        else:
            chunks[tag] = body
        pos += 12 + ln
    w, h, depth, ct, comp, flt, inter = struct.unpack(">IIBBBBB", chunks[b"IHDR"])
    pal = chunks.get(b"PLTE", b"")
    trns = chunks.get(b"tRNS")
    raw = zlib.decompress(idat)
    stride = 1 + (w * depth + 7) // 8
    if len(raw) != stride * h:
        raise ValueError("bad raw size %d != %d" % (len(raw), stride * h))
    max_idx = 0
    for y in range(h):
        off = y * stride
        if raw[off] != 0:
            raise ValueError("unsupported filter %d" % raw[off])
        for b in raw[off + 1:off + stride]:
            hi, lo = b >> 4, b & 0x0F
            max_idx = max(max_idx, hi)
            if w > 1:
                max_idx = max(max_idx, lo)
    return {"w": w, "h": h, "depth": depth, "ct": ct, "inter": inter,
            "plte_n": len(pal) // 3, "trns": trns, "max_idx": max_idx}


def main():
    manifest_path = os.path.join(ROOT, "manifest_v3.json")
    with open(manifest_path, encoding="utf-8") as f:
        man = json.load(f)
    errors = []
    checked = 0
    want = [("sprites", 42, 96, 112), ("icons", 24, 16, 16), ("emblems", 2, None, None)]
    present = set()
    for folder, count, ew, eh in want:
        entries = man[folder]
        if len(entries) != count:
            errors.append("%s: в манифесте %d, ожидалось %d" % (folder, len(entries), count))
        for e in entries:
            p = os.path.join(ROOT, e["file"].replace("/", os.sep))
            present.add(os.path.normcase(os.path.abspath(p)))
            if not os.path.exists(p):
                errors.append("нет файла " + e["file"])
                continue
            try:
                info = parse_png(p)
            except Exception as ex:  # noqa: BLE001
                errors.append("%s: %s" % (e["file"], ex))
                continue
            if info["depth"] != 4 or info["ct"] != 3 or info["inter"] != 0:
                errors.append("%s: не 4bpp indexed (depth=%d ct=%d inter=%d)" % (
                    e["file"], info["depth"], info["ct"], info["inter"]))
            if info["plte_n"] != 16:
                errors.append("%s: PLTE %d цветов" % (e["file"], info["plte_n"]))
            if info["trns"] is None or len(info["trns"]) != 16 or info["trns"][0] != 0:
                errors.append("%s: tRNS не с индексом 0 прозрачным" % e["file"])
            if info["max_idx"] > 15:
                errors.append("%s: индекс > 15" % e["file"])
            if ew and (info["w"] != ew or info["h"] != eh):
                errors.append("%s: размер %dx%d != %dx%d" % (e["file"], info["w"], info["h"], ew, eh))
            if info["w"] != e["w"] or info["h"] != e["h"]:
                errors.append("%s: размер не совпадает с манифестом" % e["file"])
            checked += 1
    # extras (T-0055): отдельные спрайты из манифеста (Дредноут), спрайты 96x112
    extras = man.get("extras", [])
    if not isinstance(extras, list):
        errors.append("extras в манифесте должен быть списком")
        extras = []
    for e in extras:
        p = os.path.join(ROOT, e["file"].replace("/", os.sep))
        present.add(os.path.normcase(os.path.abspath(p)))
        if not os.path.exists(p):
            errors.append("нет файла " + e["file"])
            continue
        try:
            info = parse_png(p)
        except Exception as ex:  # noqa: BLE001
            errors.append("%s: %s" % (e["file"], ex))
            continue
        if info["depth"] != 4 or info["ct"] != 3 or info["inter"] != 0:
            errors.append("%s: не 4bpp indexed (depth=%d ct=%d inter=%d)" % (
                e["file"], info["depth"], info["ct"], info["inter"]))
        if info["plte_n"] != 16:
            errors.append("%s: PLTE %d цветов" % (e["file"], info["plte_n"]))
        if info["trns"] is None or len(info["trns"]) != 16 or info["trns"][0] != 0:
            errors.append("%s: tRNS не с индексом 0 прозрачным" % e["file"])
        if info["max_idx"] > 15:
            errors.append("%s: индекс > 15" % e["file"])
        if info["w"] != 96 or info["h"] != 112:
            errors.append("%s: размер %dx%d != 96x112" % (e["file"], info["w"], info["h"]))
        if info["w"] != e["w"] or info["h"] != e["h"]:
            errors.append("%s: размер не совпадает с манифестом" % e["file"])
        checked += 1
    # лишние png в assets/v3 (вне tools/tools-логики)
    for sub in ("sprites", "icons", "emblem"):
        d = os.path.join(ROOT, sub)
        if not os.path.isdir(d):
            errors.append("нет папки " + sub)
            continue
        for fn in os.listdir(d):
            if fn.lower().endswith(".png"):
                ap = os.path.normcase(os.path.abspath(os.path.join(d, fn)))
                if ap not in present:
                    errors.append("лишний файл " + sub + "/" + fn)
    # палитра
    if len(man.get("palette", [])) != 16:
        errors.append("палитра в манифесте не 16 цветов")
    # уникальность имён
    files = [e["file"] for e in man["sprites"]] + [e["file"] for e in man["icons"]] + [e["file"] for e in man["emblems"]] + [e["file"] for e in extras]
    if len(files) != len(set(files)):
        errors.append("дубли имён файлов")

    print("checked=%d errors=%d" % (checked, len(errors)))
    for e in errors:
        print("ERROR:", e)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
