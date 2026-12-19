#!/usr/bin/env python3
"""Apothecary v3: fix weak cells (scout, sanguinary, dread_librarian)."""
import base64, json, os, time, urllib.request, urllib.error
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
ROOT = WORK + '/polza_states78/raw_apo_v3'
GEN = GEN_DIR
BATCH_RAW = WORK + '/polza_batch/raw'
os.makedirs(ROOT, exist_ok=True)
opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))

PROMPTS = {
 'scout': ('Edit this 16-bit pixel art sprite of a bare-headed Scout: turn him into an APOTHECARY medic. '
           'Keep his bare face, slim build, pose and thick dark outline. Paint the whole arm and shoulder pad on the viewer right side '
           'bright white with a BIG bold red cross; put a huge silver narthecium gauntlet with syringes and a drill on that arm, '
           'held up clearly at chest height; wrap a thick white bandage around the other arm and make it very visible; '
           'a white medical canister with a red drop hangs at the belt; bright cold white-blue surgical lamp glow behind the head. '
           'Medical details must be BIG and unmistakable. Solid flat neon green chroma background (#00FF00), 3:4 aspect ratio.'),
 'sanguinary': ('Edit this 16-bit pixel art sprite of a golden winged Sanguinary Guard: turn him into an APOTHECARY. '
                'Keep golden armour, death mask, feathered white wings, pose and thick outline. IMPORTANT: on the viewer right side, '
                'place a BIG bright WHITE apothecary shoulder plate marked with a large bold RED cross over the wing base; '
                'paint that whole arm white; hold a huge silver narthecium with syringes and a drill up at chest height; '
                'add a white bandage with a red blood spot across the chest; bright cold blue-white surgical lamp halo above the head. '
                'Medical details must be bigger and clearer than the wing edge and unmistakable. '
                'Solid flat neon green chroma background (#00FF00), 3:4 aspect ratio.'),
 'dread_librarian': ('Edit this 16-bit pixel art sprite of a blue-red Librarian Dreadnought: turn it into an APOTHECARY Dreadnought. '
                     'Keep blue hood and chassis, pose and thick dark outline. Paint the ENTIRE arm and shoulder on the viewer right side '
                     'bright WHITE with a BIG bold RED cross (the cross must be clearly visible); replace that arm with a huge silver medical '
                     'narthecium arm with syringes and a drill; add glowing amber diagnostic panels on the chest and bright cold white-blue '
                     'surgical lamps above; add bright white medical tanks on the back. Medical details must be large and unmistakable. '
                     'Solid flat neon green chroma background (#00FF00), 3:4 aspect ratio.'),
}

def src_path(rank):
    if rank == 'scout': return GEN + '/ref/scout_ref.jpg'
    return BATCH_RAW + '/base_' + rank + '.png'

def b64_file(path):
    raw = open(path, 'rb').read()
    mime = 'image/jpeg' if path.lower().endswith(('.jpg', '.jpeg')) else 'image/png'
    return 'data:%s;base64,%s' % (mime, base64.b64encode(raw).decode())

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

for rank, prompt in PROMPTS.items():
    key = f'{rank}_apothecary'
    rp = f'{ROOT}/{key}.png'; jp = f'{ROOT}/{key}.json'
    if not os.path.exists(rp):
        body = json.dumps({'model': MODEL, 'input': {'prompt': prompt, 'aspect_ratio': '3:4', 'image_resolution': '1K',
                'output_format': 'png', 'images': [{'type': 'base64', 'data': b64_file(src_path(rank))}]}, 'async': False}).encode()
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
            print('FAIL', key, err, flush=True); continue
        open(jp, 'w').write(json.dumps(d))
        item = d['data'][0]
        if item.get('url'):
            with opener.open(urllib.request.Request(item['url']), timeout=180) as r, open(rp, 'wb') as f:
                f.write(r.read())
        else:
            open(rp, 'wb').write(base64.b64decode(item['b64_json']))
        print('ok', key, (d.get('usage') or {}).get('cost_rub'), flush=True)
    post(rp, f'{GEN}/sprites/{key}.png')

# 3x3 sheet updated
RANKS = ['scout', 'devastator', 'stormtrooper', 'tactical', 'sergeant', 'terminator', 'sanguinary', 'dread_furioso', 'dread_librarian']
sc = 2; tw, th = 96 * sc, 112 * sc; pad = 6
sheet = Image.new('RGB', (3 * tw + 4 * pad, 3 * th + 4 * pad), (18, 20, 22))
for i, r in enumerate(RANKS):
    im = Image.open(f'{GEN}/sprites/{r}_apothecary.png').resize((tw, th), Image.NEAREST)
    box = Image.new('RGB', (tw, th), (10, 12, 10)); box.paste(im, (0, 0), im)
    sheet.paste(box, (pad + (i % 3) * (tw + pad), pad + (i // 3) * (th + pad)))
sheet.save(WORK + '/state_apothecary_v3_3x3.png')
print('sheet saved', flush=True)
