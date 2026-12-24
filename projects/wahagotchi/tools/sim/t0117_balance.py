#!/usr/bin/env python3
"""T-0117: аналитика ставок Жажды/Ярости v2 и «дней до 100 TH / 100 RG».

Модель (ставки T-0117):
  TH: фраг 0.05; прорыв к центру +2; парирование +1; промах +0.5;
      патруль 1/2/3 ч +4/+8/+12; пассив +1/ч; Чаша −40, Молитва −15.
  RG: прорыв +2; промах +1; эвакуация +3; патруль 1/2/3 ч +1/+2/+3;
      перелив при TH=100: +1 RG / 4 ч = +0.25/ч (T-0120; 24/7 онлайн;
      оффлайн/Дредноут ×0.5 → +0.125/ч, в коде 12 сотых/ч).
  RG никогда не снижается. Проверка на барже при RG=100: 75% провал (Рота),
  успех — RG остаётся 100, следующая через 24 ч.
"""
import math

def sortie_th(n_frag, n_breach, n_parry, n_miss):
    return n_frag * 0.05 + n_breach * 2 + n_parry * 1 + n_miss * 0.5

def sortie_rg(n_breach, n_miss):
    return n_breach * 2 + n_miss * 1

def sim(style, days=60):
    """Почасовой прогон. Возвращает (день TH=100, день RG=100, ожид. день Роты)."""
    th = 15.0            # стартовое значение нового Скаута
    rg = 0.0
    day_th100 = None
    day_rg100 = None
    for day in range(1, days + 1):
        # активности дня (утром)
        th += style['sorties'] * sortie_th(*style['sortie'])
        rg += style['sorties'] * sortie_rg(style['sortie'][1], style['sortie'][3])
        th += {0: 0, 1: 4, 2: 8, 3: 12}[style['patrol_h']]
        rg += {0: 0, 1: 1, 2: 2, 3: 3}[style['patrol_h']]
        th += style['mission_frag'] * 0.05
        th -= style.get('ritual', 0)
        th = max(0.0, th)
        rg = min(100.0, rg)
        if day_th100 is None and th >= 100.0:
            day_th100 = day
        # 24 часа пассива/перелива
        for _h in range(24):
            th = min(100.0, th + 1.0)
            if th >= 100.0:
                rg = min(100.0, rg + 0.25)
        if day_rg100 is None and rg >= 100.0:
            day_rg100 = day
    return day_th100, day_rg100

styles = {
    'пассивный (только пассив)': dict(sorties=0, sortie=(0, 0, 0, 0), patrol_h=0, mission_frag=0),
    'лёгкий (1 вылазка + патруль 1 ч)': dict(sorties=1, sortie=(20, 3, 1, 5), patrol_h=1, mission_frag=0),
    'активный (2 вылазки + патруль 2 ч + миссия 10 фр.)': dict(sorties=2, sortie=(20, 3, 1, 5), patrol_h=2, mission_frag=10),
    'жёсткий (4 вылазки + патруль 3 ч + миссия 20 фр.)': dict(sorties=4, sortie=(30, 5, 2, 8), patrol_h=3, mission_frag=20),
    'активный + лечение Чашей раз в день (−40 TH)': dict(sorties=2, sortie=(20, 3, 1, 5), patrol_h=2, mission_frag=10, ritual=40),
}

print("| Стиль дня | TH/сут (без лечения) | день TH=100 | день RG=100 |")
print("|---|---|---|---|")
for name, st in styles.items():
    th_day = (st['sorties'] * sortie_th(*st['sortie']) + {0: 0, 1: 4, 2: 8, 3: 12}[st['patrol_h']]
              + st['mission_frag'] * 0.05 + 24 - st.get('ritual', 0))
    d_th, d_rg = sim(st)
    print(f"| {name} | {th_day:.1f} | {d_th if d_th else '—'} | {d_rg if d_rg else '—'} |")

print()
print("Вылазка 2 мин (20 фрагов, 3 прорыва, 1 парир., 5 промахов): "
      f"{sortie_th(20,3,1,5):.1f} TH, {sortie_rg(3,5)} RG")
print("Вылазка 5 мин (30 фрагов, 5 прорывов, 2 парир., 8 промахов): "
      f"{sortie_th(30,5,2,8):.1f} TH, {sortie_rg(5,8)} RG")
print("Перелив при TH=100: 1 RG / 4 ч = 6 RG/сут (T-0120); 100 RG за ~17 сут онлайна")
print()
print("TH/день по рангам (активный день: 2 вылазки + патруль 2 ч + миссия 10 фр. + пассив 24 ч):")
print("| Ранг | Множитель | TH/день без реликвий | TH/день с «Слезой Сангвиния» (−25% пассив) |")
print("|---|---|---|---|")
RANKS = ["Скаут", "Опустошитель", "Штурмовик", "Тактик", "Сержант", "Терминатор", "Гвардия"]
ACTIVE = 2 * sortie_th(20, 3, 1, 5) + 8 + 10 * 0.05   # 29.5
for i, rn in enumerate(RANKS):
    m = 1.0 + 0.05 * i
    base = (ACTIVE + 24.0) * m
    withrel = (ACTIVE + 24.0 * 0.75) * m
    print(f"| {rn} | ×{m:.2f} | {base:.1f} | {withrel:.1f} |")
print()
print("Проверка 75%: 1-й день на 100 RG — 25% выжить, за 4 дня — {:.1f}%, за 10 — {:.1f}%".format(
    0.25 ** 4 * 100, 0.25 ** 10 * 100))
