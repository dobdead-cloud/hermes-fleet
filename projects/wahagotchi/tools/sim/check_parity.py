#!/usr/bin/env python3
"""Сверка правил Python-симулятора, SPEC и C-ядра по JSON C-харнесса (T-0069).

Запуск (из корня проекта, после сборки и прогона build/parity_check.exe):
  python tools/sim/check_parity.py build/parity_c.json build/parity_py.json

Проверяет:
  - измеренные C-ядром шансы/пороги/тики против SPEC §5/§10;
  - статистику Python-модели simulate.py (срыв 75%, Дредноут 75% со Скаута,
    пол Ярости) против C-ядра;
  - T-0071/T-0072: новый пассив +1 TH/45 мин, фраг +0.3 TH, Рота Смерти
    без лимита 3 вылазок, Гвардия — 2 реликвии IV с Пером.
Код возврата 0 — все проверки PASS, 1 — есть FAIL.
"""
from __future__ import annotations

import json
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import simulate  # noqa: E402


def python_stats():
    n = 4000
    fell = 0
    for i in range(n):
        life = simulate.Life(20261217, i, "attentive")
        life.rage = 100
        life.roll_rage()
        if life.became_dc:
            fell += 1
    dread = 0
    for i in range(n):
        life = simulate.Life(20261217, i, "attentive")
        life.hp = 0
        life.handle_zero_hp("sortie")
        if life.became_dread:
            dread += 1
    floors = {}
    for lvl in (1, 5, 10, 20):
        life = simulate.Life(20261217, 0, "attentive")
        life.level = lvl
        floors[str(lvl)] = life.min_rage()
    return {
        "fall_base_pct": round(100.0 * fell / n, 2),
        "dread_scout_base_pct": round(100.0 * dread / n, 2),
        "rage_floor": floors,
        "scenarios": sorted(simulate.SCENARIOS.keys()),
        "beam_period_s": simulate.BEAM_PERIOD,
    }


def main(argv=None) -> int:
    argv = sys.argv[1:] if argv is None else argv
    c_path = pathlib.Path(argv[0] if len(argv) > 0 else "build/parity_c.json")
    out_path = pathlib.Path(argv[1] if len(argv) > 1 else "build/parity_py.json")
    c = json.loads(c_path.read_text(encoding="utf-8"))
    py = python_stats()
    checks = []

    def chk(name, cond, detail):
        checks.append({"name": name, "ok": bool(cond), "detail": detail})

    def near(v, target, tol):
        return abs(v - target) <= tol

    chk("пол Ярости (C) == (level-1)*2, кап 38",
        c["rage_floor"] == {"1": 0, "5": 8, "10": 18, "20": 38},
        f"C={c['rage_floor']}")
    chk("пол Ярости (Python) == C", py["rage_floor"] == c["rage_floor"],
        f"Python={py['rage_floor']}")
    chk("срыв база 75% (C)", near(c["fall_base_pct"], 75.0, 2.5),
        f"{c['fall_base_pct']}%")
    chk("срыв база 75% (Python)", near(py["fall_base_pct"], 75.0, 2.5),
        f"{py['fall_base_pct']}%")
    chk("срыв с Фолиантом 63% (C)", near(c["fall_foliant_pct"], 63.0, 2.5),
        f"{c['fall_foliant_pct']}%")
    base = c["dread_base_pct"]
    chk("Дредноут 75% с любой ступени, вкл. Скаута (C)",
        all(near(v, 75.0, 3.5) for v in base.values()),
        ", ".join(f"{k}={v}%" for k, v in base.items()))
    chk("Дредноут 75% со Скаута (Python)",
        near(py["dread_scout_base_pct"], 75.0, 3.5),
        f"{py['dread_scout_base_pct']}%")
    chk("Дредноут +Череп Литониуса = 90% (C)",
        near(c["dread_skull_pct"], 90.0, 3.5), f"{c['dread_skull_pct']}%")
    chk("Дредноут Саркофаг Фуриозо = 100% (C)",
        c["dread_sarcophagus_pct"] == 100.0, f"{c['dread_sarcophagus_pct']}%")
    chk("подтип: RG>=50 Фуриозо / RG<50 Библиарий (C)",
        c["dread_subtype_50_furioso"] and c["dread_subtype_49_librarian"],
        f"50->furioso={c['dread_subtype_50_furioso']}, 49->librarian={c['dread_subtype_49_librarian']}")
    chk("второго спасения нет (C)", c["dread_no_second_save"],
        str(c["dread_no_second_save"]))
    chk("срыв Дредноута в Ярости = гибель 75% (C)",
        near(c["dread_death_on_rage_roll_pct"], 75.0, 3.5),
        f"{c['dread_death_on_rage_roll_pct']}%")
    chk("Рота Смерти: нет лимита 3 вылазок, гибель только HP<=0 (C)",
        c["dc_no_3_limit"], str(c["dc_no_3_limit"]))
    gg = c["guard_gate"]
    chk("Гвардия: !hadBlackRage + 2 реликвии IV (вкл. Перо) (C)",
        gg["no_relics_rank"] == 5 and gg["ok_rank"] == 6 and
        gg["hadBlackRage_rank"] == 5 and gg["two_relics_rank"] == 5 and
        gg["no_key_rank"] == 5,
        f"{gg}")
    pas = c["passive"]
    chk("пассивно TH +1/60мин, Библиарий ×0.5 (C)",
        pas["th_15_to_30m"] == 16 and pas["th_lib_15_to_30m"] == 15,
        f"обычный 15->{pas['th_15_to_30m']}, Библиарий 15->{pas['th_lib_15_to_30m']}")
    chk("перелив TH=100 -> RG +3/60мин; оффлайн ×0.5, кап 75 (C)",
        pas["rg_spill_0_to"] == 3 and
        pas["rg_spill_98_online"] in (80, 100) and
        pas["rg_spill_98_offline"] == 75,
        f"spill={pas['rg_spill_0_to']}, online 98->{pas['rg_spill_98_online']}, "
        f"offline 98->{pas['rg_spill_98_offline']}")
    chk("Фуриозо +4 RG/45мин, Библиарий ×0.5 (C)",
        pas["rg_furioso_10_to"] == 17 and pas["rg_lib_10_to"] == 11 and
        pas["rg_lib_frac"] == 50,
        f"Фуриозо 10->{pas['rg_furioso_10_to']}, Библиарий 10->{pas['rg_lib_10_to']}.{pas['rg_lib_frac']:02d}")
    cg = c["combat_th_gain"]
    chk("TH за фраг/удар в бою, Штурмовик x1.2 вверх (C)",
        cg == {"storm_2": 3, "storm_8": 10, "scout_2": 2, "scout_8": 8},
        f"{cg}")
    rp = c["radar_probe_2min"]
    scout = rp["scout"]
    chk("C-радар: активная 2-мин вылазка даёт 0..15 TH (T-0071)",
        scout["avg_kills"] > 0 and 0.0 <= scout["avg_th_gain"] <= 15.0,
        f"фраги={scout['avg_kills']}, касания={scout['avg_missed']}, TH+={scout['avg_th_gain']}")
    chk("Python BEAM_PERIOD == 5.0 с (SPEC v3.3/core)", py["beam_period_s"] == 5.0,
        f"{py['beam_period_s']}")
    ok = sum(1 for x in checks if x["ok"])
    fail = len(checks) - ok
    for x in checks:
        print(f"{'PASS' if x['ok'] else 'FAIL'} {x['name']}: {x['detail']}")
    print(f"ИТОГО: PASS {ok}, FAIL {fail}")
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps({
        "c": c,
        "python": py,
        "checks": checks,
        "pass": ok,
        "fail": fail,
    }, ensure_ascii=False, indent=2), encoding="utf-8")
    return 0 if fail == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
