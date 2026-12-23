#!/usr/bin/env python3
"""QA упакованных ассетов Chaosgochi (assets.bin CGAS v2 + CGFA)."""
from __future__ import annotations

import argparse
import hashlib
import json
import pathlib
import struct
import sys
import wave
import zlib

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent.parent
BG_NAMES = ["01_lair", "02_evolution", "03_altar", "04_trials", "05_duel",
            "06_invasion", "07_ritual", "08_forge", "09_arena",
            "10_possession", "11_ascension", "12_legacy", "13_link",
            "14_cogitator"]
BG_FILES = ["01_Логово.png", "02_Эволюция.png", "03_Алтарь.png",
            "04_Испытания.png", "05_Дуэль.png", "06_Отражение_вторжения.png",
            "07_Ритуал.png", "08_Кузница.png", "09_Арена.png",
            "10_Одержимость.png", "11_Вознесение.png", "12_Наследие.png",
            "13_Связь.png", "14_Когитатор.png"]
AUDIO_NAMES = ["defeat", "step", "shot", "menu", "ritual", "reload", "reward",
               "impact", "growl", "ascension", "warp", "forge", "blaster", "landing"]
EXPECT_GROUPS = []
for _r in range(1, 10):
    EXPECT_GROUPS.append((0x0100 + _r, 204, 152, 4, 1, 32))
EXPECT_GROUPS += [
    (0x0201, 240, 194, 8, 0, 40), (0x0202, 240, 194, 8, 1, 40),
    (0x0203, 240, 194, 8, 1, 40), (0x0204, 240, 194, 8, 1, 40),
    (0x0205, 240, 194, 8, 1, 6), (0x0206, 240, 194, 8, 1, 6),
    (0x0207, 240, 194, 8, 1, 6), (0x0208, 240, 194, 4, 1, 16),
    (0x0209, 84, 80, 4, 1, 5), (0x020A, 84, 84, 4, 1, 1),
    (0x020B, 96, 112, 4, 1, 1), (0x020C, 96, 112, 4, 1, 1),
    (0x020D, 240, 194, 8, 0, 1),
]
GFX_FILES = {}
for _r in range(1, 10):
    d = sorted((ROOT / "import/v18_1/Спрайты/Арена").glob(f"{_r:02d}_*"))[0]
    GFX_FILES[0x0100 + _r] = sorted(d.glob("*.png"))
_g = lambda pat: sorted((ROOT / "import/v18_1").glob(pat))
GFX_FILES[0x0201] = _g("Фоны/Анимация/06_Дредноут/Поле_50мс/*.png")
GFX_FILES[0x0202] = _g("Спрайты/Дредноут/Кабина_50мс/*.png")
GFX_FILES[0x0203] = _g("Спрайты/Дредноут/Высадка_50мс/Штурмовик/*.png")
GFX_FILES[0x0204] = _g("Спрайты/Дредноут/Высадка_50мс/Опустошитель/*.png")
GFX_FILES[0x0205] = _g("Спрайты/Дредноут/Выстрел_50мс/Левый/*.png")
GFX_FILES[0x0206] = _g("Спрайты/Дредноут/Выстрел_50мс/Центр/*.png")
GFX_FILES[0x0207] = _g("Спрайты/Дредноут/Выстрел_50мс/Правый/*.png")
GFX_FILES[0x0208] = _g("Спрайты/Дредноут/Попадание_50мс/*.png")
GFX_FILES[0x0209] = _g("Спрайты/Дредноут/Капсула/*.png")
GFX_FILES[0x020A] = [ROOT / "import/v18_1/Спрайты/Дредноут/Бластер.png"]
GFX_FILES[0x020B] = [ROOT / "import/v18_1/Спрайты/Дредноут/Штурмовик.png"]
GFX_FILES[0x020C] = [ROOT / "import/v18_1/Спрайты/Дредноут/Опустошитель.png"]
GFX_FILES[0x020D] = [ROOT / "import/v18_1/Фоны/Анимация/06_Дредноут/Пустошь.png"]


def rgb565(r, g, b):
    return ((r * 31 + 127) // 255) << 11 | ((g * 63 + 127) // 255) << 5 | ((b * 31 + 127) // 255)


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--blob", default=str(ROOT / "assets/chaosgochi/assets.bin"))
    ap.add_argument("--manifest", default=str(ROOT / "assets/chaosgochi/manifest.json"))
    args = ap.parse_args(argv)
    blob = pathlib.Path(args.blob).read_bytes()
    man = json.loads(pathlib.Path(args.manifest).read_text(encoding="utf-8"))
    errors = []

    def err(m):
        errors.append(m)

    if len(blob) != man["file_bytes"]:
        err(f"размер {len(blob)} != manifest {man['file_bytes']}")
    if len(blob) > 8 * 1024 * 1024:
        err("assets.bin больше 8 МиБ")
    if hashlib.sha256(blob).hexdigest() != man["sha256"]:
        err("sha256 блоба != manifest")
    if blob[:4] != b"CGAS" or blob[4] != 2:
        print("FAIL header:", blob[:8]); return 1
    (clips_n, bgs_n, portal_n, audio_n, fig_n, gfx_n, _res) = struct.unpack_from("<7B", blob, 5)
    if (clips_n, bgs_n, portal_n, audio_n, fig_n, gfx_n) != (81, 14, 40, 14, 9, 22):
        err(f"counts {clips_n},{bgs_n},{portal_n},{audio_n},{fig_n},{gfx_n}")
    (clip_off, bg_off, pidx_off, pdata_off, aidx_off, adata_off,
     lair_off, lair_sz, rit_off, rit_sz, seal_off, seal_sz,
     fidx_off, fdata_off, gfx_off, gfx_sz, total_sz, crc) = struct.unpack_from("<18I", blob, 12)
    if total_sz != len(blob):
        err(f"total_size {total_sz} != {len(blob)}")
    if (zlib.crc32(blob[128:]) & 0xFFFFFFFF) != crc:
        err("CRC32 не совпал")
    for k, v in man["sections"].items():
        o, n = v["offset"], v["bytes"]
        if o + n > len(blob):
            err(f"секция {k} за пределами файла")
        elif hashlib.sha256(blob[o:o + n]).hexdigest() != v["sha256"]:
            err(f"секция {k}: sha256 не совпал")

    # --- clips (V16) ---
    for rank in range(1, 10):
        for state in range(1, 10):
            k = (rank - 1) * 9 + (state - 1)
            rec = blob[clip_off + k * 21536: clip_off + (k + 1) * 21536]
            for f in range(4):
                im = Image.open(ROOT / f"import/v16/sprites/r{rank}_s{state}_f{f}.png")
                pal = im.getpalette() or []
                if f == 0:
                    for i in range(16):
                        v = rec[2 * i] + 256 * rec[2 * i + 1]
                        if v != rgb565(pal[3 * i], pal[3 * i + 1], pal[3 * i + 2]):
                            err(f"clip {rank}/{state} палитра {i}"); break
                raw = im.tobytes()
                fr = rec[32 + f * 5376: 32 + (f + 1) * 5376]
                if any(((fr[j] >> 4) & 15) != raw[2 * j] or (fr[j] & 15) != raw[2 * j + 1]
                       for j in range(5376)):
                    err(f"clip {rank}/{state} f{f} пиксели"); break

    # --- bgs (V18.1) ---
    for i, fn in enumerate(BG_FILES):
        rec = blob[bg_off + i * 28832: bg_off + (i + 1) * 28832]
        im = Image.open(ROOT / "import/v18_1/Фоны" / fn).convert("RGBA")
        px = im.tobytes()
        pal = [rec[2 * j] + 256 * rec[2 * j + 1] for j in range(16)]
        for p in range(57600):
            r, g, b, a = px[4 * p], px[4 * p + 1], px[4 * p + 2], px[4 * p + 3]
            if a != 255:
                err(f"bg {fn}: альфа"); break
            byte = rec[32 + p // 2]
            idx = (byte >> 4) if p % 2 == 0 else (byte & 15)
            if pal[idx] != rgb565(r, g, b):
                err(f"bg {fn}: пиксель {p}"); break

    # --- portal (V16) ---
    for i in range(40):
        o, sz = struct.unpack_from("<II", blob, pidx_off + 8 * i)
        if o != pdata_off + sum(struct.unpack_from("<I", blob, pidx_off + 8 * j + 4)[0] for j in range(i)):
            pass
        im = Image.open(ROOT / f"import/v16/bg/portal_{i:02d}.png")
        raw = im.tobytes(); pal = im.getpalette() or []
        nc = struct.unpack_from("<H", blob, o)[0]
        if nc != max(raw) + 1:
            err(f"portal {i}: ncolors {nc}")
        for c in range(nc):
            v = struct.unpack_from("<H", blob, o + 2 + 2 * c)[0]
            if v != rgb565(pal[3 * c], pal[3 * c + 1], pal[3 * c + 2]):
                err(f"portal {i}: палитра {c}"); break
        if blob[o + 2 + 2 * nc: o + 2 + 2 * nc + 57600] != raw:
            err(f"portal {i}: пиксели")
    # --- audio ---
    for i, name in enumerate(AUDIO_NAMES):
        o, sz = struct.unpack_from("<II", blob, aidx_off + 8 * i)
        pcm = blob[o:o + sz]
        if sz == 0 or sz % 2:
            err(f"audio {name}: размер {sz}")
        wav = (ROOT / "import/v16/audio" / f"{name}.wav") if i < 12 else (ROOT / "import/v17_1/audio" / f"{name}.wav")
        w = wave.open(str(wav), "rb")
        exp = w.getnframes() * 24000 // w.getframerate()
        w.close()
        if abs(sz // 2 - exp) > 2:
            err(f"audio {name}: {sz // 2} сэмплов != {exp}")
        if len(set(pcm)) <= 1:
            err(f"audio {name}: тишина")
    # --- lair fx / ritual fx / seal / figures ---
    def check_same(o, n, p, label):
        if blob[o:o + n] != pathlib.Path(p).read_bytes():
            err(f"{label}: байты не совпали с {p}")
    check_same(lair_off, lair_sz, ROOT / "import/v17_1/background/01_lair/01_lair_fx.bin", "lair_fx")
    check_same(rit_off, rit_sz, ROOT / "import/v17_1/background/07_ritual/07_ritual_fx.bin", "ritual_fx")
    check_same(seal_off, seal_sz, ROOT / "import/v17_1/background/07_ritual/seal.bin", "seal")
    for r in range(1, 10):
        o, sz = struct.unpack_from("<II", blob, fidx_off + 8 * (r - 1))
        d = sorted((ROOT / "import/v17_1/layers").glob(f"{r:02d}_*"))[0]
        if sz != 21536 or blob[o:o + sz] != (d / "figure.bin").read_bytes():
            err(f"figure {r}: не совпала")

    # --- gfx archive ---
    if blob[gfx_off:gfx_off + 4] != b"CGFA":
        err("CGFA magic")
    gver, gcount, gtable = struct.unpack_from("<HHI", blob, gfx_off + 4)
    if (gver, gcount) != (1, 22):
        err(f"CGFA версия/группы {gver}/{gcount}")
    if gtable != gfx_off + 12:
        err("CGFA table offset")
    groups = {}
    for gi in range(gcount):
        gid, w, h, bpp, flags, cnt, foff = struct.unpack_from("<HHHBBII", blob, gtable + 16 * gi)
        groups[gid] = (w, h, bpp, flags, cnt, foff)
    frames_seen = 0
    uncomp_total = 0
    comp_total = 0
    for (eid, ew, eh, ebpp, ealpha, ecnt) in EXPECT_GROUPS:
        if eid not in groups:
            err(f"нет группы 0x{eid:04X}"); continue
        w, h, bpp, flags, cnt, foff = groups[eid]
        if (w, h, bpp, flags, cnt) != (ew, eh, ebpp, 1 if ealpha else 0, ecnt):
            err(f"группа 0x{eid:04X}: {(w, h, bpp, flags, cnt)} != {(ew, eh, ebpp, ealpha, ecnt)}")
        files = GFX_FILES[eid]
        if len(files) != cnt:
            err(f"гр 0x{eid:04X}: файлов {len(files)} != {cnt}"); continue
        for fi in range(cnt):
            doff, clen, rlen = struct.unpack_from("<III", blob, foff + 12 * fi)
            comp = blob[doff:doff + clen]
            try:
                raw = zlib.decompress(comp)
            except Exception as ex:
                err(f"гр 0x{eid:04X}[{fi}]: zlib {ex}"); continue
            if len(raw) != rlen:
                err(f"гр 0x{eid:04X}[{fi}]: raw_len {len(raw)} != {rlen}")
            nc = struct.unpack_from("<H", raw, 0)[0]
            pal_bytes = 2 + 2 * nc
            pix_start = pal_bytes
            pix_bytes = (w * h // 2) if bpp == 4 else (w * h)
            if len(raw) != pix_start + pix_bytes:
                err(f"гр 0x{eid:04X}[{fi}]: размер payload")
                continue
            pal = [struct.unpack_from("<H", raw, 2 + 2 * k)[0] for k in range(nc)]
            im = Image.open(files[fi]).convert("RGBA")
            if im.size != (w, h):
                err(f"гр 0x{eid:04X}[{fi}]: размер PNG"); continue
            px = im.tobytes()
            if bpp == 4:
                pix = bytearray(w * h)
                for j in range(w * h // 2):
                    b = raw[pix_start + j]
                    pix[2 * j] = (b >> 4) & 15
                    pix[2 * j + 1] = b & 15
            else:
                pix = raw[pix_start:]
            # эталонная индексация (цвета в порядке первого появления)
            cmap = {}
            colors = []
            limit = 15 if (bpp == 4 and ealpha) else (16 if bpp == 4 else 255)
            bad = False
            for p in range(w * h):
                r, g, b, a = px[4 * p], px[4 * p + 1], px[4 * p + 2], px[4 * p + 3]
                if ealpha and a == 0:
                    want = 0
                else:
                    key = (r, g, b)
                    v = cmap.get(key)
                    if v is None:
                        if ealpha:
                            if len(colors) >= limit:
                                bad = True; break
                            colors.append(key); v = len(colors)
                        else:
                            if len(colors) >= limit:
                                bad = True; break
                            v = len(colors); colors.append(key)
                        cmap[key] = v
                    want = v
                if pix[p] != want:
                    err(f"гр 0x{eid:04X}[{fi}]: пиксель {p} {pix[p]} != {want}")
                    bad = True; break
            if nc != len(colors):
                err(f"гр 0x{eid:04X}[{fi}]: ncolors {nc} != {len(colors)}")
            for k, (r, g, b) in enumerate(colors):
                if pal[k] != rgb565(r, g, b):
                    err(f"гр 0x{eid:04X}[{fi}]: палитра {k}"); break
            frames_seen += 1
            uncomp_total += rlen
            comp_total += clen
    if frames_seen != 491:
        err(f"кадров проверено {frames_seen} != 491")

    if errors:
        print(f"QA FAIL ({len(errors)} ошибок):")
        for e in errors[:30]:
            print("  ", e)
        return 1
    print(f"QA PASS: {len(blob)} Б ({len(blob)/1048576:.2f} МиБ), clips 81, bgs 14, "
          f"portal 40, audio 14, figures 9, gfx 22 групп / {frames_seen} кадров "
          f"({comp_total} Б сжато из {uncomp_total} Б)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
