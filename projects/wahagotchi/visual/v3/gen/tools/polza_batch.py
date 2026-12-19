#!/usr/bin/env python3
"""T-0066 batch: generate 7 base sprites + states for 8 ranks + 5 backgrounds via polza.ai (direct)."""
import base64, json, os, sys, time, urllib.request, urllib.error
from concurrent.futures import ThreadPoolExecutor, as_completed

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
ROOT = WORK + '/polza_batch'
RAW = ROOT + '/raw'
GEN = GEN_DIR
os.makedirs(RAW, exist_ok=True)
os.makedirs(GEN + '/sprites', exist_ok=True)
os.makedirs(GEN + '/bg', exist_ok=True)

opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
MODEL_GEN = 'openai/gpt-image-2.5-flare'
MODEL_EDIT = 'google/gemini-nano-banana-3'
STYLE_TAIL = 'Crisp GBA/SNES pixel art, visible square pixels, 16-colour palette, thick 1-pixel dark outline, solid flat neon green chroma key background (#00FF00), centered, 3:4 aspect ratio.'

BASE_PROMPTS = {
 'stormtrooper': '16-bit retro pixel art game sprite of a Warhammer 40,000 Blood Angels Assault Space Marine, full body, front-facing stance, crimson red power armor with bulky jump pack with twin turbine thrusters behind shoulders, bright yellow helmet with green visors, holding a bolt pistol in right hand and a red-and-steel chainsword pointed down in left hand. ' + STYLE_TAIL,
 'tactical': '16-bit retro pixel art game sprite of a Warhammer 40,000 Blood Angels Tactical Space Marine, full body, front-facing stance, full crimson red power armor with standard backpack and crimson red helmet with green visors, holding a black metallic bolter rifle across the chest with both hands. ' + STYLE_TAIL,
 'sergeant': '16-bit retro pixel art game sprite of a Warhammer 40,000 Blood Angels Space Marine Sergeant, full body, front-facing stance, crimson red power armor with gold shoulder trim, black shoulder pads, golden veteran helmet with green visors, holding a storm bolter in right hand and a glowing blue power sword pointed down in left hand. ' + STYLE_TAIL,
 'terminator': '16-bit retro pixel art game sprite of a Warhammer 40,000 Blood Angels Terminator Space Marine, full body, front-facing stance, bulky heavy crimson red Terminator armor with massive shoulder pads, white helmet with green eyes, holding a storm bolter in right hand and a large red power fist on left arm. ' + STYLE_TAIL,
 'sanguinary': '16-bit retro pixel art game sprite of a Warhammer 40,000 Blood Angels Sanguinary Guard, full body, front-facing stance, ornate golden armor, golden death mask helmet, white angelic jump-pack wings behind shoulders, holding a glowing blue power glaive. ' + STYLE_TAIL,
 'dread_furioso': '16-bit retro pixel art game sprite of a Warhammer 40,000 Blood Angels Furioso Dreadnought walker, full body, front-facing stance, bulky box-shaped crimson red armored sarcophagus with gold winged skull emblem and two massive mechanical power fists with blood talons. ' + STYLE_TAIL,
 'dread_librarian': '16-bit retro pixel art game sprite of a Warhammer 40,000 Blood Angels Librarian Dreadnought walker, full body, front-facing stance, bulky box-shaped crimson red and deep blue armored sarcophagus with psychic hood and glowing blue force halberd. ' + STYLE_TAIL,
}
BG_PROMPTS = {
 'bg_drop_bay': '16-bit retro pixel art background, dark gothic space marine launch bay interior, heavy steel mechanical servo-arms and chains hanging from the top corners, a dark launch platform in the center, dim red warning lights, dark atmospheric shadows, crisp GBA pixel art style, 1:1 square.',
 'bg_forge': '16-bit retro pixel art background, dark Warhammer 40k techmarine forge and apothecarion chamber, glowing red furnace embers and gothic steel pillars on the edges, dark clean floor in the center for a character sprite, dim moody lighting, crisp GBA pixel art style, 1:1 square.',
 'bg_chapel': '16-bit retro pixel art background, dark gothic Warhammer 40k Blood Angels chapel sanctuary, stained glass window with angel wings high in the background, flickering candles on stone altars on the sides, a beam of dim golden light falling into the dark center, crisp GBA pixel art style, 1:1 square.',
 'bg_cogitator': '16-bit retro pixel art background, close-up of a dark grimdark Warhammer 40k gothic cogitator terminal frame, brass skulls, rivets, and green wiring along the outer border, very dark almost black screen glass in the center for readable text and item grids, crisp GBA pixel art style, 1:1 square.',
 'bg_space_hulk': '16-bit retro pixel art background, deep dark space with a massive derelict gothic Space Hulk ship wreck floating in purple-black warp nebula, distant stars, dark center area for a drop pod sprite and timer, crisp GBA pixel art style, 1:1 square.',
}
STATE_PROMPTS = {
 'repair': 'Edit this 16-bit pixel art sprite: one shoulder plate removed, showing dark mechanical inner workings with steel ribs; in the right hand a welding torch with a bright white-yellow flame, in the left hand a steel forge hammer; bright welding spark pixels at the shoulder; keep the same character, stance basis, proportions, palette, 1-pixel dark outline and solid neon green background (#00FF00).',
 'pray': 'Edit this 16-bit pixel art sprite: the warrior kneels on one knee, head bowed, thin golden halo ring above the helmet, sword point down in front, keep the same character, armour, palette, 1-pixel dark outline and solid neon green background (#00FF00).',
 'thirst': 'Edit this 16-bit pixel art sprite: aggressive hunched stance, crimson-red glowing lenses, dark red blood spatter on chest plate and gauntlet, small blood drops falling, keep the exact same character, palette, 1-pixel dark outline and solid neon green background (#00FF00).',
 'rage': 'Edit this 16-bit pixel art sprite: repaint all red armor plates into charcoal black (#222222) with bright red X saltire crosses on the chest and shoulder pad, glowing red eyes, keep the exact same pose, proportions, 1-pixel dark outline, and solid neon green background (#00FF00).',
 'wounded': 'Edit this 16-bit pixel art sprite: heavy battle damage — a crushed deformed shoulder pad and a deep crack in the chest plate with dark red blood flowing out and dripping down; hunched posture leaning forward on one knee; blue electrical sparks at the shoulder; keep the exact same character, palette, 1-pixel dark outline and solid neon green background (#00FF00).',
}
RANKS_EDIT = ['devastator', 'stormtrooper', 'tactical', 'sergeant', 'terminator', 'sanguinary', 'dread_furioso', 'dread_librarian']
STATES = ['repair', 'pray', 'thirst', 'rage', 'wounded']

def b64_file(path):
    raw = open(path, 'rb').read()
    mime = 'image/jpeg' if path.lower().endswith(('.jpg', '.jpeg')) else 'image/png'
    return 'data:%s;base64,%s' % (mime, base64.b64encode(raw).decode())

def api(model, prompt, aspect='3:4', res='1K', images=None):
    inp = {'prompt': prompt, 'aspect_ratio': aspect, 'image_resolution': res, 'output_format': 'png'}
    if images:
        inp['images'] = images
    body = json.dumps({'model': model, 'input': inp, 'async': False}).encode()
    for attempt in range(4):
        try:
            req = urllib.request.Request(API, data=body, headers={'Authorization': 'Bearer ' + KEY, 'Content-Type': 'application/json'}, method='POST')
            with opener.open(req, timeout=300) as r:
                return json.loads(r.read().decode())
        except urllib.error.HTTPError as e:
            txt = e.read().decode('utf-8', 'replace')[:300]
            print('HTTP', e.code, model, txt, flush=True)
            if e.code in (429, 500, 502, 503, 504):
                time.sleep(10); continue
            raise
        except Exception as e:
            print('ERR', type(e).__name__, str(e)[:200], flush=True); time.sleep(8)
    raise RuntimeError('api failed')

def save_result(key, d):
    open(f'{RAW}/{key}.json', 'w').write(json.dumps(d))
    item = d.get('data', [{}])[0]
    if item.get('url'):
        path = f'{RAW}/{key}.png'
        req = urllib.request.Request(item['url'])
        with opener.open(req, timeout=120) as r, open(path, 'wb') as f:
            f.write(r.read())
        return path
    if item.get('b64_json'):
        path = f'{RAW}/{key}.png'
        open(path, 'wb').write(base64.b64decode(item['b64_json']))
        return path
    raise RuntimeError('no image in response')

def make_base(key):
    d = api(MODEL_GEN, BASE_PROMPTS[key], aspect='3:4', res='1K')
    return key, save_result('base_' + key, d)

def make_state(rank, state, base_path):
    d = api(MODEL_EDIT, STATE_PROMPTS[state], aspect='3:4', res='1K', images=[{'type': 'base64', 'data': b64_file(base_path)}])
    return f'{rank}_{state}', save_result(f'{rank}_{state}', d)

def make_bg(key):
    d = api(MODEL_GEN, BG_PROMPTS[key], aspect='1:1', res='1K')
    return key, save_result(key, d)

def main():
    started = time.time()
    # reference bases we already have
    refs = {
        'devastator': GEN + '/ref/devastator_ref.jpg',
        'scout': GEN + '/ref/scout_ref.jpg',
    }
    results = {'bases': {}, 'states': {}, 'bg': {}, 'errors': []}
    # 1) bases (7 new)
    with ThreadPoolExecutor(max_workers=3) as ex:
        futs = {ex.submit(make_base, k): k for k in BASE_PROMPTS}
        for f in as_completed(futs):
            k = futs[f]
            try:
                kk, path = f.result(); results['bases'][kk] = path; print('base', kk, os.path.basename(path), flush=True)
            except Exception as e:
                results['errors'].append('base ' + k + ': ' + str(e)); print('FAIL base', k, e, flush=True)
    bases = dict(refs); bases.update(results['bases'])
    # 2) states edit
    tasks = []
    for rank in RANKS_EDIT:
        if rank not in bases: continue
        for st in STATES:
            tasks.append((rank, st, bases[rank]))
    # scout repair/wounded regenerate with new prompts
    for st in ('repair', 'wounded'):
        tasks.append(('scout', st, refs['scout']))
    with ThreadPoolExecutor(max_workers=4) as ex:
        futs = {ex.submit(make_state, r, s, p): (r, s) for r, s, p in tasks}
        for f in as_completed(futs):
            r, s = futs[f]
            try:
                key, path = f.result(); results['states'][key] = path; print('state', key, os.path.basename(path), flush=True)
            except Exception as e:
                results['errors'].append(f'state {r}_{s}: {e}'); print('FAIL state', r, s, e, flush=True)
    # 3) remaining backgrounds
    with ThreadPoolExecutor(max_workers=3) as ex:
        futs = {ex.submit(make_bg, k): k for k in BG_PROMPTS}
        for f in as_completed(futs):
            k = futs[f]
            try:
                kk, path = f.result(); results['bg'][kk] = path; print('bg', kk, os.path.basename(path), flush=True)
            except Exception as e:
                results['errors'].append('bg ' + k + ': ' + str(e)); print('FAIL bg', k, e, flush=True)
    results['elapsed_s'] = round(time.time() - started, 1)
    json.dump(results, open(ROOT + '/batch_results.json', 'w'), indent=1)
    print('DONE', results['elapsed_s'], 's; errors:', len(results['errors']), flush=True)

if __name__ == '__main__':
    main()
