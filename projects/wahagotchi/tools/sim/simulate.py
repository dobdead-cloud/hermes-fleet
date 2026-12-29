#!/usr/bin/env python3
"""Headless-симулятор баланса «Вахагочи» v3 (Python stdlib).

1000 жизней: боец (Скаут → 7 ступеней / 20 уровней) играет до гибели или
горизонта --horizon-days (по умолчанию 30 игровых суток). Правила и числа
зеркалят SPEC v3.2 §10 и ядро C99 (core/*.c): LEVEL_XP, 7 ступеней, условие
Сангвинарной гвардии, пол Ярости, срыв 75% → Рота Смерти (T-0072: без лимита 3 вылазок),
Дредноут 75% с любой ступени, включая Скаута (+15% Череп, 100% Саркофаг; Фуриозо/Библиарий),
Ритуал, радар (нагрев/охлаждение/крит/окно, Патриарх 04:30), патрули 1/2/3 ч,
пассивный рост TH/RG, фраг в активной вылазке +2% TH.

Сценарии (--scenario / --all-scenarios):
  careless      «Беззаботный»: не жмёт Чашу/Молитву/Искусство/лечение
  attentive     «Внимательный»: лечится/ремонтируется, гасит TH/RG
  offline72     «Оффлайн 72 ч»: внимательный, каждые 7 суток 72 ч оффлайна
  patrols_only  «только патрули»: внимательный, только патрули
  patrols_careless «только патрули» без опеки (контроль)
  active_only   «только активные вылазки»: внимательный, только вылазки
  scout_novice  «новичок-Скаут»: только 1-я ступень (Скаут), без опеки
  scout_careful Скаут-новичок под опекой (контрольный сценарий)
  heal_only     Контроль политики: лечение/ремонт без Чаши/Молитвы/Искусства
  active_only_mid/vet  «Только актив» со старта 9 / 15 ур. (проверка 3/5 мин)
  optimal       Эталонный планировщик: лечение HP<80%, ремонт AR<60%,
                Молитва/Чаша до RG>=80, вылазки 3/5 мин только при AR>=75 и RG<=50

Запуск:
  python3 tools/sim/simulate.py
  python3 tools/sim/simulate.py --lives 1000 --seed 20261217 --horizon-days 30
  python3 tools/sim/simulate.py --all-scenarios --json build/sim_T-0069.json
"""
from __future__ import annotations

import argparse
import json
from collections import deque
import pathlib
import random
import statistics
import sys

HERE = pathlib.Path(__file__).resolve().parent
CONTENT = HERE.parent / "content"
POLICY_VERSION = "t79.1-2026-12-22"  # фиксируем политику бота для сравнений

LEVEL_XP = [0, 125, 250, 533, 817, 1100, 1600, 2100, 2600, 3333,
            4067, 4800, 5867, 6933, 8000, 9500, 11000, 12500, 15000, 17500]
XP_CAP = 20000
PASSIVE_TICK = 3600  # T-0075: 60 мин

RANK_NAMES = ["Скаут", "Опустошитель", "Штурмовик", "Тактик", "Сержант",
              "Терминатор", "Сангвинарная гвардия", "Рота Смерти",
              "Дредноут Фуриозо", "Библиарий-дредноут"]

# Оружие/нагрев/окно крита/прочистка клина (SPEC §10.1)
WEAPONS = [
    {"damage": 20, "shots": 1, "heat": 8, "cooling": 12, "crit_ms": 225, "jam": 3},
    {"damage": 20, "shots": 2, "heat": 14, "cooling": 8, "crit_ms": 250, "jam": 3},
    {"damage": 22, "shots": 1, "heat": 8, "cooling": 11, "crit_ms": 260, "jam": 3},
    {"damage": 22, "shots": 1, "heat": 9, "cooling": 10, "crit_ms": 350, "jam": 3},
    {"damage": 24, "shots": 1, "heat": 10, "cooling": 10, "crit_ms": 280, "jam": 3},
    {"damage": 30, "shots": 1, "heat": 12, "cooling": 6, "crit_ms": 240, "jam": 5},
    {"damage": 28, "shots": 1, "heat": 8, "cooling": 12, "crit_ms": 300, "jam": 3},
]

ACTIVE_MIN = {0: [2], 1: [2, 3], 2: [2, 3], 3: [2, 3], 4: [2, 3, 5],
              5: [2, 3, 5], 6: [2, 3, 5]}
PATROL_H = {0: [1], 1: [1, 2], 2: [1, 2], 3: [1, 2, 3], 4: [1, 2, 3],
            5: [1, 2, 3], 6: [1, 2, 3]}

ENEMY_CENTER = {"single": 15, "swarm": 12, "jumper": 18, "shooter": 10}
SPAWN_INTERVAL = 4.0
BEAM_PERIOD = 5.0  # SPEC v3.3 / core radar.h: оборот луча 5.0 с

SCENARIOS = {
    "careless": {"care": False, "activities": "normal", "offline72": False, "scout_only": False},
    "attentive": {"care": True, "activities": "normal", "offline72": False, "scout_only": False},
    "offline72": {"care": True, "activities": "normal", "offline72": True, "scout_only": False},
    "patrols_only": {"care": True, "activities": "patrol", "offline72": False, "scout_only": False},
    "patrols_careless": {"care": False, "activities": "patrol", "offline72": False, "scout_only": False},
    "active_only": {"care": True, "activities": "sortie", "offline72": False, "scout_only": False,
                    "emergency_evac": True},
    "scout_novice": {"care": False, "activities": "scout", "offline72": False, "scout_only": True},
    "scout_careful": {"care": True, "activities": "scout", "offline72": False, "scout_only": True},
    # T-0073 стенд: контроль политики и честный актив со среднего/ветеранского ранга
    "heal_only": {"care": True, "activities": "normal", "offline72": False,
                  "scout_only": False, "ritual_care": False},
    "active_only_mid": {"care": True, "activities": "sortie", "offline72": False,
                        "scout_only": False, "start_level": 9, "emergency_evac": True},
    "active_only_vet": {"care": True, "activities": "sortie", "offline72": False,
                        "scout_only": False, "start_level": 15, "emergency_evac": True},
    # T-0075: эталонное прохождение (планировщик без пороговых ошибок бота)
    "optimal": {"care": True, "activities": "normal", "offline72": False,
                "scout_only": False, "optimal": True, "emergency_evac": True},
}


def ceil_pct(v: int, pct: int) -> int:
    if pct > 0:
        return (v * (100 + pct) + 99) // 100
    return v * (100 + pct) // 100


def level_for_xp(xp: int) -> int:
    lvl = 1
    for i in range(1, 20):
        if xp >= LEVEL_XP[i]:
            lvl = i + 1
        else:
            break
    return lvl


def rank_for_level(level: int) -> int:
    if level <= 2:
        return 0
    if level <= 5:
        return 1
    if level <= 8:
        return 2
    if level <= 11:
        return 3
    if level <= 14:
        return 4
    if level <= 17:
        return 5
    return 6


def load_relics():
    with open(CONTENT / "relics.json", "r", encoding="utf-8") as fh:
        relics = json.load(fh)
    out = []
    for idx, r in enumerate(relics):
        params = {k: int(v) for k, v in r.get("params", {}).items()}
        out.append({"idx": idx, "tier": idx // 10 + 1, "params": params})
    return out


RELICS = load_relics()


class Life:
    def __init__(self, seed: int, idx: int, scenario: str = "attentive"):
        cfg = SCENARIOS[scenario]
        self.scenario = scenario
        self.care = bool(cfg["care"])
        self.activities = str(cfg["activities"])
        self.offline72 = bool(cfg["offline72"])
        self.scout_only = bool(cfg["scout_only"])
        self.ritual_care = bool(cfg.get("ritual_care", True))
        self.optimal = bool(cfg.get("optimal", False))
        self.emergency_evac = bool(cfg.get("emergency_evac", False))
        self.optimal_patrol_turn = False
        self.start_level = int(cfg.get("start_level", 1))
        self.rng = random.Random((seed * 1000003 + idx * 7919 + 17) & 0xFFFFFFFF)
        self.relics = [False] * 40
        self.achievements = set()
        self.req = 0
        self.dead = False
        self.cause = None
        self.xp = 0
        self.level = 1
        self.rank = 0
        self.hp = 100
        self.armor = 40
        self.thirst = 15
        self.rage = 0
        self.thirst_frac = 0
        self.rage_frac = 0
        self.had_black_rage = False
        self.dc_days_survived = 0
        self.dc_sorties_survived = 0
        self.dc_seconds = 0
        self.dc_xp_remainder = 0
        self.burial_events = 0
        self.time = 0
        self.kills = 0
        self.sorties = 0
        self.patrols = 0
        self.evacs = 0
        self.arts = 0
        self.became_dc = False
        self.became_dread = False
        self.dread_sub = None
        self.reached_guard = False
        self.had_black_rage_trial = 0
        self.had_black_rage_resist = 0
        self.max_level = 1
        self.max_rank = 0
        self.skill = self.rng.uniform(0.35, 0.95)
        self.evac_thr = self.rng.uniform(0.20, 0.45)
        self.heal_thr = self.rng.uniform(0.55, 0.90)
        self.relics_gained = 0
        self.art_needed = 0
        self.orders_done = 0
        # метрики T-0069
        self.first_dc_time = None
        self.first_dread_time = None
        self.first_guard_time = None
        self.rage_rolls = 0
        self.rage_resists = 0
        self.req_care = 0
        self.art_seconds = 0
        self.chalices = 0
        self.heals = 0
        self.repairs = 0
        # диагностика срыва/гибели
        self.dc_entry_source = None
        self.dc_entry_rank = None
        self.dc_entry_level = None
        self.dc_entry_hp = 0
        self.dc_sources = {}
        self.rage_roll_sources = {}
        self.death_context = None
        self.death_rank = None
        self.death_level = None
        self.psy_shocks = 0
        self.last_sortie = {}
        self._sortie_kills = 0
        self._sortie_contacts = 0
        self.events = deque(maxlen=80)
        if self.start_level > 1:
            sl = min(20, self.start_level)
            self.level = sl
            self.rank = rank_for_level(sl)
            self.xp = LEVEL_XP[sl - 1]
            self.max_level = sl
            self.max_rank = self.rank
            self.hp = self.max_hp()
            self.armor = self.max_armor()

    def log_event(self, kind: str, **kw) -> None:
        ev = {"t_min": int(self.time // 60), "kind": kind}
        ev.update(kw)
        self.events.append(ev)

    # --- прогресс и реликвии -------------------------------------------------
    def relic_has(self, idx: int) -> bool:
        return 0 <= idx < 40 and self.relics[idx]

    def param_sum(self, key: str) -> int:
        total = 0
        for r in RELICS:
            if self.relics[r["idx"]] and key in r["params"]:
                total += r["params"][key]
        return total

    def param_has(self, key: str) -> bool:
        return self.param_sum(key) != 0

    def base_rank(self) -> int:
        if self.rank <= 6:
            return self.rank
        if self.rank in (8, 9):
            return 6
        return rank_for_level(self.level)

    def max_hp(self) -> int:
        if self.rank in (8, 9):
            return 100
        v = 100 + self.param_sum("hp_max_bonus")
        pct = self.param_sum("hp_max_pct")
        return max(1, ceil_pct(v, pct))

    def max_armor(self) -> int:
        if self.rank in (8, 9):
            return 100
        base = 40 if self.rank == 0 else 100
        v = base + self.param_sum("armor_max_bonus")
        return max(1, ceil_pct(v, self.param_sum("armor_max_pct")))

    def min_rage(self) -> int:
        return min(38, max(0, (self.level - 1) * 2))

    def guard_eligible(self) -> bool:
        if self.had_black_rage:
            return False
        tier4 = sum(1 for i in range(30, 40) if self.relics[i])
        if tier4 < 2:  # T-0071: 2 реликвии IV тира, одна — Перо
            return False
        return self.param_has("guard_key")

    def xp_bonus_pct(self) -> int:
        return max(0, self.param_sum("xp_bonus_pct"))

    def scaled_xp(self, base: int) -> int:
        return ceil_pct(base, self.xp_bonus_pct())

    def award_xp(self, base: int) -> int:
        v = self.scaled_xp(base)
        self.add_xp(v)
        return v

    def add_xp(self, xp: int) -> None:
        if self.rank == 7:
            # T-0072: уровни стоят, 10 XP = 1 реквизиция, остаток копится
            pool = self.dc_xp_remainder + xp
            self.req += pool // 10
            self.dc_xp_remainder = pool % 10
            return
        self.xp = min(XP_CAP, self.xp + xp)
        if self.rank >= 7:
            return
        if self.scout_only:
            # «новичок-Скаут»: живёт только 1-й ступенью (Скаут, ур. 1, тир I)
            self.level = 1
            self.rank = 0
            return
        self.update_rank()

    def update_rank(self) -> None:
        if self.scout_only:
            self.level = 1
            self.rank = 0
            return
        if self.rank >= 7:
            return
        old = self.rank
        self.level = level_for_xp(self.xp)
        cand = rank_for_level(self.level)
        if cand == 6 and not self.guard_eligible():
            cand = 5
        if cand > self.rank:
            self.rank = cand
        if old == 0 and self.rank >= 1:
            self.armor = self.max_armor()
        if self.rank > self.max_rank and self.rank <= 6:
            self.max_rank = self.rank
        self.max_level = max(self.max_level, self.level)
        if self.rank == 6:
            self.reached_guard = True
            if self.first_guard_time is None:
                self.first_guard_time = self.time

    def unlock_relic(self, idx: int) -> bool:
        if idx < 0 or idx >= 40 or self.relics[idx]:
            return False
        self.relics[idx] = True
        self.relics_gained += 1
        if self.relics_gained >= 10:
            self.achievements.add("relic10")
        if self.relics_gained >= 40:
            self.achievements.add("relic40")
        if self.rank <= 6:
            self.update_rank()
        return True

    def open_tiers(self) -> int:
        if self.level >= 15:
            return 4
        if self.level >= 9:
            return 3
        if self.level >= 3:
            return 2
        return 1

    def roll_tier(self, weights) -> int:
        total = sum(weights)
        if total <= 0:
            return 0
        r = self.rng.randrange(total)
        acc = 0
        for i, w in enumerate(weights):
            acc += w
            if r < acc:
                return i + 1
        return 4

    def grant_relic_tier(self, tier: int) -> int:
        open_t = self.open_tiers()
        order = [(tier - 1 + k) % 4 + 1 for k in range(4)]
        for t in order:
            if t > open_t:
                continue
            lo = (t - 1) * 10
            pool = [i for i in range(lo, lo + 10) if not self.relics[i]]
            if pool:
                if t == 4:
                    # T-0071: вес «Пера из крыла Примарха» (idx 32) в IV тире ×2
                    weights = [2 if i == 32 else 1 for i in pool]
                    pick = self.rng.choices(pool, weights=weights, k=1)[0]
                else:
                    pick = self.rng.choice(pool)
                self.unlock_relic(pick)
                return pick
        return -1

    # --- шкалы ---------------------------------------------------------------
    def add_thirst_centi(self, centi: int) -> None:
        total = max(0, min(10000, self.thirst * 100 + self.thirst_frac + centi))
        self.thirst = total // 100
        self.thirst_frac = total % 100

    def add_thirst(self, delta: int) -> None:
        self.add_thirst_centi(delta * 100)

    def add_rage(self, delta: int) -> None:
        if self.rank == 7:
            # T-0072: в Роте Смерти RG зафиксирована на 100
            self.rage = 100
            self.rage_frac = 0
            return
        floor = self.min_rage()
        self.rage = max(floor, min(100, self.rage + delta))

    def _th_gain_centi(self, base_centi: int) -> int:
        v = base_centi
        if self.base_rank() == 2:
            v = (v * 120 + 99) // 100
        post = self.param_sum("post_battle_thirst_pct")
        if post:
            v = max(0, v * (100 + post) // 100)
        return v

    def _th_gain(self, base: int) -> int:
        return self._th_gain_centi(base * 100) // 100

    def passive_tick(self, offline: bool = False) -> None:
        pct_th = max(-90, self.param_sum("passive_thirst_pct"))
        pct_rg = max(-90, self.param_sum("passive_rage_pct"))
        th_add = 100 * (100 + pct_th) // 100  # T-0071: +1 TH / 45 мин
        if self.rank in (8, 9):
            th_add //= 2  # T-0079a: Дредноут (оба подтипа) ×0.5
        if offline:
            th_add //= 2  # T-0073: оффлайн TH +1/90 мин
        th_add = max(0, th_add)
        spill = False
        if self.thirst >= 100:
            spill = True
        else:
            total = self.thirst * 100 + self.thirst_frac + th_add
            if total >= 10000:
                self.thirst = 100
                self.thirst_frac = 0
                spill = True
            else:
                self.thirst = total // 100
                self.thirst_frac = total % 100
        rg_add = 0
        if spill:
            rg_add += 2200
        if self.rank == 8:
            rg_add += 400
        if rg_add > 0:
            rg_add = rg_add * (100 + pct_rg) // 100
            if self.rank in (8, 9):
                rg_add //= 2  # T-0079a: Дредноут (оба подтипа) ×0.5
            rg_add //= 2  # T-0076: онлайн-перелив = оффлайн-скорости (×0.5)
            if rg_add > 0:
                total = self.rage * 100 + self.rage_frac + rg_add
                cap = 75 if offline else 100  # T-0075: оффлайн-кап RG 75
                self.rage = min(cap, total // 100)
                self.rage_frac = total % 100 if self.rage < cap else 0
                self.rage = max(self.rage, self.min_rage())
        if self.rank == 7:
            self.rage = 100
            self.rage_frac = 0
        elif not offline and self.rage >= 100 and not self.dead:
            self.roll_rage("passive_tick")  # T-0071: онлайн-тик RG=100 → бросок

    def _dc_apply_time(self, dt: int, offline: bool) -> None:
        if self.rank != 7 or dt <= 0 or self.dead:
            return
        old_s = self.dc_seconds
        new_s = old_s + dt
        self.dc_seconds = new_s
        days = new_s // 86400 - old_s // 86400
        if days > 0:
            self.dc_days_survived += days
        burns = new_s // 7200 - old_s // 7200
        for _ in range(min(64, burns)):
            if offline:
                if self.hp <= 1:
                    break
                self.hp = 1 if self.hp <= 4 else self.hp - 3
            else:
                old_hp = self.hp
                self.hp = max(0, self.hp - 3)
                self.log_event("dc_burn", hp=self.hp, delta=self.hp - old_hp)
                if self.hp == 0:
                    self.handle_zero_hp("sortie", "dc_burn")
                    break

    def advance_to(self, target: int, offline: bool = False) -> None:
        if target <= self.time:
            return
        start = self.time
        was_dc = (self.rank == 7)
        n = target // PASSIVE_TICK - self.time // PASSIVE_TICK
        if n > 100000:
            n = 100000
        for _ in range(n):
            self.passive_tick(offline=offline)
            if self.dead:
                break
        self.time = target
        if was_dc and self.rank == 7 and not self.dead:
            self._dc_apply_time(target - start, offline)

    # --- срыв / Рота Смерти / Дредноут --------------------------------------
    def enter_dc(self, source: str = "unknown") -> None:
        if self.first_dc_time is None:
            self.first_dc_time = self.time
        self.dc_entry_source = source
        self.dc_entry_rank = self.rank
        self.dc_entry_level = self.level
        self.dc_entry_hp = self.hp
        self.dc_sources[source] = self.dc_sources.get(source, 0) + 1
        self.rank = 7
        self.dc_days_survived = 0
        self.dc_sorties_survived = 0
        self.dc_seconds = 0
        self.dc_xp_remainder = 0
        self.rage = 100
        self.rage_frac = 0
        self.became_dc = True
        self.achievements.add("dc")
        self.log_event("enter_dc", source=source, hp=self.hp, thirst=self.thirst,
                       rank=self.dc_entry_rank, lvl=self.level)

    def die(self, cause: str, context: str | None = None) -> None:
        if self.dead:
            return
        self.dead = True
        self.cause = cause
        self.death_context = context or cause
        self.death_rank = self.rank
        self.death_level = self.level
        self.log_event("death", cause=cause, context=self.death_context,
                       hp=self.hp, armor=self.armor, thirst=self.thirst,
                       rage=self.rage, req=self.req, rank=self.rank)
        if self.rank == 7:
            self.rage = 100

    def roll_rage(self, source: str = "unknown") -> None:
        if self.rank == 7 or self.rage < 100:
            return
        resist = self.param_sum("fall_resist_bonus_pct")
        chance = max(0, min(100, 75 - resist))
        self.rage_rolls += 1
        self.rage_roll_sources[source] = self.rage_roll_sources.get(source, 0) + 1
        if self.rng.randrange(100) < chance:
            if self.rank == 9:
                # T-0076: пси-шок саркофага — −25 HP и сброс RG; смерть только при HP<=0
                self.hp = max(0, self.hp - 25)
                if self.hp <= 0:
                    self.die("black_rage", "black_rage/" + source)
                    return
                self.psy_shocks += 1
                self.rage = max(50, self.min_rage())
                self.rage_frac = 0
                self.log_event("psy_shock", hp=self.hp, rage=self.rage, source=source)
                return
            self.enter_dc(source)  # T-0079a: Фуриозо — Рота Смерти, не пси-шок
        else:
            self.rage = 80
            self.rage_frac = 0
            self.had_black_rage = True
            self.rage_resists += 1

    def try_dread(self) -> bool:
        if self.rank in (7, 8, 9):
            return False
        chance = 75 + self.param_sum("dread_save_bonus_pct")
        if self.param_has("dread_save_guarantee"):
            chance = 100
        chance = max(0, min(100, chance))
        if self.rng.randrange(100) >= chance:
            return False
        self.rank = 8 if self.rage >= 50 else 9
        if self.first_dread_time is None:
            self.first_dread_time = self.time
        self.dread_sub = "furioso" if self.rank == 8 else "librarian"
        self.became_dread = True
        self.achievements.add("dread")
        self.hp = 100
        self.armor = 100
        self.thirst = 0
        self.thirst_frac = 0
        self.rage = max(50, self.min_rage())
        self.rage_frac = 0
        self.burial_events += 1
        return True

    def handle_zero_hp(self, cause: str, context: str | None = None) -> bool:
        if self.hp > 0:
            return False
        ctx = context or cause
        if self.rank == 7:
            self.die("death_company", ctx)
            return True
        if self.rank in (8, 9):
            self.die("dread", ctx)
            return True
        if self.try_dread():
            return False
        self.die(cause, ctx)
        return True

    def dc_survived_sortie(self) -> None:
        if self.rank == 7:
            self.dc_sorties_survived += 1
            self.achievements.add("dc_oath")

    # --- урон по центру ------------------------------------------------------
    def apply_center_damage(self, dmg: int) -> None:
        pct = max(-90, self.param_sum("armor_damage_taken_pct"))
        eff = (dmg * (100 + pct) + 50) // 100
        eff = max(1, eff)
        maxar = self.max_armor()
        if self.armor == 0:
            self.hp -= eff
        elif self.armor * 2 < maxar:
            leak = eff // 2
            armor_part = eff - leak
            if armor_part >= self.armor:
                over = armor_part - self.armor
                self.armor = 0
                self.hp -= leak + over
            else:
                self.armor -= armor_part
                self.hp -= leak
        else:
            if eff >= self.armor:
                over = eff - self.armor
                self.armor = 0
                self.hp -= over
            else:
                self.armor -= eff
        self.hp = max(0, self.hp)

    def center_rage(self) -> None:
        pct = self.param_sum("combat_rage_growth_pct") + self.param_sum("center_rage_growth_pct")
        pct = max(-90, pct)
        v = (4 * (100 + pct) + 50) // 100  # T-0071: +4 RG за прорыв
        self.add_rage(max(0, v))

    def miss_rage(self) -> None:
        if self.param_has("miss_no_rage"):
            return
        pct = max(-90, self.param_sum("combat_rage_growth_pct"))
        v = (3 * (100 + pct) + 50) // 100
        self.add_rage(max(0, v))

    # --- Ритуал --------------------------------------------------------------
    def do_repair(self) -> bool:
        # T-0072: в Роте Смерти ремонт доступен
        maxar = self.max_armor()
        if self.armor >= maxar:
            return False
        all_b = max(0, self.param_sum("ritual_all_bonus_pct"))
        amount = min(maxar - self.armor, max(1, 10 * (100 + all_b) // 100))
        cost = max(1, amount * (100 + self.param_sum("repair_cost_pct")) // 100)
        if self.req < cost:
            return False
        self.req -= cost
        self.req_care += cost
        self.repairs += 1
        self.armor = min(maxar, self.armor + amount)
        self.log_event("repair", armor=self.armor, cost=cost)
        return True

    def do_apothecary(self) -> bool:
        # T-0072: в Роте Смерти лечение доступно, но +50% к цене
        maxhp = self.max_hp()
        if self.hp >= maxhp:
            return False
        heal_b = max(0, self.param_sum("heal_bonus_pct"))
        all_b = max(0, self.param_sum("ritual_all_bonus_pct"))
        amount = min(maxhp - self.hp, max(1, 10 * (100 + heal_b) * (100 + all_b) // 10000))
        cost = amount * 2
        if self.rank == 7:
            cost += cost // 2
        if self.req < cost:
            return False
        self.req -= cost
        self.req_care += cost
        self.heals += 1
        self.hp = min(maxhp, self.hp + amount)
        self.log_event("apothecary", hp=self.hp, cost=cost)
        return True

    def do_chalice(self) -> bool:
        if self.rank == 7 or self.req < 20:
            return False
        self.req -= 20
        self.req_care += 20
        self.chalices += 1
        self.log_event("chalice", thirst_before=self.thirst, rage_before=self.rage)
        all_b = max(0, self.param_sum("ritual_all_bonus_pct"))
        drop = 40 * (100 + all_b) // 100  # T-0078: −50 TH
        self.add_thirst(-drop)
        self.add_rage(-2)  # T-0078: −2 RG
        return True

    def do_art(self) -> bool:
        if self.rank == 7:
            return False
        art_b = max(0, self.param_sum("ritual_art_bonus_pct"))
        all_b = max(0, self.param_sum("ritual_all_bonus_pct"))
        dur = self.rng.randrange(900, 1801)
        self.advance_to(self.time + dur)
        if self.dead:
            return False
        th_drop = 15 * (100 + art_b + all_b) // 100  # T-0078
        rg_drop = 15 * (100 + art_b + all_b) // 100  # T-0078
        self.add_thirst(-th_drop)
        self.rage = max(self.min_rage(), self.rage - rg_drop)
        self.rage_frac = 0
        self.arts += 1
        self.art_seconds += dur
        if self.arts >= 20:
            self.achievements.add("art20")
        return True

    # --- патруль и вылазка ---------------------------------------------------
    def roll_relic_patrol(self, hours: int) -> int:
        bonus = max(0, self.param_sum("patrol_loot_bonus_pct"))
        base = {1: 10, 2: 12, 3: 15}[hours]
        chance_bp = base * 100 * (100 + bonus) // 100
        if self.rng.randrange(10000) >= chance_bp:
            return -1
        if hours == 1:
            weights = [100, 0, 0, 0]
        elif hours == 2:
            weights = [60, 40, 0, 0]
        else:
            weights = [40, 40, 20, 0]
        # T-0146/T-0150: тира IV в патруле нет; «вес тира III» (Кровь +15)
        # добавляется к weights[2], только если тир III в пуле.
        if weights[2] > 0:
            t3 = max(0, self.param_sum("tier3_loot_bonus_pct"))
            weights[2] += t3
        tier = self.roll_tier(weights)
        if tier <= 0:
            return -1
        return self.grant_relic_tier(tier)

    def do_patrol(self, hours: int) -> None:
        dur = hours * 3600 * (100 + self.param_sum("patrol_duration_pct")) // 100
        dur = max(1, dur)
        self.advance_to(self.time + dur)
        if self.dead:
            return
        was_dc = (self.rank == 7)
        r = self.base_rank()
        kills = int(round(hours * (1.5 + 0.4 * r) * self.rng.uniform(0.8, 1.2)))
        ar_dmg = int(round(hours * 12.0 * (1.0 + 0.15 * r) * self.rng.uniform(0.6, 1.3)))
        hp_dmg = (ar_dmg * 30 + 50) // 100  # T-0078: патруль бьёт по HP сильнее
        if was_dc:
            ar_dmg = (ar_dmg * 130 + 50) // 100  # T-0072: износ AR ×1.3
        base_xp = int(kills * (12 + 3 * r) * 0.5 + 20 * hours)
        self.award_xp(base_xp)
        req = kills + 10 * hours
        self.req += req
        self.kills += kills
        self.patrols += 1
        if self.kills >= 1:
            self.achievements.add("first_blood")
        relic_idx = self.roll_relic_patrol(hours)
        # T-0071: базовая нагрузка патруля (TH/RG/AR)
        load_th = [0, 8, 15, 22][hours]
        load_rg = [0, 3, 6, 10][hours]
        load_ar = [0, 12, 22, 35][hours]
        if was_dc:
            load_ar = (load_ar * 130 + 50) // 100  # T-0072: износ ×1.3
        self.add_thirst(load_th)
        self.add_rage(load_rg)
        pct = max(-90, self.param_sum("armor_damage_taken_pct"))
        ar_eff = ar_dmg
        if pct < 0:
            ar_eff = max(1, ar_dmg * (100 + pct) // 100) if ar_dmg > 0 else 0
        self.armor = max(0, self.armor - ar_eff - load_ar)
        self.hp = max(0, self.hp - hp_dmg)
        if self.hp == 0:
            self.handle_zero_hp("patrol", "patrol")
            return
        if was_dc and self.hp > 0:
            # T-0072: каждые 10 фрагов в патруле +4 HP (не выше 100)
            self.hp = min(100, self.hp + (kills // 10) * 4)
            if self.rank == 7:
                self.dc_survived_sortie()
        # T-0071: онлайн-событие завершения патруля — бросок при RG=100
        if self.rage >= 100 and not self.dead:
            self.roll_rage("patrol_end")
        if self.dead:
            return

    def _sortie_relic(self, minutes: int) -> int:
        chance_bp = 300 if minutes == 5 else 150  # T-0073: 35% за 5-мин вылазку
        if self.rng.randrange(10000) >= chance_bp:
            return -1
        open_t = self.open_tiers()
        if open_t >= 3:
            # T-0146: тир IV из вылазки убран — пул 1..3 (33/33/34).
            weights = [33, 33, 34, 0]
        else:
            share = 100 // open_t
            weights = [share if i < open_t else 0 for i in range(4)]
        if self.rank == 7:
            # T-0072: шанс III/IV тиров в вылазке +15% (вес ×1.15)
            weights[2] = (weights[2] * 115 + 50) // 100
            weights[3] = (weights[3] * 115 + 50) // 100
        if open_t >= 3:
            # T-0150: «вес тира III» (Кровь +15) — только если тир III доступен.
            weights[2] += max(0, self.param_sum("tier3_loot_bonus_pct"))
        tier = self.roll_tier(weights)
        if tier <= 0:
            return -1
        return self.grant_relic_tier(tier)

    def optimal_farm_eligible(self) -> bool:
        # T-0077: перед активной вылазкой добираем HP/AR до полных (кроме Роты/Дредноута)
        return (self.optimal and self.activities != "patrol" and
                self.rank not in (7, 8, 9) and self.rank < 6 and
                self.open_tiers() >= 4 and not self.guard_eligible())

    def evac_limit(self) -> float:
        # T-0076: active_only*/optimal гарантированно эвакуируются при HP<=25%
        if self.emergency_evac:
            return max(self.evac_thr, 0.25)
        return self.evac_thr

    def do_sortie(self, minutes: int) -> None:
        hp0 = self.hp
        ar0 = self.armor
        th0 = self.thirst * 100 + self.thirst_frac
        rg0 = self.rage * 100 + self.rage_frac
        evac0 = self.evacs
        burial0 = self.burial_events
        self._sortie_kills = 0
        self._sortie_contacts = 0
        self._sortie_ar_prexp = ar0
        self._sortie_hp_prexp = hp0
        self._do_sortie_impl(minutes)
        ar_end = self._sortie_ar_prexp
        hp_end = self._sortie_hp_prexp
        self.last_sortie = {
            "minutes": minutes,
            "kills": self._sortie_kills,
            "contacts": self._sortie_contacts,
            "ar_dmg": max(0, ar0 - ar_end),
            "hp_dmg": max(0, hp0 - hp_end),
            "th_gain": round((self.thirst * 100 + self.thirst_frac - th0) / 100.0, 2),
            "rg_gain": round((self.rage * 100 + self.rage_frac - rg0) / 100.0, 2),
            "evac": self.evacs > evac0,
            "buried": self.burial_events > burial0,
            "dead": self.dead,
        }

    def _do_sortie_impl(self, minutes: int) -> None:
        import math
        self.log_event("sortie_start", minutes=minutes, hp=self.hp, armor=self.armor,
                       thirst=self.thirst, rage=self.rage, req=self.req)
        dur = minutes * 60
        self.advance_to(self.time + dur)
        if self.dead:
            return
        was_dc = (self.rank == 7)
        r = self.base_rank()
        weapon = WEAPONS[r]
        crit_bonus = self.param_sum("crit_window_bonus_pct")
        crit_factor = 0.80 + 0.20 * min(1.5, weapon["crit_ms"] / 300.0)
        if crit_bonus:
            crit_factor += 0.0004 * crit_bonus
        # T-0077: калибровка боевой модели по C-ядру.
        # В C-радаре блип виден несколько тиков, а перегрев сбрасывается
        # прожатием [A] (jam clear), поэтому одна цель имеет несколько окон
        # на выстрел, а не один бросок skill*crit.
        p_shot = max(0.05, min(0.98, self.skill * crit_factor))
        # T-0077b: шесть окон выстрела на спавн.
        def hit_at_least(need: int, p: float, n: int = 6) -> float:
            if need <= 0:
                return 1.0
            if need > n:
                return 0.0
            # P(Bin(n,p) >= need)
            prob = 0.0
            for k in range(need, n + 1):
                prob += math.comb(n, k) * (p ** k) * ((1.0 - p) ** (n - k))
            return prob
        dmg = max(1, int(weapon["damage"]))
        # T-0079c / T-0079e: волны идут по сценариям C-радара (одиночка 1,
        # рой 2-3 медленные, смешанный 2), спавн раз в 4 с; после зачистки
        # волны «выдох» 2.5 с. Модель пошаговая по времени, цели по HP
        # (30 single, 50 swarm, 25 jumper/shooter); 6 окон на цель и выдох
        # в ~70% зачищенных волн откалиброваны по radar_probe C-ядра.
        p_kill_by = {}
        for ehp in (30, 50, 25):
            need = (ehp + dmg - 1) // dmg
            p_kill_by[ehp] = max(0.05, min(0.99, hit_at_least(need, p_shot, 6)))
        t_ms = 1000.0
        dur_ms = dur * 1000.0
        spawn_count = 0
        kills = 0
        while t_ms < dur_ms:
            wave = int(t_ms // 4000.0) % 3
            if wave == 0:
                kinds = [30]
            elif wave == 1:
                kinds = [50] * (2 + self.rng.randrange(2))
            elif self.rng.randrange(100) < 50:
                kinds = [30, 25]
            else:
                kinds = [25, 30]
            cleared = True
            for ehp in kinds:
                spawn_count += 1
                if self.rng.random() < p_kill_by[ehp]:
                    kills += 1
                else:
                    cleared = False
            breath = cleared and self.rng.random() < 0.70
            t_ms += 4000.0 + (2500.0 if breath else 0.0)
        missed = spawn_count - kills
        contacts = min(missed, int(missed * self.rng.uniform(0.35, 0.75)))
        self._sortie_kills = kills
        self._sortie_contacts = contacts
        if was_dc:
            contacts = min(missed, int(contacts * 1.25) + (1 if contacts > 0 else 0))
        empty_misses = max(0, missed - contacts)
        if empty_misses:
            # T-0071: +0.5 TH за холостой выстрел в пустоту
            self.add_thirst_centi(self._th_gain_centi(50) * empty_misses)
        if kills:
            # T-0073: +0.1 TH за фраг на радаре
            self.add_thirst_centi(self._th_gain_centi(10) * kills)
        if was_dc and kills > 0:
            # T-0072: вампиризм — криты/парирования лечат (приближение симулятора)
            p_crit = min(0.60, 0.18 + 0.15 * crit_factor)
            crit_heal = 2 * int(round(kills * p_crit))  # T-0075: +2 HP за крит
            parry_heal = 2 * int(contacts * 0.20) if r == 2 else 0  # +2 HP за парирование
            self.hp = min(100, self.hp + crit_heal + parry_heal)
        buried = False
        evac = False
        for _ in range(contacts):
            roll = self.rng.randrange(100)
            if roll < 45:
                dmg = ENEMY_CENTER["single"]
            elif roll < 65:
                dmg = ENEMY_CENTER["swarm"]
            elif roll < 80:
                dmg = ENEMY_CENTER["jumper"]
            else:
                dmg = ENEMY_CENTER["shooter"]
            if was_dc:
                dmg = (dmg * 120 + 99) // 100  # T-0072: прорыв к центру +20%
            self.apply_center_damage(dmg)
            self.log_event("contact", dmg=dmg, hp=self.hp, armor=self.armor)
            if self.hp <= 0:
                if self.handle_zero_hp("sortie", "contact"):
                    return
                buried = True
                break
            self.add_thirst(self._th_gain(5))  # T-0071: прорыв +5 TH
            self.center_rage()
            self.roll_rage("contact")
            if self.dead:
                return
            if self.hp <= self.max_hp() * self.evac_limit():
                evac = True
                break
        if not buried:
            if self.hp <= self.max_hp() * self.evac_limit():
                evac = True
            if minutes == 5 and not evac:
                # T-0077b: в C-ядре 5-мин босс добивается за 30 с нормальным
                # темпом; Python не должен считать его провал частым.
                p_boss = min(0.98, 1.0 - (1.0 - p_shot) ** 6)
                if self.rng.random() < p_boss:
                    kills += 1
                    self.add_thirst_centi(self._th_gain_centi(10))  # T-0073: +0.1 TH за босса
                    self.achievements.add("patriarch")
                    # T-0071: победа над Патриархом — 25% шанс Пера (если тир IV открыт)
                    if self.open_tiers() >= 4 and not self.relics[32] and self.rng.randrange(100) < 25:
                        self.unlock_relic(32)
                else:
                    pct = 35
                    if was_dc:
                        pct = (pct * 120 + 99) // 100  # T-0072: удар босса +20%
                    hits = 1 if self.rng.random() < 0.55 else 2
                    for _ in range(hits):
                        self.armor = max(0, self.armor - self.max_armor() * pct // 100)
                        self.hp = max(0, self.hp - self.max_hp() * pct // 100)
                        if self.hp <= 0:
                            if self.handle_zero_hp("sortie", "boss_hit"):
                                return
                            buried = True
                            break
                        self.add_thirst(self._th_gain(5))  # T-0071: удар босса = прорыв
                        self.center_rage()
                        self.roll_rage("boss_hit")
                        if self.dead:
                            return
                        if self.hp < self.max_hp() * 0.40:
                            break
        if not evac and not buried and contacts <= 2:
            # T-0076: 0 прорывов −4/−8/−12; 1–2 — −2/−4/−6; ≥3 — 0
            if contacts == 0:
                victory_delta = {2: -4, 3: -8, 5: -12}.get(minutes, 0)
            else:
                victory_delta = {2: -2, 3: -4, 5: -6}.get(minutes, 0)
            if victory_delta:
                self.add_rage(victory_delta)
        self._sortie_ar_prexp = self.armor
        self._sortie_hp_prexp = self.hp
        frag_base = kills * (12 + 3 * r)
        frag_scaled = self.scaled_xp(frag_base)
        if evac and not buried:
            xp = frag_scaled * 30 // 100
            self.add_xp(xp)
            # T-0075: эвакуация +6 RG, без броска срыва; RG зажимается 99
            self.add_rage(6)
            if self.rank != 7 and self.rage >= 100:
                self.rage = 99
                self.rage_frac = 0
            self.evacs += 1
            self.kills += kills
            if self.kills >= 1:
                self.achievements.add("first_blood")
            if self.rank == 7:
                self.dc_survived_sortie()
            return
        bonus = self.scaled_xp(60 + 15 * r)
        self.add_xp(frag_scaled + bonus)
        self.req += (kills + 25 + 5 * r) * 2  # T-0071: реквизиция за вылазку ×2
        self.kills += kills
        self.sorties += 1
        if self.kills >= 1:
            self.achievements.add("first_blood")
        self._sortie_relic(minutes)
        if self.rank == 7:
            self.dc_survived_sortie()

    # --- политика бота -------------------------------------------------------
    def pick_patrol_hours(self) -> int:
        r = self.base_rank()
        if self.scout_only:
            return 1
        if self.activities == "patrol":
            return 1  # T-0078: безопасный контрольный дозор — только 1 ч
        return self.rng.choice(PATROL_H[min(r, 6)])

    def choose_activity(self) -> None:
        r = self.base_rank()
        if self.optimal:
            # T-0077: эталонный игрок — та же экономика, что у attentive,
            # но с обязательной опекой, упреждающими ритуалами, полным
            # HP/AR перед 3/5-мин вылазкой и экстренной эвакуацией HP<=25%.
            if self.rank == 7:
                if self.hp > self.max_hp() * 0.60:
                    self.do_sortie(2)
                else:
                    self.do_patrol(1)
                return
            if self.rank in (8, 9):
                if self.hp > self.max_hp() * 0.60 and self.armor > self.max_armor() * 0.50:
                    self.do_sortie(2)
                else:
                    self.do_patrol(1)
                return
            if self.activities == "patrol":
                self.do_patrol(self.pick_patrol_hours())
                return
            # T-0077b: после достижения Гвардии — только безопасные патрули 1 ч.
            if self.rank >= 6 or self.guard_eligible():
                self.do_patrol(1)
                return
            full = (self.hp >= self.max_hp() and self.armor >= self.max_armor())
            safe2 = (self.hp * 100 >= self.max_hp() * 85 and
                     self.armor * 100 >= self.max_armor() * 80 and
                     self.rage <= 60)
            choices = ACTIVE_MIN[min(r, 6)]
            if safe2:
                if (self.open_tiers() >= 4 and full and self.rage <= 50 and
                        5 in choices):
                    self.do_sortie(5)
                elif (full and self.rage <= 50 and 3 in choices):
                    self.do_sortie(3)
                else:
                    self.do_sortie(2)
            else:
                if self.level < 9:
                    self.do_patrol(1)
                else:
                    self.do_patrol(1)
            return
        if self.rank == 7:
            # Рота Смерти (T-0072): без лимита 3 вылазок; выбираем безопаснее
            if self.activities == "patrol":
                self.do_patrol(1)
            elif self.activities in ("sortie", "scout"):
                self.do_sortie(2)
            elif self.hp > self.max_hp() * 0.60:
                self.do_sortie(2)
            else:
                self.do_patrol(1)
            return
        if self.rank in (8, 9):
            # финальная форма: вылазки/патрули
            if self.activities == "patrol":
                self.do_patrol(1)
            elif self.activities == "sortie":
                self.do_sortie(2)
            elif self.rng.random() < 0.6:
                self.do_sortie(2)
            else:
                self.do_patrol(1)
            return
        if self.activities == "patrol":
            self.do_patrol(self.pick_patrol_hours())
            return
        if self.activities == "sortie":
            choices = ACTIVE_MIN[0 if self.scout_only else min(r, 6)]
            if self.level >= 15 and self.rage < 60 and self.rng.random() < 0.55:
                self.do_sortie(5)
            else:
                self.do_sortie(self.rng.choice(choices))
            return
        if self.care and self.hp < self.max_hp() * self.heal_thr:
            self.do_patrol(1)
            return
        if not self.scout_only and self.level >= 15 and self.rage < 60:
            if self.rng.random() < 0.55:
                self.do_patrol(3)
            else:
                self.do_sortie(5)
            return
        choices = ACTIVE_MIN[0 if self.scout_only else min(r, 6)]
        if self.care and self.hp < self.max_hp() * 0.75 and len(choices) > 1:
            choices = [d for d in choices if d < 5] or choices
        if self.rng.random() < 0.62:
            dur = self.rng.choice(choices)
            if self.care and self.req < 15 and self.rng.random() < 0.5:
                dur = 2
            self.do_sortie(dur)
        else:
            self.do_patrol(self.pick_patrol_hours())

    def run(self, horizon_sec: int) -> None:
        offline_next = 3 * 86400 if self.offline72 else None
        while not self.dead and self.time < horizon_sec:
            if offline_next is not None and self.time >= offline_next:
                # «Оффлайн 72 ч»: 72 часа без активных действий (кап RG 99%)
                target = min(horizon_sec, self.time + 72 * 3600)
                self.advance_to(target, offline=True)
                offline_next += 7 * 86400
                continue
            acted = False
            maxhp = self.max_hp()
            maxar = self.max_armor()
            if self.optimal:
                # T-0077: обязательный порог HP<85%/AR<80%; до полных HP/AR
                # добираемся только перед 3/5-мин фарм-вылазкой.
                heal_cut = 0.85
                repair_cut = 0.80
                # T-0077b: при низком HP не тратить последние рекв. на броню —
                # копить на Апотекарион (иначе смерть в патруле без лечения).
                if self.hp < maxhp * heal_cut:
                    if self.req >= 20 and self.do_apothecary():
                        acted = True
                elif self.armor < maxar * repair_cut and self.req >= 1:
                    if self.do_repair():
                        acted = True
                if (not acted and self.optimal and self.level >= 15 and
                        self.rank < 6 and not self.guard_eligible() and self.req >= 60):
                    if self.hp < maxhp:
                        if self.do_apothecary():
                            acted = True
                    if self.armor < maxar:
                        if self.do_repair():
                            acted = True
                if not acted and self.rank != 7:
                    if self.rage >= 48 or self.thirst >= 68:
                        # T-0077b: чашу — только при запасе реквизиции под лечение;
                        # T-0079e: пороги упреждающей опеки подняты (48/68), иначе
                        # новый темп радара T-0079c даёт Жажде накопиться к срыву.
                        if self.thirst >= 68 and self.req >= 40:
                            acted = self.do_chalice()
                        else:
                            acted = self.do_art()
            elif self.care:
                # лечение/ремонт при необходимости (в Роте Смерти тоже доступны)
                if self.hp < maxhp * self.heal_thr and self.req >= 2:
                    if self.do_apothecary():
                        acted = True
                if (not acted and self.hp >= maxhp * self.heal_thr * 0.85 and
                        self.armor < maxar * 0.80 and self.req >= 1):
                    if self.do_repair():
                        acted = True
                if not acted and self.rank != 7 and self.ritual_care:
                    if self.rage >= 80 or (self.thirst >= 70 and self.rage >= 55):
                        acted = self.do_art()
                    elif self.thirst >= 65 and self.req >= 20 and self.rage < 55:
                        acted = self.do_chalice()
                    elif self.thirst >= 72 or self.rage >= 70:
                        acted = self.do_art()
            if not acted:
                self.choose_activity()
            if self.dead or self.time >= horizon_sec:
                break
            rest = self.rng.randrange(20 * 60, 70 * 60)
            self.advance_to(min(horizon_sec, self.time + rest))


def _mean(vals):
    return round(statistics.mean(vals), 2) if vals else 0.0


def _median(vals):
    return round(statistics.median(vals), 2) if vals else 0.0


def summarize(lives, horizon_days, seed, scenario="attentive"):
    n = len(lives)
    died = [l for l in lives if l.dead]
    survived = [l for l in lives if not l.dead]
    death_rate = len(died) / n if n else 0.0
    dc_rate = sum(1 for l in lives if l.became_dc) / n if n else 0.0
    dread_rate = sum(1 for l in lives if l.became_dread) / n if n else 0.0
    guard_rate = sum(1 for l in lives if l.reached_guard) / n if n else 0.0
    causes = {}
    for l in lives:
        if l.dead and l.cause:
            causes[l.cause] = causes.get(l.cause, 0) + 1
    days = [l.time / 86400.0 for l in died]
    days_all = [l.time / 86400.0 for l in lives]
    med_death = statistics.median(days) if days else 0.0
    med_time = statistics.median(days_all) if days_all else 0.0
    ranks = {}
    for l in lives:
        key = RANK_NAMES[l.rank] if l.rank < len(RANK_NAMES) else str(l.rank)
        ranks[key] = ranks.get(key, 0) + 1
    max_ranks = {}
    for l in lives:
        k = RANK_NAMES[l.max_rank] if not l.became_dc else "был в Роте Смерти"
        max_ranks[k] = max_ranks.get(k, 0) + 1
    relics = [l.relics_gained for l in lives]
    levels = [l.level for l in lives]
    max_levels = [l.max_level for l in lives]
    kills = [l.kills for l in lives]
    fall_days = [l.first_dc_time / 86400.0 for l in lives if l.first_dc_time is not None]
    dread_days = [l.first_dread_time / 86400.0 for l in lives if l.first_dread_time is not None]
    guard_days = [l.first_guard_time / 86400.0 for l in lives if l.first_guard_time is not None]
    care_req = [l.req_care for l in lives]
    art_min = [l.art_seconds / 60.0 for l in lives]
    sub_f = sum(1 for l in lives if l.dread_sub == "furioso")
    sub_l = sum(1 for l in lives if l.dread_sub == "librarian")
    total_rolls = sum(l.rage_rolls for l in lives)
    total_resists = sum(l.rage_resists for l in lives)
    total_psy_shocks = sum(l.psy_shocks for l in lives)
    entry_sources = {}
    entry_ranks = {}
    death_contexts = {}
    dc_death_contexts = {}
    death_ranks = {}
    death_level_buckets = {}
    roll_sources = {}
    for l in lives:
        if l.became_dc:
            src = l.dc_entry_source or "unknown"
            entry_sources[src] = entry_sources.get(src, 0) + 1
            rk = RANK_NAMES[l.dc_entry_rank] if l.dc_entry_rank is not None and l.dc_entry_rank < len(RANK_NAMES) else "?"
            entry_ranks[rk] = entry_ranks.get(rk, 0) + 1
        if l.dead:
            ctx = l.death_context or "unknown"
            death_contexts[ctx] = death_contexts.get(ctx, 0) + 1
            rk = RANK_NAMES[l.death_rank] if l.death_rank is not None and l.death_rank < len(RANK_NAMES) else "?"
            death_ranks[rk] = death_ranks.get(rk, 0) + 1
            lvl = l.death_level or 1
            bucket = "1-2" if lvl <= 2 else "3-8" if lvl <= 8 else "9-14" if lvl <= 14 else "15-20"
            death_level_buckets[bucket] = death_level_buckets.get(bucket, 0) + 1
            if l.cause == "death_company":
                dc_death_contexts[ctx] = dc_death_contexts.get(ctx, 0) + 1
        for k, v in l.rage_roll_sources.items():
            roll_sources[k] = roll_sources.get(k, 0) + v
    return {
        "scenario": scenario,
        "seed": seed,
        "lives": n,
        "horizon_days": horizon_days,
        "policy_version": (POLICY_VERSION + "+optimal" if scenario == "optimal" else POLICY_VERSION),
        "died": len(died),
        "survived": len(survived),
        "death_rate": round(death_rate, 4),
        "death_company_rate": round(dc_rate, 4),
        "dreadnought_rate": round(dread_rate, 4),
        "guard_rate": round(guard_rate, 4),
        "median_days_death": round(med_death, 2),
        "mean_days_death": _mean(days),
        "median_days_any": round(med_time, 2),
        "mean_days_first_fall": _mean(fall_days),
        "median_days_first_fall": _median(fall_days),
        "mean_days_first_dread": _mean(dread_days),
        "mean_days_guard": _mean(guard_days),
        "median_days_guard": _median(guard_days),
        "mean_req_care": _mean(care_req),
        "mean_art_min": _mean(art_min),
        "mean_chalices": _mean([l.chalices for l in lives]),
        "mean_heals": _mean([l.heals for l in lives]),
        "mean_repairs": _mean([l.repairs for l in lives]),
        "mean_relics": _mean(relics),
        "mean_level": _mean(levels),
        "mean_max_level": _mean(max_levels),
        "mean_kills": round(statistics.mean(kills), 1) if kills else 0.0,
        "rage_rolls": total_rolls,
        "rage_resists": total_resists,
        "dread_subtypes": {"furioso": sub_f, "librarian": sub_l},
        "causes": dict(sorted(causes.items())),
        "final_ranks": dict(sorted(ranks.items())),
        "max_ranks": dict(sorted(max_ranks.items())),
        "total_sorties": sum(l.sorties for l in lives),
        "total_patrols": sum(l.patrols for l in lives),
        "total_evacs": sum(l.evacs for l in lives),
        "total_arts": sum(l.arts for l in lives),
        "total_relics": sum(l.relics_gained for l in lives),
        "burial_events": sum(l.burial_events for l in lives),
        "mean_dc_days": _mean([l.dc_days_survived for l in lives]),
        "mean_dc_sorties": _mean([l.dc_sorties_survived for l in lives]),
        "dc_entry_sources": dict(sorted(entry_sources.items())),
        "dc_entry_ranks": dict(sorted(entry_ranks.items())),
        "dc_entry_hp_mean": _mean([l.dc_entry_hp for l in lives if l.became_dc]),
        "death_contexts": dict(sorted(death_contexts.items())),
        "dc_death_contexts": dict(sorted(dc_death_contexts.items())),
        "death_by_rank": dict(sorted(death_ranks.items())),
        "death_level_buckets": dict(sorted(death_level_buckets.items())),
        "rage_roll_sources": dict(sorted(roll_sources.items())),
        "psy_shocks": total_psy_shocks,
    }


def print_report(s):
    lines = [
        f"== Вахагочи v3 — симулятор 1000 жизней [{s['scenario']}] ==",
        f"сид: {s['seed']}, жизней: {s['lives']}, горизонт: {s['horizon_days']} сут",
        f"погибли: {s['died']} ({s['death_rate']:.1%}), дожили: {s['survived']}",
        f"Рота Смерти (срыв, хотя бы раз): {s['death_company_rate']:.1%}",
        f"Дредноут: {s['dreadnought_rate']:.1%} (Фуриозо={s['dread_subtypes']['furioso']}, "
        f"Библиарий={s['dread_subtypes']['librarian']}); Сангвинарная гвардия: {s['guard_rate']:.1%}",
        f"ср. дней до 1-го срыва: {s['mean_days_first_fall']:.2f}; до гибели: {s['mean_days_death']:.2f}; "
        f"до Дредноута: {s['mean_days_first_dread']:.2f}; до Гвардии: {s['mean_days_guard']:.2f}",
        f"медиана дней до гибели: {s['median_days_death']:.2f}; медиана времени жизни: {s['median_days_any']:.2f}",
        f"опека: реквизиции {s['mean_req_care']:.1f}, Искусство/Молитва {s['mean_art_min']:.1f} мин, "
        f"чаш {s['mean_chalices']:.1f}, лечений {s['mean_heals']:.1f}, ремонтов {s['mean_repairs']:.1f}",
        f"средние: реликвий {s['mean_relics']:.2f}, уровень {s['mean_level']:.2f}, "
        f"макс. уровень {s['mean_max_level']:.2f}, фрагов {s['mean_kills']:.1f}",
        f"броски срыва: {s['rage_rolls']}, успешных сопротивлений: {s['rage_resists']}",
        "причины гибели: " + ", ".join(f"{k}={v}" for k, v in s["causes"].items()),
        "итоговые ранги: " + ", ".join(f"{k}={v}" for k, v in s["final_ranks"].items()),
        "макс. достигнутый ранг: " + ", ".join(f"{k}={v}" for k, v in s["max_ranks"].items()),
        f"всего: вылазок {s['total_sorties']}, патрулей {s['total_patrols']}, эвакуаций {s['total_evacs']}, "
        f"молитв/искусства {s['total_arts']}, реликвий {s['total_relics']}",
        f"погребений: {s.get('burial_events', 0)}; в Роте пережито дней (ср.): {s.get('mean_dc_days', 0):.2f}, "
        f"выходов (ср.): {s.get('mean_dc_sorties', 0):.2f}",
        f"политика: {s.get('policy_version', '?')}; вход в Роту: {s.get('dc_entry_sources', {})}; "
        f"гибель по контексту: {s.get('death_contexts', {})}; в Роте: {s.get('dc_death_contexts', {})}",
        f"смерти по рангу: {s.get('death_by_rank', {})}; по уровню: {s.get('death_level_buckets', {})}; "
        f"броски по источнику: {s.get('rage_roll_sources', {})}",
    ]
    print("\n".join(lines))


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Симулятор «Вахагочи» v3 (1000 жизней)")
    ap.add_argument("--lives", type=int, default=1000)
    ap.add_argument("--seed", type=int, default=20261217)
    ap.add_argument("--horizon-days", type=int, default=30)
    ap.add_argument("--scenario", type=str, default="attentive", choices=list(SCENARIOS))
    ap.add_argument("--all-scenarios", action="store_true")
    ap.add_argument("--optimal", action="store_true",
                    help="T-0075: эталонный планировщик (сценарий optimal)")
    ap.add_argument("--json", type=str, default="")
    ap.add_argument("--trace-deaths", type=int, default=0,
                    help="напечатать последние события для первых N погибших (один сценарий)")
    args = ap.parse_args(argv)
    if args.lives <= 0:
        print("lives должно быть > 0", file=sys.stderr)
        return 2
    if args.optimal and not args.all_scenarios:
        args.scenario = "optimal"
    horizon = args.horizon_days * 86400
    if args.all_scenarios:
        result = {
            "seed": args.seed,
            "lives": args.lives,
            "horizon_days": args.horizon_days,
            "scenarios": {},
        }
        for name in SCENARIOS:
            lives = []
            for i in range(args.lives):
                life = Life(args.seed, i, name)
                life.run(horizon)
                lives.append(life)
            summary = summarize(lives, args.horizon_days, args.seed, name)
            result["scenarios"][name] = summary
            print_report(summary)
            print()
        if args.json:
            out = pathlib.Path(args.json)
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding="utf-8")
        return 0
    lives = []
    for i in range(args.lives):
        life = Life(args.seed, i, args.scenario)
        life.run(horizon)
        lives.append(life)
    summary = summarize(lives, args.horizon_days, args.seed, args.scenario)
    print_report(summary)
    if args.trace_deaths > 0:
        shown = 0
        for l in lives:
            if l.dead and shown < args.trace_deaths:
                shown += 1
                print(f"-- trace life #{shown}: died {l.cause}/{l.death_context} at {l.time/86400:.2f}d")
                for ev in l.events:
                    print("   ", ev)
    if args.json:
        out = pathlib.Path(args.json)
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(json.dumps(summary, ensure_ascii=False, indent=2), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
