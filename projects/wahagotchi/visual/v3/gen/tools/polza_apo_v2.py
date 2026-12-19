#!/usr/bin/env python3
"""Apothecary v2: stronger, loud medical cues for all 9 ranks."""
import base64, json, os, time, urllib.request, urllib.error
from concurrent.futures import ThreadPoolExecutor, as_completed
from collections import deque
from PIL import Image

KEY = os.environ.get('POLZA_API_KEY')
if not KEY:
    _env = os.path.join(os.environ.get('HERMES_HOME', os.path.expanduser('~/.hermes')), '.env')
    if os.path.isfile(_env):
        for l in open(_env, encoding='utf-8'):
            l = l.strip()
            if l.startswith('POLZA_API_KEY=') and '=' in l:
                KEY = l.split('=', 1)[1].strip().strip('"').strip("'")
                break
if not KEY:
    raise SystemExit('POLZA_API_KEY не задан: экспортируйте переменную или положите её в $HERMES_HOME/.env')
_HERE = os.path.dirname(os.path.abspath(__file__))
GEN_DIR = os.path.normpath(os.path.join(_HERE, '..'))            # visual/v3/gen
REPO_ROOT = os.path.normpath(os.path.join(_HERE, '..', '..', '..', '..'))
WORK = os.environ.get('WAH_GEN_WORK', os.path.expanduser('~/.cache/wahagotchi_gen'))
API = 'https://polza.ai/api/v1/media'
MODEL = 'google/gemini-nano-banana-3'
ROOT = WORK + '/polza_states78'
RAW = ROOT + '/raw_apo_v2'
GEN = GEN_DIR
BATCH_RAW = WORK + '/polza_batch/raw'
os.makedirs(RAW, exist_ok=True)
opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
RANKS = ['scout', 'devastator', 'stormtrooper', 'tactical', 'sergeant', 'terminator', 'sanguinary', 'dread_furioso', 'dread_librarian']
DREADS = {'dread_furioso', 'dread_librarian'}

def src_path(rank):
    if rank == 'scout': return GEN + '/ref/scout_ref.jpg'
    if rank == 'devastator': return GEN + '/ref/devastator_ref.jpg'
    return BATCH_RAW + '/base_' + rank + '.png'

def b64_file(path):
    raw = open(path, 'rb').read()
    mime = 'image/jpeg' if path.lower().endswith(('.jpg', '.jpeg')) else 'image/png'
    return 'data:%s;base64,%s' % (mime, base64.b64encode(raw).decode())

def prompt_for(rank):
    if rank in DREADS:
        return ('Edit this 16-bit pixel art sprite of a Dreadnought walker: turn it into an APOTHECARY Dreadnought. '
                'Keep the same walker chassis, colours, pose and thick 1-pixel dark outline, BUT clearly repaint one entire arm and its shoulder '
                'bright white with a bold red apothecary cross, and replace that arm with a huge silver medical narthecium arm showing '
                'big syringes and a drill; open a small chest access hatch with glowing amber diagnostic lights; add bright cold white-blue '
                'surgical lamps glowing above it. These medical details must be large and clearly visible. '
                'Solid flat neon green chroma background (#00FF00), 3:4 aspect ratio.')
    return ('Edit this 16-bit pixel art sprite: turn the warrior into an APOTHECARY (Space Marine medic) during treatment. '
            'Keep the same character, face/helmet, body pose, proportions and thick 1-pixel dark outline, BUT clearly repaint the entire arm '
            'and shoulder pad on the viewer right side pure white, with a bold bright red apothecary cross on the shoulder pad; replace that hand '
            'with a large silver narthecium gauntlet showing clear syringes and a drill; wrap a white bandage around the other upper arm; '
            'hang a small glass vial of dark red blood at the belt; add a bright cold white-blue surgical lamp glow behind the head. '
            'These medical details must be large and clearly visible. Solid flat neon green chroma background (#00FF00), 3:4 aspect ratio.')

def key_green(im):
    im = im.convert('RGBA'); px = im.load(); w, h = im.size
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if g > 100 and g - r > 50 and g - b > 50:
                px[x, y] = (0, 0, 0, 0)
    return im

def post(path, out):
    im = key_green(Image.open(path))
    bb = im.split()[-1].getbbox()
    if bb: im = im.crop(bb)
    w, h = im.size
    s = min(92.0 / w, 102.0 / h)
    nw, nh = max(1, round(w * s)), max(1, round(h * s))
    im = im.resize((nw, nh), Image.NEAREST)
    canvas = Image.new('RGBA', (96, 112), (0, 0, 0, 0))
    x = round(48 - nw / 2); y = 111 - nh
    x = max(0, min(96 - nw, x)); y = max(0, min(112 - nh, y))
    canvas.paste(im, (x, y), im)
    rgb = canvas.convert('RGB')
    q = rgb.quantize(colors=16, method=Image.MEDIANCUT, dither=Image.NONE).convert('RGBA')
    q.putalpha(canvas.split()[-1]); q.save(out)

def restore_lens(rank, state):
    if rank not in ('devastator', 'stormtrooper', 'tactical', 'sergeant', 'terminator'):
        return 0
    p = f'{GEN}/sprites/{rank}_{state}.png'
    im = Image.open(p).convert('RGBA'); w, h = im.size; px = im.load()
    seen = [[False] * w for _ in range(h)]; filled = 0
    for y in range(h):
        for x in range(w):
            if px[x, y][3] == 0 and not seen[y][x]:
                comp = []; dq = deque([(x, y)]); seen[y][x] = True; border = False
                while dq:
                    cx, cy = dq.popleft(); comp.append((cx, cy))
                    if cx in (0, w - 1) or cy in (0, h - 1): border = True
                    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                        nx, ny = cx + dx, cy + dy
                        if 0 <= nx < w and 0 <= ny < h and not seen[ny][nx] and px[nx, ny][3] == 0:
                            seen[ny][nx] = True; dq.append((nx, ny))
                if border: continue
                xs = [q[0] for q in comp]; ys = [q[1] for q in comp]
                if len(comp) <= 14 and 36 <= min(xs) and max(xs) <= 60 and 15 <= min(ys) and max(ys) <= 42:
                    for (qx, qy) in comp:
                        px[qx, qy] = (80, 150, 68, 255); filled += 1
    if filled: im.save(p)
    return filled

def gen(rank):
    key = f'{rank}_apothecary'
    rp = f'{RAW}/{key}.png'; jp = f'{RAW}/{key}.json'
    if os.path.exists(rp) and os.path.exists(jp):
        print('skip', key, flush=True); return key
    data = b64_file(src_path(rank))
    body = json.dumps({'model': MODEL, 'input': {
        'prompt': prompt_for(rank), 'aspect_ratio': '3:4', 'image_resolution': '1K',
        'output_format': 'png', 'images': [{'type': 'base64', 'data': data}]}, 'async': False}).encode()
    d = None; err = ''
    for i in range(3):
        try:
            req = urllib.request.Request(API, data=body, headers={'Authorization': 'Bearer ' + KEY, 'Content-Type': 'application/json'}, method='POST')
            d = json.loads(opener.open(req, timeout=300).read().decode()); break
        except urllib.error.HTTPError as e:
            err = f'HTTP {e.code} ' + e.read().decode('utf-8', 'replace')[:200]; print('retry', key, err, flush=True)
            if e.code in (429, 500, 502, 503, 504): time.sleep(10); continue
            break
        except Exception as e:
            err = str(e)[:150]; print('retry', key, err, flush=True); time.sleep(8)
    if not d:
        print('FAIL', key, err, flush=True); return None
    open(jp, 'w').write(json.dumps(d))
    item = d['data'][0]
    if item.get('url'):
        with opener.open(urllib.request.Request(item['url']), timeout=180) as r, open(rp, 'wb') as f:
            f.write(r.read())
    else:
        open(rp, 'wb').write(base64.b64decode(item['b64_json']))
    print('ok', key, (d.get('usage') or {}).get('cost_rub'), flush=True)
    return key

if __name__ == '__main__':
    with ThreadPoolExecutor(max_workers=4) as ex:
        futs = {ex.submit(gen, r): r for r in RANKS}
        for f in as_completed(futs):
            try: f.result()
            except Exception as e: print('ERR', futs[f], e, flush=True)
    for r in RANKS:
        rp = f'{RAW}/{r}_apothecary.png'
        if os.path.exists(rp):
            post(rp, f'{GEN}/sprites/{r}_apothecary.png')
            print(r, 'lens', restore_lens(r, 'apothecary'), flush=True)
    sc = 2; tw, th = 96 * sc, 112 * sc; pad = 6
    sheet = Image.new('RGB', (3 * tw + 4 * pad, 3 * th + 4 * pad), (18, 20, 22))
    for i, r in enumerate(RANKS):
        im = Image.open(f'{GEN}/sprites/{r}_apothecary.png').resize((tw, th), Image.NEAREST)
        box = Image.new('RGB', (tw, th), (10, 12, 10)); box.paste(im, (0, 0), im)
        sheet.paste(box, (pad + (i % 3) * (tw + pad), pad + (i // 3) * (th + pad)))
    sheet.save(WORK + '/state_apothecary_v2_3x3.png')
    print('sheet saved', sheet.size, flush=True)
    cost = 0.0
    for f in os.listdir(RAW):
        if f.endswith('.json'):
            try: cost += float((json.load(open(f'{RAW}/{f}')).get('usage') or {}).get('cost_rub', 0) or 0)
            except Exception: pass
    print('total_cost_v2', round(cost, 2), flush=True)
