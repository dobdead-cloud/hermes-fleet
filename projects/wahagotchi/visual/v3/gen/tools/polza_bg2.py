#!/usr/bin/env python3
"""Wave-2 backgrounds for Wahagotchi: title, radar, results, memorial, apothecary, chalice."""
import base64, json, os, time, urllib.request, urllib.error
from concurrent.futures import ThreadPoolExecutor, as_completed
from PIL import Image, ImageEnhance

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
MODEL = 'openai/gpt-image-2.5-flare'
ROOT = WORK + '/polza_bg2'
RAW = ROOT + '/raw'
GEN = GEN_DIR + '/bg'
os.makedirs(RAW, exist_ok=True); os.makedirs(GEN, exist_ok=True)
opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))

PROMPTS = {
 'bg_title': ('16-bit retro pixel art title screen background, dark gothic Warhammer 40k Blood Angels battle-barge sanctuary: '
              'a huge ornate circular rose window high on the back wall with a glowing golden winged angel silhouette holding a crimson blood chalice, '
              'deep starfield night sky behind the stained glass, tall stone gothic arches and candle sconces on the sides, '
              'cold green cogitator glow and warm red-gold highlights, dark empty stone floor and dark clean centre area for title text, '
              'NO banners, NO flags, NO double-headed eagle, NO aquila, NO text, crisp GBA pixel art style, 1:1 square.'),
 'bg_radar': ('16-bit retro pixel art background, dark gothic Warhammer 40k brass and iron cogitator console, '
              'ornate riveted frame with small skulls and cables around the outer edges, a large round black glass screen with faint dark-green phosphor glow precisely centered, '
              'NO grid, NO radar lines, NO blips, NO text, dark corners, crisp GBA pixel art style, 1:1 square.'),
 'bg_results': ('16-bit retro pixel art background, dark gothic Warhammer 40k tactical data-slate and astropathic star-map table: '
                'aged dark metal and parchment map of a sector with faint red route lines on the outer edges, '
                'red wax purity seals and brass corners in the corners, a flickering candle, '
                'very dark clean central area for result text, NO text, NO legible letters, crisp GBA pixel art style, 1:1 square.'),
 'bg_memorial': ('16-bit retro pixel art background, dark gothic Warhammer 40k memorial crypt wall: '
                 'rows of blank brass memorial plaques and stone niches on both sides, tall flickering candles on iron stands, deep shadows, '
                 'a dark empty central stone wall panel for names, NO legible text, crisp GBA pixel art style, 1:1 square.'),
 'bg_apothecary': ('16-bit retro pixel art background, dark gothic Warhammer 40k Space Marine apothecarion med-bay: '
                   'pale marble arches and steel gothic ribs, glass racks of blood vials and medical servo-arms on the sides, '
                   'dim clean pale white-green surgical light from above, dark clean floor in the centre for a character sprite, '
                   'NO text, crisp GBA pixel art style, 1:1 square.'),
 'bg_chalice': ('16-bit retro pixel art background, dark gothic Warhammer 40k Blood Angels reliquary: '
                'a great ornate golden blood chalice on a stone altar high in the background, deep crimson stained glass with angel wings, '
                'votive candles, gothic columns on the sides, dark central aisle for a character sprite, '
                'NO flags, NO banners, NO aquila, NO text, crisp GBA pixel art style, 1:1 square.'),
}

def gen(name):
    jpath = f'{ROOT}/{name}.json'; rpath = f'{RAW}/{name}.png'
    if os.path.exists(jpath) and os.path.exists(rpath):
        print('skip', name, flush=True); return name
    prompt = PROMPTS[name]
    body = json.dumps({'model': MODEL, 'input': {'prompt': prompt, 'aspect_ratio': '1:1',
            'image_resolution': '1K', 'output_format': 'png'}, 'async': False}).encode()
    d = None; err = ''
    for i in range(3):
        try:
            req = urllib.request.Request(API, data=body, headers={'Authorization': 'Bearer ' + KEY, 'Content-Type': 'application/json'}, method='POST')
            d = json.loads(opener.open(req, timeout=300).read().decode()); break
        except urllib.error.HTTPError as e:
            err = f'HTTP {e.code} ' + e.read().decode('utf-8', 'replace')[:200]
            print('retry', name, err, flush=True)
            if e.code in (429, 500, 502, 503, 504): time.sleep(10); continue
            break
        except Exception as e:
            err = str(e)[:150]; print('retry', name, err, flush=True); time.sleep(8)
    if not d:
        print('FAIL', name, err, flush=True); return None
    open(jpath, 'w').write(json.dumps(d))
    item = d['data'][0]
    url = item.get('url')
    if url:
        with opener.open(urllib.request.Request(url), timeout=180) as r, open(rpath, 'wb') as f:
            f.write(r.read())
    elif item.get('b64_json'):
        open(rpath, 'wb').write(base64.b64decode(item['b64_json']))
    else:
        print('FAIL no image', name, flush=True); return None
    im = Image.open(rpath).convert('RGB').resize((240, 240), Image.NEAREST)
    im = ImageEnhance.Brightness(im).enhance(0.65)
    im.save(f'{GEN}/{name}.png')
    print('ok', name, (d.get('usage') or {}).get('cost_rub'), flush=True)
    return name

if __name__ == '__main__':
    with ThreadPoolExecutor(max_workers=3) as ex:
        futs = {ex.submit(gen, n): n for n in PROMPTS}
        for f in as_completed(futs):
            try: f.result()
            except Exception as e: print('ERR', futs[f], e, flush=True)

    # contact sheet 3x2
    names = list(PROMPTS)
    sheet = Image.new('RGB', (3 * 240 + 4 * 8, 2 * 240 + 3 * 8), (18, 20, 22))
    for i, n in enumerate(names):
        p = f'{GEN}/{n}.png'
        if os.path.exists(p):
            sheet.paste(Image.open(p), (8 + (i % 3) * 248, 8 + (i // 3) * 248))
    out = WORK + '/bg_wave2_sheet.png'
    sheet.save(out)
    print('sheet', out, sheet.size)

    cost = 0.0
    for n in names:
        jp = f'{ROOT}/{n}.json'
        if os.path.exists(jp):
            try: cost += float((json.load(open(jp)).get('usage') or {}).get('cost_rub', 0) or 0)
            except Exception: pass
    print('total_cost', round(cost, 2))
