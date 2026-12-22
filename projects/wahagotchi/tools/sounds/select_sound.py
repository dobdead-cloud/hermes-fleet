#!/usr/bin/env python3
"""T-0086: отбор сэмплов из распакованного банка -> assets/sounds/ + sound_samples.h.

Читает `tools/sounds/selection.json` (событие -> клип HULKFX), ресемплит
11 025 -> 24 000 Гц (линейная интерполяция), режет по длительности, нормирует
пик, кладёт WAV в `assets/sounds/` и пишет C-заголовок для `tools/emu/sound.c`.
Музыка (TRACK*) хранится в заголовке 8-битной (бюджет flash), в assets — 16-битной.

Запуск (из каталога projects/wahagotchi):
  python3 tools/sounds/select_sound.py --src ~/spacehulk/snd/out
"""
import argparse
import io
import json
import os
import struct
import wave

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
SEL = os.path.join(HERE, "selection.json")
ASSETS = os.path.join(ROOT, "assets", "sounds")
HDR = os.path.join(ROOT, "tools", "emu", "sound_samples.h")

# порядок совпадает с WAH_SND_* в tools/emu/sound.h (T-0086)
EVENT_IDS = {
    "ping": "WAH_SND_PING",
    "click": "WAH_SND_CLICK",
    "shot": "WAH_SND_SHOT",
    "hit": "WAH_SND_HIT",
    "scream": "WAH_SND_SCREAM",
    "siren": "WAH_SND_SIREN",
    "step": "WAH_SND_STEP",
    "door": "WAH_SND_DOOR",
    "overheat": "WAH_SND_OVERHEAT",
    "music": "WAH_SND_MUSIC",
}


def read_wav(path):
    w = wave.open(path, "rb")
    ch = w.getnchannels()
    sr = w.getframerate()
    bits = w.getsampwidth() * 8
    n = w.getnframes()
    raw = w.readframes(n)
    w.close()
    if bits != 16:
        raise SystemExit("%s: ожидались 16-бит PCM, а тут %d" % (path, bits))
    s = struct.unpack("<%dh" % (n * ch), raw)
    if ch > 1:  # в моно: среднее каналов
        s = [sum(s[i * ch:(i + 1) * ch]) // ch for i in range(n)]
    return list(s), sr


def resample(s, sr_in, sr_out):
    if sr_in == sr_out or not s:
        return list(s)
    n_out = int(len(s) * sr_out / float(sr_in))
    out = []
    step = sr_in / float(sr_out)
    for i in range(n_out):
        pos = i * step
        j = int(pos)
        f = pos - j
        a = s[j]
        b = s[j + 1] if j + 1 < len(s) else a
        out.append(int(round(a + (b - a) * f)))
    return out


def normalize(s, peak_target=0.90):
    if not s:
        return s
    pk = max(abs(v) for v in s) or 1
    target = 32767 * peak_target
    if pk > target:  # только затухание, тихие не разгоняем
        g = target / pk
        s = [int(round(v * g)) for v in s]
    return s


def fade_tail(s, sr, ms=12):
    n = min(len(s), int(sr * ms / 1000))
    for i in range(n):
        s[len(s) - n + i] = int(s[len(s) - n + i] * (n - i) / float(n))
    return s


def write_wav(path, s, sr):
    w = wave.open(path, "wb")
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(sr)
    w.writeframes(struct.pack("<%dh" % len(s), *s))
    w.close()


def cut(s, sr, ms, from_ms=0):
    a = int(sr * from_ms / 1000)
    b = a + int(sr * ms / 1000)
    return s[a:b]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--src", required=True, help="каталог из extract_sound.py (с hulkfx_*.wav)")
    a = ap.parse_args()
    sel = json.load(open(SEL, encoding="utf-8"))
    rate = int(sel["rate"])
    os.makedirs(ASSETS, exist_ok=True)

    arrays = []   # (name, bits, list[int])
    table = []    # (event, array_index, len, bits, loop)
    total_bytes = 0
    print("событие    клип              длина  пик")
    for ev in sel["events"]:
        src = os.path.join(a.src, ev["src"])
        s, sr = read_wav(src)
        s = resample(s, sr, rate)
        s = cut(s, rate, ev["ms"], ev.get("from_ms", 0))
        s = fade_tail(s, rate)
        s = normalize(s)
        name = ev["event"]
        write_wav(os.path.join(ASSETS, name + ".wav"), s, rate)
        arrays.append((name, 16, s))
        table.append((name, len(arrays) - 1, len(s), 16, 0))
        total_bytes += len(s) * 2
        print("%-10s %-17s %5d мс  %5d" % (name, ev["src"], ev["ms"],
                                           max(abs(v) for v in s)))

    musics = sel.get("music", [])
    if isinstance(musics, dict):
        musics = [musics]
    for mu in musics:
        s, sr = read_wav(os.path.join(a.src, mu["src"]))
        s = resample(s, sr, rate)
        s = cut(s, rate, mu["ms"], mu.get("from_ms", 0))
        s = normalize(s, 0.80)
        mname = mu.get("name", "music")
        write_wav(os.path.join(ASSETS, mname + ".wav"), s, rate)
        bits = int(mu.get("bits", 8))
        if bits == 8:
            q = [max(0, min(255, int(round(v / 256.0)) + 128)) for v in s]
            arrays.append((mname, 8, q))
            total_bytes += len(q)
        else:
            arrays.append((mname, 16, s))
            total_bytes += len(s) * 2
        table.append((mname, len(arrays) - 1, len(s), bits, 1))
        print("%-12s %-17s %5d мс  %d бит" % (mname, mu["src"], mu["ms"], bits))

    max_bytes = int(sel["max_bytes"])
    print("итого встроено: %d Б (бюджет %d Б)" % (total_bytes, max_bytes))
    if total_bytes > max_bytes:
        raise SystemExit("бюджет превышен: %d > %d" % (total_bytes, max_bytes))

    lines = []
    lines.append("/* Сгенерировано tools/sounds/select_sound.py из tools/sounds/selection.json.")
    lines.append(" * T-0086/T-0091: сэмплы Space Hulk 3DO (HULKFX.FRM, MUSIC.FF) 24 кГц, моно.")
    lines.append(" * Не править руками — менять selection.json и перегенерировать. */")
    lines.append("#ifndef WAH_SOUND_SAMPLES_H")
    lines.append("#define WAH_SOUND_SAMPLES_H")
    lines.append("")
    lines.append("#include <stdint.h>")
    lines.append("")
    lines.append("#define WAH_SND_SAMPLE_RATE 24000")
    lines.append("#define WAH_SND_SAMPLE_BYTES %du" % total_bytes)
    lines.append("")
    lines.append("typedef struct {")
    lines.append("    const void *data; /* PCM S16 (bits=16) или U8 (bits=8) */")
    lines.append("    uint32_t len;     /* сэмплов */")
    lines.append("    uint8_t bits;     /* 16 / 8 */")
    lines.append("    uint8_t loop;     /* 1 — фоновая дорожка, играть петлёй */")
    lines.append("    const char *name;")
    lines.append("} WahSndSample;")
    lines.append("")
    for i, (name, bits, arr) in enumerate(arrays):
        if bits == 16:
            lines.append("/* %s: %d сэмплов (S16) */" % (name, len(arr)))
            lines.append("static const int16_t WAH_SND_DATA_%d[%d] = {" % (i, len(arr)))
            for k in range(0, len(arr), 16):
                lines.append("    " + ",".join(str(v) for v in arr[k:k + 16]) + ",")
            lines.append("};")
        else:
            lines.append("/* %s: %d сэмплов (U8, 24 кГц) */" % (name, len(arr)))
            lines.append("static const uint8_t WAH_SND_DATA_%d[%d] = {" % (i, len(arr)))
            for k in range(0, len(arr), 24):
                lines.append("    " + ",".join(str(v) for v in arr[k:k + 24]) + ",")
            lines.append("};")
        lines.append("")
    lines.append("#define WAH_SND_SAMPLE_COUNT %d" % len(table))
    lines.append("static const WahSndSample WAH_SND_SAMPLES[WAH_SND_SAMPLE_COUNT] = {")
    for (name, ai, ln, bits, loop) in table:
        lines.append('    { WAH_SND_DATA_%d, %du, %d, %d, "%s" },' % (ai, ln, bits, loop, name))
    lines.append("};")
    lines.append("")
    lines.append("#endif /* WAH_SOUND_SAMPLES_H */")
    open(HDR, "w", encoding="utf-8").write("\n".join(lines) + "\n")
    print("записано: %s, %s" % (ASSETS, HDR))


if __name__ == "__main__":
    main()
