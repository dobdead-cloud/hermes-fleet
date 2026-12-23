#!/usr/bin/env python3
"""Распаковка ассетов Vahagochi V16 (HTML-сборка «Ветка Хаоса») в читаемые файлы.

Вход:  Vahagochi_V16.html (single-file, 4,1 МБ)
Выход: import/v16/{balance.json,audio/*.wav,sprites/*.png,bg/*.png,ui/*.png,README.md}

Форматы исходника (из JS-кода HTML):
- clips: 81 шт = 9 форм x 9 состояний; на клип 32 байта палитры (16 x RGB565 LE)
  + 4 кадра по 96x112 4bpp (5376 Б), индекс 0 = прозрачный.
  Кадры 0..3, фактически уникальны 0,1,2 (кадр 3 == 1: ping-pong).
- bg/ring/shrine/dead: 240x240 4bpp, 32 байта палитры + 28800 Б пикселей.
- PNG: 99 data-URL (портреты 96x112, 40 кадров портала 240x240 и пр.)
- WAV: 12 шт, 16 кГц, 16 бит, моно.
"""
import base64
import io
import json
import os
import re
import sys
import wave

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(HERE, 'v16')

RANKS = ['Отступник', 'Легионер', 'Раптор', 'Опустошитель', 'Тяжёлый ветеран',
         'Избранный', 'Чемпион', 'Лорд Хаоса', 'Демон-принц']
STATES = ['Покой', 'Ранение', 'Критическое ранение', 'Молитва', 'Бой',
          'Одержимость', 'Перезарядка', 'Подношение', 'Истощение']


def rgb565(v):
    return ((v >> 11) * 255 // 31, ((v >> 5) & 63) * 255 // 63, (v & 31) * 255 // 31)


def pal4(image_bytes, offset=0):
    return [image_bytes[offset + 2 * i] + 256 * image_bytes[offset + 2 * i + 1] for i in range(16)]


def decode_clip_frames(b):
    """4bpp 96x112 -> список 4 RGBA/P-кадров."""
    colors = [rgb565(v) for v in pal4(b, 0)]
    frames = []
    for p in range(4):
        base = 32 + p * 5376
        im = Image.new('P', (96, 112), 0)
        pal = []
        for c in colors:
            pal += list(c)
        im.putpalette(pal + [0] * (768 - len(pal)))
        px = bytearray(96 * 112)
        for i in range(96 * 112):
            px[i] = (b[base + (i >> 1)] >> (0 if i & 1 else 4)) & 15
        im.frombytes(bytes(px))
        im.info['transparency'] = 0
        frames.append(im)
    return frames


def decode_static(b, w, h):
    colors = [rgb565(v) for v in pal4(b, 0)]
    im = Image.new('P', (w, h), 0)
    pal = []
    for c in colors:
        pal += list(c)
    im.putpalette(pal + [0] * (768 - len(pal)))
    n = w * h
    px = bytearray(n)
    for i in range(n):
        px[i] = (b[32 + (i >> 1)] >> (0 if i & 1 else 4)) & 15
    im.frombytes(bytes(px))
    im.info['transparency'] = 0
    return im


def main(src):
    html = open(src, encoding='utf-8').read()
    a = json.loads(re.search(r'const a=(\{.*?\})\s*\n', html, re.S).group(1))
    os.makedirs(os.path.join(OUT, 'audio'), exist_ok=True)
    os.makedirs(os.path.join(OUT, 'sprites'), exist_ok=True)
    os.makedirs(os.path.join(OUT, 'bg'), exist_ok=True)
    os.makedirs(os.path.join(OUT, 'ui'), exist_ok=True)

    json.dump(a['balance'], open(os.path.join(OUT, 'balance.json'), 'w'),
              ensure_ascii=False, indent=1)

    for name, b64 in a['sounds'].items():
        raw = base64.b64decode(b64)
        open(os.path.join(OUT, 'audio', name + '.wav'), 'wb').write(raw)
        w = wave.open(io.BytesIO(raw))
        assert (w.getframerate(), w.getnchannels(), w.getsampwidth()) == (16000, 1, 2), name

    n_clips = len(a['clips'])
    for k, b64 in enumerate(a['clips']):
        rank, state = divmod(k, 9)
        frames = decode_clip_frames(base64.b64decode(b64))
        for p, im in enumerate(frames):
            im.save(os.path.join(OUT, 'sprites',
                                 'r%d_s%d_f%d.png' % (rank + 1, state + 1, p)),
                    transparency=0)

    for k in ('bg', 'ring', 'shrine', 'dead'):
        decode_static(base64.b64decode(a[k]), 240, 240).save(
            os.path.join(OUT, 'bg', k + '.png'), transparency=0)

    pngs = re.findall(r'"data:image/png;base64,([A-Za-z0-9+/=]+)"', html)
    for i, b64 in enumerate(pngs):
        raw = base64.b64decode(b64)
        im = Image.open(io.BytesIO(raw))
        if i >= 59:                       # 40 кадров портала 240x240
            im.save(os.path.join(OUT, 'bg', 'portal_%02d.png' % (i - 59)))
        elif i == 0:
            im.save(os.path.join(OUT, 'bg', 'base_00.png'))
        else:
            im.save(os.path.join(OUT, 'ui', 'img_%02d.png' % i))

    print('clips:', n_clips, 'sounds:', len(a['sounds']), 'png:', len(pngs))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else
         'C:/Users/dobde/Downloads/Telegram Desktop/Vahagochi_V16.html')
