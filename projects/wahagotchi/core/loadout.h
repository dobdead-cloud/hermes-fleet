#ifndef WAH_LOADOUT_H
#define WAH_LOADOUT_H

#include <stddef.h>
#include <stdint.h>

#include "model.h"

/* T-0085: СБОР перед миссией (TZ_V6 §T-0085).
 * Каталог оружия (урон, очередь, дальность в тайлах, нагрев за выстрел,
 * задержка после удара ближнего боя), пулы по рангу, правило рук
 * (двуручное занимает обе руки — остальные слоты пусты) и эффекты активной
 * реликвии в миссии (только выбранная одна; остальные найденные работают вне
 * миссий как раньше). Числа — черновые, тюнить после первого прогона. */

#define WAH_LOADOUT_SLOTS 3
#define WAH_LOADOUT_NONE (-1)

typedef enum {
    WAH_LSLOT_MAIN = 0,   /* основное */
    WAH_LSLOT_PISTOL = 1, /* пистолет */
    WAH_LSLOT_MELEE = 2   /* ближний бой */
} wah_loadout_slot;

typedef enum {
    WAH_W_SHOTGUN = 0,
    WAH_W_BOLTER,
    WAH_W_STORM_BOLTER,
    WAH_W_HEAVY_BOLTER,
    WAH_W_FLAMER,
    WAH_W_MISSILE_LAUNCHER,
    WAH_W_ASSAULT_CANNON,
    WAH_W_HEAVY_FLAMER,
    WAH_W_BOLT_PISTOL,
    WAH_W_PLASMA_PISTOL,
    WAH_W_KNIFE,
    WAH_W_CHAINSWORD,
    WAH_W_POWER_SWORD,
    WAH_W_THUNDER_HAMMER,
    WAH_W_POWER_FIST,
    WAH_W_CHAINFIST,
    WAH_W_ENCARMINE_GLAIVE,
    WAH_W_COUNT
} wah_weapon_id;

typedef struct {
    const char *id;
    const char *name;
    uint8_t slot;        /* wah_loadout_slot */
    uint8_t hands;       /* 1 или 2 */
    uint8_t damage;      /* урон за выстрел/удар */
    uint8_t burst;       /* выстрелов в очереди (1 у пистолетов/дробовика) */
    uint8_t range;       /* дальность в тайлах (0 у ближнего боя) */
    uint8_t heat;        /* нагрев за выстрел (0 у ближнего боя) */
    uint16_t melee_delay_ms; /* задержка после удара ближнего боя, мс */
} wah_weapon_def;

/* T-0089 (§T-0085b): готовый набор — до двух стволов (первый — огнестрел,
 * второй — ближний бой; двуручное — один ствол и вторая рука пуста). */
#define WAH_LOADOUT_KIT_MAX 2
#define WAH_LOADOUT_KIT_WEAPONS 2

typedef struct {
    int8_t w[WAH_LOADOUT_KIT_WEAPONS]; /* id оружия или WAH_LOADOUT_NONE */
} wah_loadout_kit;

typedef struct {
    int8_t w[WAH_LOADOUT_SLOTS]; /* id оружия или WAH_LOADOUT_NONE */
    int16_t relic;               /* индекс активной реликвии или -1 */
    uint8_t rank;                /* ранг бойца, для которого собран */
    int8_t kit;                  /* выбранный набор 0..kit_count-1 (T-0089) */
} wah_loadout;

/* Эффекты активной реликвии в миссии (только они; вне миссий всё как раньше). */
typedef struct {
    int damage_pct;        /* WCH_RP_DAMAGE_BONUS_PCT */
    int crit_pct;          /* WCH_RP_CRIT_WINDOW_BONUS_PCT */
    int cooling_pct;       /* WCH_RP_COOLING_BONUS_PCT */
    int heat_pct;          /* WCH_RP_HEAT_GAIN_PCT */
    int hp_bonus;          /* WCH_RP_HP_MAX_BONUS */
    int ar_bonus;          /* WCH_RP_ARMOR_MAX_BONUS */
    int hp_pct;            /* WCH_RP_HP_MAX_PCT */
    int ar_pct;            /* WCH_RP_ARMOR_MAX_PCT */
    int swarm_pct;         /* WCH_RP_SWARM_DAMAGE_PCT */
    int armor_taken_pct;   /* WCH_RP_ARMOR_DAMAGE_TAKEN_PCT */
    int parry_ar_pct;      /* WCH_RP_PARRY_AR_RESTORE_PCT */
    uint8_t parry_no_thirst;      /* WCH_RP_PARRY_NO_THIRST */
    uint8_t every3rd_crit_double; /* WCH_RP_EVERY_3RD_CRIT_DOUBLE */
} wah_relic_effect;

int wah_loadout_weapon_count(void);
const wah_weapon_def *wah_loadout_weapon_at(int idx);
int wah_loadout_weapon_find(const char *id);

/* Пул оружия ранга для слота: вернуть число id в out[] (до max). Ранг 0..9
 * (7 — Рота Смерти, 8/9 — Дредноуты). */
int wah_loadout_pool(int rank, int slot, int *out, int max);
int wah_loadout_available(int rank, int wid);
int wah_loadout_rank_fixed(int rank); /* 1 — Дредноут, оружие фиксировано */

/* T-0089: готовые наборы ранга (TZ_V6 §T-0085b). По 2 на ранг (у Гвардии
 * и Дредноута — 1). wah_loadout_kit_count — число наборов, wah_loadout_kit_at —
 * описание набора (NULL вне диапазона), wah_loadout_kit_apply — разложить
 * набор по слотам lo (w[main/pistol/melee]) и запомнить lo->kit. */
int wah_loadout_kit_count(int rank);
const wah_loadout_kit *wah_loadout_kit_at(int rank, int idx);
int wah_loadout_kit_apply(wah_loadout *lo, int kit);

/* Сборка по умолчанию: набор 0 ранга. */
void wah_loadout_default(wah_loadout *lo, int rank);
/* Надеть оружие в слот (с проверкой ранга, слота и правила рук).
 * 1 — надето, 0 — отказ. */
int wah_loadout_equip(wah_loadout *lo, int slot, int wid);
/* Прокрутить пул слота на delta (+1/-1) с правилом рук. 1 — изменилось. */
int wah_loadout_cycle(wah_loadout *lo, int slot, int delta);
/* Проверка правила рук: двуручное — остальные слоты пусты. 1 — ок. */
int wah_loadout_hands_ok(const wah_loadout *lo);

/* Активная реликвия по умолчанию (старший тир среди найденных) или -1. */
int wah_loadout_default_relic(const wah_progress *p);
/* Эффекты реликвии в миссии. relic < 0 или не найдена — нули. */
void wah_loadout_relic_effect(const wah_progress *p, int relic,
                              wah_relic_effect *out);
/* Число параметров реликвии, влияющих на миссию (для СБОР/отчёта). */
int wah_loadout_relic_mission_params(int relic);
/* Короткая строка эффекта для экрана СБОР («+20% УРОН, ...») или «НЕТ». */
void wah_loadout_effect_text(const wah_relic_effect *re, char *out, size_t cap);

#endif /* WAH_LOADOUT_H */
