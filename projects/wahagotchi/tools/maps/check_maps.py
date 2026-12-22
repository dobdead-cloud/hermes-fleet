#!/usr/bin/env python3
"""T-0081: проверка maps/*.map.json — сетка, границы, обязательные поля."""
import glob
import json
import os
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
bad = 0
files = sorted(glob.glob(os.path.join(ROOT, 'maps', '*.map.json')))
for f in files:
    m = json.load(open(f))
    errs = []
    if m['width'] <= 0 or m['height'] <= 0 or m['width'] * m['height'] > 7500:
        errs.append('size %dx%d' % (m['width'], m['height']))
    if len(m['rows']) != m['height']:
        errs.append('rows %d != H %d' % (len(m['rows']), m['height']))
    for i, r in enumerate(m['rows']):
        if len(r) != m['width']:
            errs.append('row %d len %d' % (i, len(r)))
            break
    for key in ('doors', 'spawns', 'zones', 'marines', 'objects', 'aliens'):
        for it in m.get(key, []):
            if not (-1 <= it['x'] < m['width'] and -1 <= it['y'] < m['height']):
                errs.append('%s out of bounds (%d,%d)' % (key, it['x'], it['y']))
    if not any(ch == '.' for r in m['rows'] for ch in r):
        errs.append('no floor tiles')
    if errs:
        bad += 1
        print('FAIL', m['id'], '; '.join(errs))
print('maps=%d bad=%d' % (len(files), bad))
sys.exit(1 if bad else 0)
