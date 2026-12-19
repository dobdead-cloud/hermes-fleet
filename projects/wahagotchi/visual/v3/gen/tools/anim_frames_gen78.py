#!/usr/bin/env python3
"""Generate AI frame-2 for the 18 new sprites (apothecary, chalice)."""
import base64, json, os, sys, time, urllib.request, urllib.error
from concurrent.futures import ThreadPoolExecutor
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
opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
GEN = GEN_DIR
OUT = WORK + '/polza_anim'
RAW = OUT + '/frames/raw'
os.makedirs(RAW, exist_ok=True)
RANKS = ['scout', 'devastator', 'stormtrooper', 'tactical', 'sergeant', 'terminator', 'sanguinary', 'dread_furioso', 'dread_librarian']
STATES = ['apothecary', 'chalice']
DREADS = {'dread_furioso', 'dread_librarian'}

def cue_for(rank, state):
    if state == 'apothecary':
        return ('BIG bright medical glow: the white surgical lamp orb above the shoulder emits a bold wide cold white-blue halo and rays, '
                'the glass blood vial glows bright red, and the silver syringes and drill glint with sharp white highlights and small bright sparkles; '
                'the figure, arms and pose stay unchanged.')
    if state == 'chalice':
        return ('BIG bold blood: the dark crimson blood inside the golden chalice glows brighter with bright red highlights and a strong golden-red bloom; '
                'large dark-red drops (2-4 pixels at sprite scale) drip and hang from the chalice rim and fall in the air; '
                'the figure, pose and armour stay unchanged.')
    return 'nothing else moves.'

def make_ref(rank, state):
    spr = Image.open(f'{GEN}/sprites/{rank}_{state}.png').convert('RGBA')
    bg = Image.new('RGBA', (96, 112), (0, 255, 0, 255)); bg.paste(spr, (0, 0), spr)
    ups = bg.convert('RGB').resize((768, 896), Image.NEAREST)
    canvas = Image.new('RGB', (768, 1024), (0, 255, 0)); canvas.paste(ups, (0, 64))
    return canvas

def gen(rank, state):
    if os.path.exists(f'{RAW}/{rank}_{state}.json') and os.path.exists(f'{RAW}/{rank}_{state}.png'):
        print('skip', rank, state, flush=True); return
    refp = f'{RAW}/{rank}_{state}_ref.png'
    make_ref(rank, state).save(refp)
    data = 'data:image/png;base64,' + base64.b64encode(open(refp, 'rb').read()).decode()
    prompt = ('Frame 2 of 2 of a looping 16-bit pixel-art sprite animation (' + state + ' state). '
              'Keep the SAME camera, SAME framing, SAME scale and exact same pixel position: the whole figure stays fully visible with identical margins. '
              'Do NOT zoom, do NOT crop, do NOT rescale, do NOT redraw the character. Change ONLY: ' + cue_for(rank, state) + ' '
              'Keep the same character, pose, silhouette, armour, weapon, proportions, colours, palette, thick 1-pixel dark outline and flat neon green background (#00FF00). '
              'No new elements except the described effect, no text.')
    body = json.dumps({'model': 'google/gemini-nano-banana-3', 'input': {'prompt': prompt, 'aspect_ratio': '3:4',
            'image_resolution': '1K', 'output_format': 'png', 'images': [{'type': 'base64', 'data': data}]}, 'async': False}).encode()
    d = None; err = ''
    for i in range(4):
        try:
            req = urllib.request.Request('https://polza.ai/api/v1/media', data=body,
                headers={'Authorization': 'Bearer ' + KEY, 'Content-Type': 'application/json'}, method='POST')
            d = json.loads(opener.open(req, timeout=300).read().decode()); break
        except urllib.error.HTTPError as e:
            err = f'HTTP {e.code} ' + e.read().decode('utf-8', 'replace')[:200]
            print('retry', rank, state, err, flush=True); time.sleep(10)
        except Exception as e:
            err = str(e)[:150]; print('retry', rank, state, err, flush=True); time.sleep(8)
    if not d:
        print('FAIL', rank, state, err, flush=True); return
    open(f'{RAW}/{rank}_{state}.json', 'w').write(json.dumps(d))
    with opener.open(urllib.request.Request(d['data'][0]['url']), timeout=180) as r, open(f'{RAW}/{rank}_{state}.png', 'wb') as f:
        f.write(r.read())
    print('ok', rank, state, (d.get('usage') or {}).get('cost_rub'), flush=True)

if __name__ == '__main__':
    pairs = [(r, s) for r in RANKS for s in STATES]
    with ThreadPoolExecutor(max_workers=4) as ex:
        list(ex.map(lambda p: gen(*p), pairs))
    print('ALL DONE', flush=True)
