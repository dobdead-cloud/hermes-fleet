#!/usr/bin/env python3
"""T-0081: превью карты (map.json) в PNG — стены зелёным контуром, как в 3DO.

usage: render_map.py <map.json> <out.png>
"""
import json
import sys
from PIL import Image, ImageDraw

G = (60, 235, 110)
B = (170, 255, 190)
C = (90, 220, 255)
P = (255, 70, 120)
R = (255, 80, 80)
Y = (255, 200, 70)


def main():
    m = json.load(open(sys.argv[1]))
    W, H = m['width'], m['height']
    T, M = 16, 12
    img = Image.new('RGB', (W * T + 2 * M, H * T + 2 * M), (8, 14, 12))
    d = ImageDraw.Draw(img)
    rows = m['rows']

    def wall(x, y):
        if x < 0 or y < 0 or x >= W or y >= H:
            return True
        return rows[y][x] == '#'

    for y in range(H):
        for x in range(W):
            if wall(x, y):
                continue
            x0, y0 = M + x * T, M + y * T
            d.rectangle([x0, y0, x0 + T - 1, y0 + T - 1], fill=(6, 26, 18))
            if wall(x, y - 1):
                d.line([x0, y0, x0 + T, y0], fill=G, width=2)
            if wall(x, y + 1):
                d.line([x0, y0 + T, x0 + T, y0 + T], fill=G, width=2)
            if wall(x - 1, y):
                d.line([x0, y0, x0, y0 + T], fill=G, width=2)
            if wall(x + 1, y):
                d.line([x0 + T, y0, x0 + T, y0 + T], fill=G, width=2)
    for door in m.get('doors', []):
        x0, y0 = M + door['x'] * T, M + door['y'] * T
        d.rectangle([x0 + 4, y0 + 4, x0 + T - 5, y0 + T - 5], outline=C, width=2)
    for sp in m.get('spawns', []):
        x0, y0 = M + sp['x'] * T, M + sp['y'] * T
        d.polygon([(x0 + T // 2, y0 + 3), (x0 + 3, y0 + T - 3),
                   (x0 + T - 3, y0 + T - 3)], fill=R)
    for ob in m.get('objects', []):
        x0, y0 = M + ob['x'] * T, M + ob['y'] * T
        d.rectangle([x0 + 5, y0 + 5, x0 + T - 6, y0 + T - 6], fill=Y)
    for mr in m.get('marines', []):
        x0, y0 = M + mr['x'] * T, M + mr['y'] * T
        d.rectangle([x0 + 3, y0 + 3, x0 + T - 4, y0 + T - 4], outline=B, width=2)
    for al in m.get('aliens', []):
        x0, y0 = M + al['x'] * T, M + al['y'] * T
        d.ellipse([x0 + 5, y0 + 5, x0 + T - 6, y0 + T - 6], fill=P)

    img = img.resize((img.width * 2, img.height * 2), Image.NEAREST)
    img.save(sys.argv[2])
    print('saved', sys.argv[2], img.size)


if __name__ == '__main__':
    main()
