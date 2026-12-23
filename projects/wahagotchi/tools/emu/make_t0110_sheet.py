"""T-0110: контактный лист «миссия до/после + без рамки» (x3 NEAREST).

Вход: build/emu_shots_t0110_before/, build/emu_shots_t0110_after/ (BMP из
`wahagotchi_emu --selftest --shots DIR`).
Выход: visual/t0110/t0110_sheet.png (2x2) + одиночные png.
"""
from PIL import Image

BEFORE = 'build/emu_shots_t0110_before'
AFTER = 'build/emu_shots_t0110_after'
SC = 3
W = H = 240

items = [
    (BEFORE + '/157_t0105_hud_goals.bmp', 'до: карта 15x15, без рамки'),
    (AFTER + '/157_t0105_hud_goals.bmp', 'после: рамка + зум 19 px'),
    (AFTER + '/195_t0110_mission_frame.bmp', 'миссия t110: окно прозрачно, HUD поверх'),
    (AFTER + '/196_t0110_bridge_noframe.bmp', 'Мостик: рамки нет'),
]
sheet = Image.new('RGB', (2 * W * SC, 2 * H * SC), (0, 0, 0))
for idx, (path, _) in enumerate(items):
    im = Image.open(path).convert('RGB').resize((W * SC, H * SC), Image.NEAREST)
    r, c = divmod(idx, 2)
    sheet.paste(im, (c * W * SC, r * H * SC))
sheet.save('visual/t0110/t0110_sheet.png')

# одиночные кадры (x3)
for src, dst in [
    (AFTER + '/157_t0105_hud_goals.bmp', 'visual/t0110/t0110_mission_after.png'),
    (BEFORE + '/157_t0105_hud_goals.bmp', 'visual/t0110/t0110_mission_before.png'),
    (AFTER + '/195_t0110_mission_frame.bmp', 'visual/t0110/t0110_mission_t110.png'),
]:
    Image.open(src).convert('RGB').resize((W * SC, H * SC), Image.NEAREST).save(dst)
print('ok: visual/t0110/t0110_sheet.png', sheet.size)
