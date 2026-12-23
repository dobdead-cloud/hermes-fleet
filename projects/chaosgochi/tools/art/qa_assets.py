#!/usr/bin/env python3
"""QA упакованных ассетов Chaosgochi (assets.bin CGAS v1).

Проверяет: заголовок/CRC/размеры/индексы/хэши против manifest, побайтное
совпадение распакованных палитр и пикселей с import/v16 PNG, длительность и
непустоту PCM (ресемпл 16→24 кГц), лимит 8 МБ, непустоту спрайтов.

Запуск: python tools/art/qa_assets.py [--blob F] [--manifest F] [--import DIR]
Pillow нужен для PNG; остальное stdlib. Код 0 = PASS.
"""
from __future__ import annotations

import argparse
import array
import hashlib
import json
import pathlib
import struct
import sys
import wave
import zlib

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent

CLIP_COUNT, BG_COUNT, PORTAL_COUNT, AUDIO_COUNT = 81, 4, 40, 12
CLIP_REC = 21536
BG_REC = 28832
HEADER = 48
BG_NAMES = ["bg", "ring", "shrine", "dead"]
AUDIO_NAMES = ["defeat", "step", "shot", "menu", "ritual", "reload",
               "reward", "impact", "growl", "ascension", "warp", "forge"]
AUDIO_RATE_OUT = 24000
MAX_BYTES = 8 * 1024 * 1024


def rgb888(v: int):
    return ((v >> 11) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31)


def fail(errors: list[str], msg: str):
    errors.append(msg)


def rgb565(r: int, g: int, b: int) -> int:
    return ((r * 31 + 127) // 255) << 11 | ((g * 63 + 127) // 255) << 5 | ((b * 31 + 127) // 255)


def check_png_palette(errors, where, blob_pal: bytes, png_pal: list[int], n: int):
    for i in range(n):
        v = blob_pal[2 * i] + 256 * blob_pal[2 * i + 1]
        r, g, b = png_pal[3 * i], png_pal[3 * i + 1], png_pal[3 * i + 2]
        if v != rgb565(r, g, b):
            fail(errors, f"{where}: палитра[{i}] 0x{v:04X} != RGB565(PNG {(r, g, b)}) = 0x{rgb565(r, g, b):04X}")
            return


def png_raw(path: pathlib.Path, errors, size=None):
    im = Image.open(path)
    if im.mode != "P":
        fail(errors, f"{path.name}: режим {im.mode} != P")
    if size is not None and im.size != size:
        fail(errors, f"{path.name}: размер {im.size} != {size}")
    return im.tobytes(), (im.getpalette() or [])


def check_clips(blob, off, imp, errors):
    opaque_min = 10 ** 9
    for rank in range(1, 10):
        for state in range(1, 10):
            k = (rank - 1) * 9 + (state - 1)
            rec = blob[off + k * CLIP_REC: off + (k + 1) * CLIP_REC]
            if len(rec) != CLIP_REC:
                fail(errors, f"clip {rank}/{state}: запись обрезана")
                continue
            pal = rec[:32]
            for f in range(4):
                raw, ppal = png_raw(imp / "sprites" / f"r{rank}_s{state}_f{f}.png",
                                    errors, (96, 112))
                if f == 0:
                    check_png_palette(errors, f"clip {rank}/{state}", pal, ppal, 16)
                frame = rec[32 + f * 5376: 32 + (f + 1) * 5376]
                if len(raw) != 96 * 112:
                    continue
                ok = True
                for j in range(5376):
                    hi = (frame[j] >> 4) & 15
                    lo = frame[j] & 15
                    if hi != raw[2 * j] or lo != raw[2 * j + 1]:
                        fail(errors, f"clip {rank}/{state} f{f}: пиксель {2 * j} не совпал")
                        ok = False
                        break
                if f == 0:
                    nz = sum(1 for b in raw if b)
                    opaque_min = min(opaque_min, nz)
                    if nz < 50:
                        fail(errors, f"clip {rank}/{state}: почти пустой кадр ({nz} пикс.)")
    return opaque_min


def check_bgs(blob, off, imp, errors):
    for i, name in enumerate(BG_NAMES):
        rec = blob[off + i * BG_REC: off + (i + 1) * BG_REC]
        if len(rec) != BG_REC:
            fail(errors, f"bg {name}: запись обрезана")
            continue
        raw, ppal = png_raw(imp / "bg" / f"{name}.png", errors, (240, 240))
        check_png_palette(errors, f"bg {name}", rec[:32], ppal, 16)
        if len(raw) != 57600:
            continue
        for j in range(28800):
            if ((rec[32 + j] >> 4) & 15) != raw[2 * j] or (rec[32 + j] & 15) != raw[2 * j + 1]:
                fail(errors, f"bg {name}: пиксель {2 * j} не совпал")
                break


def check_portal(blob, idx_off, data_off, imp, errors):
    total = 0
    for i in range(PORTAL_COUNT):
        o, sz = struct.unpack_from("<II", blob, idx_off + i * 8)
        if o != data_off + total:
            fail(errors, f"portal[{i}]: смещение {o} != {data_off + total}")
        rec = blob[o:o + sz]
        if len(rec) != sz or sz < 2 + 57600:
            fail(errors, f"portal[{i}]: размер {sz} неверен")
            continue
        n = struct.unpack_from("<H", rec, 0)[0]
        pal = rec[2:2 + 2 * n]
        pix = rec[2 + 2 * n:]
        if len(pix) != 57600:
            fail(errors, f"portal[{i}]: пикселей {len(pix)} != 57600")
        raw, ppal = png_raw(imp / "bg" / f"portal_{i:02d}.png", errors, (240, 240))
        if len(raw) != 57600:
            continue
        if n != max(raw) + 1:
            fail(errors, f"portal[{i}]: ncolors {n} != max+1 {max(raw) + 1}")
        check_png_palette(errors, f"portal[{i}]", pal, ppal, n)
        if pix != raw:
            fail(errors, f"portal[{i}]: пиксели не совпали с PNG")
        total += sz
    return total


def expected_audio(imp: pathlib.Path, name: str):
    w = wave.open(str(imp / "audio" / f"{name}.wav"), "rb")
    try:
        n_in = w.getnframes()
        rate = w.getframerate()
        if (rate, w.getnchannels(), w.getsampwidth()) != (16000, 1, 2):
            return None, None, f"{name}: WAV {rate}Гц ch={w.getnchannels()} w={w.getsampwidth()}"
        src = array.array("h")
        src.frombytes(w.readframes(n_in))
    finally:
        w.close()
    n_out = n_in * AUDIO_RATE_OUT // rate
    out = array.array("h")
    for i in range(n_out):
        num = i * rate
        k = num // AUDIO_RATE_OUT
        rem = num - k * AUDIO_RATE_OUT
        if k + 1 < n_in:
            a, b = src[k], src[k + 1]
            val = a + (b - a) * rem / AUDIO_RATE_OUT
        else:
            val = float(src[k])
        iv = int(val + 0.5) if val >= 0 else -int(-val + 0.5)
        out.append(max(-32768, min(32767, iv)))
    return out.tobytes(), n_in, None


def check_audio(blob, idx_off, data_off, imp, errors):
    total = 0
    total_sec = 0.0
    for i, name in enumerate(AUDIO_NAMES):
        o, sz = struct.unpack_from("<II", blob, idx_off + i * 8)
        if o != data_off + total:
            fail(errors, f"audio[{name}]: смещение {o} != {data_off + total}")
        pcm = blob[o:o + sz]
        if len(pcm) != sz:
            fail(errors, f"audio[{name}]: запись обрезана ({len(pcm)} != {sz})")
            continue
        want, n_in, err = expected_audio(imp, name)
        if err:
            fail(errors, err)
            continue
        if pcm != want:
            fail(errors, f"audio[{name}]: PCM не совпал с ресемплом 16→24 (len {len(pcm)} vs {len(want)})")
        if len(pcm) % 2:
            fail(errors, f"audio[{name}]: нечётная длина PCM")
        samples = array.array("h")
        samples.frombytes(pcm)
        if len(samples) and max(abs(min(samples)), abs(max(samples))) == 0:
            fail(errors, f"audio[{name}]: тишина")
        total += sz
        total_sec += len(samples) / AUDIO_RATE_OUT
    return total, total_sec


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="QA ассетов Chaosgochi")
    ap.add_argument("--blob", default=str(ROOT / "assets" / "chaosgochi" / "assets.bin"))
    ap.add_argument("--manifest", default=str(ROOT / "assets" / "chaosgochi" / "manifest.json"))
    ap.add_argument("--import", dest="imp", default=str(ROOT / "import" / "v16"))
    args = ap.parse_args(argv)
    blob = pathlib.Path(args.blob).read_bytes()
    manifest = json.loads(pathlib.Path(args.manifest).read_text(encoding="utf-8"))
    imp = pathlib.Path(args.imp)
    errors: list[str] = []

    if len(blob) != manifest.get("file_bytes"):
        fail(errors, "file_bytes != размер файла")
    if hashlib.sha256(blob).hexdigest() != manifest.get("sha256"):
        fail(errors, "sha256 файла != manifest")
    if len(blob) > MAX_BYTES:
        fail(errors, f"файл {len(blob)} Б > 8 МБ")
    if len(blob) < HEADER:
        print("QA FAIL: файл короче заголовка")
        return 1
    (magic, ver, clips, bgs, portal, audio, _res, clip_off, bg_off,
     pidx_off, pdata_off, aidx_off, adata_off, total_size, crc, _res2) = \
        struct.unpack_from("<4sBBBBB3sIIIIIIIII", blob, 0)
    if magic != b"CGAS" or ver != 1:
        fail(errors, f"magic/version {magic}/{ver}")
    if (clips, bgs, portal, audio) != (CLIP_COUNT, BG_COUNT, PORTAL_COUNT, AUDIO_COUNT):
        fail(errors, f"counts {(clips, bgs, portal, audio)}")
    if total_size != len(blob):
        fail(errors, f"total_size {total_size} != {len(blob)}")
    if zlib.crc32(blob[HEADER:total_size]) & 0xFFFFFFFF != crc:
        fail(errors, "data_crc32 не совпал")
    if clip_off != HEADER:
        fail(errors, f"clip_off {clip_off} != {HEADER}")
    if bg_off != clip_off + CLIP_COUNT * CLIP_REC:
        fail(errors, "bg_off не стыкуется")
    if pidx_off != bg_off + BG_COUNT * BG_REC:
        fail(errors, "portal_index_off не стыкуется")
    if pdata_off != pidx_off + PORTAL_COUNT * 8:
        fail(errors, "portal_data_off не стыкуется")
    for name, sec in manifest.get("sections", {}).items():
        got = blob[sec["offset"]:sec["offset"] + sec["bytes"]]
        if hashlib.sha256(got).hexdigest() != sec["sha256"]:
            fail(errors, f"секция {name}: sha256 не совпал")

    opaque_min = check_clips(blob, clip_off, imp, errors) if not errors else 0
    check_bgs(blob, bg_off, imp, errors)
    ptotal = check_portal(blob, pidx_off, pdata_off, imp, errors)
    if aidx_off != pdata_off + ptotal:
        fail(errors, f"audio_index_off {aidx_off} != {pdata_off + ptotal}")
    if adata_off != aidx_off + AUDIO_COUNT * 8:
        fail(errors, "audio_data_off не стыкуется")
    atotal, asec = check_audio(blob, aidx_off, adata_off, imp, errors)
    if total_size != adata_off + atotal:
        fail(errors, f"total_size {total_size} != {adata_off + atotal}")

    if errors:
        for e in errors[:15]:
            print("FAIL:", e)
        if len(errors) > 15:
            print(f"… ещё {len(errors) - 15} ошибок")
        return 1
    print(f"qa_assets PASS: {len(blob)} Б ({len(blob) / 1048576:.2f} МиБ / 8 МиБ), "
          f"clips {CLIP_COUNT}×4 кадра (мин. непрозрачных пикс. в кадре {opaque_min}), "
          f"bgs {BG_COUNT}, portal {PORTAL_COUNT}, audio {AUDIO_COUNT} "
          f"({asec:.2f} с, {AUDIO_RATE_OUT} Гц)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
