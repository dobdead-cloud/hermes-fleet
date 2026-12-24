#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""T-0123 — аудит баланса Жажды/Ярости после T-0117/T-0120.
T-0128 — пересчёт с реальным профилем вылазки 2 мин (20 фрагов, 1 прорыв,
2 промаха, 1 парирование); числа ядра не менялись.

Почасовая 30-дневная симуляция ПРАВИЛ ЯДРА (core/curse.c, core/tick.c,
core/patrol.c, core/combat.c, core/radar.c, core/game.c, core/mapmission.c,
core/model.c) для трёх стилей игры и трёх рангов. Ядро не меняет — только
считает и печатает таблицы для reports/T-0123.md. Python stdlib.

Запуск:
    python tools/sim/t0123_thirst_audit.py                    # отчёт (30 дней)
    python tools/sim/t0123_thirst_audit.py --selftest         # проверки формул/инвариантов
    python tools/sim/t0123_thirst_audit.py --days 30 --json out.json

Что зеркалим (ссылки на ядро):
  TH (сотые доли): пассив +1/ч ×(1+0.05·ранг) ×(100+pct)/100 (core/tick.c),
      оффлайн /2, Дредноут /2; фраг 0.05 (core/combat.c, core/mapmission.c);
      парирование +1, прорыв +2, промах +0.5 (T-0117); патруль +4/+8/+12
      (core/patrol.c); Чаша −40 (3/3, core/game.c); Молитва — TH → 0 (T-0119);
      множитель ранга 100+5·ранг применяется к любому приросту TH
      (core/curse.c wah_curse_th_rank_pct), к сбросам не применяется.
  RG (целые + rageFrac сотые): прорыв +2, промах +1 (T-0117), эвакуация +3
      (core/radar.c), патруль +1/+2/+3 (core/patrol.c), перелив при TH=100
      +25 сотых за 60-мин тик = +1 RG/4 ч = 6/сутки (T-0120, core/tick.c);
      оффлайн и Дредноут ×0.5 (целочисленно); Фуриозо +400 сотых/ч (T-0078);
      RG не уменьшается (T-0117), кроме Молитвы −5 (6 ч)/−12 (12 ч) (T-0119);
      целое добавление RG сбрасывает rageFrac (core/curse.c).
  Срыв: RG=100 на барже — бросок 75% (минус резист), провал → Рота Смерти,
      успех → RG остаётся 100, следующая проверка через 24 ч (T-0117).
"""
import argparse
import json
import sys

# --- константы ядра -------------------------------------------------------
TICK_HOURS = 1                      # WAH_PASSIVE_TICK_SEC = 3600 (core/tick.h)
TH_CAP = 10000                      # 100.00 TH (сотые)
PASSIVE_TH_CENTI = 100              # core/tick.c: th_add = 100*(100+pct)/100
SPILL_RG_CENTI = 25                 # WAH_SPILL_RG_CENTI (T-0120, core/tick.h)
FURIOSO_RG_CENTI = 400              # core/tick.c: Фуриозо +4 RG/ч (T-0078)
FRAG_TH_CENTI = 5                   # core/combat.c: 5 сотых за фраг (T-0112)
PARRY_TH_CENTI = 100                # T-0117: парирование +1 TH
BREACH_TH_CENTI = 200               # T-0117: прорыв к центру +2 TH
MISS_TH_CENTI = 50                  # T-0117: промах +0.5 TH
BREACH_RG = 2                       # T-0117: прорыв +2 RG (add_center_rage)
MISS_RG = 1                         # T-0117: промах +1 RG
EVAC_RG = 3                         # T-0117: эвакуация +3 RG (core/radar.c)
PATROL_TH = (0, 400, 800, 1200)     # core/patrol.c PATROL_LOAD_TH (T-0117)
PATROL_RG = (0, 1, 2, 3)            # core/patrol.c PATROL_LOAD_RG (T-0117)
CHALICE_DROP_TH = 40                # core/game.c: −40 TH (3/3)
PRAYER_RG_RELIEF = {6: 5, 12: 12}   # T-0119 (core/game.h)
ROLL_FAIL_PCT = 75                  # core/curse.c wah_curse_roll
CHECK_GATE_H = 24                   # T-0117: повтор проверки через 24 ч
START_TH_CENTI = 1500               # core/model.c: новый герой TH = 15
RANK_PCT_STEP = 5                   # T-0117 доп.: 100 + 5·ранг
RANK_NAMES = ("Скаут", "Опустошитель", "Штурмовик", "Тактик", "Сержант",
              "Терминатор", "Гвардия")
RANK_SCOUT, RANK_STORMTROOPER, RANK_SERGEANT, RANK_GUARD = 0, 2, 4, 6
RANK_DC, RANK_DREAD_FURIOSO, RANK_DREAD_LIB = 7, 8, 9
MAX_RAGE = 100

# T-0128: реальный профиль вылазки 2 мин — 20 фрагов / 1 прорыв / 1 парирование /
# 2 промаха (вариант B: числа ядра не меняются, пересчёт аудита). Миссия = 20 фрагов
# (только TH, core/mapmission.c).
SORTIE_2MIN = {"frags": 20, "breach": 1, "parry": 1, "miss": 2}
MISSION_FRAGS = 20
STYLES = {
    "активный": {"sorties": 2, "mission": MISSION_FRAGS, "patrol_h": 3},
    "умеренный": {"sorties": 1, "mission": 0, "patrol_h": 1},
    "запущенный": {"sorties": 2, "mission": MISSION_FRAGS, "patrol_h": 3},
}
AUDIT_RANKS = (("Скаут", RANK_SCOUT), ("Сержант", RANK_SERGEANT), ("Гвардия", RANK_GUARD))


def cdiv(a, b):
    """Деление как в C (к нулю), не floor."""
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b >= 0) else -q


def clamp(v, lo, hi):
    return lo if v < lo else (hi if v > hi else v)


class Marine:
    """Состояние бойца + операции ядра (сотые TH, RG + rageFrac)."""

    def __init__(self, rank=RANK_SCOUT, dread=False, furioso=False, lib=False,
                 dc=False, offline=False, pct_th=0, pct_rg=0):
        self.rank = rank
        self.dread = dread or furioso or lib
        self.furioso = furioso
        self.lib = lib
        self.dc = dc
        self.offline = offline
        self.pct_th = pct_th          # реликтовый % пассивного TH (0 по умолчанию)
        self.pct_rg = pct_rg          # реликтовый % пассивного/переливного RG
        self.th = START_TH_CENTI      # сотые TH
        self.rg = MAX_RAGE if dc else 0   # целые RG
        self.rg_frac = 0              # сотые RG (rageFrac)
        self.base_rank = RANK_SCOUT
        self.rank_pct = 100
        self._sync_rank()

    def _sync_rank(self):
        if self.dc:
            br = RANK_SCOUT
        elif self.dread:
            br = RANK_GUARD            # wah_marine_base_rank: Дредноут → Гвардия
        else:
            br = min(self.rank, RANK_GUARD)
        self.base_rank = br
        self.rank_pct = 100 + RANK_PCT_STEP * br

    # --- TH ---------------------------------------------------------------
    def add_thirst_centi(self, centi):
        """core/curse.c wah_curse_add_thirst_centi_src."""
        if centi > 0 and self.rank_pct != 100:
            centi = cdiv(centi * self.rank_pct + 50, 100)
        if self.dread:
            centi = cdiv(centi, 2)
        self.th = clamp(self.th + centi, 0, TH_CAP)

    def add_thirst_src(self, delta):
        """wah_curse_add_thirst_src: delta в целых TH."""
        self.add_thirst_centi(delta * 100)

    def combat_th_whole(self, base):
        """wah_combat_th_gain (core/combat.c): целые TH, Штурмовик ×1.2 вверх."""
        v = base
        if self.base_rank == RANK_STORMTROOPER:
            v = cdiv(v * 120 + 99, 100)
        return v

    def combat_th_centi(self, base_centi):
        """wah_combat_th_gain_centi: сотые TH, Штурмовик ×1.2 вверх."""
        v = base_centi
        if self.base_rank == RANK_STORMTROOPER:
            v = cdiv(v * 120 + 99, 100)
        self.add_thirst_centi(v)

    # --- RG ---------------------------------------------------------------
    def add_rage(self, delta):
        """core/curse.c wah_curse_add_rage_src."""
        if self.dc:
            self.rg = MAX_RAGE
            self.rg_frac = 0
            return
        if delta < 0:
            return                      # T-0117: Ярость не уменьшается
        if self.dread:
            delta = cdiv(delta, 2)
        self.rg = clamp(self.rg + delta, 0, MAX_RAGE)
        self.rg_frac = 0                # целое добавление сбрасывает rageFrac

    def prayer_relief(self, delta):
        """T-0119: wah_curse_prayer_rage_relief — снимает Ярость не ниже 0."""
        if delta <= 0 or self.dc:
            return 0
        before = self.rg * 100 + self.rg_frac
        total = max(0, before - delta * 100)
        self.rg = total // 100
        self.rg_frac = total % 100
        return (before - total) // 100

    # --- тик --------------------------------------------------------------
    def tick(self):
        """core/tick.c wah_tick_passive_one (онлайн/оффлайн по self.offline)."""
        pct_th = max(-90, self.pct_th)
        pct_rg = max(-90, self.pct_rg)
        th_add = cdiv(PASSIVE_TH_CENTI * (100 + pct_th), 100)
        th_add = cdiv(th_add * self.rank_pct, 100)
        if self.dread:
            th_add = cdiv(th_add, 2)
        if self.offline:
            th_add = cdiv(th_add, 2)
        if th_add < 0:
            th_add = 0
        spill = False
        if self.th >= TH_CAP:
            spill = True
        else:
            total = self.th + th_add
            if total >= TH_CAP:
                self.th = TH_CAP
                spill = True
            else:
                self.th = total
        rg_add = 0
        if spill:
            rg_add += SPILL_RG_CENTI
        if self.furioso:
            rg_add += FURIOSO_RG_CENTI
        if rg_add > 0:
            rg_add = cdiv(rg_add * (100 + pct_rg), 100)
            if self.dread:
                rg_add = cdiv(rg_add, 2)
            if self.offline:
                rg_add = cdiv(rg_add, 2)
            if rg_add > 0:
                total = self.rg * 100 + self.rg_frac + rg_add
                self.rg = total // 100
                self.rg_frac = total % 100
                if self.rg > MAX_RAGE:
                    self.rg = MAX_RAGE
                    self.rg_frac = 0
        return spill

    # --- активности -------------------------------------------------------
    def sortie(self, spec):
        for _ in range(spec["frags"]):
            self.combat_th_centi(FRAG_TH_CENTI)
        for _ in range(spec["parry"]):
            self.add_thirst_src(self.combat_th_whole(1))     # T-0117: +1 TH
        for _ in range(spec["breach"]):
            self.add_thirst_src(self.combat_th_whole(2))     # T-0117: +2 TH
            self.add_rage(BREACH_RG)                         # T-0117: +2 RG
        for _ in range(spec["miss"]):
            self.combat_th_centi(MISS_TH_CENTI)              # T-0117: +0.5 TH
            self.add_rage(MISS_RG)                           # T-0117: +1 RG

    def mission(self, frags):
        for _ in range(frags):
            self.combat_th_centi(FRAG_TH_CENTI)              # core/mapmission.c

    def patrol(self, hours):
        self.add_thirst_centi(PATROL_TH[hours])              # T-0117: 4/8/12 TH
        self.add_rage(PATROL_RG[hours])                      # T-0117: 1/2/3 RG

    def evac(self):
        self.add_rage(EVAC_RG)                               # T-0117: +3 RG

    # --- ритуалы ----------------------------------------------------------
    def chalice(self, hits=3):
        """core/game.c game_ritual_chalice_trial: −40 TH ×(3+hits)/6, +1 RG/промах."""
        if self.dc:
            return 0
        drop = CHALICE_DROP_TH * (3 + hits) // 6
        if drop < 1:
            drop = 1
        self.add_thirst_src(-drop)
        self.add_rage(3 - hits)
        return drop

    def prayer_complete(self, hours):
        """core/game.c game_art_complete (T-0119): TH → 0, RG −5/−12 (3/3)."""
        if self.dc:
            return
        self.th = 0
        self.prayer_relief(PRAYER_RG_RELIEF[hours])
        self.add_rage(0)                                     # сброс rageFrac


def roll_outcome(roll_100, resist_pct=0):
    """Бросок проверки Ярости 75% (core/curse.c wah_curse_roll)."""
    chance = clamp(ROLL_FAIL_PCT - resist_pct, 0, 100)
    if chance >= 100:
        return "fell"
    return "fell" if roll_100 < chance else "resisted"


# --- симуляция --------------------------------------------------------------
def day_timeline(cfg, plan):
    """Раскладка дня по часам: события начала/конца часа (после тика)."""
    start = [[] for _ in range(24)]
    end = [[] for _ in range(24)]
    p = plan.get("prayer", 0)
    times = plan.get("prayer_times", 1) if p else 0
    busy = set()
    for i in range(times):
        for h in range(i * p, i * p + p):
            if h < 24:
                busy.add(h)
        eh = i * p + p - 1
        if 0 <= eh < 24:
            end[eh].append(("prayer_done", p))
    free = [h for h in range(24) if h not in busy]
    fi = 0
    fit = True
    ph = cfg["patrol_h"]
    if ph:
        if fi + ph > len(free):
            fit = False
        else:
            end[free[fi + ph - 1]].append(("patrol", ph))
            fi += ph
    for _ in range(cfg["sorties"]):
        if fi >= len(free):
            fit = False
            break
        start[free[fi]].append(("sortie", SORTIE_2MIN))
        fi += 1
    if cfg["mission"]:
        if fi >= len(free):
            fit = False
        else:
            start[free[fi]].append(("mission", cfg["mission"]))
            fi += 1
    return start, end, fit


def new_state():
    return {"checks": 0, "last_check_h": None, "th_hit_day": None,
            "rg_hit_day": None, "th_peak": 0, "rg_peak": 0, "chalice": 0,
            "prayer_h": 0, "rolls_expected": 0.0, "p_collapse": 0.0}


def simulate(cfg, rank, plan, days=30, pct_th=0, offline=False, track=False):
    m = Marine(rank=rank, pct_th=pct_th, offline=offline)
    st = new_state()
    daily = []
    for d in range(days):
        start, end, fit = day_timeline(cfg, plan)
        for hour in range(24):
            h_abs = d * 24 + hour
            for kind, arg in start[hour]:
                if kind == "sortie":
                    m.sortie(arg)
                elif kind == "mission":
                    m.mission(arg)
            m.tick()
            for kind, arg in end[hour]:
                if kind == "prayer_done":
                    m.prayer_complete(arg)
                    st["prayer_h"] += arg
                elif kind == "patrol":
                    m.patrol(arg)
            thr = plan.get("chalice_thr")
            if thr is not None:
                guard = 0
                while m.th >= thr * 100 and m.th > 0 and guard < 24:
                    m.chalice(3)
                    st["chalice"] += 1
                    guard += 1
            if m.th > st["th_peak"]:
                st["th_peak"] = m.th
            if m.rg * 100 + m.rg_frac > st["rg_peak"]:
                st["rg_peak"] = m.rg * 100 + m.rg_frac
            if m.th >= TH_CAP and st["th_hit_day"] is None:
                st["th_hit_day"] = d + 1
            if m.rg >= MAX_RAGE and st["rg_hit_day"] is None:
                st["rg_hit_day"] = d + 1
            # проверка Ярости на барже (в конце дня, активности завершены)
            if hour == 23 and m.rg >= MAX_RAGE and not m.dc:
                if st["last_check_h"] is None or h_abs >= st["last_check_h"] + CHECK_GATE_H:
                    st["checks"] += 1
                    st["last_check_h"] = h_abs
        if track:
            daily.append({"day": d + 1, "th": m.th / 100.0,
                          "rg": m.rg + m.rg_frac / 100.0})
    return m, st, daily


def expected_rolls(n):
    """Ожидаемое число бросков до срыва за n проверок (провал 75%):
    Σ_{k=0..n-1} 0.25^k = (1 − 0.25^n)/0.75."""
    return 0.0 if n <= 0 else (1.0 - 0.25 ** n) / 0.75


def p_collapse(n):
    return 0.0 if n <= 0 else 1.0 - 0.25 ** n


PLANS = (
    ("Чаша по порогу 60 TH", {"chalice_thr": 60}),
    ("Молитва 6 ч/сут", {"prayer": 6}),
    ("Молитва 12 ч/сут", {"prayer": 12}),
    ("2× Молитва 6 ч/сут", {"prayer": 6, "prayer_times": 2}),
    ("2× Молитва 12 ч/сут", {"prayer": 12, "prayer_times": 2}),
)

# Значения ядра на T-0123 (для --what-if: сброс к ним перед каждым сценарием).
_CORE_DEFAULTS = {
    "breach_rg": BREACH_RG,
    "miss_rg": MISS_RG,
    "prayer6": PRAYER_RG_RELIEF[6],
    "prayer12": PRAYER_RG_RELIEF[12],
    "spill": SPILL_RG_CENTI,
    "chalice": CHALICE_DROP_TH,
    "rank_step": RANK_PCT_STEP,
}


def apply_overrides(spec):
    """--what-if: «ключ=значение[,ключ=значение…]» — рекомендации считаются тем же
    движком. Ключи: breach_rg, miss_rg, prayer6, prayer12, spill, chalice, rank_step.
    Каждый вызов сначала возвращает все ключи к значениям ядра."""
    global BREACH_RG, MISS_RG, SPILL_RG_CENTI, CHALICE_DROP_TH, RANK_PCT_STEP
    BREACH_RG = _CORE_DEFAULTS["breach_rg"]
    MISS_RG = _CORE_DEFAULTS["miss_rg"]
    SPILL_RG_CENTI = _CORE_DEFAULTS["spill"]
    CHALICE_DROP_TH = _CORE_DEFAULTS["chalice"]
    RANK_PCT_STEP = _CORE_DEFAULTS["rank_step"]
    PRAYER_RG_RELIEF[6] = _CORE_DEFAULTS["prayer6"]
    PRAYER_RG_RELIEF[12] = _CORE_DEFAULTS["prayer12"]
    applied = {}
    if not spec:
        return applied
    for part in str(spec).split(","):
        if not part.strip():
            continue
        key, _, val = part.partition("=")
        key = key.strip()
        val = int(val)
        if key == "breach_rg":
            BREACH_RG = val
        elif key == "miss_rg":
            MISS_RG = val
        elif key == "prayer6":
            PRAYER_RG_RELIEF[6] = val
        elif key == "prayer12":
            PRAYER_RG_RELIEF[12] = val
        elif key == "spill":
            SPILL_RG_CENTI = val
        elif key == "chalice":
            CHALICE_DROP_TH = val
        elif key == "rank_step":
            RANK_PCT_STEP = val
        else:
            raise SystemExit("неизвестный ключ --what-if: " + key)
        applied[key] = val
    return applied


def no_treat_plan(style):
    return {} if style != "запущенный" else {}


def analyze(days=30):
    out = {}
    for style, cfg in STYLES.items():
        out[style] = {}
        for rname, rk in AUDIT_RANKS:
            m, st, daily = simulate(cfg, rk, {}, days=days, track=True)
            # без реликвий; TH/сут и RG/сут = дельта конца 1-го дня
            th_day = daily[0]["th"] - START_TH_CENTI / 100.0
            rg_day = daily[0]["rg"]
            # с реликвией −25% пассивного TH («Слеза Сангвиния»)
            _, _, daily_rel = simulate(cfg, rk, {}, days=1, pct_th=-25, track=True)
            th_day_rel = daily_rel[0]["th"] - START_TH_CENTI / 100.0
            checks = st["checks"]
            plans = {}
            for pname, plan in PLANS:
                pm, pst, pdaily = simulate(cfg, rk, plan, days=days, track=True)
                _, _, fit = day_timeline(cfg, plan)
                held = (fit and pst["th_peak"] < TH_CAP and pst["rg_peak"] < MAX_RAGE * 100)
                plans[pname] = {
                    "fit": fit,
                    "held": held,
                    "chalice_per_day": round(pst["chalice"] / float(days), 2),
                    "chalice_total": pst["chalice"],
                    "prayer_h_per_day": round(pst["prayer_h"] / float(days), 2),
                    "rg_end": pdaily[-1]["rg"],
                    "rg_peak": pst["rg_peak"] / 100.0,
                    "th_peak": pst["th_peak"] / 100.0,
                    "th_hit_day": pst["th_hit_day"],
                    "rg_hit_day": pst["rg_hit_day"],
                    "checks": pst["checks"],
                }
            # вердикт
            ch = plans["Чаша по порогу 60 TH"]
            p6 = plans["Молитва 6 ч/сут"]
            p12 = plans["Молитва 12 ч/сут"]
            easy = (ch["held"] and ch["chalice_per_day"] <= 1.0) or p6["held"]
            any_hold = any(p["held"] for p in plans.values())
            verdict = "комфортно" if easy else ("жёстко" if any_hold else "невозможно")
            # текст «нужное лечение»
            ch = plans["Чаша по порогу 60 TH"]
            if style == "запущенный":
                treat = ("не лечит: TH=100 день %s, RG=100 день %s → %d проверок срыва 75%%"
                         % (st["th_hit_day"], st["rg_hit_day"], checks))
            elif p12["held"]:
                treat = ("Молитва 12 ч 1/сут (RG +%.0f/−12 → не выше 0, TH → 0); "
                         "Чаша ~%.1f/сут держит только TH (RG=100 день %s)"
                         % (rg_day, max(1.0, ch["chalice_per_day"]), st["rg_hit_day"]))
            else:
                treat = ("не удерживается: 1 Молитва 12 ч/сут → RG +%.0f/сут нетто "
                         "(100 на дне %s); Чаша ~%.1f/сут держит TH, RG +%.0f/сут"
                         % (rg_day - 12, p12["rg_hit_day"],
                            max(1.0, ch["chalice_per_day"]), rg_day))
            out[style][rname] = {
                "rank": rk,
                "th_per_day": round(th_day, 2),
                "rg_per_day": round(rg_day, 2),
                "th_per_day_relic25": round(th_day_rel, 2),
                "th_hit_day": st["th_hit_day"],
                "rg_hit_day": st["rg_hit_day"],
                "daily": daily,
                "checks": checks,
                "exp_rolls": round(expected_rolls(checks), 3),
                "p_collapse": round(p_collapse(checks), 4),
                "exp_collapse_day": (st["rg_hit_day"] + 0.25 / 0.75
                                     if st["rg_hit_day"] else None),
                "plans": plans,
                "verdict": verdict,
                "treat": treat,
            }
    return out


# --- --selftest -------------------------------------------------------------
class Checker:
    def __init__(self):
        self.checks = 0
        self.fails = 0
        self.msgs = []

    def check(self, cond, msg):
        self.checks += 1
        if not cond:
            self.fails += 1
            self.msgs.append(msg)


def selftest():
    c = Checker()

    # 1. модификатор ранга 100 + 5·ранг (T-0117 доп.)
    for r in range(7):
        c.check(Marine(rank=r).rank_pct == 100 + 5 * r, "rank_pct %d" % r)
    c.check(sorted(Marine(rank=r).rank_pct for r in range(7)) ==
            [100, 105, 110, 115, 120, 125, 130], "rank_pct table")
    c.check(Marine(dread=True).rank_pct == 130, "dread base rank = Гвардия (×1.30)")

    # 2. пассив TH: +1/ч Скаут, ×1.2 Сержант, ×1.3 Гвардия; Дредноут и оффлайн /2
    m = Marine()
    m.tick()
    c.check(m.th == 1600, "Скаут 1 тик: 15→16")
    for _ in range(23):
        m.tick()
    c.check(m.th == 3900, "Скаут 24 тика: +24 TH")
    m = Marine(rank=RANK_SERGEANT)
    for _ in range(24):
        m.tick()
    c.check(m.th == START_TH_CENTI + 2880, "Сержант 24 тика: +28.8 TH")
    m = Marine(rank=RANK_GUARD)
    for _ in range(24):
        m.tick()
    c.check(m.th == START_TH_CENTI + 3120, "Гвардия 24 тика: +31.2 TH")
    m = Marine(rank=RANK_GUARD, offline=True)
    m.tick()
    c.check(m.th == 1565, "оффлайн ×0.5: 130/2 = 65 сотых")
    m = Marine(dread=True)
    m.tick()
    c.check(m.th == 1565, "Дредноут: 130/2 = 65 сотых")
    m = Marine(dread=True, offline=True)
    m.tick()
    c.check(m.th == 1532, "Дредноут+оффлайн: 130/2/2 = 32 сотых")

    # 3. перелив T-0120: TH=100 24/7 → +6 RG/сутки; оффлайн/Библиарий 2.88; Фуриозо 50.88
    m = Marine()
    m.th = TH_CAP
    for _ in range(24):
        c.check(m.tick() is True, "spill каждый тик при TH=100")
    c.check(m.rg == 6 and m.rg_frac == 0, "перелив 24 ч онлайн = 6 RG")
    m = Marine(offline=True)
    m.th = TH_CAP
    for _ in range(24):
        m.tick()
    c.check(m.rg == 2 and m.rg_frac == 88, "оффлайн-перелив 24 ч = 2.88 RG")
    m = Marine(dread=True, lib=True)
    m.th = TH_CAP
    for _ in range(24):
        m.tick()
    c.check(m.rg == 2 and m.rg_frac == 88, "Библиарий-дредноут 24 ч = 2.88 RG")
    m = Marine(dread=True, furioso=True)
    m.th = TH_CAP
    for _ in range(24):
        m.tick()
    c.check(m.rg == 50 and m.rg_frac == 88, "Фуриозо 24 ч = (25+400)/2 → 50.88 RG")
    # первый RG на 4-м часе (25+25+25+25)
    m = Marine()
    m.th = TH_CAP
    for h in range(1, 5):
        m.tick()
        if h < 4:
            c.check(m.rg == 0, "до 4-го часа RG=0 (h=%d)" % h)
    c.check(m.rg == 1 and m.rg_frac == 0, "+1 RG ровно на 4-м часе")

    # 4. порог перелива: TH=99 → тик добивает до 100 и перелив в тот же тик
    m = Marine()
    m.th = 9900
    c.check(m.tick() is True, "TH=99 +1 → 100 и перелив этот же тик")
    c.check(m.rg == 0 and m.rg_frac == 25, "после тика rageFrac=25")
    m = Marine()
    m.th = 9950
    c.check(m.tick() is True and m.th == TH_CAP, "99.5 +1 → кап 100")
    c.check(m.rg == 0 and m.rg_frac == 25, "перелив с дробного 99.5")

    # 5. RG: не уменьшается; целое добавление сбрасывает rageFrac
    m = Marine()
    m.th = TH_CAP
    m.tick()
    c.check(m.rg_frac == 25, "rageFrac 25 после перелива")
    m.add_rage(-4)
    c.check(m.rg == 0 and m.rg_frac == 25, "add_rage(-4) игнорируется (T-0117)")
    m.add_rage(2)
    c.check(m.rg == 2 and m.rg_frac == 0, "целое RG обнуляет rageFrac и прибавляет 2")
    m.rg = 99
    m.add_rage(5)
    c.check(m.rg == 100, "кап RG=100")
    m = Marine(rank=RANK_DC, dc=True)
    m.add_rage(5)
    c.check(m.rg == 100, "Рота: RG=100")

    # 6. Чаша: −40 TH (3/3), промахи испытания +1 RG каждый, RG не снижается
    m = Marine()
    m.th = 6000
    drop = m.chalice(3)
    c.check(drop == 40 and m.th == 2000 and m.rg == 0, "Чаша 3/3: −40 TH, RG 0")
    m = Marine()
    m.th = 6000
    m.chalice(0)
    c.check(m.th == 4000 and m.rg == 3, "Чаша 0/3: −20 TH, +3 RG")
    m = Marine()
    m.th = 6000
    m.chalice(2)
    c.check(m.th == 6000 - 3300 and m.rg == 1, "Чаша 2/3: −33 TH, +1 RG")
    m = Marine(rank=RANK_GUARD)
    m.th = 6000
    m.chalice(3)
    c.check(m.th == 2000, "сброс Чаши не масштабируется рангом/Гвардией")

    # 7. Молитва T-0119: TH → 0, RG −5 (6 ч)/−12 (12 ч), не ниже 0, Рота — без эффекта
    m = Marine()
    m.th = 8750
    m.rg = 30
    m.rg_frac = 40
    m.prayer_complete(12)
    c.check(m.th == 0, "Молитва 12 ч: TH → 0")
    c.check(m.rg == 18 and m.rg_frac == 0, "Молитва 12 ч: RG 30 → 18")
    m = Marine()
    m.th = 5000
    m.rg = 3
    m.prayer_complete(6)
    c.check(m.rg == 0 and m.th == 0, "Молитва 6 ч: RG 3 → 0, не ниже нуля")
    m = Marine(rank=RANK_DC, dc=True)
    m.th = 5000
    m.prayer_complete(12)
    c.check(m.th == 5000 and m.rg == 100, "в Роте Смерти Молитва не действует")

    # 8. боевые ставки TH (T-0117) с множителем ранга
    cases = [(RANK_SCOUT, 5, 5), (RANK_SERGEANT, 5, 6), (RANK_GUARD, 5, 7),
             (RANK_SCOUT, 50, 50), (RANK_SERGEANT, 50, 60), (RANK_GUARD, 50, 65),
             (RANK_SCOUT, 100, 100), (RANK_SERGEANT, 100, 120), (RANK_GUARD, 100, 130),
             (RANK_SCOUT, 200, 200), (RANK_SERGEANT, 200, 240), (RANK_GUARD, 200, 260)]
    for rk, base, exp in cases:
        m = Marine(rank=rk)
        m.combat_th_centi(base)
        c.check(m.th - START_TH_CENTI == exp, "TH centi r=%d base=%d → %d" % (rk, base, exp))
    m = Marine(rank=RANK_STORMTROOPER)
    m.combat_th_centi(5)
    c.check(m.th - START_TH_CENTI == 7, "Штурмовик: фраг 5 → 6 → ×1.1 = 7 сотых")
    m = Marine(rank=RANK_STORMTROOPER)
    m.add_thirst_src(m.combat_th_whole(2))
    c.check(m.th - START_TH_CENTI == 330, "Штурмовик: прорыв 2 → 3 TH ×1.1 → 3.3")
    m = Marine()
    m.sortie(SORTIE_2MIN)
    c.check(m.th - START_TH_CENTI == 500, "вылазка 2 мин Скаут: 5.0 TH (20 фр., 1 прорыв, 1 парир., 2 промаха)")
    c.check(m.rg == 4 and m.rg_frac == 0, "вылазка 2 мин: 1×2 + 2×1 = 4 RG")
    m = Marine(rank=RANK_GUARD)
    m.patrol(3)
    c.check(m.th - START_TH_CENTI == 1560, "патруль 3 ч Гвардия: 12×1.3 = 15.6 TH")
    c.check(m.rg == 3, "патруль 3 ч: +3 RG (ранг не масштабирует RG)")
    m = Marine()
    m.evac()
    c.check(m.rg == EVAC_RG, "эвакуация +3 RG")

    # 9. бросок 75% и гейт 24 ч
    c.check(roll_outcome(0) == "fell" and roll_outcome(74) == "fell", "бросок <75 — провал")
    c.check(roll_outcome(75) == "resisted" and roll_outcome(99) == "resisted",
            "бросок ≥75 — сопротивление")
    c.check(roll_outcome(64, resist_pct=10) == "fell" and
            roll_outcome(65, resist_pct=10) == "resisted", "резист −10% → порог 65")
    c.check(expected_rolls(1) == 1.0 and abs(expected_rolls(2) - 1.25) < 1e-9,
            "ожидаемые броски за 1/2 проверки")
    c.check(abs(expected_rolls(27) - 1.0 / 0.75) < 1e-6, "ожидаемые броски → 1/0.75")
    c.check(abs(p_collapse(2) - 0.9375) < 1e-9 and p_collapse(0) == 0.0,
            "P(срыв) за 2 проверки = 0.9375")

    # 10. известные точки дневного прогона (старт 15 TH, без лечения, онлайн)
    _, st, d = simulate(STYLES["активный"], RANK_SCOUT, {}, days=30, track=True)
    c.check(abs(d[0]["th"] - 62.0) < 1e-9 and d[0]["rg"] == 11, "активный Скаут день 1: 62.0 (15+47) / 11")
    c.check(st["th_hit_day"] == 2 and st["rg_hit_day"] == 7, "активный Скаут: TH=100 день 2, RG=100 день 7")
    c.check(st["checks"] == 24, "активный без лечения: 24 проверки за 30 дней (с 7-го)")
    _, st, d = simulate(STYLES["умеренный"], RANK_SCOUT, {}, days=30, track=True)
    c.check(abs(d[0]["th"] - 48.0) < 1e-9 and d[0]["rg"] == 5.0, "умеренный Скаут день 1: 48.0 (15+33) / 5")
    c.check(abs(d[1]["th"] - 81.0) < 1e-9, "умеренный Скаут день 2: 81.0")
    c.check(st["th_hit_day"] == 3 and st["rg_hit_day"] == 11,
            "умеренный Скаут: TH день 3, RG день 11 (перелив после TH=100)")
    _, st, d = simulate(STYLES["активный"], RANK_GUARD, {}, days=30, track=True)
    c.check(abs(d[0]["th"] - 76.4) < 1e-9, "активный Гвардия день 1: 76.4")
    c.check(st["th_hit_day"] == 2 and st["rg_hit_day"] == 7, "активный Гвардия: TH/ RG день 2/7")
    _, st, d = simulate(STYLES["умеренный"], RANK_GUARD, {}, days=30, track=True)
    c.check(abs(d[0]["th"] - 58.0) < 1e-9, "умеренный Гвардия день 1: 58.0")
    c.check(st["th_hit_day"] == 2 and st["rg_hit_day"] == 11,
            "умеренный Гвардия: TH день 2, RG день 11")

    # 11. инварианты: целый RG не убывает в базовом прогоне (сброс доли при капе 100 —
    # как в core/curse.c), 0 ≤ TH ≤ 100, 0 ≤ RG ≤ 100, rageFrac ∈ [0;99]
    cfg = STYLES["активный"]
    m = Marine(rank=RANK_GUARD)
    prev = 0
    mono = True
    for day in range(5):
        start, end, _ = day_timeline(cfg, {})
        for hour in range(24):
            for kind, arg in start[hour]:
                if kind == "sortie":
                    m.sortie(arg)
                elif kind == "mission":
                    m.mission(arg)
            m.tick()
            for kind, arg in end[hour]:
                if kind == "patrol":
                    m.patrol(arg)
            cur = m.rg
            if cur < prev:
                mono = False
            prev = cur
            if not (0 <= m.th <= TH_CAP and 0 <= m.rg <= MAX_RAGE and 0 <= m.rg_frac <= 99):
                mono = False
    c.check(mono, "инварианты: целый RG не убывает, 0 ≤ TH ≤ 100, 0 ≤ RG ≤ 100")

    # 12. лечение: Молитва 12 ч/сут держит умеренный (пик RG 5) и активный (пик RG 11) день;
    # Молитва 6 ч/сут держит умеренный (5−5), но не активный (11−5=+6/сутки)
    _, st_m, dm = simulate(STYLES["умеренный"], RANK_GUARD, {"prayer": 12}, days=30, track=True)
    c.check(st_m["th_peak"] < TH_CAP and st_m["rg_peak"] < MAX_RAGE * 100,
            "умеренный Гвардия + Молитва 12 ч: TH<100 и RG<100 30 дней")
    c.check(st_m["checks"] == 0 and st_m["th_hit_day"] is None and st_m["rg_hit_day"] is None,
            "умеренный + Молитва 12 ч: ноль проверок срыва")
    c.check(dm[-1]["rg"] == 5.0, "умеренный + Молитва 12 ч: конец дня RG=5 (5−12 → 0)")
    _, st_a, da = simulate(STYLES["активный"], RANK_GUARD, {"prayer": 12}, days=30, track=True)
    c.check(st_a["rg_hit_day"] is None and st_a["rg_peak"] < MAX_RAGE * 100,
            "активный + Молитва 12 ч: RG<100 30 дней (11−12 → 0)")
    c.check(st_a["checks"] == 0 and da[-1]["rg"] == 11.0,
            "активный + Молитва 12 ч: ноль проверок, пик/конец RG=11")
    _, st6a, _ = simulate(STYLES["активный"], RANK_GUARD, {"prayer": 6}, days=30, track=True)
    c.check(st6a["rg_hit_day"] is not None,
            "активный + Молитва 6 ч: не держит RG (11−5=+6/сутки)")
    _, st6m, _ = simulate(STYLES["умеренный"], RANK_GUARD, {"prayer": 6}, days=30, track=True)
    c.check(st6m["rg_hit_day"] is None and st6m["rg_peak"] < MAX_RAGE * 100,
            "умеренный + Молитва 6 ч: держит RG (5−5 → 0, пик 5)")

    # 13. Чаша по порогу держит TH активного Гвардия (но не RG)
    _, st_c, dc = simulate(STYLES["активный"], RANK_GUARD, {"chalice_thr": 60}, days=30, track=True)
    c.check(st_c["th_peak"] < TH_CAP, "Чаша по порогу 60: TH < 100 весь срок")
    c.check(st_c["rg_hit_day"] is not None, "Чаша не держит RG (RG=100 достигается)")
    c.check(st_c["chalice"] >= 30, "Чаша: ≥1 применение в сутки (активный Гвардия)")

    # 14. с реликвией −25% пассивного TH: пассив 0.75/ч Скаут
    _, _, dr = simulate(STYLES["умеренный"], RANK_SCOUT, {}, days=1, pct_th=-25, track=True)
    # 15 + 18 + 5 + 4 = 42 → 15 старт + 27 = 42
    c.check(abs(dr[0]["th"] - 42.0) < 1e-9, "Слеза Сангвиния −25%: умеренный Скаут 42.0 TH (15+27)")

    if c.fails == 0:
        print("T-0123 selftest: PASS (checks=%d, fails=0)" % c.checks)
        return 0
    for msg in c.msgs:
        print("T-0123 selftest FAIL: " + msg)
    print("T-0123 selftest: FAIL (checks=%d, fails=%d)" % (c.checks, c.fails))
    return 1


# --- вывод -------------------------------------------------------------------
def fmt(v):
    return "%.1f" % v


def print_report(res, days):
    print("T-0123/T-0128 — аудит баланса Жажды/Ярости (T-0117 / T-0120 / T-0119); "
          "%d дней, онлайн, без реликвий, профиль T-0128" % days)
    print()
    print("## Сводка: стиль × ранг (без лечения)")
    print()
    print("| Стиль | Ранг | TH/сут | RG/сут | дни до TH=100 | дни до RG=100 | проверок | P(срыв) | вердикт |")
    print("|---|---|---|---|---|---|---|---|---|")
    for style in STYLES:
        for rname, _ in AUDIT_RANKS:
            r = res[style][rname]
            print("| %s | %s | %s | %.0f | %s | %s | %d | %.3f | %s |" % (
                style, rname, fmt(r["th_per_day"]), r["rg_per_day"],
                r["th_hit_day"] if r["th_hit_day"] else "—",
                r["rg_hit_day"] if r["rg_hit_day"] else "—",
                r["checks"], r["p_collapse"], r["verdict"]))
    print()
    print("## Основная таблица: стиль → дни до 100 TH / 100 RG → нужное лечение → вердикт")
    print()
    print("| Стиль | Ранг | дни до 100 TH | дни до 100 RG | нужное лечение | вердикт |")
    print("|---|---|---|---|---|---|")
    for style in STYLES:
        for rname, _ in AUDIT_RANKS:
            r = res[style][rname]
            print("| %s | %s | %s | %s | %s | %s |" % (
                style, rname,
                r["th_hit_day"] if r["th_hit_day"] else "—",
                r["rg_hit_day"] if r["rg_hit_day"] else "—",
                r["treat"], r["verdict"]))
    print()
    print("## Планы лечения (30 дней)")
    print()
    print("| Стиль | Ранг | план | держит TH<100 и RG<100 | Чаша/сут | Молитва ч/сут | RG конец | TH пик | RG пик |")
    print("|---|---|---|---|---|---|---|---|---|")
    for style in STYLES:
        for rname, _ in AUDIT_RANKS:
            r = res[style][rname]
            for pname, p in r["plans"].items():
                print("| %s | %s | %s | %s | %.2f | %.0f | %.0f | %.1f | %.1f |" % (
                    style, rname, pname, "да" if p["held"] else "нет",
                    p["chalice_per_day"], p["prayer_h_per_day"],
                    p["rg_end"], p["th_peak"], p["rg_peak"]))
    print()
    print("## Срыв (бросок 75%, проверка раз в 24 ч на барже)")
    print()
    print("| Стиль | Ранг | RG=100 с дня | проверок за 30 дн | ожид. бросков | P(срыв за 30 дн) | ожид. день Роты |")
    print("|---|---|---|---|---|---|---|")
    for style in STYLES:
        for rname, _ in AUDIT_RANKS:
            r = res[style][rname]
            print("| %s | %s | %s | %d | %.2f | %.3f | %s |" % (
                style, rname,
                r["rg_hit_day"] if r["rg_hit_day"] else "—",
                r["checks"], r["exp_rolls"], r["p_collapse"],
                ("%.1f" % r["exp_collapse_day"]) if r["exp_collapse_day"] else "—"))
    print()
    print("## По дням: TH / RG на конец суток (без лечения; «запущенный» = «активный» без лечения)")
    for style in ("активный", "умеренный"):
        print()
        print("### %s" % style)
        print()
        print("| День | Скаут TH | Скаут RG | Сержант TH | Сержант RG | Гвардия TH | Гвардия RG |")
        print("|---|---|---|---|---|---|---|")
        for i in range(days):
            row = ["%d" % (i + 1)]
            for rname, _ in AUDIT_RANKS:
                d = res[style][rname]["daily"][i]
                row.append(fmt(d["th"]))
                row.append("%.0f" % min(d["rg"], 100.0))
            print("| " + " | ".join(row) + " |")
    print()
    print("## TH/сут с реликвией −25% пассивного TH («Слеза Сангвиния»)")
    print()
    print("| Стиль | Скаут | Сержант | Гвардия |")
    print("|---|---|---|---|")
    for style in STYLES:
        print("| %s | %s |" % (
            style,
            " | ".join(fmt(res[style][r]["th_per_day_relic25"]) for r, _ in AUDIT_RANKS)))


def main(argv=None):
    ap = argparse.ArgumentParser(description="T-0123 аудит Жажды/Ярости (симуляция 30 дней)")
    ap.add_argument("--days", type=int, default=30, help="горизонт в сутках (по умолчанию 30)")
    ap.add_argument("--selftest", action="store_true", help="проверки формул и инвариантов")
    ap.add_argument("--json", default=None, help="сохранить результаты в JSON")
    ap.add_argument("--what-if", default=None,
                    help="сценарий рекомендаций: breach_rg=1,prayer12=20,...")
    args = ap.parse_args(argv)
    if args.selftest:
        return selftest()
    if args.what_if is not None:
        applied = apply_overrides(args.what_if)
        print("WHAT-IF (рекомендация, ядро не меняется): %s" % applied)
        print()
    else:
        apply_overrides(None)
    res = analyze(days=args.days)
    print_report(res, args.days)
    if args.json:
        with open(args.json, "w", encoding="utf-8") as fh:
            json.dump(res, fh, ensure_ascii=False, indent=1)
        print("\nJSON: " + args.json)
    return 0


if __name__ == "__main__":
    sys.exit(main())
