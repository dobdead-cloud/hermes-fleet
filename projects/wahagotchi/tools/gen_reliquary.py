#!/usr/bin/env python3
"""T-0085: RELIQUARY.md из core/content_data.c — id | имя | тир | текст |
параметры (WCH_RP_*) | эффект в миссии."""
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
src = (ROOT / "core" / "content_data.c").read_text(encoding="utf-8")

MISSION_KEYS = {
    "WCH_RP_DAMAGE_BONUS_PCT": ("damage", "%+d%% УРОН"),
    "WCH_RP_CRIT_WINDOW_BONUS_PCT": ("crit", "ОКНО КРИТА %+d%%"),
    "WCH_RP_COOLING_BONUS_PCT": ("cool", "ОХЛАЖДЕНИЕ %+d%%"),
    "WCH_RP_HEAT_GAIN_PCT": ("heat", "НАГРЕВ %+d%%"),
    "WCH_RP_HP_MAX_BONUS": ("hp_flat", "HP %+d"),
    "WCH_RP_ARMOR_MAX_BONUS": ("ar_flat", "БРОНЯ %+d"),
    "WCH_RP_HP_MAX_PCT": ("hp_pct", "HP %+d%%"),
    "WCH_RP_ARMOR_MAX_PCT": ("ar_pct", "БРОНЯ %+d%%"),
    "WCH_RP_SWARM_DAMAGE_PCT": ("swarm", "СТАЯ %+d%%"),
    "WCH_RP_ARMOR_DAMAGE_TAKEN_PCT": ("armor_taken", "УРОН ПО БРОНЕ %+d%%"),
    "WCH_RP_PARRY_AR_RESTORE_PCT": ("parry_ar", "ПАРИР. +%d%% AR"),
    "WCH_RP_PARRY_NO_THIRST": ("parry_no_thirst", "ПАРИР. БЕЗ ЖАЖДЫ"),
    "WCH_RP_EVERY_3RD_CRIT_DOUBLE": ("crit3", "3-Й КРИТ X2"),
}

params = {}
for m in re.finditer(
    r"static const wah_content_relic_param (g_relic_params_\d+)\[\] = \{(.*?)\};",
    src,
    re.S,
):
    name, body = m.group(1), m.group(2)
    lst = []
    for k, v in re.findall(r"\{\s*(WCH_RP_[A-Z0-9_]+)\s*,\s*(-?\d+)\s*\}", body):
        lst.append((k, int(v)))
    params[name] = lst

rows = []
for m in re.finditer(
    r"\{\s*\"([a-z0-9_]+)\",\s*\"([^\"]+)\",\s*(\d+)u,\s*\"([^\"]*)\",\s*(g_relic_params_\d+),\s*(\d+)u\s*\}",
    src,
):
    rid, name, tier, text, pname, cnt = m.groups()
    plist = params.get(pname, [])
    plist = plist[: int(cnt)]
    eff = []
    for k, v in plist:
        if k in MISSION_KEYS:
            _, fmt = MISSION_KEYS[k]
            if k == "WCH_RP_PARRY_NO_THIRST":
                eff.append(fmt)
            elif k == "WCH_RP_EVERY_3RD_CRIT_DOUBLE":
                eff.append(fmt)
            elif k == "WCH_RP_PARRY_AR_RESTORE_PCT":
                eff.append(fmt % abs(v))
            elif fmt.count("%") == 2:
                eff.append(fmt % (v, v))
            else:
                eff.append(fmt % v)
    pstr = ", ".join(f"{k}={v}" for k, v in plist)
    estr = "; ".join(eff) if eff else "вне миссий (работает как раньше)"
    rows.append((rid, name, int(tier), text, pstr, estr))

out = [
    "# RELIQUARY — 40 реликвий и их эффекты в миссии (T-0085)",
    "",
    "Источник: `core/content_data.c` (`wch_relics`, параметры `WCH_RP_*` из",
    "`core/content.h`). Сгенерировано `tools/gen_reliquary.py`.",
    "",
    "В миссии на карте действует **только активная** реликвия, выбранная на экране",
    "СБОР; остальные найденные работают вне миссий как раньше (`wah_relic_param_sum`",
    "по всем найденным в ядре не тронут). Параметры не из списка миссии в миссии не",
    "применяются (вне миссий — как раньше).",
    "",
    "| id | имя | тир | текст в реликварии | параметры (WCH_RP_*) | эффект в миссии |",
    "|---|---|---|---|---|---|",
]
for rid, name, tier, text, pstr, estr in rows:
    out.append(f"| {rid} | {name} | {tier} | {text} | {pstr} | {estr} |")
out.append("")
out.append(f"Всего: {len(rows)}.")
(ROOT / "RELIQUARY.md").write_text("\n".join(out) + "\n", encoding="utf-8")
print(f"RELIQUARY.md: {len(rows)} relics")
