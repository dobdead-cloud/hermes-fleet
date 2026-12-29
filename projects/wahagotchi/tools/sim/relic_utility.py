#!/usr/bin/env python3
"""T-0122: полезность реликвий — дельта к базе на типовых сутках.

Модель зеркалит числа ядра C99 (`core/*.c`), а не переписывает их «на глаз»:
  - пассив: +1 TH/60 мин ×(1+0.05·ранг) (tick.c), перелив +1 RG/4 ч (25 сот/ч);
  - вылазка 2 мин: фраг +0.05 TH, прорыв +2 TH/+2 RG, парирование +1 TH,
    промах +0.5 TH/+1 RG, штраф-промах в пустоту +10 heat (combat.c);
  - XP: фраг 2 + бонус 40 (radar.h), миссия 25/50/80/120/170/250 (mapmission.c),
    патруль floor(фраги·(12+3·ранг)·0.5 + 40·h) (patrol.c), Приказ 40 XP;
  - патруль 3 ч: TH +12, RG +3 (T-0117), шанс реликвии 15%;
  - Молитва 6 ч: TH→0, RG −5 (game.c: WAH_PRAYER_RG_RELIEF_6), таймер 21600 с;
  - лечение 90 HP = 540 с, ремонт 60 AR = 360 с (60 с на 10 ед., потолок 1 ч);
  - Дредноут 75% (+бонусы), Рота: шанс 75−resist (curse.c);
  - крит: окно crit_ms/яркое окно блипа (fade 1800 мс, яркая половина 50%);
  - тусклая цель 50% попадания, DIM_NO_MISS → 100%; промах в пустоту без урона;
  - оружие/нагрев/охлаждение: g_weapons[] (combat.c), охлаждение раз в оборот луча
    (radar.c do_cooling), heat растёт на shot*heat + промах в пустоту 10;
  - HP 100+2·(ур−1) (Скаут), AR 40/100 +2·(ур−1), осколок/плита +плоско/процентно;
  - таймеры процедур: ×(100+pct)/100, шанс мгновенного завершения — отдельно.

Сутки: «типовые» (2 вылазки 2 мин, 1 миссия, патруль 3 ч, лечение, ремонт,
Молитва 6 ч, пассив 24 ч), «активный» (4 вылазки, 2 лечения/ремонта),
«сутки без боя» (только пассив и Приказ дня).

Запуск:
  python3 tools/sim/relic_utility.py            # таблицы по типовым суткам
  python3 tools/sim/relic_utility.py --selftest # проверки модели (fails=0)
  python3 tools/sim/relic_utility.py --json build/relic_utility.json
"""
from __future__ import annotations

import argparse
import json
import math
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent  # projects/wahagotchi
RELICS_JSON = ROOT / "tools" / "content" / "relics.json"

# --- константы ядра -------------------------------------------------------
# g_weapons[] core/combat.c: damage, shots, heat, cooling, crit_ms, jam_clear
WEAPONS = {
    0: (20, 1, 8, 12, 225, 3),
    4: (24, 1, 10, 10, 280, 3),
    6: (28, 1, 8, 12, 300, 3),
}
RANKS = [("Скаут", 0, 1), ("Сержант", 4, 23), ("Гвардия", 6, 33)]
SORTIE_MS = 120000
BEAM_MS = 5000
FADE_MS = 1800
BRIGHT_PCT = 50
RELOAD_MS = 2300
AMMO_MAX = 30  # WAH_W_BOLTER
SPAWN_PER_2M = 30  # 1 с + шаг 4 с (radar.h)
XP_FRAG = 2
SORTIE_BONUS = 40
MISSION_XP = 80  # средняя по 25/50/80/120/170/250
PATROL_H = 3
PATROL_TH = 12
PATROL_RG = 3
PATROL_RELIC_PCT = 15
MISSION_RELIC_PCT = 15
DAY_ORDER_XP = 40
AWARD_REL_PCT = 5
PASSIVE_TH_H = 1.0
SPILL_RG_DAY = 6.0
PRAYER_SEC = 6 * 3600
PRAYER_RELIEF = 5
PRAYER_RELIEF_12 = 12
HEAL_HP, REPAIR_AR = 90, 60
DREAD_BASE = 75
FALL_BASE = 75
# средний урон прорыва к центру по смеси врагов (simulate.py: 45/20/15/20)
BREACH_DMG = 15 * 0.45 + 12 * 0.20 + 18 * 0.15 + 10 * 0.20  # 13.85
SINGLE_SHARE = 0.45
# средний HP врага по той же смеси (30/50/25/25)
AVG_ENEMY_HP = 30 * 0.45 + 50 * 0.20 + 25 * 0.15 + 25 * 0.20  # 31.75
SORTIE_FRAGS = 24  # ~30 блипов × доля убитых
BREACHES, PARRIES, MISSES = 3, 1, 5
REACTION_SIGMA_MS = 180.0  # разброс реакции на парирование, мс

SCENARIOS = {
    "typical": dict(sorties=2, mission=1, patrol=1, heal=1, repair=1, prayer=1, order=1),
    "active": dict(sorties=4, mission=1, patrol=1, heal=2, repair=2, prayer=1, order=1),
    "nocalm": dict(sorties=0, mission=0, patrol=0, heal=0, repair=0, prayer=1, order=1),
}

VERDICT = [(2.0, "шум"), (10.0, "заметно"), (15.0, "ощутимо"), (1e9, "имба")]


def verdict(pct: float) -> str:
    a = abs(pct)
    for lim, name in VERDICT:
        if a < lim:
            return name
    return "имба"


def load_relics():
    r = json.loads(RELICS_JSON.read_text(encoding="utf-8"))
    return [{"idx": i, **x, "params": {k: int(v) for k, v in x.get("params", {}).items()}}
            for i, x in enumerate(r)]


def rank_base_hp_ar(rank, level):
    hp = 100 + 2 * (level - 1)
    ar = (40 if rank == 0 else 100) + 2 * (level - 1)
    return hp, ar


def erf(x: float) -> float:
    return math.erf(x)


def pct_ceil(base: int, pct: int) -> int:
    """Как в core: для положительного pct округление вверх (combat.c crit/cooling)."""
    if pct > 0:
        return (base * (100 + pct) + 99) // 100
    return base * (100 + pct) // 100


def evaluate(rank: int, level: int, sc: dict, mods: dict) -> dict:
    """Метрики суток при наборе модификаторов mods (ключи relics.json)."""
    g = lambda k, d=0: mods.get(k, d)
    dmg_base, shots_per_volley, heat_v, cool_v, crit_ms, _jam = WEAPONS[rank]

    # --- бары
    hp = 100 + 2 * (level - 1)
    ar = (40 if rank == 0 else 100) + 2 * (level - 1)
    hp += g("hp_max_bonus")
    ar += g("armor_max_bonus")
    if g("hp_max_pct"):
        hp = -(-hp * (100 + g("hp_max_pct")) // 100)
    if g("armor_max_pct"):
        ar = -(-ar * (100 + g("armor_max_pct")) // 100)

    # --- крит и попадание
    crit_w = pct_ceil(crit_ms, g("crit_window_bonus_pct"))
    fade = FADE_MS * (100 + g("blip_fade_pct")) // 100
    bright_ms = fade * BRIGHT_PCT // 100
    crit_chance = min(1.0, crit_w / bright_ms)
    hit_rate = 1.0 if g("dim_no_miss") else 0.5 * 1.0 + 0.5 * 0.5  # яркая 100%, тусклая 50%

    # --- оружие
    avg_dmg = dmg_base * (1.0 + crit_chance)
    hits_per_kill = AVG_ENEMY_HP / avg_dmg
    shots_per_kill = hits_per_kill / hit_rate
    frags = min(float(SPAWN_PER_2M), SORTIE_FRAGS * (crit_chance + 1) /
                ((crit_ms / (FADE_MS * BRIGHT_PCT // 100)) + 1) * (hit_rate / 0.75))
    shots = frags * shots_per_kill

    # --- нагрев/охлаждение за вылазку 2 мин
    beam = BEAM_MS * 100 // (100 + min(100, g("beam_speed_pct")))
    cycles = SORTIE_MS // beam
    heat_shot = max(1, heat_v * (100 + g("heat_gain_pct")) // 100)
    cool = min(100, pct_ceil(cool_v, g("cooling_bonus_pct")))
    heat_load = shots * heat_shot + MISSES * 10
    cool_budget = cycles * cool
    jams = max(0.0, heat_load - cool_budget) / 100.0

    # --- ауспекс (тусклые цели)
    cd = 45000 * (100 + g("auspex_cooldown_pct")) // 100
    ausp_uses = SORTIE_MS / cd
    ausp_uptime = min(1.0, ausp_uses * 3000 / SORTIE_MS)

    # --- парирование
    parry_ms = 400 * (100 + min(400, g("parry_window_pct"))) // 100
    parry_chance = erf((parry_ms / 2.0) / (math.sqrt(2) * REACTION_SIGMA_MS))

    # --- XP/сутки
    xp_mult = (100 + g("xp_bonus_pct")) / 100.0
    sortie_xp = (frags * XP_FRAG + SORTIE_BONUS) * xp_mult
    mission_xp = MISSION_XP * xp_mult
    kills_patrol = sc["patrol"] * (1.5 + 0.4 * rank) * PATROL_H
    patrol_xp_base = int(kills_patrol * (24 + 6 * rank) / 4 + 40 * PATROL_H)
    patrol_xp = patrol_xp_base * xp_mult
    order_xp = DAY_ORDER_XP * (100 + g("day_order_reward_pct")) / 100.0 * xp_mult
    xp_day = sc["sorties"] * sortie_xp + sc["mission"] * mission_xp + \
        sc["patrol"] * patrol_xp + sc["order"] * order_xp

    # --- Жажда/сутки (до Молитвы)
    post = (100 + g("post_battle_thirst_pct")) / 100.0
    th_sortie = (frags * 0.05 + BREACHES * 2 + PARRIES * 1 + MISSES * 0.5) * post
    th_passive = 24 * (100 + g("passive_thirst_pct")) / 100.0 * (1 + 0.05 * rank)
    th_day = sc["sorties"] * th_sortie + th_passive + sc["patrol"] * PATROL_TH

    # --- Ярость/сутки (как в коде — с целочисленным округлением)
    pct_rg = g("combat_rage_growth_pct")
    breach_rg = (2 * (100 + pct_rg) + 50) // 100
    miss_rg = 0 if g("miss_no_rage") else (1 * (100 + pct_rg) + 50) // 100
    rg_gain = sc["sorties"] * (BREACHES * breach_rg + MISSES * miss_rg) + \
        sc["patrol"] * PATROL_RG
    spill = SPILL_RG_DAY * (100 + g("passive_rage_pct")) / 100.0 if th_day >= 100 or g("passive_rage_pct") else 0.0
    if th_day < 100:
        spill = 0.0
    relief = PRAYER_RELIEF + g("prayer_rage_extra")
    rg_net = rg_gain + spill - (relief if sc["prayer"] else 0)
    rg_week = 7 * rg_net

    # --- урон/выживаемость
    block = g("melee_block_pct") / 100.0
    breach_dmg = BREACHES * BREACH_DMG * (1 - block) * (100 + g("armor_damage_taken_pct")) / 100.0
    if g("center_autokill_single"):
        breach_dmg *= (1 - SINGLE_SHARE)
    ar_patrol = (PATROL_H * (1200 + 180 * rank) * 95 + 5000) // 10000
    patrol_dmg = (ar_patrol + (ar_patrol * 30 + 50) // 100) * \
        (100 + g("patrol_damage_reduce_pct")) / 100.0
    day_dmg = sc["sorties"] * breach_dmg + sc["patrol"] * patrol_dmg
    pool = hp + ar
    endurance = pool / day_dmg if day_dmg > 0 else float("inf")
    dread = 100 if g("dread_save_guarantee") else min(100, DREAD_BASE + g("dread_save_bonus_pct"))
    evac = g("evac_chance_pct") if sc["sorties"] else 0
    death_zero = (1 - dread / 100.0) * (1 - evac / 100.0)
    risk_day = (day_dmg / pool) * death_zero if day_dmg > 0 else 0.0

    # --- таймеры процедур
    heal_sec = 60 * (HEAL_HP // 10) * (100 + g("timer_heal_pct")) // 100
    repair_sec = 60 * (REPAIR_AR // 10) * (100 + g("timer_repair_pct")) // 100
    prayer_sec = PRAYER_SEC * (100 + g("timer_prayer_pct")) // 100
    ritual_sec = sc["heal"] * heal_sec + sc["repair"] * repair_sec + \
        (sc["prayer"] * prayer_sec if sc["prayer"] else 0)
    inst = g("instant_finish_pct") / 100.0
    instant_save = sc["heal"] * heal_sec * inst + sc["repair"] * repair_sec * inst + \
        (sc["prayer"] * prayer_sec * inst if sc["prayer"] else 0)

    # --- реликвии
    p_ch = min(75, PATROL_RELIC_PCT + g("patrol_loot_bonus_pct")) if sc["patrol"] else 0
    m_ch = min(75, MISSION_RELIC_PCT + g("relic_find_mission_pct")) if sc["mission"] else 0
    relic_week = 7 * (p_ch + m_ch) / 100.0

    # --- срыв в Роту
    fall = max(0, min(100, FALL_BASE - g("fall_resist_bonus_pct")))
    checks_to_fall = 100.0 / fall if fall > 0 else float("inf")

    return {
        "xp_day": xp_day,
        "th_day": th_day,
        "rg_gain": rg_gain + spill,
        "rg_week": rg_week,
        "max_hp": hp,
        "max_ar": ar,
        "pool": pool,
        "day_dmg": day_dmg,
        "endurance": endurance,
        "death_zero": death_zero,
        "risk_day": risk_day,
        "crit_chance": crit_chance,
        "hit_rate": hit_rate,
        "frags": frags,
        "shots": shots,
        "shots_per_30": SPAWN_PER_2M * shots_per_kill,
        "reloads": shots / AMMO_MAX,
        "jams": jams,
        "ausp_uptime": ausp_uptime,
        "parry_chance": parry_chance,
        "parry_ms": parry_ms,
        "ritual_min": ritual_sec / 60.0,
        "ritual_eff_min": (ritual_sec - instant_save) / 60.0,
        "heal_min": sc["heal"] * heal_sec / 60.0,
        "repair_min": sc["repair"] * repair_sec / 60.0,
        "prayer_min": (sc["prayer"] * prayer_sec / 60.0 if sc["prayer"] else 0.0),
        "instant_min": instant_save / 60.0,
        "relic_week": relic_week,
        "checks_to_fall": checks_to_fall,
        "beam_ms": beam,
    }


# какая метрика показывает эффект каждого параметра -> (ключ, подпись, знак)
PARAM_METRIC = {
    "xp_bonus_pct": ("xp_day", "XP/сутки", "+"),
    "day_order_reward_pct": ("xp_day", "XP/сутки", "+"),
    "auspex_cooldown_pct": ("ausp_uptime", "время тусклых целей", "+"),
    "crit_window_bonus_pct": ("crit_chance", "шанс крита", "+"),
    "timer_repair_pct": ("repair_min", "минут ремонта/сутки", "+"),
    "timer_heal_pct": ("heal_min", "минут лечения/сутки", "+"),
    "timer_prayer_pct": ("prayer_min", "минут Молитвы/сутки", "+"),
    "instant_finish_pct": ("ritual_eff_min", "минут процедур/сутки", "+"),
    "combat_rage_growth_pct": ("rg_week", "Ярость/неделя", "+"),
    "miss_no_rage": ("rg_week", "Ярость/неделя", "+"),
    "prayer_rage_extra": ("rg_week", "Ярость/неделя", "+"),
    "passive_rage_pct": ("rg_week", "Ярость/неделя", "+"),
    "armor_max_bonus": ("pool", "пул HP+AR", "+"),
    "armor_max_pct": ("pool", "пул HP+AR", "+"),
    "hp_max_bonus": ("pool", "пул HP+AR", "+"),
    "hp_max_pct": ("pool", "пул HP+AR", "+"),
    "armor_damage_taken_pct": ("endurance", "суток до нуля HP", "+"),
    "patrol_damage_reduce_pct": ("endurance", "суток до нуля HP", "+"),
    "melee_block_pct": ("endurance", "суток до нуля HP", "+"),
    "center_autokill_single": ("endurance", "суток до нуля HP", "+"),
    "patrol_duration_pct": ("patrol_min", "минут патруля/сутки", "+"),
    "patrol_loot_bonus_pct": ("relic_week", "реликвий/неделя", "+"),
    "relic_find_mission_pct": ("relic_week", "реликвий/неделя", "+"),
    "tier3_loot_bonus_pct": ("relic_week", "вес III тира", "+"),
    "evac_chance_pct": ("risk_day", "индекс риска/сутки", "+"),
    "dread_save_bonus_pct": ("risk_day", "индекс риска/сутки", "+"),
    "dread_save_guarantee": ("risk_day", "индекс риска/сутки", "+"),
    "fall_resist_bonus_pct": ("checks_to_fall", "проверок до срыва", "+"),
    "parry_window_pct": ("parry_chance", "шанс парирования", "+"),
    "beat": ("beam_ms", "оборот луча", "+"),
    "beam_speed_pct": ("beam_ms", "оборот луча", "-"),
    "blip_fade_pct": ("relic_week", "время на реакцию", "+"),
    "cooling_bonus_pct": ("jams", "клинов/сутки", "-"),
    "heat_gain_pct": ("jams", "клинов/сутки", "-"),
    "dim_no_miss": ("shots", "выстрелов/сутки", "-"),
    "post_battle_thirst_pct": ("th_day", "Жажда/сутки", "+"),
    "passive_thirst_pct": ("th_day", "Жажда/сутки", "+"),
    "guard_key": ("relic_week", "ключ пути", "+"),
}


def delta(base: float, val: float) -> float:
    if base == 0:
        return 0.0 if val == 0 else 100.0
    return (val - base) / base * 100.0


def selftest() -> int:
    ok = 0
    fails = 0

    def chk(cond, name):
        nonlocal ok, fails
        if cond:
            ok += 1
        else:
            fails += 1
            print("FAIL:", name)

    # 1. бары
    chk(rank_base_hp_ar(0, 1) == (100, 40), "Скаут HP/AR 100/40")
    chk(rank_base_hp_ar(4, 23) == (144, 144), "Сержант 23 ур. 144/144")
    b = evaluate(4, 23, SCENARIOS["typical"], {})
    h = evaluate(4, 23, SCENARIOS["typical"], {"hp_max_bonus": 10})
    chk(h["max_hp"] == 154, "осколок/плита +10 HP плоско")
    chk(evaluate(4, 23, SCENARIOS["typical"], {"hp_max_pct": 20})["max_hp"] == 173,
        "Данте +20% HP: (144*120+99)//100=173")
    chk(evaluate(4, 23, SCENARIOS["typical"], {"armor_max_pct": 20})["max_ar"] == 173,
        "Данте +20% AR: 173")

    # 2. Жажда: пассивка ×(1+0.05·ранг)
    chk(abs(b["th_day"] - (2 * (24 * 0.05 + 3 * 2 + 1 * 1 + 5 * 0.5) + 24 * 1.2 + 12)) < 1e-6,
        "Жажда/сутки Сержант = 62.2")
    chk(abs(evaluate(0, 1, SCENARIOS["typical"], {"passive_thirst_pct": -3})["th_day"] -
            (2 * b["th_day"] / 2 * 0 + 2 * 10.7 + 24 * 0.97 + 12)) < 1e-6,
        "Молитвенник −3% пассивной Жажды")

    # 3. Ярость: целочисленное округление как в combat.c
    chk(evaluate(4, 23, SCENARIOS["typical"], {"combat_rage_growth_pct": -3})["rg_week"] ==
        b["rg_week"], "Клятва −3%: (2*97+50)//100=2, (1*97+50)//100=1 — дельта 0")
    chk(b["rg_week"] == 140.0, "база Ярость/нед Сержант = 140 (20/сутки)")

    # 4. Молитва
    chk(evaluate(4, 23, SCENARIOS["typical"], {"prayer_rage_extra": 2})["rg_week"] == 126.0,
        "Чаша жреца: −2 RG/сутки → −14/нед")
    chk(evaluate(4, 23, SCENARIOS["typical"], {"miss_no_rage": 1})["rg_week"] == 70.0,
        "Знамя Терры: −10 RG/сутки → −70/нед")

    # 5. Ритуалы: таймеры
    chk(evaluate(4, 23, SCENARIOS["typical"], {"timer_heal_pct": -5})["ritual_min"] ==
        b["ritual_min"] - 9 * 0.05, "Фляга −5%: 540 с → 513 с (−0.45 мин)")
    chk(evaluate(4, 23, SCENARIOS["typical"], {"timer_prayer_pct": -10})["ritual_min"] ==
        b["ritual_min"] - 36.0, "Резцовый нож −10% Молитвы: −36 мин")

    # 6. Реликвии: аддитивный бонус к базе 15% с капом 75
    r = evaluate(4, 23, SCENARIOS["typical"], {"patrol_loot_bonus_pct": 15,
                                               "relic_find_mission_pct": 15})
    chk(abs(r["relic_week"] - 7 * (0.30 + 0.30)) < 1e-9, "Кровь: 15→30% в обеих активностях")
    rcap = evaluate(4, 23, SCENARIOS["typical"], {"patrol_loot_bonus_pct": 90})
    chk(rcap["relic_week"] == 7 * (0.75 + 0.15), "кап 75% на шанс реликвии")

    # 7. Срыв в Роту и Дредноут
    chk(abs(b["checks_to_fall"] - 100 / 75) < 1e-9, "срыв 75% → 1.33 проверки")
    f = evaluate(4, 23, SCENARIOS["typical"], {"fall_resist_bonus_pct": 12})
    chk(abs(f["checks_to_fall"] - 100 / 63) < 1e-9, "Фолиант: 75→63% → 1.59 проверки")
    chk(abs(b["death_zero"] - 0.25) < 1e-9, "смерть при 0 HP = 25% (Дредноут 75%)")
    chk(abs(evaluate(4, 23, SCENARIOS["typical"], {"dread_save_bonus_pct": 15})["death_zero"] -
            0.10) < 1e-9, "Череп: Дредноут 90% → смерть 10%")
    chk(evaluate(4, 23, SCENARIOS["typical"], {"dread_save_guarantee": 100})["death_zero"] == 0.0,
        "Саркофаг: смерть 0")
    chk(evaluate(4, 23, SCENARIOS["typical"], {"evac_chance_pct": 10})["death_zero"] == 0.225,
        "Медальон: 25%×0.9=22.5%")

    # 8. Крит: окно / яркая половина затухания
    chk(abs(b["crit_chance"] - 280 / 900) < 1e-9, "Сержант: 280/900=31.1%")
    c = evaluate(4, 23, SCENARIOS["typical"], {"crit_window_bonus_pct": 10})
    chk(abs(c["crit_chance"] - 308 / 900) < 1e-9, "Коготь +10%: 308/900")

    # 9. Маска Героя: 50% тусклых → 100%
    chk(abs(b["hit_rate"] - 0.75) < 1e-9, "база: яркая 100%, тусклая 50% → 0.75")
    m = evaluate(4, 23, SCENARIOS["typical"], {"dim_no_miss": 1})
    chk(m["hit_rate"] == 1.0 and m["shots"] < b["shots"], "Маска: hit 1.0, выстрелов меньше")

    # 10. Нагрев: −50% урона нагревом
    hm = evaluate(4, 23, SCENARIOS["typical"], {"heat_gain_pct": -50})
    chk(hm["jams"] < b["jams"] or b["jams"] == 0, "Реликвия #40 снижает клины")

    # 11. Мелочи: Тир I реликвии с нулевой дельтой
    chk(evaluate(4, 23, SCENARIOS["typical"], {"combat_rage_growth_pct": -3})["rg_gain"] ==
        b["rg_gain"], "Клятва: рост Ярости в бою не изменился")
    x = evaluate(4, 23, SCENARIOS["typical"], {"xp_bonus_pct": 3})
    chk(abs(delta(b["xp_day"], x["xp_day"]) - 3.0) < 1e-6, "Жетон: +3% XP")
    rep = evaluate(4, 23, SCENARIOS["typical"], {"timer_repair_pct": -5})
    chk(abs(rep["ritual_min"] - b["ritual_min"] - (-0.3)) < 1e-6, "Инфопланшет: 360с→342с")
    pw = evaluate(4, 23, SCENARIOS["typical"], {"parry_window_pct": 15})["parry_ms"]
    chk(pw == 460, "Клинок Чемпиона: окно парирования 400→460")
    ap = evaluate(4, 23, SCENARIOS["typical"], {"center_autokill_single": 1})
    chk(ap["day_dmg"] < b["day_dmg"], "Энкармин: урон ниже")
    bl = evaluate(4, 23, SCENARIOS["typical"], {"center_autokill_single": 1})["endurance"]
    chk(bl > b["endurance"], "Энкармин: запас суток выше")
    chk(b["shots"] > 0 and b["reloads"] > 0 and b["jams"] >= 0, "санити вылазки")

    print(f"T-0122 selftest: {'PASS' if fails == 0 else 'FAIL'} "
          f"(fails={fails}, checks={ok + fails})")
    return 0 if fails == 0 else 1


def report(rank_name: str, rank: int, level: int, sc_name: str, relics) -> dict:
    sc = SCENARIOS[sc_name]
    base = evaluate(rank, level, sc, {})
    rows = []
    for r in relics:
        mods = r["params"]
        val = evaluate(rank, level, sc, mods)
        seen = set()
        for k, v in mods.items():
            key = PARAM_METRIC.get(k)
            if key is not None and key[0] == "relic_week" and "relic_week" in seen \
                    and k != "tier3_loot_bonus_pct":
                continue
            if key is not None and key[0] == "pool" and "pool" in seen:
                continue
            if key is not None:
                seen.add(key[0])
            if key is None:
                continue
            metric, label, _sign = key
            if metric == "patrol_min":
                continue
            if k == "tier3_loot_bonus_pct":
                rows.append((r["idx"] + 1, r["tier"], r["name"], "вес III тира",
                             "—", f"+{v} п.п.", 0.0, "см. отчёт"))
                continue
            if k in ("evac_chance_pct", "dread_save_bonus_pct", "dread_save_guarantee"):
                pct = delta(base["risk_day"], val["risk_day"])
                rows.append((r["idx"] + 1, r["tier"], r["name"], "индекс риска/сутки",
                             f"{base['risk_day']*100:.1f}%", f"{val['risk_day']*100:.1f}%",
                             pct, verdict(pct)))
                continue
            if k in ("cooling_bonus_pct", "heat_gain_pct"):
                if base["jams"] <= 0:
                    rows.append((r["idx"] + 1, r["tier"], r["name"], "клинов/вылазка",
                                 "0.00", "0.00", 0.0, "нет базы"))
                else:
                    pct = delta(base["jams"], val["jams"])
                    rows.append((r["idx"] + 1, r["tier"], r["name"], "клинов/вылазка",
                                 f"{base['jams']:.2f}", f"{val['jams']:.2f}",
                                 pct, verdict(pct)))
                continue
            if k == "guard_key":
                rows.append((r["idx"] + 1, r["tier"], r["name"], "ключ пути",
                             "—", "открывает гвардию", 0.0, "особый"))
                continue
            if k == "patrol_duration_pct":
                rows.append((r["idx"] + 1, r["tier"], r["name"], "время патруля 3 ч",
                             "180 мин", f"{180*(100+v)//100} мин", float(v),
                             verdict(float(v))))
                continue
            if k == "blip_fade_pct":
                rows.append((r["idx"] + 1, r["tier"], r["name"], "подсветка блипа",
                             "1800 мс", f"{1800*(100+v)//100} мс",
                             float(v), verdict(float(v))))
                continue
            if k == "beam_speed_pct":
                pct = delta(base["beam_ms"], val["beam_ms"])
                rows.append((r["idx"] + 1, r["tier"], r["name"], "оборот луча",
                             f"{base['beam_ms']} мс", f"{val['beam_ms']} мс",
                             pct, verdict(pct)))
                continue
            pct = delta(base[metric], val[metric])
            rows.append((r["idx"] + 1, r["tier"], r["name"], label,
                         base[metric], val[metric], pct, verdict(pct)))
    return {"base": base, "rows": rows,
            "with": {r["idx"] + 1: evaluate(rank, level, sc, r["params"]) for r in relics}}


def fmt(v, metric=None):
    if isinstance(v, float):
        if abs(v) < 1 and v != 0:
            return f"{v:.4f}"
        return f"{v:.1f}"
    return str(v)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--selftest", action="store_true")
    ap.add_argument("--json", default="")
    ap.add_argument("--rank", default="Сержант")
    args = ap.parse_args()
    if args.selftest:
        return selftest()
    relics = load_relics()
    out = {}
    for rn, rank, level in RANKS:
        for scn in ("typical", "active", "nocalm"):
            out[f"{rn}/{scn}"] = report(rn, rank, level, scn, relics)

    for rn, rank, level in RANKS:
        res = out[f"{rn}/typical"]
        b = res["base"]
        print(f"\n## {rn} — типовые сутки")
        print(f"XP {b['xp_day']:.1f} · TH {b['th_day']:.1f} · RG/нед {b['rg_week']:.0f} · "
              f"пул {b['pool']} · выстрелов {b['shots']:.1f} · рел/нед {b['relic_week']:.2f} · "
              f"процедур {b['ritual_min']:.0f} мин")
        print("| # | Тир | Реликвия | Метрика | База | С реликвией | Δ% | Вердикт |")
        print("|---|---|---|---|---|---|---|---|")
        for (n, t, name, label, bv, vv, pct, ver) in res["rows"]:
            print(f"| {n} | {t} | {name} | {label} | {fmt(bv)} | {fmt(vv)} | "
                  f"{pct:+.1f}% | {ver} |")
    print("\n## Посмертная маска Героя (DIM_NO_MISS) — идеальный прицел")
    print("| Ранг | hit% база→маска | выстр/убийство | выстр на 30 блипов | магазинов | "
          "фраги/2 мин | урон/вылазку (HP) |")
    print("|---|---|---|---|---|---|---|")
    for rn, rank, level in RANKS:
        b = evaluate(rank, level, SCENARIOS["typical"], {})
        m = evaluate(rank, level, SCENARIOS["typical"], {"dim_no_miss": 1})
        hpk = AVG_ENEMY_HP / (WEAPONS[rank][0] * (1 + b["crit_chance"]))
        print(f"| {rn} | {b['hit_rate']*100:.0f}→{m['hit_rate']*100:.0f}% | "
              f"{b['shots']/b['frags']:.2f}→{m['shots']/m['frags']:.2f} | "
              f"{b['shots_per_30']:.1f}→{m['shots_per_30']:.1f} | "
              f"{b['reloads']:.2f}→{m['reloads']:.2f} | "
              f"{b['frags']:.0f}→{m['frags']:.0f} | "
              f"{b['frags']*AVG_ENEMY_HP:.0f}→{m['frags']*AVG_ENEMY_HP:.0f} |")

    print("\n## Сценарии (Сержант): база без реликвий")
    print("| Сутки | XP | Жажда | Ярость/нед | урон/сутки | пул | процедур мин |")
    print("|---|---|---|---|---|---|---|")
    for scn in ("typical", "active", "nocalm"):
        e = evaluate(4, 23, SCENARIOS[scn], {})
        print(f"| {scn} | {e['xp_day']:.1f} | {e['th_day']:.1f} | {e['rg_week']:.0f} | "
              f"{e['day_dmg']:.0f} | {e['pool']} | {e['ritual_min']:.0f} |")

    print("\n## Ключевые реликвии по рангам (Δ% к базе, типовые сутки)")
    keys = [1, 3, 6, 8, 11, 13, 17, 23, 26, 29, 30, 31, 32, 34, 35, 36, 37, 38, 39, 40]
    print("| # | Метрика | Скаут | Сержант | Гвардия |")
    print("|---|---|---|---|---|")
    for idx in keys:
        cells = []
        label = None
        for rn, rank, level in RANKS:
            res = out[f"{rn}/typical"]
            row = next((x for x in res["rows"] if x[0] == idx), None)
            if row:
                label = row[3]
                cells.append(f"{row[6]:+.1f}%")
            else:
                cells.append("—")
        print(f"| {idx} | {label} | " + " | ".join(cells) + " |")

    if args.json:
        p = pathlib.Path(args.json)
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(json.dumps(out, ensure_ascii=False, indent=1), encoding="utf-8")
        print("json:", p)
    return 0


if __name__ == "__main__":
    sys.exit(main())
