#!/usr/bin/env python3
"""Headless-симулятор баланса «Вахагочи» (этап 2, Python stdlib).

Два прогона:
  --lives N    — N жизней бойца (по умолчанию 1000) до горизонта --horizon-days
                 (по умолчанию 30 игровых суток): уход, Изъян, вылазки с радаром,
                 приказы дня, тренировки, Искусство, чаша, боссы, Рубикон, Рота Смерти.
  --sweeps N   — N независимых зачисток с радаром (5/15/45 мин × 6 отсеков ×
                 3 снаряжения): доля пропущенных блипов → засады → травмы.

Правила зеркалят ядро C99 (core/*.c): тик 1 мин, распад шкал, Жажда/Ярость,
авторасчёт вылазки, расписание блипов, бой с боссом, Рубикон. Числа баланса
этапа 2 (BAL) продублированы в core/*.c и DECISIONS.md; менять только парой.
Контент читается из tools/content/*.json (после validate.py).
"""
from __future__ import annotations

import argparse
import json
import math
import pathlib
import random
import statistics
import sys

HERE = pathlib.Path(__file__).resolve().parent
CONTENT = HERE.parent / "content"
if str(CONTENT) not in sys.path:
    sys.path.insert(0, str(CONTENT))

import validate as content_validate  # noqa: E402

STATS = ("strength", "agility", "will", "endurance")
SKINS = ("blood_angels", "flesh_tearers", "angels_vermillion", "lamenters")
DURATIONS = (5, 15, 45)
DANGER = {"radiation": 1, "flooded": 1, "psychosis": 1,
          "reinforcements": 2, "heavy_combat": 2, "warp_distortion": 2}
BOSS_CHANCE = 0.35          # шанс встретить босса отсека в первой зачистке там
MISSIONS_PER_DAY = 2        # темп игрока: не больше 2 вылазок в сутки

# --- Числа баланса этапа 2 (те же в core/*.c; см. DECISIONS.md) -----------------
BAL = {
    "decay_satiety_min": 10,     # -1 каждые 10 мин = 6/ч (как этап 1)
    "decay_energy_min": 90,      # 1/ч (1 ед. за 90 мин)
    "decay_equipment_min": 30,   # 2/ч
    "decay_tradition_min": 30,   # 2/ч
    "xp_base": 6.0,              # xp = xp_base × factor × danger × ...
    "req_base": 5.0,             # реквизиция = req_base × factor × danger × ...
    "xp_dread_mul": 1.15,
    "xp_low_energy_mul": 0.85,   # Энергия < 20
    "injury_low_equip_mul": 1.25,  # Снаряжение < 30
    "injury_base": 4.0,
    "injury_per_factor": 1.0,
    "heavy_chance_pct": 30,
    "thresholds": (300, 900, 1800),  # XP: Тактик / ветка / Сангвинарная гвардия
    "feed_cost": 10,
    "feed_satiety": 25,
    "feed_energy": 12,
    "heal_light": 20,
    "heal_heavy": 50,
    "art_thirst": -20,
    "art_rage": -10,
    "art_tradition": 15,
    "art_equipment": 12,
    "chalice_rage": -25,
    "chalice_tradition": 10,
    "chalice_risk_rage": 60,
    "chalice_risk_pct": 20,
    "chalice_cooldown_min": 1440,  # чаша — ритуал раз в сутки
    "train_energy": 15,
    "train_thirst": 3,
    "dozor_xp": 3,
    "dozor_req": 2,
    "dozor_relic_pct": 12,
    "heavy_rage": 25,
    "thirst_combat_factor": 2,   # thirst += factor × 2 за вылазку
    "rage_combat_base": 2,       # при thirst > 70: rage += 2 + factor/2
}


def clamp(v, lo=0, hi=100):
    return lo if v < lo else hi if v > hi else v


class Content:
    def __init__(self):
        data, errors, warnings, counts = content_validate.validate_all(stage=2)
        if errors:
            raise SystemExit("Контент не прошёл валидатор: " + "; ".join(errors[:5]))
        self.data = data
        self.warnings = warnings
        self.counts = counts
        self.sectors = data["sectors"]
        self.equipment = data["equipment"]
        self.skins = {o["id"]: o for o in data["orders"] if o["kind"] == "skin"}
        self.order = next(o for o in data["orders"] if o["kind"] == "order")
        self.day_orders = {d["id"]: d for d in data["day_orders"]}
        self.day_order_ids = [d["id"] for d in data["day_orders"]]
        self.bosses = {b["id"]: b for b in data["bosses"]}
        self.enemies = {e["id"]: e for e in data["enemies"]}
        self.relics = {r["id"]: r for r in data["relics"]}
        self.events = data["events"]


class Fighter:
    def __init__(self, content: Content, skin_id: str):
        skin = content.skins.get(skin_id, content.order)
        self.skin = skin_id
        self.stats = {k: 30 for k in STATS}
        for k, delta in skin.get("stat_shift", {}).items():
            self.stats[k] = clamp(self.stats[k] + delta, 0, 99)
        self.care = {"satiety": 70, "energy": 75, "equipment": 65, "tradition": 50}
        self.thirst = 0
        self.rage = 0
        self.xp = 0
        self.req = 100
        self.career_stage = 1
        self.branch = None
        self.pending_branch = 0
        self.dreadnought = None
        self.primaris = 0
        self.flag_black_rage = 0
        self.dc_total = 0
        self.dc_used = 0
        self.injuries = []          # [(kind, severity)]
        self.relic_count = 0
        self.missions = 0
        self.kills = 0
        self.chalice_ready = 0
        self.pending_rubicon = 0
        self.gene_seed = 0

    def heavy_count(self):
        return sum(1 for _, sev in self.injuries if sev == 2)


class Sim:
    def __init__(self, content: Content, seed: int, bal: dict | None = None):
        self.c = content
        self.seed = seed
        self.rng = random.Random(seed)
        self.bal = dict(BAL)
        if bal:
            self.bal.update(bal)

    # ---------- ядро: прогрессия / Изъян (зеркало core/*.c) ----------
    def add_stat(self, f: Fighter, stat: str, delta: int):
        f.stats[stat] = clamp(f.stats[stat] + delta, 0, 99)

    def check_promotion(self, f: Fighter, log: dict):
        if f.dreadnought is not None:
            return
        guard = 0
        while guard < 4:
            guard += 1
            t1, t2, t3 = self.bal["thresholds"]
            if f.career_stage == 1 and f.xp >= t1:
                f.career_stage = 2
                continue
            if f.career_stage == 2:
                if f.xp >= t2:
                    f.pending_branch = 1
                break
            if f.career_stage == 3:
                if (f.xp >= t3 and not f.flag_black_rage and f.branch
                        and f.dreadnought is None):
                    f.career_stage = 4
                    if log.get("sg_tick") is None:
                        log["sg_tick"] = self.tick
                break
            break

    def add_xp(self, f: Fighter, xp: int, log: dict):
        f.xp += int(xp)
        self.check_promotion(f, log)

    def add_thirst(self, f: Fighter, delta: int):
        f.thirst = clamp(f.thirst + delta, 0, 100)

    def add_rage(self, f: Fighter, delta: int):
        f.rage = clamp(f.rage + delta, 0, 100)

    def check_dc(self, f: Fighter, log: dict):
        if f.flag_black_rage or f.rage < 100:
            return
        f.flag_black_rage = 1
        f.rage = 100
        f.dc_total = 3 + self.rng.randrange(3)
        f.dc_used = 0
        log["dc_tick"] = self.tick

    def add_injury(self, f: Fighter, kind: int, severity: int, log: dict):
        if len(f.injuries) < 12:
            f.injuries.append((kind, severity))
        drop = 4 if severity == 2 else 1
        stat = ("agility", "agility", "endurance", "will", "endurance", "endurance", "agility")[kind % 7]
        self.add_stat(f, stat, -drop)
        if severity == 2:
            self.add_rage(f, self.bal["heavy_rage"])
            if f.heavy_count() >= 2 and f.dreadnought is None:
                f.pending_rubicon = 1
        log["injury_count"] += 1
        if severity == 2:
            log["heavy_injury_count"] += 1
        log["injuries"].append((self.tick, kind, severity))

    def die(self, f: Fighter, cause: str, log: dict):
        if log["dead"]:
            return
        log["dead"] = True
        log["death_cause"] = cause
        log["death_tick"] = self.tick
        log["death_day"] = self.tick // 1440 + 1

    # ---------- тик ----------
    def tick_once(self, f: Fighter, log: dict):
        b = self.bal
        self.tick += 1
        t = self.tick
        if t % b["decay_satiety_min"] == 0 and f.care["satiety"] > 0:
            f.care["satiety"] -= 1
        if t % b["decay_energy_min"] == 0 and f.care["energy"] > 0:
            f.care["energy"] -= 1
        if t % b["decay_equipment_min"] == 0 and f.care["equipment"] > 0:
            f.care["equipment"] -= 1
        if t % b["decay_tradition_min"] == 0 and f.care["tradition"] > 0:
            f.care["tradition"] -= 1
        if not f.flag_black_rage:
            if f.care["satiety"] == 0 and t % 30 == 0:
                self.add_thirst(f, 1)
            elif f.care["satiety"] < 25 and t % 60 == 0:
                self.add_thirst(f, 1)
            if f.thirst > 70 and t % 30 == 0:
                self.add_rage(f, 1)
            self.check_dc(f, log)
        if t % 60 == 0:
            mods = self.day_mods(log)
            if mods.get("thirst_per_hour", 0):
                self.add_thirst(f, mods["thirst_per_hour"])
            if mods.get("rage_per_hour", 0):
                self.add_rage(f, mods["rage_per_hour"])
                self.check_dc(f, log)
        day = t // 1440 + 1
        if day != self.day:
            self.day = day
            log["order_id"] = None
            self.order_pending = True
            self.missions_today = 0
            self.offer = self.rng.sample(self.c.day_order_ids, 3)

    def advance(self, f: Fighter, log: dict, minutes: int):
        for _ in range(minutes):
            if log["dead"] or self.tick >= self.horizon:
                break
            self.tick_once(f, log)

    def day_mods(self, log: dict) -> dict:
        if log["order_id"] is None:
            return {}
        return self.c.day_orders[log["order_id"]]["modifiers"]

    # ---------- действия меню (game.c) ----------
    def act_feed(self, f: Fighter):
        b = self.bal
        if f.flag_black_rage or f.req < b["feed_cost"]:
            return False
        f.req -= b["feed_cost"]
        f.care["satiety"] = clamp(f.care["satiety"] + b["feed_satiety"])
        f.care["energy"] = clamp(f.care["energy"] + b["feed_energy"])
        return True

    def heal_cost(self, f: Fighter):
        b = self.bal
        if not f.injuries:
            return 10
        return sum(b["heal_heavy"] if sev == 2 else b["heal_light"] for _, sev in f.injuries)

    def act_heal(self, f: Fighter):
        b = self.bal
        if f.flag_black_rage:
            return False
        cost = self.heal_cost(f)
        if f.req < cost:
            return False
        f.req -= cost
        had = bool(f.injuries)
        if had:
            f.injuries = []
            f.care["satiety"] = clamp(f.care["satiety"] + 10)
        else:
            f.care["satiety"] = clamp(f.care["satiety"] + 25)
        return True

    def act_art(self, f: Fighter, log: dict):
        b = self.bal
        if f.flag_black_rage:
            return False
        self.add_thirst(f, b["art_thirst"])
        self.add_rage(f, b["art_rage"])
        f.care["tradition"] = clamp(f.care["tradition"] + b["art_tradition"])
        f.care["equipment"] = clamp(f.care["equipment"] + b["art_equipment"])
        self.advance(f, log, 60)
        return True

    def act_chalice(self, f: Fighter, log: dict):
        b = self.bal
        if f.flag_black_rage:
            return False
        if self.tick < f.chalice_ready:
            return False
        old_rage = f.rage
        self.add_rage(f, b["chalice_rage"])
        f.care["tradition"] = clamp(f.care["tradition"] + b["chalice_tradition"])
        f.chalice_ready = self.tick + b["chalice_cooldown_min"]
        if old_rage > b["chalice_risk_rage"] and self.rng.randrange(100) < b["chalice_risk_pct"]:
            self.add_injury(f, self.rng.randrange(7), 1, log)
        self.advance(f, log, 30)
        return True

    def act_train(self, f: Fighter, stat: str, log: dict):
        b = self.bal
        if f.flag_black_rage or f.care["energy"] < b["train_energy"]:
            return False
        f.care["energy"] -= b["train_energy"]
        self.add_stat(f, stat, 1)
        self.add_thirst(f, b["train_thirst"])
        self.advance(f, log, 60)
        return True

    # ---------- радар (radar.c) ----------
    def radar_window_ms_core(self, sector_idx: int, equip_idx: int) -> int:
        w = 5000
        if sector_idx == 1:
            w = 4000
        if equip_idx == 2:
            if w > 4000:
                w -= 1000
            elif w > 3000:
                w = 3000
        return w

    def radar_interval_ms(self, rng: random.Random, index: int, rate_pct: int) -> int:
        if index == 0:
            ms = rng.uniform(60000, 120000)
        else:
            ms = rng.uniform(240000, 600000)
        rate_pct = max(50, min(200, rate_pct))
        ms = ms * 100.0 / rate_pct
        return int(max(10000, ms))

    def radar_ambush(self, f: Fighter, log: dict, mission: dict):
        roll = self.rng.randrange(100)
        apply = 0
        sev = 1
        if f.thirst > 60:
            if roll < 35:
                apply, sev = 1, 1
            elif roll < 75:
                apply, sev = 1, 2
        else:
            if roll < 50:
                apply, sev = 1, 1
            elif roll < 75:
                apply, sev = 1, 2
        mission["ambushes"] += 1
        mission["missed"] += 1
        if apply:
            self.add_injury(f, self.rng.randrange(7), sev, log)
            mission["ambush_injuries"] += 1

    def radar_dozor(self, f: Fighter, log: dict, mission: dict):
        b = self.bal
        mission["dodged"] += 1
        mission["req_gained"] += b["dozor_req"]
        f.req += b["dozor_req"]
        self.add_xp(f, b["dozor_xp"], log)
        if self.rng.randrange(100) < b["dozor_relic_pct"] and f.relic_count < 40:
            f.relic_count += 1
            mission["finds"] += 1

    # ---------- вылазка (radar + combat) ----------
    def run_mission(self, f: Fighter, log: dict, sector_idx: int, equip_idx: int,
                    duration: int, p_react: float, started_dc: bool) -> dict:
        b = self.bal
        sector = self.c.sectors[sector_idx]
        equip = self.c.equipment[equip_idx]
        mods = self.day_mods(log)
        rate_pct = max(50, min(200, int(mods.get("blip_rate_multiplier", 1.0) * 100 + 0.5)))
        duration_ms = duration * 60000
        window = self.radar_window_ms_core(sector_idx, equip_idx)
        mission = {"sector": sector["id"], "equipment": equip["id"], "duration": duration,
                   "spawned": 0, "dodged": 0, "missed": 0, "ambushes": 0,
                   "ambush_injuries": 0, "result_injury": 0, "req_gained": 0, "xp_gained": 0,
                   "finds": 0}
        blip_rng = random.Random(self.rng.getrandbits(64))
        next_at = float(self.radar_interval_ms(blip_rng, 0, rate_pct))
        idx = 0
        while next_at < duration_ms:
            mission["spawned"] += 1
            notices = self.rng.random() < p_react
            expires = next_at + window
            if notices:
                self.radar_dozor(f, log, mission)
            elif expires <= duration_ms:
                self.radar_ambush(f, log, mission)
            idx += 1
            next_at = next_at + self.radar_interval_ms(blip_rng, idx, rate_pct)
        self.advance(f, log, duration)
        f.missions += 1
        if log["dead"]:
            return mission
        danger = DANGER[sector["hazard"]]
        factor = max(1, duration // 5)
        m = equip["modifiers"]
        xp_f = b["xp_base"] * factor * danger
        xp_f *= 1.0 + (m["melee"] - 50.0) / 250.0
        xp_f *= 1.0 + (m["ranged"] - 50.0) / 250.0
        xp_f *= mods.get("xp_multiplier", 1.0)
        if f.dreadnought is not None:
            xp_f *= b["xp_dread_mul"]
        if f.care["energy"] < 20:
            xp_f *= b["xp_low_energy_mul"]
        xp_f = max(0.0, xp_f)
        req_f = b["req_base"] * factor * danger * mods.get("requisition_multiplier", 1.0)
        req_f = max(0.0, req_f)
        gained_xp = int(xp_f + 0.5)
        gained_req = int(req_f + 0.5)
        chance = (b["injury_base"] + b["injury_per_factor"] * factor)
        chance *= sector["modifiers"].get("injury_risk_multiplier", 1.0)
        chance *= mods.get("injury_risk_multiplier", 1.0)
        chance *= 1.0 - (m["armor"] + m["mobility"]) / 500.0
        if f.care["equipment"] < 30:
            chance *= b["injury_low_equip_mul"]
        chance = min(95.0, max(0.0, chance))
        if self.rng.randrange(100) < int(chance + 0.5):
            sev = 2 if self.rng.randrange(100) < b["heavy_chance_pct"] else 1
            self.add_injury(f, self.rng.randrange(7), sev, log)
            mission["result_injury"] += 1
        kills = factor * (1 + self.rng.randrange(2))
        if f.flag_black_rage:
            kills += factor
        f.kills += kills
        loot_chance = 20 + int(mods.get("loot_chance_delta", 0.0) * 100) + danger * 5
        loot_chance = min(90, max(5, loot_chance))
        if self.rng.randrange(100) < loot_chance and f.relic_count < 40:
            f.relic_count += 1
            mission["finds"] += 1
        self.add_thirst(f, factor * b["thirst_combat_factor"])
        if f.thirst > 70:
            self.add_rage(f, b["rage_combat_base"] + factor // 2)
        self.check_dc(f, log)
        self.add_xp(f, gained_xp, log)
        f.req += gained_req
        mission["xp_gained"] = gained_xp
        mission["req_gained"] += gained_req
        if started_dc and not log["dead"]:
            f.dc_used += 1
            if f.dc_used >= f.dc_total:
                self.die(f, "black_rage", log)
                log["dc_death"] = True
        return mission

    def boss_fight(self, f: Fighter, log: dict, sector_idx: int, equip_idx: int):
        c = self.c
        sector = c.sectors[sector_idx]
        boss = c.bosses[sector["boss_id"]]
        equip = c.equipment[equip_idx]
        block = equip["modifiers"].get("block", 0)
        armor = equip["modifiers"]["armor"]
        if boss["kind"] == "magus":
            boss_hp, boss_dmg_base, xp, req = 60, 8, 80, 100
        else:
            boss_hp, boss_dmg_base, xp, req = 100, 11, 180, 220
        integrity = 50 + f.stats["endurance"] + armor // 5 + block // 10
        win = 0
        turns = 0
        for i in range(1, 11):
            turns = i
            dmg = 6 + f.stats["strength"] // 12 + self.rng.randrange(4)
            if f.flag_black_rage:
                dmg = dmg * 3 // 2
            if i < 5 and dmg >= boss_hp:
                dmg = boss_hp - 1
            dmg = max(1, dmg)
            boss_hp -= dmg
            if boss_hp <= 0:
                win = 1
                break
            bd = boss_dmg_base + self.rng.randrange(4)
            bd = bd * (100 - block // 4) // 100
            bd = max(1, bd)
            integrity -= bd
            if integrity <= 0:
                win = 0
                break
        turns = min(10, max(5, turns))
        log["boss_fights"] += 1
        if win:
            log["boss_wins"] += 1
            self.add_xp(f, xp, log)
            f.req += req
            return
        log["boss_losses"] += 1
        roll = self.rng.randrange(100) + f.stats["will"] // 2
        if roll < 55:
            self.die(f, "boss", log)
            return
        self.add_injury(f, self.rng.randrange(7), 2, log)
        f.pending_rubicon = 1

    # ---------- Рубикон (progression.c) ----------
    def resolve_rubicon(self, f: Fighter, log: dict):
        if not f.pending_rubicon:
            return
        log["rubicons"] += 1
        # игрок, идущий к Сангвинарной гвардии: всегда Примарис (риск ~50%)
        if True:
            roll = self.rng.randrange(100) + f.stats["will"] // 2
            if roll >= 65:
                f.primaris = 1
                f.injuries = []
                f.pending_rubicon = 0
                for st in STATS:
                    self.add_stat(f, st, 5)
                log["primaris"] += 1
                return
            self.die(f, "rubicon", log)
            log["rubicon_deaths"] += 1
            return
        f.dreadnought = "dreadnought_librarian" if f.stats["will"] >= 60 else "dreadnought_furioso"
        f.injuries = []
        f.pending_rubicon = 0
        self.add_stat(f, "will", 5)
        log["dreadnought"] += 1

    def choose_branch(self, f: Fighter):
        if f.flag_black_rage or f.dreadnought is not None:
            return
        if f.career_stage != 2 or f.xp < self.bal["thresholds"][1] or f.branch:
            return
        f.branch = "branch_terminator" if self.rng.random() < 0.5 else "branch_stormtrooper"
        f.pending_branch = 0
        f.career_stage = 3

    # ---------- жизнь (1000 жизней) ----------
    def choose_order(self, f: Fighter, log: dict):
        pending = f.pending_branch

        def score(oid):
            m = self.c.day_orders[oid]["modifiers"]
            s = 0.0
            s += (m["xp_multiplier"] - 1.0) * 100.0
            s += (m["requisition_multiplier"] - 1.0) * 60.0
            s -= (m["injury_risk_multiplier"] - 1.0) * 120.0
            s -= (m["blip_rate_multiplier"] - 1.0) * 60.0
            s -= m.get("thirst_delta_per_hour", 0) * 4.0
            s -= m.get("rage_delta_per_hour", 0) * 3.0
            if pending:
                s += m.get("xp_multiplier", 1.0) * 5.0
            return s
        best = max(self.offer, key=score)
        log["order_id"] = best
        self.order_pending = False

    def sim_life(self, life_idx: int) -> dict:
        rng = self.rng
        skin = SKINS[life_idx % len(SKINS)]
        f = Fighter(self.c, skin)
        self.tick = 0
        self.day = 1
        self.order_pending = True
        self.missions_today = 0
        self.offer = rng.sample(self.c.day_order_ids, 3)
        self.horizon = self.horizon_ticks
        p_react = rng.uniform(0.78, 0.97)
        # невнимательность игрока 0..0.6: чем больше, тем позже реакция на шкалы
        slack = rng.uniform(0.0, 0.65)
        feed_thr = 35.0 + 35.0 * slack
        art_thr = 55.0 + 45.0 * slack
        chalice_thr = 55.0 + 40.0 * slack
        log = {
            "life": life_idx, "seed": self.life_seed(life_idx), "skin": skin,
            "p_react": p_react, "slack": slack,
            "dead": False, "death_cause": None, "death_tick": None, "death_day": None,
            "dc_tick": None, "sg_tick": None, "dc_death": False,
            "order_id": None, "injury_count": 0, "heavy_injury_count": 0, "injuries": [],
            "sweeps": [], "boss_fights": 0, "boss_wins": 0, "boss_losses": 0,
            "rubicons": 0, "primaris": 0, "rubicon_deaths": 0, "dreadnought": 0,
            "missions": 0, "blips_spawned": 0, "blips_dodged": 0, "blips_missed": 0,
            "ambushes": 0, "ambush_injuries": 0, "boss_done": [],
        }
        actions = {"feed": 0, "heal": 0, "art": 0, "chalice": 0, "train": 0}
        steps = 0
        while self.tick < self.horizon and not log["dead"]:
            steps += 1
            if steps > 500000:
                log["stuck"] = True
                break
            if self.order_pending:
                self.choose_order(f, log)
            if f.pending_rubicon:
                self.resolve_rubicon(f, log)
                if log["dead"]:
                    break
            if f.pending_branch:
                self.choose_branch(f)
            if f.flag_black_rage:
                self.start_mission(f, log, p_react, actions)
                continue
            acted = False
            if f.care["satiety"] <= feed_thr and f.req >= self.bal["feed_cost"]:
                while (f.care["satiety"] <= 65 and f.req >= self.bal["feed_cost"]
                       and self.act_feed(f)):
                    actions["feed"] += 1
                acted = True
            if not acted and f.injuries and f.req >= self.heal_cost(f):
                if f.heavy_count() > 0 or f.req >= self.heal_cost(f) + 40:
                    if self.act_heal(f):
                        actions["heal"] += 1
                        acted = True
            if not acted and f.rage >= chalice_thr and self.tick >= f.chalice_ready:
                if self.act_chalice(f, log):
                    actions["chalice"] += 1
                    acted = True
            if not acted and (f.thirst >= art_thr or f.rage >= art_thr - 15):
                if self.act_art(f, log):
                    actions["art"] += 1
                    acted = True
            if (not acted and f.care["energy"] >= 55 and f.care["satiety"] >= 30
                    and f.thirst < art_thr and f.rage < chalice_thr):
                if f.stats["will"] < 45:
                    stat = "will"
                elif f.stats["endurance"] < 40:
                    stat = "endurance"
                else:
                    stat = min(STATS, key=lambda s: f.stats[s])
                if self.act_train(f, stat, log):
                    actions["train"] += 1
                    acted = True
            if acted:
                continue
            can_mission = (f.care["equipment"] >= 10
                           and (f.care["satiety"] >= 35 or f.req < 10))
            if can_mission and self.missions_today < MISSIONS_PER_DAY:
                self.start_mission(f, log, p_react, actions)
                self.missions_today += 1
                continue
            self.advance(f, log, 10)
        log["actions"] = actions
        log["final"] = {
            "tick": self.tick, "dead": log["dead"], "career_stage": f.career_stage,
            "xp": f.xp, "missions": f.missions, "req": f.req,
            "thirst": f.thirst, "rage": f.rage, "dc": f.flag_black_rage,
            "dreadnought": f.dreadnought, "injuries": len(f.injuries),
            "relics": f.relic_count, "branch": f.branch,
        }
        log["missions"] = f.missions
        return log

    def start_mission(self, f: Fighter, log: dict, p_react: float, actions: dict):
        rng = self.rng
        dc = bool(f.flag_black_rage)
        if dc:
            sector_idx = rng.randrange(6)
            duration = rng.choice(DURATIONS)
            equip_idx = rng.randrange(3)
        else:
            duration = self.choose_duration(f)
            sector_idx = self.choose_sector(f)
            equip_idx = self.choose_equipment(f, sector_idx)
        mission = self.run_mission(f, log, sector_idx, equip_idx, duration, p_react, dc)
        log["missions"] += 1
        log["blips_spawned"] += mission["spawned"]
        log["blips_dodged"] += mission["dodged"]
        log["blips_missed"] += mission["missed"]
        log["ambushes"] += mission["ambushes"]
        log["ambush_injuries"] += mission["ambush_injuries"]
        log["sweeps"].append(mission)
        sector = self.c.sectors[sector_idx]
        if (not log["dead"] and sector.get("boss_id") and not dc
                and sector["id"] not in log["boss_done"]):
            log["boss_done"].append(sector["id"])
            if rng.random() < BOSS_CHANCE:
                self.boss_fight(f, log, sector_idx, equip_idx)

    def choose_duration(self, f: Fighter) -> int:
        if f.care["satiety"] >= 45 and f.care["energy"] >= 30:
            return 45
        if f.care["satiety"] >= 35 and f.care["energy"] >= 20:
            return 15
        return 5

    def choose_sector(self, f: Fighter) -> int:
        rng = self.rng
        if f.xp < 150:
            return 0
        if f.xp < self.bal["thresholds"][1]:
            return rng.choice([0, 2, 3])
        r = rng.random()
        if r < 0.45:
            return 1
        if r < 0.75:
            return 5
        return 4

    def choose_equipment(self, f: Fighter, sector_idx: int) -> int:
        rng = self.rng
        sector = self.c.sectors[sector_idx]
        if f.injuries or sector.get("boss_id"):
            return 2
        if sector["id"] == "hive" and rng.random() < 0.3:
            return 1
        return 0

    # ---------- 1000 зачисток с радаром ----------
    def sim_sweep(self, idx: int) -> dict:
        rng = random.Random(self.sweep_seed(idx))
        sector_idx = rng.randrange(6)
        equip_idx = rng.randrange(3)
        duration = rng.choice(DURATIONS)
        p_react = rng.uniform(0.78, 0.97)
        thirst = rng.randrange(101)
        order = self.c.day_orders[rng.choice(self.c.day_order_ids)]
        f = Fighter(self.c, SKINS[idx % len(SKINS)])
        f.thirst = thirst
        log = {"dead": False, "injury_count": 0, "heavy_injury_count": 0, "injuries": []}
        self.tick = 0
        self.horizon = 10 ** 9
        log["order_id"] = order["id"]
        self.day = 1
        mission = self.run_mission(f, log, sector_idx, equip_idx, duration, p_react, False)
        mission.update({
            "p_react": p_react, "thirst": thirst,
            "window_ms": self.radar_window_ms_core(sector_idx, equip_idx),
            "injuries": log["injury_count"],
        })
        return mission

    def life_seed(self, idx: int) -> int:
        return (self.seed * 1000003 + idx * 7919 + 17) & 0xFFFFFFFF

    def sweep_seed(self, idx: int) -> int:
        return (self.seed * 5000011 + idx * 104729 + 101) & 0xFFFFFFFF

    def run_lives(self, n: int, horizon_days: int) -> dict:
        self.horizon_ticks = horizon_days * 1440
        lives = []
        base_seed = self.seed
        for i in range(n):
            self.seed = (base_seed + i * 2654435761) & 0xFFFFFFFF
            lives.append(self.sim_life(i))
        self.seed = base_seed
        return aggregate_lives(lives, horizon_days)

    def run_sweeps(self, n: int) -> dict:
        sweeps = [self.sim_sweep(i) for i in range(n)]
        return aggregate_sweeps(sweeps)


def _nonfinite(obj, path="root"):
    """Ищет NaN/inf в любой вложенной структуре отчёта."""
    bad = []
    if isinstance(obj, float):
        if not math.isfinite(obj):
            bad.append(path)
    elif isinstance(obj, dict):
        for k, v in obj.items():
            bad.extend(_nonfinite(v, f"{path}.{k}"))
    elif isinstance(obj, (list, tuple)):
        for i, v in enumerate(obj):
            bad.extend(_nonfinite(v, f"{path}[{i}]"))
    return bad


def pct(x):
    return round(100.0 * x, 2)


def safe_stats(values):
    if not values:
        return None
    return {"n": len(values), "mean": round(statistics.fmean(values), 2),
            "median": round(statistics.median(values), 2),
            "p25": round(statistics.quantiles(values, n=4)[0], 2) if len(values) > 3 else None,
            "p75": round(statistics.quantiles(values, n=4)[2], 2) if len(values) > 3 else None}


def aggregate_lives(lives, horizon_days):
    n = len(lives)
    stuck = [l for l in lives if l.get("stuck")]
    dead = [l for l in lives if l["dead"]]
    dc = [l for l in lives if l["dc_tick"] is not None]
    sg = [l for l in lives if l["sg_tick"] is not None]
    causes = {}
    for l in dead:
        causes[l["death_cause"]] = causes.get(l["death_cause"], 0) + 1
    res = {
        "lives": n, "horizon_days": horizon_days,
        "stuck": len(stuck),
        "dead": len(dead), "death_share": len(dead) / n,
        "death_causes": causes,
        "death_day": safe_stats([l["death_tick"] / 1440.0 for l in dead]),
        "dc_reached": len(dc), "dc_share": len(dc) / n,
        "dc_day": safe_stats([l["dc_tick"] / 1440.0 for l in dc]),
        "dc_deaths": sum(1 for l in dead if l["death_cause"] == "black_rage"),
        "sg_reached": len(sg), "sg_share": len(sg) / n,
        "sg_day": safe_stats([l["sg_tick"] / 1440.0 for l in sg]),
        "rubicons": sum(l["rubicons"] for l in lives),
        "primaris": sum(l["primaris"] for l in lives),
        "dreadnought": sum(l["dreadnought"] for l in lives),
        "rubicon_deaths": sum(l["rubicon_deaths"] for l in lives),
        "boss_fights": sum(l["boss_fights"] for l in lives),
        "boss_wins": sum(l["boss_wins"] for l in lives),
        "missions": sum(l["missions"] for l in lives),
        "blips_spawned": sum(l["blips_spawned"] for l in lives),
        "blips_dodged": sum(l["blips_dodged"] for l in lives),
        "blips_missed": sum(l["blips_missed"] for l in lives),
        "ambushes": sum(l["ambushes"] for l in lives),
        "ambush_injuries": sum(l["ambush_injuries"] for l in lives),
    }
    res["boss_win_pct"] = (100.0 * res["boss_wins"] / res["boss_fights"]) if res["boss_fights"] else None
    res["missed_blip_share"] = (res["blips_missed"] / res["blips_spawned"]) if res["blips_spawned"] else 0.0
    res["nan_issues"] = [k for k in ("death_share", "dc_share", "sg_share")
                         if not math.isfinite(res[k])]
    res["lives_detail"] = [{
        "life": l["life"], "dead": l["dead"], "death_cause": l["death_cause"],
        "death_day": l["death_day"],
        "dc_day": (l["dc_tick"] / 1440.0) if l["dc_tick"] is not None else None,
        "sg_day": (l["sg_tick"] / 1440.0) if l["sg_tick"] is not None else None,
        "dreadnought": l["final"]["dreadnought"], "xp": l["final"]["xp"],
        "missions": l["missions"], "skin": l["skin"], "slack": round(l["slack"], 3),
        "p_react": round(l["p_react"], 3),
    } for l in lives]
    return res


def aggregate_sweeps(sweeps):
    n = len(sweeps)
    spawned = sum(s["spawned"] for s in sweeps)
    dodged = sum(s["dodged"] for s in sweeps)
    missed = sum(s["missed"] for s in sweeps)
    ambushes = sum(s["ambushes"] for s in sweeps)
    amb_inj = sum(s["ambush_injuries"] for s in sweeps)
    res_inj = sum(s["result_injury"] for s in sweeps)
    any_inj = sum(1 for s in sweeps if s["injuries"] > 0)
    by_duration = {}
    for d in DURATIONS:
        grp = [s for s in sweeps if s["duration"] == d]
        if not grp:
            continue
        sp = sum(s["spawned"] for s in grp)
        ms = sum(s["missed"] for s in grp)
        by_duration[str(d)] = {
            "sweeps": len(grp), "spawned": sp, "missed": ms,
            "blips_per_sweep": round(sp / len(grp), 2),
            "missed_share": (ms / sp) if sp else 0.0,
            "ambush_injuries_per_sweep": round(sum(s["ambush_injuries"] for s in grp) / len(grp), 3),
            "result_injuries_per_sweep": round(sum(s["result_injury"] for s in grp) / len(grp), 3),
        }
    by_sector = {}
    for sec in sorted({s["sector"] for s in sweeps}):
        grp = [s for s in sweeps if s["sector"] == sec]
        sp = sum(s["spawned"] for s in grp)
        ms = sum(s["missed"] for s in grp)
        by_sector[sec] = {
            "sweeps": len(grp), "blips_per_sweep": round(sp / len(grp), 2),
            "missed_share": (ms / sp) if sp else 0.0,
            "ambush_injuries_per_sweep": round(sum(s["ambush_injuries"] for s in grp) / len(grp), 3),
        }
    by_window = {}
    for w in sorted({s["window_ms"] for s in sweeps}):
        grp = [s for s in sweeps if s["window_ms"] == w]
        sp = sum(s["spawned"] for s in grp)
        ms = sum(s["missed"] for s in grp)
        by_window[str(w)] = {"sweeps": len(grp), "missed_share": (ms / sp) if sp else 0.0,
                             "ambush_injuries_per_sweep": round(sum(s["ambush_injuries"] for s in grp) / len(grp), 3)}
    return {
        "sweeps": n, "spawned": spawned, "dodged": dodged, "missed": missed,
        "missed_share": (missed / spawned) if spawned else 0.0,
        "ambushes": ambushes, "ambush_injuries": amb_inj,
        "ambush_injury_per_ambush": (amb_inj / ambushes) if ambushes else 0.0,
        "ambush_injury_per_sweep": round(amb_inj / n, 3),
        "result_injury_per_sweep": round(res_inj / n, 3),
        "injuries_per_sweep": round((amb_inj + res_inj) / n, 3),
        "sweeps_with_injury_share": round(any_inj / n, 3),
        "blips_per_sweep": round(spawned / n, 2),
        "by_duration": by_duration, "by_sector": by_sector, "by_window": by_window,
    }


# Коридоры этапа 2 (фиксируются в DECISIONS.md и отчёте T-0022).
CORRIDORS = {
    "death_share": (0.30, 0.60),          # доля жизней, погибших за 30 суток
    "dc_share": (0.08, 0.30),             # доля жизней, дошедших до Роты Смерти
    "sg_share": (0.20, 0.45),             # доля жизней, дошедших до Сангвинарной гвардии
    "sg_median_day": (8.0, 20.0),         # медиана суток до Сангвинарной гвардии
    "missed_blip_share": (0.08, 0.25),    # доля пропущенных блипов в 1000 зачистках
    "ambush_injury_per_sweep": (0.20, 0.60),  # травм от засад на зачистку
}


def corridor_report(lives, sweeps):
    checks = []

    def chk(name, value, corridor):
        lo, hi = corridor
        ok = value is not None and lo <= value <= hi
        checks.append({"metric": name, "value": round(value, 4) if value is not None else None,
                       "corridor": [lo, hi], "ok": bool(ok)})

    chk("death_share", lives["death_share"], CORRIDORS["death_share"])
    chk("dc_share", lives["dc_share"], CORRIDORS["dc_share"])
    chk("sg_share", lives["sg_share"], CORRIDORS["sg_share"])
    sg_med = lives["sg_day"]["median"] if lives["sg_day"] else None
    chk("sg_median_day", sg_med, CORRIDORS["sg_median_day"])
    chk("missed_blip_share", sweeps["missed_share"], CORRIDORS["missed_blip_share"])
    chk("ambush_injury_per_sweep", sweeps["ambush_injury_per_sweep"],
        CORRIDORS["ambush_injury_per_sweep"])
    return checks


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Симулятор баланса «Вахагочи»")
    ap.add_argument("--lives", type=int, default=1000)
    ap.add_argument("--sweeps", type=int, default=1000)
    ap.add_argument("--horizon-days", type=int, default=30)
    ap.add_argument("--seed", type=int, default=20261216)
    ap.add_argument("--json", default=None, help="куда записать отчёт (JSON)")
    ap.add_argument("--quiet", action="store_true")
    args = ap.parse_args(argv)
    content = Content()
    sim = Sim(content, args.seed)
    lives = sim.run_lives(args.lives, args.horizon_days)
    sweeps = sim.run_sweeps(args.sweeps)
    checks = corridor_report(lives, sweeps)
    nonfinite = _nonfinite({"lives": {k: v for k, v in lives.items() if k != "lives_detail"},
                            "sweeps": sweeps, "corridors": checks})
    lives["nan_issues"] = lives["nan_issues"] + nonfinite
    out = {"seed": args.seed, "bal": sim.bal, "content_counts": content.counts,
           "content_warnings": content.warnings,
           "lives": {k: v for k, v in lives.items() if k != "lives_detail"},
           "sweeps": sweeps, "corridors": checks}
    if args.json:
        path = pathlib.Path(args.json)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps(out, ensure_ascii=False, indent=2), encoding="utf-8")
    if not args.quiet:
        print("== Жизни: %d, горизонт %d суток, seed %d ==" % (args.lives, args.horizon_days, args.seed))
        print("тупиков: %d, NaN: %d" % (lives["stuck"], len(lives["nan_issues"])))
        print("смертей: %d (%.1f%%), причины: %s" % (
            lives["dead"], pct(lives["death_share"]),
            ", ".join(f"{k}={v}" for k, v in sorted(lives["death_causes"].items()))))
        print("смерть в сутках: %s" % lives["death_day"])
        print("Рота Смерти: %d (%.1f%%), из них погибли по счётчику: %d; день входа: %s" % (
            lives["dc_reached"], pct(lives["dc_share"]), lives["dc_deaths"], lives["dc_day"]))
        print("Сангвинарная гвардия: %d (%.1f%%), сутки: %s" % (
            lives["sg_reached"], pct(lives["sg_share"]), lives["sg_day"]))
        print("Рубиконов: %d (Примарис %d, дредноут %d, смертей %d); боссы: %d боёв, побед %s" % (
            lives["rubicons"], lives["primaris"], lives["dreadnought"], lives["rubicon_deaths"],
            lives["boss_fights"], lives["boss_win_pct"]))
        print("вылазок: %d, блипов: %d (пропущено %.1f%%), засад: %d, травм от засад: %d" % (
            lives["missions"], lives["blips_spawned"], 100 * lives["missed_blip_share"],
            lives["ambushes"], lives["ambush_injuries"]))
        print()
        print("== Зачистки с радаром: %d ==" % args.sweeps)
        print("блипов: %d, пропущено: %d (%.1f%%), засад: %d, травм от засад: %d (%.3f на зачистку)" % (
            sweeps["spawned"], sweeps["missed"], pct(sweeps["missed_share"]), sweeps["ambushes"],
            sweeps["ambush_injuries"], sweeps["ambush_injury_per_sweep"]))
        print("травм от исхода вылазки: %.3f на зачистку; всего травм: %.3f; зачисток с травмой: %.1f%%" % (
            sweeps["result_injury_per_sweep"], sweeps["injuries_per_sweep"],
            100 * sweeps["sweeps_with_injury_share"]))
        for d, row in sweeps["by_duration"].items():
            print("  %2s мин: блипов/зачистку %.2f, пропущено %.1f%%, травм-засад/зачистку %.3f, травм-исхода %.3f" % (
                d, row["blips_per_sweep"], 100 * row["missed_share"],
                row["ambush_injuries_per_sweep"], row["result_injuries_per_sweep"]))
        print()
        print("== Коридоры ==")
        for c in checks:
            print("  %-24s %s  [%s..%s] %s" % (
                c["metric"], c["value"], c["corridor"][0], c["corridor"][1],
                "OK" if c["ok"] else "ВНЕ КОРИДОРА"))
    bad = [c for c in checks if not c["ok"]]
    if lives["stuck"] or lives["nan_issues"]:
        return 1
    return 0 if not bad else 2


if __name__ == "__main__":
    sys.exit(main())
