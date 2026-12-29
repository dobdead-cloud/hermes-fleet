#!/usr/bin/env python3
"""T-0147 (TZ_V10 §2): баланс-стенд «враг — константа, сложность — количество».

Что делает:
  1) собирает и запускает tools/balance/dump_params.c — дамп констант ядра
     (core/balance.h, оружие core/loadout.c, перки core/rankperk.c, HP/AR рангов
     core/model.c, гейты миссий core/mapmission.c);
  2) считает таблицу (миссия 1..20 × ранг 1..7):
     B(m), выстрелов до убийства, укусов до смерти, время миссии, индекс угрозы;
  3) пишет docs/BALANCE.md;
  4) проверяет инварианты; при нарушении — exit 1.

Запуск:  python3 tools/balance/bench.py            (пишет docs/BALANCE.md)
         python3 tools/balance/bench.py --check    (только инварианты)
"""
from __future__ import annotations

import argparse
import datetime
import math
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
CORE = ROOT / "core"
OUT_MD = ROOT / "docs" / "BALANCE.md"
BUILD = ROOT / "build" / "balance"
DUMP_C = ROOT / "tools" / "balance" / "dump_params.c"

# Допущения модели (все — из ТЗ/кода, не из головы):
#  * уровень бойца ранга r — вход в ранг: 1, 6, 11, ..., 31 (runtime дампа);
#  * HP и AR — core/model.c: 100+2(lvl-1), скаут AR 40+2(lvl-1) (runtime дампа);
#  * «выстрелов до убийства» — попадание (×1.0), ствол набора 0 ранга (СБОР);
#    дробь округляется вверх: 30 HP / 16 = 2;
#  * «укусов до смерти» — HP бойца / средний укус ((8+12)/2 = 10), без брони и
#    перков: это базовая стойкость бойца (враг-константа), броня и перки —
#    отдельный слой; для справки есть колонки «с бронёй» и «в бою» (симуляция
#    wah_combat_damage_apply: AR, утечка 50% при AR < ARmax/2, Термо-броня −20%);
#  * время миссии — консервативно, 1-на-1: hits_to_kill * aim_ms/1000 (полупериод
#    ползунка = 1.5 с на выстрел) + 2.7 с подхода (6 тайлов * 0.45 с); очередь,
#    клив и комбо в оценке не учтены (они время режут);
#  * индекс угрозы — TZ_V10 §2: B * средний_урон / EHP, EHP = HP + AR.
APPROACH_TILES = 6

INVARIANTS = {
    "hits_to_kill": (1, 3),
    "hits_to_die": (7, 18),
    "threat_step_min": 0.95,  # индекс угрозы не падает больше чем на 5% на шаг m
}


def build_dump() -> str:
    BUILD.mkdir(parents=True, exist_ok=True)
    exe = BUILD / "dump_params"
    src = sorted(str(p) for p in CORE.glob("*.c"))
    cmd = ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-pedantic",
           "-I", str(CORE), str(DUMP_C)] + src + ["-o", str(exe)]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit("dump_params: сборка не прошла")
    out = subprocess.run([str(exe)], capture_output=True, text=True)
    if out.returncode != 0:
        sys.stderr.write(out.stdout + out.stderr)
        raise SystemExit("dump_params: запуск не прошёл")
    return out.stdout


def parse_dump(text: str) -> dict:
    d = {"weapons": {}, "ranks": [], "missions": []}
    for line in text.splitlines():
        f = line.split()
        if not f:
            continue
        k = f[0]
        if k in ("mob_hp", "bite_min", "bite_max", "aim_ms", "mob_step_ms",
                 "perk_ranks"):
            d[k] = float(f[1]) if k in ("aim_ms", "mob_step_ms") else int(f[1])
        elif k == "weapon":
            d["weapons"][f[2]] = {"id": f[2], "damage": int(f[3]),
                                  "burst": int(f[4]), "heat": int(f[5]),
                                  "range": int(f[6])}
        elif k == "rank":
            mm = re.match(r"^rank (\d+) (.+?) (\d+) (\d+) (\d+) (\d+) (\S+) (\d+) "
                          r"(\d+) (\S+) (\d+) (\S+) (-?\d+) (\S+) (-?\d+)$", line)
            if not mm:
                raise SystemExit(f"dump_params: не разобрал строку ранга: {line!r}")
            g = mm.groups()
            d["ranks"].append({
                "rank": int(g[0]), "name": g[1].strip(), "level": int(g[2]),
                "hp": int(g[3]), "ar": int(g[4]), "rank_of_level": int(g[5]),
                "ranged_id": g[6], "ranged_dmg": int(g[7]),
                "ranged_burst": int(g[8]),
                "melee_id": g[9], "melee_dmg": int(g[10]),
                "perk1": g[11], "perk1_param": int(g[12]),
                "perk2": g[13], "perk2_param": int(g[14]),
            })
        elif k == "mission":
            d["missions"].append({
                "m": int(f[1]), "total": int(f[2]), "wave": int(f[3]),
                "start_extra": int(f[4]), "ambush": int(f[5]), "gate": int(f[6]),
            })
    return d


def hits_to_kill(rank: dict, mob_hp: int) -> int:
    dmg = rank["ranged_dmg"] if rank["ranged_dmg"] > 0 else rank["melee_dmg"]
    if dmg <= 0:
        return 0
    return int(math.ceil(mob_hp / dmg))


def bite_with_perk(rank: dict, dmg: int) -> int:
    """Термо-броня Терминатора: pct_apply(dmg, -20) (round down, min 1)."""
    if rank["perk1"] == "armor_taken_pct":
        pct = rank["perk1_param"]
    elif rank["perk2"] == "armor_taken_pct":
        pct = rank["perk2_param"]
    else:
        return dmg
    v = dmg * (100 + pct) // 100 if pct < 0 else (dmg * (100 + pct) + 99) // 100
    return max(1, v)


def bites_in_fight(rank: dict, avg_bite: int) -> int:
    """Симуляция wah_combat_damage_apply со средним укусом: AR, утечка 50% при
    AR < ARmax/2, Термо-броня −20% (pct_apply до брони). Возвращает число
    укусов до HP 0."""
    ar, hp, armax = rank["ar"], rank["hp"], rank["ar"]
    dmg = bite_with_perk(rank, avg_bite)
    n = 0
    while hp > 0 and n < 500:
        n += 1
        eff = dmg
        if ar == 0:
            hp = max(0, hp - eff)
        elif ar * 2 < armax:
            leak = eff // 2
            armor_part = eff - leak
            if armor_part >= ar:
                over = armor_part - ar
                ar = 0
                hp = max(0, hp - (leak + over))
            else:
                ar -= armor_part
                hp = max(0, hp - leak)
        else:
            if eff >= ar:
                over = eff - ar
                ar = 0
                hp = max(0, hp - over)
            else:
                ar -= eff
    return n


def enemy_params_static_check() -> tuple[bool, list[str]]:
    """Инвариант §2.4: параметры врага не зависят от m/ранга.

    Константы врага — литералы в core/balance.h; в остальном ядре они могут
    встречаться только как алиасы #define, присвоение HP мобу при спавне и
    разброс укуса [MIN..MAX] через ms_rand(b) % (MAX - MIN + 1). Любая другая
    арифметика/привязка к mission/rank — нарушение принципа.
    """
    ids = ("WAH_BAL_MOB_HP", "WAH_BAL_BITE_MIN", "WAH_BAL_BITE_MAX",
           "WAH_BATTLE_MOB_HP", "WAH_BATTLE_MELEE_DMG_MIN",
           "WAH_BATTLE_MELEE_DMG_MAX")
    bad: list[str] = []
    seen = 0
    for path in sorted(list(CORE.glob("*.c")) + list(CORE.glob("*.h"))):
        if path.name == "balance.h":
            continue
        lines = path.read_text(encoding="utf-8", errors="replace").splitlines()
        for i, line in enumerate(lines):
            if not any(x in line for x in ids):
                continue
            seen += 1
            ctx = "\n".join(lines[max(0, i - 1):i + 2])
            ok = bool(re.match(r"^\s*#define\s+WAH_BATTLE_\w+\s+WAH_BAL_\w+\s*$",
                               line.split("/*")[0])) or \
                "b->hp[i] = WAH_BATTLE_MOB_HP;" in line or \
                "ms_rand(b) %" in ctx
            if not ok:
                bad.append(f"{path.relative_to(ROOT)}:{i + 1}: {line.strip()}")
    print(f"  статическая проверка констант врага: строк с константами {seen}, "
          f"подозрительных {len(bad)}")
    return (len(bad) == 0, bad)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true", help="только инварианты")
    ap.add_argument("--no-write", action="store_true")
    ap.add_argument("--dump", help="взять дамп параметров из файла (тест инвариантов "
                                   "на подменённых числах) вместо сборки")
    args = ap.parse_args()

    if args.dump:
        d = parse_dump(pathlib.Path(args.dump).read_text(encoding="utf-8"))
    else:
        d = parse_dump(build_dump())
    mob_hp = d["mob_hp"]
    avg_bite = (d["bite_min"] + d["bite_max"]) / 2.0
    aim_s = d["aim_ms"] / 1000.0
    step_s = d["mob_step_ms"] / 1000.0
    approach_s = APPROACH_TILES * step_s

    # Таблица 1 — по рангам.
    ranks = []
    for r in d["ranks"]:
        hk = hits_to_kill(r, mob_hp)
        hd = int(math.ceil(r["hp"] / avg_bite))
        hd_ehp = int(math.ceil((r["hp"] + r["ar"]) / avg_bite))
        hd_fight = bites_in_fight(r, int(avg_bite))
        ehp = r["hp"] + r["ar"]
        time_per_mob = hk * aim_s + approach_s
        ranks.append({**r, "hits_to_kill": hk, "hits_to_die": hd,
                      "hits_to_die_ehp": hd_ehp, "hits_to_die_fight": hd_fight,
                      "ehp": ehp, "time_per_mob": time_per_mob})

    # Таблица 2 — матрица миссия × ранг.
    rows = []
    for ms in d["missions"]:
        for r in ranks:
            threat = ms["total"] * avg_bite / r["ehp"]
            rows.append({
                "m": ms["m"], "rank": r["rank"] + 1, "rank_name": r["name"],
                "B": ms["total"], "wave": ms["wave"], "ambush": ms["ambush"],
                "gate": ms["gate"], "hits_to_kill": r["hits_to_kill"],
                "hits_to_die": r["hits_to_die"],
                "time_min": ms["total"] * r["time_per_mob"] / 60.0,
                "threat": threat,
            })

    # Инварианты.
    fails: list[str] = []
    lo, hi = INVARIANTS["hits_to_kill"]
    bad_hk = sorted({(x["rank_name"], x["hits_to_kill"]) for x in rows
                     if not (lo <= x["hits_to_kill"] <= hi)})
    if bad_hk:
        fails.append(f"hits-to-kill вне [{lo}..{hi}]: {bad_hk}")

    lo, hi = INVARIANTS["hits_to_die"]
    bad_hd = [(r["name"], r["hits_to_die"]) for r in ranks
              if not (lo <= r["hits_to_die"] <= hi)]
    if bad_hd:
        fails.append(f"hits-to-die вне [{lo}..{hi}]: {bad_hd}")
    drops = [(ranks[i]["name"], ranks[i]["hits_to_die"], ranks[i + 1]["name"],
              ranks[i + 1]["hits_to_die"]) for i in range(len(ranks) - 1)
             if ranks[i + 1]["hits_to_die"] < ranks[i]["hits_to_die"]]
    if drops:
        fails.append(f"hits-to-die падает с ростом ранга: {drops}")

    tol = INVARIANTS["threat_step_min"]
    thr_fail = []
    for r in ranks:
        seq = [x for x in rows if x["rank"] == r["rank"] + 1]
        for a, b in zip(seq, seq[1:]):
            if b["threat"] < a["threat"] * tol:
                thr_fail.append((r["name"], a["m"], round(a["threat"], 3),
                                 b["m"], round(b["threat"], 3)))
    if thr_fail:
        fails.append(f"индекс угрозы не растёт с m (допуск {tol}): {thr_fail}")

    ok_static, bad_static = enemy_params_static_check()
    if not ok_static:
        fails.append("параметры врага зависят от m/ранга: " + "; ".join(bad_static))

    # docs/BALANCE.md
    src_sha = subprocess.run(["git", "-C", str(ROOT), "rev-parse", "--short",
                              "HEAD"], capture_output=True, text=True).stdout.strip()
    now = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d %H:%M UTC")
    out = []
    out.append("# BALANCE — баланс-стенд миссий (TZ_V10 §2)")
    out.append("")
    out.append(f"Сгенерировано `tools/balance/bench.py` · {now} · ядро `{src_sha}`.")
    out.append("Правки руками не держать — перегенерировать: `python3 tools/balance/bench.py`.")
    out.append("")
    out.append("## Модель")
    out.append(f"- Генокрад — константа: HP {mob_hp}, укус {d['bite_min']}..{d['bite_max']} "
               f"(средний {avg_bite:g}). От миссии и ранга не меняется.")
    out.append("- Ранг → уровень входа в ранг (1, 6, 11, …, 31); HP = 100+2·(ур−1), "
               "AR = 40+2·(ур−1) у Скаута, 100+2·(ур−1) у остальных; EHP = HP+AR.")
    out.append("- «Выстрелов до убийства» — попадание (×1.0) стволом набора 0 ранга, "
               "вверх: ⌈30 / урон⌉.")
    out.append("- «Укусов до смерти» — ⌈HP / средний укус⌉ (база, без брони и перков). "
               "«EHP» — ⌈EHP / средний укус⌉, «в бою» — симуляция "
               "`wah_combat_damage_apply` (AR, утечка 50% при AR < ARmax/2, Термо-броня −20%).")
    out.append(f"- Время миссии — консервативно, 1-на-1: B · (выстрелов · {aim_s:g} с + "
               f"{approach_s:g} с подхода: {APPROACH_TILES} тайла · {step_s:g} с). "
               "Очередь, клив и комбо не учтены.")
    out.append("- Индекс угрозы = B · средний укус / EHP.")
    out.append("")
    out.append("## Ранги")
    out.append("")
    out.append("| Ранг | Ур. | HP | AR | EHP | Ствол (урон) | Выстр. до убийства | "
               "Укусов до смерти | EHP | В бою | Перк |")
    out.append("|---|---|---|---|---|---|---|---|---|---|---|")
    for r in ranks:
        w = f"{r['ranged_id']} ({r['ranged_dmg']})" if r["ranged_dmg"] > 0 \
            else f"{r['melee_id']} ({r['melee_dmg']})"
        perk = r["perk1"] if r["perk1"] != "none" else r["perk2"]
        pp = r["perk1_param"] if r["perk1"] != "none" else r["perk2_param"]
        if perk == "none":
            perk_txt = "—"
        else:
            perk_txt = f"{perk} {pp:+d}"
            if r["perk2"] != "none":
                perk_txt += f", {r['perk2']} {r['perk2_param']:+d}"
        out.append(f"| {r['name']} | {r['level']} | {r['hp']} | {r['ar']} | {r['ehp']} | "
                   f"{w} | {r['hits_to_kill']} | {r['hits_to_die']} | "
                   f"{r['hits_to_die_ehp']} | {r['hits_to_die_fight']} | {perk_txt} |")
    out.append("")
    out.append("## Миссии × ранги")
    out.append("")
    out.append("| Миссия | B | Волна | Засада | L(m) | Ранг | Выстр. до убийства | "
               "Укусов до смерти | Время, мин | Индекс угрозы |")
    out.append("|---|---|---|---|---|---|---|---|---|---|")
    for x in rows:
        out.append(f"| {x['m']} | {x['B']} | {x['wave']} | {x['ambush']} | {x['gate']} | "
                   f"{x['rank']} {x['rank_name']} | {x['hits_to_kill']} | "
                   f"{x['hits_to_die']} | {x['time_min']:.1f} | {x['threat']:.2f} |")
    out.append("")
    out.append("## Инварианты")
    out.append("")
    out.append(f"- [{'OK' if not bad_hk else 'FAIL'}] выстрелов до убийства ∈ "
               f"[{INVARIANTS['hits_to_kill'][0]}..{INVARIANTS['hits_to_kill'][1]}] "
               "при любом ранге.")
    out.append(f"- [{'OK' if not bad_hd else 'FAIL'}] укусов до смерти ∈ "
               f"[{INVARIANTS['hits_to_die'][0]}..{INVARIANTS['hits_to_die'][1]}] "
               "и не падает с ростом ранга.")
    out.append(f"- [{'OK' if not thr_fail else 'FAIL'}] индекс угрозы растёт с m "
               f"(допуск {tol:.0%} на шаг).")
    out.append(f"- [{'OK' if ok_static else 'FAIL'}] параметры врага не зависят от "
               "m/ранга (статическая проверка core/).")
    out.append("")
    if bad_hd or drops or bad_hk or thr_fail or not ok_static:
        out.append("**ПРОВАЛ:** " + " | ".join(fails))
        out.append("")

    if not args.check and not args.no_write:
        OUT_MD.parent.mkdir(parents=True, exist_ok=True)
        OUT_MD.write_text("\n".join(out) + "\n", encoding="utf-8")

    print(f"BALANCE: строк {len(rows)} (миссий {len(d['missions'])} × рангов "
          f"{len(ranks)}), инвариантов 4, провалов {len(fails)}")
    for f in fails:
        print("  FAIL:", f)
    print(f"docs/BALANCE.md → {OUT_MD.relative_to(ROOT)}"
          if not args.check else "docs/BALANCE.md не писался (--check)")
    return 1 if fails else 0


if __name__ == "__main__":
    raise SystemExit(main())
