#!/usr/bin/env python3
"""Generate AI frame-2 for all 54 sprites (effect layers), from upscaled processed sprites."""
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
STATES = ['calm', 'repair', 'pray', 'thirst', 'rage', 'wounded']
DREADS = {'dread_furioso', 'dread_librarian'}

def cue_for(rank, state):
    if state == 'calm':
        if rank in DREADS:
            return ('the exhaust vents on the back puff a small puff of grey smoke, and the visor lenses glow brighter with a soft green bloom; '
                    'nothing else moves.')
        if rank == 'scout':
            return 'the chest and shoulders rise slightly as he inhales (about 1 pixel at sprite scale), and his eyes glint brighter; nothing else moves.'
        return ('the chest plate and shoulder pads rise slightly as he inhales (about 1 pixel at sprite scale); '
                'the green visor lenses glow brighter with a soft green bloom around them; nothing else moves.')
    if state == 'repair':
        return ('BIG bright welding sparks: a large blazing white-yellow torch flame at the welding torch and a thick shower of bold yellow-orange sparks '
                'flying out to both sides (each spark 2-4 pixels at sprite scale), with a strong hot glow lighting the shoulder; '
                'the figure, arms and pose stay unchanged.')
    if state == 'pray':
        return ('the golden halo above his head blazes much brighter: a bold wide golden ring with shining rays of light shooting outward '
                '(rays up to a quarter of the sprite height), bright golden glow; the figure, arms and pose stay unchanged.')
    if state == 'thirst':
        return ('BIG bold blood: thick dark-crimson streams pouring from his mouth and chin, large blood drops (2-4 pixels at sprite scale) '
                'flying and hanging in the air around his hands and weapon, blood dripping off both gauntlets and the blade tip, '
                'and his eye lenses blazing brighter red; the body, pose and armour stay unchanged.')
    if state == 'rage':
        return ('the red X crosses on the chest and shoulder pads and the eye lenses blaze much brighter with a strong red glow/bloom '
                'spreading around them; the figure, pose and armour stay unchanged.')
    if state == 'wounded':
        return ('BIG bold battle damage effects: thick dark blood pours from the chest wound and drips down in large drops (2-4 pixels) '
                'falling in the air, the blue-white electrical sparks on the crushed shoulder flare bigger and brighter, chest heaves; '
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
    only = sys.argv[1:]
    if only:
        pairs = [(r, s) for r, s in pairs if f'{r}_{s}' in only]
    with ThreadPoolExecutor(max_workers=4) as ex:
        list(ex.map(lambda p: gen(*p), pairs))
    print('ALL DONE', flush=True)
