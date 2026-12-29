/* T-0085: тест СБОРа (core/loadout.c) и применения сбора к бою (mapbattle). */
#include <stdio.h>
#include <string.h>

#include "content.h"
#include "game.h"
#include "loadout.h"
#include "mapbattle.h"
#include "mapmission.h"
#include "mapwalk.h"
#include "model.h"

static int fails = 0;
static int checks = 0;

#define CHECK(c) do { \
    checks++; \
    if (!(c)) { \
        fails++; \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
    } \
} while (0)

static const char ROWS[] =
    "##############"
    "#....+.......#"
    "#....#.......#"
    "#....#.......#"
    "#............#"
    "#............#"
    "##############";

static const wah_map_def MAP = {
    "loadout", 14u, 7u, ROWS,
    1u, { { 1u, 1u, 1u } },
    0u, { { 0u, 0u, 0u } },
    0u, { { 0u, 0u, 0u } },
    0u, { { 0u, 0u, 0u, 0u, 0u } },
    0u, { { 0u, 0u, 0u } },
    0u
};

static void put_mob(wah_mission *m, int idx, int x, int y, int hp)
{
    (void)hp;
    m->mobs[idx].alive = 1u;
    m->mobs[idx].x = (uint8_t)x;
    m->mobs[idx].y = (uint8_t)y;
    if ((int)m->mob_count < idx + 1) {
        m->mob_count = (uint8_t)(idx + 1);
    }
    m->wave_total = m->mob_count;
    m->wave_spawned = m->mob_count;
    m->wave_alive = m->mob_count;
    m->phase = WAH_WAVE_HUNT;
    m->timer_ms = 100000.0;
}

static void fix_mob(wah_battle *b, wah_mission *m, int idx, int hp)
{
    b->mob_seen = m->mob_count;
    if (idx >= 0 && idx < (int)WAH_MAP_MAX_ALIENS) {
        b->hp[idx] = (uint16_t)hp;
    }
}

static void test_catalog(void)
{
    const wah_weapon_def *w;
    int i;
    int ranged_count = 0;
    int two_handed = 0;

    CHECK(wah_loadout_weapon_count() == 17);
    CHECK(wah_loadout_weapon_find("shotgun") == WAH_W_SHOTGUN);
    CHECK(wah_loadout_weapon_find("encarmine_glaive") == WAH_W_ENCARMINE_GLAIVE);
    CHECK(wah_loadout_weapon_find("nope") == -1);
    CHECK(wah_loadout_weapon_at(-1) == NULL);
    CHECK(wah_loadout_weapon_at(WAH_W_COUNT) == NULL);
    for (i = 0; i < wah_loadout_weapon_count(); i++) {
        w = wah_loadout_weapon_at(i);
        CHECK(w != NULL && w->name != NULL && w->name[0] != '\0');
        CHECK(w->hands == 1u || w->hands == 2u);
        CHECK(w->damage > 0u);
        CHECK(w->burst >= 1u);
        if (w->slot == WAH_LSLOT_MELEE) {
            CHECK(w->range == 0u && w->heat == 0u);
            CHECK(w->melee_delay_ms >= 300u && w->melee_delay_ms <= 600u);
        } else {
            ranged_count++;
            CHECK(w->range >= 3u && w->range <= 12u);
            CHECK(w->heat >= 4u && w->heat <= 20u); /* T-0115: тяж. болтер 20 */
            CHECK(w->melee_delay_ms == 0u);
        }
        if (w->hands >= 2u) {
            two_handed++;
        }
    }
    CHECK(ranged_count == 10);
    CHECK(two_handed == 5);
    w = wah_loadout_weapon_at(WAH_W_MISSILE_LAUNCHER);
    CHECK(w != NULL && w->hands == 2u && w->damage == 40u && w->range == 12u);
    w = wah_loadout_weapon_at(WAH_W_KNIFE);
    CHECK(w != NULL && w->melee_delay_ms == 300u && w->damage == 18u);
}

static void test_pools(void)
{
    int ids[8];
    int n;

    /* Скаут: дробовик / болт-пистолет / нож. */
    n = wah_loadout_pool(WAH_RANK_SCOUT, WAH_LSLOT_MAIN, ids, 8);
    CHECK(n == 1 && ids[0] == WAH_W_SHOTGUN);
    n = wah_loadout_pool(WAH_RANK_SCOUT, WAH_LSLOT_PISTOL, ids, 8);
    CHECK(n == 1 && ids[0] == WAH_W_BOLT_PISTOL);
    n = wah_loadout_pool(WAH_RANK_SCOUT, WAH_LSLOT_MELEE, ids, 8);
    CHECK(n == 1 && ids[0] == WAH_W_KNIFE);
    CHECK(wah_loadout_available(WAH_RANK_SCOUT, WAH_W_BOLTER) == 0);
    CHECK(wah_loadout_available(WAH_RANK_SCOUT, WAH_W_SHOTGUN) == 1);

    /* Опустошитель: только основное (3 варианта), вторые слоты пусты. */
    n = wah_loadout_pool(WAH_RANK_DEVASTATOR, WAH_LSLOT_MAIN, ids, 8);
    CHECK(n == 3);
    CHECK(ids[0] == WAH_W_HEAVY_BOLTER && ids[1] == WAH_W_FLAMER &&
          ids[2] == WAH_W_MISSILE_LAUNCHER);
    CHECK(wah_loadout_pool(WAH_RANK_DEVASTATOR, WAH_LSLOT_PISTOL, ids, 8) == 0);
    CHECK(wah_loadout_pool(WAH_RANK_DEVASTATOR, WAH_LSLOT_MELEE, ids, 8) == 0);

    /* Штурмовик: пистолеты и клинки, основного нет. */
    CHECK(wah_loadout_pool(WAH_RANK_STORMTROOPER, WAH_LSLOT_MAIN, ids, 8) == 0);
    n = wah_loadout_pool(WAH_RANK_STORMTROOPER, WAH_LSLOT_PISTOL, ids, 8);
    CHECK(n == 2 && ids[0] == WAH_W_BOLT_PISTOL && ids[1] == WAH_W_PLASMA_PISTOL);
    n = wah_loadout_pool(WAH_RANK_STORMTROOPER, WAH_LSLOT_MELEE, ids, 8);
    CHECK(n == 2 && ids[0] == WAH_W_CHAINSWORD && ids[1] == WAH_W_POWER_SWORD);

    /* Тактик: болтер/штурмболтер · болт-пистолет · цепной меч. */
    n = wah_loadout_pool(WAH_RANK_TACTICAL, WAH_LSLOT_MAIN, ids, 8);
    CHECK(n == 2 && ids[0] == WAH_W_BOLTER && ids[1] == WAH_W_STORM_BOLTER);
    n = wah_loadout_pool(WAH_RANK_TACTICAL, WAH_LSLOT_PISTOL, ids, 8);
    CHECK(n == 1 && ids[0] == WAH_W_BOLT_PISTOL);
    n = wah_loadout_pool(WAH_RANK_TACTICAL, WAH_LSLOT_MELEE, ids, 8);
    CHECK(n == 1 && ids[0] == WAH_W_CHAINSWORD);

    /* Сержант: штурмболтер · плазмо-пистолет · силовой меч/молот+щит. */
    n = wah_loadout_pool(WAH_RANK_SERGEANT, WAH_LSLOT_MAIN, ids, 8);
    CHECK(n == 1 && ids[0] == WAH_W_STORM_BOLTER);
    n = wah_loadout_pool(WAH_RANK_SERGEANT, WAH_LSLOT_PISTOL, ids, 8);
    CHECK(n == 1 && ids[0] == WAH_W_PLASMA_PISTOL);
    n = wah_loadout_pool(WAH_RANK_SERGEANT, WAH_LSLOT_MELEE, ids, 8);
    CHECK(n == 2 && ids[0] == WAH_W_POWER_SWORD && ids[1] == WAH_W_THUNDER_HAMMER);

    /* Терминатор: штурмболтер/штурм-пушка/тяж. огнемёт · кулак/chainfist. */
    n = wah_loadout_pool(WAH_RANK_TERMINATOR, WAH_LSLOT_MAIN, ids, 8);
    CHECK(n == 3 && ids[0] == WAH_W_STORM_BOLTER && ids[1] == WAH_W_ASSAULT_CANNON &&
          ids[2] == WAH_W_HEAVY_FLAMER);
    CHECK(wah_loadout_pool(WAH_RANK_TERMINATOR, WAH_LSLOT_PISTOL, ids, 8) == 0);
    n = wah_loadout_pool(WAH_RANK_TERMINATOR, WAH_LSLOT_MELEE, ids, 8);
    CHECK(n == 2 && ids[0] == WAH_W_POWER_FIST && ids[1] == WAH_W_CHAINFIST);

    /* Гвардия: только глефа Энкармин. */
    CHECK(wah_loadout_pool(WAH_RANK_SANGUINARY_GUARD, WAH_LSLOT_MAIN, ids, 8) == 0);
    CHECK(wah_loadout_pool(WAH_RANK_SANGUINARY_GUARD, WAH_LSLOT_PISTOL, ids, 8) == 0);
    n = wah_loadout_pool(WAH_RANK_SANGUINARY_GUARD, WAH_LSLOT_MELEE, ids, 8);
    CHECK(n == 1 && ids[0] == WAH_W_ENCARMINE_GLAIVE);

    /* Дредноут: штурм-пушка + кулак — фикс. */
    CHECK(wah_loadout_rank_fixed(WAH_RANK_DREADNOUGHT_FURIOSO) == 1);
    CHECK(wah_loadout_rank_fixed(WAH_RANK_DREADNOUGHT_LIB) == 1);
    CHECK(wah_loadout_rank_fixed(WAH_RANK_SCOUT) == 0);
    n = wah_loadout_pool(WAH_RANK_DREADNOUGHT_FURIOSO, WAH_LSLOT_MAIN, ids, 8);
    CHECK(n == 1 && ids[0] == WAH_W_ASSAULT_CANNON);
    n = wah_loadout_pool(WAH_RANK_DREADNOUGHT_LIB, WAH_LSLOT_MELEE, ids, 8);
    CHECK(n == 1 && ids[0] == WAH_W_POWER_FIST);
}

static void test_defaults_and_hands(void)
{
    int r;
    wah_loadout lo;

    for (r = 0; r <= 9; r++) {
        int s;
        wah_loadout_default(&lo, r);
        CHECK(lo.rank == (uint8_t)r);
        CHECK(wah_loadout_hands_ok(&lo) == 1);
        for (s = 0; s < WAH_LOADOUT_SLOTS; s++) {
            if (lo.w[s] >= 0) {
                const wah_weapon_def *w = wah_loadout_weapon_at((int)lo.w[s]);
                CHECK(w != NULL && (int)w->slot == s);
                CHECK(wah_loadout_available(r, (int)lo.w[s]) == 1);
            }
        }
    }

    /* Скаут по умолчанию (T-0089, набор 1): дробовик + нож, пистолет пуст. */
    wah_loadout_default(&lo, WAH_RANK_SCOUT);
    CHECK(lo.w[WAH_LSLOT_MAIN] == WAH_W_SHOTGUN);
    CHECK(lo.w[WAH_LSLOT_PISTOL] == WAH_LOADOUT_NONE);
    CHECK(lo.w[WAH_LSLOT_MELEE] == WAH_W_KNIFE);
    CHECK(lo.kit == 0);

    /* Тактик: выбор штурмболтера в основном не снимает клинок. */
    wah_loadout_default(&lo, WAH_RANK_TACTICAL);
    CHECK(wah_loadout_cycle(&lo, WAH_LSLOT_MAIN, 1) == 1);
    CHECK(lo.w[WAH_LSLOT_MAIN] == WAH_W_STORM_BOLTER);
    CHECK(lo.w[WAH_LSLOT_PISTOL] == WAH_LOADOUT_NONE);
    CHECK(lo.w[WAH_LSLOT_MELEE] == WAH_W_CHAINSWORD);
    CHECK(wah_loadout_hands_ok(&lo) == 1);

    /* Терминатор: штурм-пушка (двуруч.) в основном — пистолет/кулак пусты. */
    wah_loadout_default(&lo, WAH_RANK_TERMINATOR);
    CHECK(lo.w[WAH_LSLOT_MAIN] == WAH_W_STORM_BOLTER);
    CHECK(lo.w[WAH_LSLOT_MELEE] == WAH_W_POWER_FIST);
    CHECK(wah_loadout_equip(&lo, WAH_LSLOT_MAIN, WAH_W_ASSAULT_CANNON) == 1);
    CHECK(lo.w[WAH_LSLOT_MAIN] == WAH_W_ASSAULT_CANNON);
    CHECK(lo.w[WAH_LSLOT_MELEE] == WAH_LOADOUT_NONE);
    CHECK(lo.w[WAH_LSLOT_PISTOL] == WAH_LOADOUT_NONE);
    CHECK(wah_loadout_hands_ok(&lo) == 1);
    /* Выбор одноручного кулака снимает двуручное основное. */
    CHECK(wah_loadout_equip(&lo, WAH_LSLOT_MELEE, WAH_W_POWER_FIST) == 1);
    CHECK(lo.w[WAH_LSLOT_MAIN] == WAH_LOADOUT_NONE);
    CHECK(lo.w[WAH_LSLOT_MELEE] == WAH_W_POWER_FIST);
    CHECK(wah_loadout_hands_ok(&lo) == 1);
    /* Отказ: чужой слот, чужой ранг. */
    CHECK(wah_loadout_equip(&lo, WAH_LSLOT_MAIN, WAH_W_KNIFE) == 0);
    CHECK(wah_loadout_equip(&lo, WAH_LSLOT_MAIN, WAH_W_BOLTER) == 0);

    /* Сержант: громовой молот + щит (двуруч.) освобождает основное и пистолет. */
    wah_loadout_default(&lo, WAH_RANK_SERGEANT);
    CHECK(wah_loadout_cycle(&lo, WAH_LSLOT_MELEE, 1) == 1);
    CHECK(lo.w[WAH_LSLOT_MELEE] == WAH_W_THUNDER_HAMMER);
    CHECK(lo.w[WAH_LSLOT_MAIN] == WAH_LOADOUT_NONE);
    CHECK(lo.w[WAH_LSLOT_PISTOL] == WAH_LOADOUT_NONE);
    CHECK(wah_loadout_hands_ok(&lo) == 1);
    /* Обратно одноручный меч — пулы основного/пистолета доступны, ставим. */
    CHECK(wah_loadout_equip(&lo, WAH_LSLOT_MELEE, WAH_W_POWER_SWORD) == 1);
    CHECK(wah_loadout_equip(&lo, WAH_LSLOT_MAIN, WAH_W_STORM_BOLTER) == 1);
    CHECK(wah_loadout_equip(&lo, WAH_LSLOT_PISTOL, WAH_W_PLASMA_PISTOL) == 1);
    CHECK(wah_loadout_hands_ok(&lo) == 1);

    /* Гвардия: глефа (двуруч.) — оба других слота пусты. */
    wah_loadout_default(&lo, WAH_RANK_SANGUINARY_GUARD);
    CHECK(lo.w[WAH_LSLOT_MELEE] == WAH_W_ENCARMINE_GLAIVE);
    CHECK(lo.w[WAH_LSLOT_MAIN] == WAH_LOADOUT_NONE);
    CHECK(lo.w[WAH_LSLOT_PISTOL] == WAH_LOADOUT_NONE);
    CHECK(wah_loadout_hands_ok(&lo) == 1);
    CHECK(wah_loadout_cycle(&lo, WAH_LSLOT_MAIN, 1) == 0);

    /* Дредноут: штурм-пушка + кулак, выбор запрещён. */
    wah_loadout_default(&lo, WAH_RANK_DREADNOUGHT_FURIOSO);
    CHECK(lo.w[WAH_LSLOT_MAIN] == WAH_W_ASSAULT_CANNON);
    CHECK(lo.w[WAH_LSLOT_MELEE] == WAH_W_POWER_FIST);
    CHECK(wah_loadout_hands_ok(&lo) == 1);
    CHECK(wah_loadout_equip(&lo, WAH_LSLOT_MAIN, WAH_W_HEAVY_BOLTER) == 0);
    CHECK(wah_loadout_cycle(&lo, WAH_LSLOT_MAIN, 1) == 0);

    /* Нарушение правила рук вручную: двуручное + что-то ещё. */
    wah_loadout_default(&lo, WAH_RANK_TERMINATOR);
    lo.w[WAH_LSLOT_MELEE] = WAH_W_POWER_FIST;
    lo.w[WAH_LSLOT_MAIN] = WAH_W_ASSAULT_CANNON;
    CHECK(wah_loadout_hands_ok(&lo) == 0);

    /* Пустой слот и пул рангов. */
    wah_loadout_default(&lo, WAH_RANK_DEVASTATOR);
    CHECK(lo.w[WAH_LSLOT_MAIN] == WAH_W_HEAVY_BOLTER);
    CHECK(lo.w[WAH_LSLOT_PISTOL] == WAH_LOADOUT_NONE);
    CHECK(lo.w[WAH_LSLOT_MELEE] == WAH_LOADOUT_NONE);
    CHECK(wah_loadout_cycle(&lo, WAH_LSLOT_MAIN, 1) == 1);
    CHECK(lo.w[WAH_LSLOT_MAIN] == WAH_W_FLAMER);
    CHECK(wah_loadout_cycle(&lo, WAH_LSLOT_MAIN, 1) == 1);
    CHECK(lo.w[WAH_LSLOT_MAIN] == WAH_W_MISSILE_LAUNCHER);
    CHECK(lo.w[WAH_LSLOT_PISTOL] == WAH_LOADOUT_NONE);
    CHECK(wah_loadout_cycle(&lo, WAH_LSLOT_MAIN, 1) == 1);
    CHECK(lo.w[WAH_LSLOT_MAIN] == WAH_W_HEAVY_BOLTER);
}

static void test_kits(void)
{
    wah_loadout lo;
    wah_battle b;
    wah_relic_effect re;
    const wah_loadout_kit *k;
    int r;
    int i;

    memset(&re, 0, sizeof(re));

    /* По 2 набора на ранг, у Гвардии и Дредноутов — 1. */
    for (r = 0; r < (int)WAH_RANK_COUNT; r++) {
        int expect = (r == WAH_RANK_SANGUINARY_GUARD ||
                      r == WAH_RANK_DREADNOUGHT_FURIOSO ||
                      r == WAH_RANK_DREADNOUGHT_LIB)
                         ? 1
                         : 2;
        CHECK(wah_loadout_kit_count(r) == expect);
        CHECK(wah_loadout_kit_at(r, -1) == NULL);
        CHECK(wah_loadout_kit_at(r, expect) == NULL);
        for (i = 0; i < expect; i++) {
            k = wah_loadout_kit_at(r, i);
            CHECK(k != NULL);
            CHECK((k->w[0] >= 0 || k->w[1] >= 0));
            wah_loadout_default(&lo, r);
            CHECK(wah_loadout_kit_apply(&lo, i) == 1);
            CHECK(lo.kit == (int8_t)i);
            /* Набор каждого ранга — из пулов этого ранга, руки не нарушены. */
            {
                int j;
                for (j = 0; j < WAH_LOADOUT_KIT_WEAPONS; j++) {
                    int wid = (int)k->w[j];
                    if (wid >= 0) {
                        CHECK(wah_loadout_available(r, wid) == 1);
                    }
                }
            }
            CHECK(wah_loadout_hands_ok(&lo) == 1);
        }
        CHECK(wah_loadout_kit_apply(&lo, expect) == 0);
    }

    /* Таблица наборов ТЗ §T-0085b (все ранги). */
    /* Скаут: дробовик+нож / болт-пистолет+нож. */
    k = wah_loadout_kit_at(WAH_RANK_SCOUT, 0);
    CHECK(k != NULL && k->w[0] == WAH_W_SHOTGUN && k->w[1] == WAH_W_KNIFE);
    k = wah_loadout_kit_at(WAH_RANK_SCOUT, 1);
    CHECK(k != NULL && k->w[0] == WAH_W_BOLT_PISTOL && k->w[1] == WAH_W_KNIFE);
    /* Тактик: болтер+цепной меч / штурмболтер+цепной меч. */
    k = wah_loadout_kit_at(WAH_RANK_TACTICAL, 0);
    CHECK(k != NULL && k->w[0] == WAH_W_BOLTER && k->w[1] == WAH_W_CHAINSWORD);
    k = wah_loadout_kit_at(WAH_RANK_TACTICAL, 1);
    CHECK(k != NULL && k->w[0] == WAH_W_STORM_BOLTER &&
          k->w[1] == WAH_W_CHAINSWORD);
    /* Опустошитель: тяж. болтер / огнемёт (один ствол). */
    k = wah_loadout_kit_at(WAH_RANK_DEVASTATOR, 0);
    CHECK(k != NULL && k->w[0] == WAH_W_HEAVY_BOLTER && k->w[1] == WAH_LOADOUT_NONE);
    k = wah_loadout_kit_at(WAH_RANK_DEVASTATOR, 1);
    CHECK(k != NULL && k->w[0] == WAH_W_FLAMER && k->w[1] == WAH_LOADOUT_NONE);
    /* Штурмовик: болт-пистолет+цепной меч / плазмо-пистолет+силовой меч. */
    k = wah_loadout_kit_at(WAH_RANK_STORMTROOPER, 0);
    CHECK(k != NULL && k->w[0] == WAH_W_BOLT_PISTOL &&
          k->w[1] == WAH_W_CHAINSWORD);
    k = wah_loadout_kit_at(WAH_RANK_STORMTROOPER, 1);
    CHECK(k != NULL && k->w[0] == WAH_W_PLASMA_PISTOL &&
          k->w[1] == WAH_W_POWER_SWORD);
    /* Сержант: штурмболтер+силовой меч / гром. молот+щит (двуруч.). */
    k = wah_loadout_kit_at(WAH_RANK_SERGEANT, 0);
    CHECK(k != NULL && k->w[0] == WAH_W_STORM_BOLTER &&
          k->w[1] == WAH_W_POWER_SWORD);
    k = wah_loadout_kit_at(WAH_RANK_SERGEANT, 1);
    CHECK(k != NULL && k->w[0] == WAH_W_THUNDER_HAMMER &&
          k->w[1] == WAH_LOADOUT_NONE);
    /* Терминатор: штурмболтер+силовой кулак / штурм-пушка (двуруч.). */
    k = wah_loadout_kit_at(WAH_RANK_TERMINATOR, 0);
    CHECK(k != NULL && k->w[0] == WAH_W_STORM_BOLTER &&
          k->w[1] == WAH_W_POWER_FIST);
    k = wah_loadout_kit_at(WAH_RANK_TERMINATOR, 1);
    CHECK(k != NULL && k->w[0] == WAH_W_ASSAULT_CANNON &&
          k->w[1] == WAH_LOADOUT_NONE);
    /* Гвардия: глефа Энкармин (один набор). */
    k = wah_loadout_kit_at(WAH_RANK_SANGUINARY_GUARD, 0);
    CHECK(k != NULL && k->w[0] == WAH_W_ENCARMINE_GLAIVE &&
          k->w[1] == WAH_LOADOUT_NONE);
    /* Рота Смерти: болтер+цепной меч / штурмболтер+силовой меч. */
    k = wah_loadout_kit_at(WAH_RANK_DEATH_COMPANY, 0);
    CHECK(k != NULL && k->w[0] == WAH_W_BOLTER && k->w[1] == WAH_W_CHAINSWORD);
    k = wah_loadout_kit_at(WAH_RANK_DEATH_COMPANY, 1);
    CHECK(k != NULL && k->w[0] == WAH_W_STORM_BOLTER &&
          k->w[1] == WAH_W_POWER_SWORD);
    /* Дредноут: штурм-пушка + кулак (фикс, один набор). */
    k = wah_loadout_kit_at(WAH_RANK_DREADNOUGHT_FURIOSO, 0);
    CHECK(k != NULL && k->w[0] == WAH_W_ASSAULT_CANNON &&
          k->w[1] == WAH_W_POWER_FIST);
    k = wah_loadout_kit_at(WAH_RANK_DREADNOUGHT_LIB, 0);
    CHECK(k != NULL && k->w[0] == WAH_W_ASSAULT_CANNON &&
          k->w[1] == WAH_W_POWER_FIST);

    /* Раскладка по слотам: пистолет+меч — во второй и третий слот. */
    wah_loadout_default(&lo, WAH_RANK_SCOUT);
    CHECK(wah_loadout_kit_apply(&lo, 1) == 1);
    CHECK(lo.w[WAH_LSLOT_MAIN] == WAH_LOADOUT_NONE);
    CHECK(lo.w[WAH_LSLOT_PISTOL] == WAH_W_BOLT_PISTOL);
    CHECK(lo.w[WAH_LSLOT_MELEE] == WAH_W_KNIFE);

    /* Терминатор, штурм-пушка: один ствол, оба слота пусты, руки ок. */
    wah_loadout_default(&lo, WAH_RANK_TERMINATOR);
    CHECK(wah_loadout_kit_apply(&lo, 1) == 1);
    CHECK(lo.w[WAH_LSLOT_MAIN] == WAH_W_ASSAULT_CANNON);
    CHECK(lo.w[WAH_LSLOT_PISTOL] == WAH_LOADOUT_NONE);
    CHECK(lo.w[WAH_LSLOT_MELEE] == WAH_LOADOUT_NONE);
    CHECK(wah_loadout_hands_ok(&lo) == 1);

    /* Сержант, молот+щит: двуручное занимает обе руки. */
    wah_loadout_default(&lo, WAH_RANK_SERGEANT);
    CHECK(wah_loadout_kit_apply(&lo, 1) == 1);
    CHECK(lo.w[WAH_LSLOT_MELEE] == WAH_W_THUNDER_HAMMER);
    CHECK(lo.w[WAH_LSLOT_MAIN] == WAH_LOADOUT_NONE);
    CHECK(lo.w[WAH_LSLOT_PISTOL] == WAH_LOADOUT_NONE);

    /* Выбор набора меняет бой через существующий loadout. */
    wah_loadout_default(&lo, WAH_RANK_TACTICAL);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(b.w_damage == 22 && b.w_burst == 1 && b.w_range == WAH_BATTLE_RANGE_TILES && b.w_heat == 9);
    CHECK(b.w_melee_damage == 24 && b.w_melee_delay_ms == 350.0);
    CHECK(wah_loadout_kit_apply(&lo, 1) == 1);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(b.w_damage == 18 && b.w_burst == 2 && b.w_range == WAH_BATTLE_RANGE_TILES && b.w_heat == 5);
    CHECK(b.w_melee_damage == 24 && b.w_melee_delay_ms == 350.0);

    /* Скаут, набор 2: болт-пистолет 20/1/6/8 + нож 18/300 мс. */
    wah_loadout_default(&lo, WAH_RANK_SCOUT);
    CHECK(wah_loadout_kit_apply(&lo, 1) == 1);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(b.w_damage == 20 && b.w_burst == 1 && b.w_range == WAH_BATTLE_RANGE_TILES && b.w_heat == 8);
    CHECK(b.w_melee_damage == 18 && b.w_melee_delay_ms == 300.0);

    /* Опустошитель, набор 2: огнемёт 14/1/4/7. */
    wah_loadout_default(&lo, WAH_RANK_DEVASTATOR);
    CHECK(wah_loadout_kit_apply(&lo, 1) == 1);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(b.w_damage == 14 && b.w_range == WAH_BATTLE_RANGE_TILES && b.w_heat == 7);

    /* Терминатор, штурм-пушка: 20×3/9/8. */
    wah_loadout_default(&lo, WAH_RANK_TERMINATOR);
    CHECK(wah_loadout_kit_apply(&lo, 1) == 1);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(b.w_damage == 20 && b.w_burst == 3 && b.w_range == WAH_BATTLE_RANGE_TILES && b.w_heat == 8);

    /* Рота Смерти, набор 2: штурмболтер + силовой меч, урон x1.5. */
    wah_loadout_default(&lo, WAH_RANK_DEATH_COMPANY);
    CHECK(wah_loadout_kit_apply(&lo, 1) == 1);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(b.dc_dmg_x15 == 1u && b.w_burst == 2 && b.w_damage == 18);
    CHECK(b.w_melee_damage == 30 && b.w_melee_delay_ms == 400.0);
}

static void test_relics(void)
{
    wah_progress p;
    wah_relic_effect re;
    char txt[160];
    int i;

    wah_progress_init(&p);
    CHECK(wah_loadout_default_relic(&p) == -1);
    wah_loadout_relic_effect(&p, 31, &re);
    CHECK(re.damage_pct == 0 && re.hp_pct == 0 && re.ar_pct == 0);

    CHECK(wah_relic_unlock(&p, 0) == 1);  /* тир 1 */
    CHECK(wah_relic_unlock(&p, 39) == 1); /* тир 4 */
    CHECK(wah_relic_unlock(&p, 11) == 1); /* Охладитель плазмы +8% */
    CHECK(wah_relic_unlock(&p, 34) == 1); /* Маска Героя: DIM_NO_MISS (T-0122) */
    CHECK(wah_relic_unlock(&p, 31) == 1); /* Данте: +20% XP/HP/AR (T-0121) */
    CHECK(wah_relic_unlock(&p, 24) == 1); /* Катафракт: -10% урон по броне */
    CHECK(wah_relic_unlock(&p, 20) == 1); /* Клинок Чемпиона: окно парирования */
    CHECK(wah_relic_unlock(&p, 26) == 1); /* Грозовой коготь: крит +12% (T-0127) */

    CHECK(wah_loadout_default_relic(&p) == 39);

    wah_loadout_relic_effect(&p, 31, &re);
    CHECK(re.damage_pct == 0 && re.hp_pct == 20 && re.ar_pct == 20);
    CHECK(re.hp_bonus == 0 && re.ar_bonus == 0);

    wah_loadout_relic_effect(&p, 39, &re);
    CHECK(re.heat_pct == -50 && re.damage_pct == 0);

    wah_loadout_relic_effect(&p, 11, &re);
    CHECK(re.cooling_pct == 20); /* T-0127: было +8% */

    wah_loadout_relic_effect(&p, 26, &re);
    CHECK(re.crit_pct == 12); /* T-0127: было +10% */

    wah_loadout_relic_effect(&p, 24, &re);
    CHECK(re.armor_taken_pct == -15); /* T-0127: было −10% */

    /* T-0121: у Клинка Чемпиона и Маски в миссии эффектов нет (окно
     * парирования — только на радаре, идеальный прицел — только радар). */
    wah_loadout_relic_effect(&p, 20, &re);
    CHECK(re.damage_pct == 0 && re.armor_taken_pct == 0);
    wah_loadout_relic_effect(&p, 34, &re);
    CHECK(re.crit_pct == 0);

    /* Неподнятая реликвия — нули. */
    wah_loadout_relic_effect(&p, 4, &re);
    CHECK(re.damage_pct == 0 && re.cooling_pct == 0);

    wah_loadout_effect_text(&re, txt, sizeof(txt));
    CHECK(strcmp(txt, "ВНЕ МИССИЙ") == 0);
    wah_loadout_relic_effect(&p, 31, &re);
    wah_loadout_effect_text(&re, txt, sizeof(txt));
    CHECK(strstr(txt, "HP") != NULL && strstr(txt, "20%") != NULL);

    /* Число миссионных параметров. */
    CHECK(wah_loadout_relic_mission_params(31) == 2); /* hp_pct + ar_pct */
    CHECK(wah_loadout_relic_mission_params(39) == 1);
    CHECK(wah_loadout_relic_mission_params(20) == 0);
    CHECK(wah_loadout_relic_mission_params(0) == 0);
    CHECK(wah_loadout_relic_mission_params(-1) == 0);

    /* Хотя бы одна из 40 реликвий даёт миссионный эффект. */
    {
        int n = 0;
        for (i = 0; i < (int)WCH_RELICS_COUNT; i++) {
            if (wah_loadout_relic_mission_params(i) > 0) {
                n++;
            }
        }
        CHECK(n >= 10);
    }
}

static void test_battle_scout(void)
{
    wah_loadout lo;
    wah_relic_effect re;
    wah_battle b;
    wah_mission m;
    wah_walk w;
    wah_game g;
    int i;

    memset(&re, 0, sizeof(re));
    CHECK(wah_walk_init(&w, &MAP) == 1);
    game_init(&g, 42u, 0u);

    /* Скаут по умолчанию: дробовик 16/4/6, нож 18/300 мс. */
    wah_loadout_default(&lo, WAH_RANK_SCOUT);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(b.use_loadout == 1u);
    CHECK(b.w_damage == 16 && b.w_burst == 1 && b.w_range == WAH_BATTLE_RANGE_TILES && b.w_heat == 6);
    CHECK(b.w_melee_damage == 18 && b.w_melee_delay_ms == 300.0);
    CHECK(b.crit_ms == 300.0 && b.beam_period_ms == WAH_BATTLE_BEAM_PERIOD_MS);

    /* T-0115: радиус 3 — цель на дистанции 4+ не обстреливается. */
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 6, 1, 30);
    fix_mob(&b, &m, 0, 100);
    for (i = 0; i < 12; i++) {
        wah_battle_update(&b, &m, &w, &g, 100.0, 1, 1);
        m.mobs[0].x = 6u;
        m.mobs[0].y = 1u;
    }
    CHECK(b.shots == 0);
    /* T-0144: автобоя нет; вне радиуса цели нет — ползунка нет, [B] молчит. */
    CHECK(wah_battle_aim_active(&b) == 0);
    CHECK(wah_battle_try_fire(&b, &m, &g, WAH_AIM_IDEAL) == 0);

    /* Цель на дистанции 3 (4,1): ИДЕАЛ — 16×1.5 = 24. */
    m.mobs[0].x = 4u;
    m.mobs[0].y = 1u;
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    CHECK(wah_battle_aim_active(&b) == 1);
    CHECK(wah_battle_try_fire(&b, &m, &g, WAH_AIM_IDEAL) == 1);
    CHECK(b.shots == 1);
    CHECK(b.crits == 1u);
    CHECK(b.hp[0] == 76u); /* 100 − 24 */
    CHECK(b.heat == 6.0);

    /* Обычное попадание: урон 16. */
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 4, 1, 30);
    fix_mob(&b, &m, 0, 100);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    CHECK(wah_battle_try_fire(&b, &m, &g, WAH_AIM_HIT) == 1);
    CHECK(b.shots == 1 && b.crits == 0u);
    CHECK(b.hp[0] == 84u);
}

static void test_battle_bolter_burst(void)
{
    wah_loadout lo;
    wah_relic_effect re;
    wah_battle b;
    wah_mission m;
    wah_walk w;
    wah_game g;

    memset(&re, 0, sizeof(re));
    CHECK(wah_walk_init(&w, &MAP) == 1);
    game_init(&g, 42u, 0u);

    /* Тактик (T-0089, набор 1): болтер + цепной меч. */
    wah_loadout_default(&lo, WAH_RANK_TACTICAL);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(b.w_damage == 22 && b.w_burst == 1 && b.w_range == WAH_BATTLE_RANGE_TILES && b.w_heat == 9);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 4, 1, 30); /* T-0115: дистанция 3 — предел радиуса */
    fix_mob(&b, &m, 0, 100);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    CHECK(wah_battle_try_fire(&b, &m, &g, WAH_AIM_HIT) == 1);
    CHECK(b.shots == 1 && b.hp[0] == 78u && b.heat == 9.0);

    /* Штурмболтер: очередь 2 (18 урона ×2, нагрев 5 ×2); точность очереди
     * заморожена на [B] — оба выстрела попаданием. */
    CHECK(wah_loadout_equip(&lo, WAH_LSLOT_MAIN, WAH_W_STORM_BOLTER) == 1);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(b.w_burst == 2 && b.w_damage == 18 && b.w_heat == 5);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 4, 1, 30); /* T-0115: радиус 3 */
    fix_mob(&b, &m, 0, 100);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    CHECK(wah_battle_try_fire(&b, &m, &g, WAH_AIM_HIT) == 1);
    CHECK(b.shots == 1 && b.burst_left == 1);
    CHECK(b.burst_acc == (uint8_t)WAH_AIM_HIT);
    CHECK(b.hp[0] == 82u); /* 100 − 18 */
    /* storm bolter — залп: w_burst_ms 0, второй выстрел в том же тике. */
    CHECK(b.w_burst_ms == 0);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    m.mobs[0].x = 4u;
    m.mobs[0].y = 1u;
    CHECK(b.shots == 2);
    CHECK(b.burst_left == 0);
    CHECK(b.hp[0] == 64u);
    CHECK(b.heat > 8.0 && b.heat <= 10.0);
}

static void test_battle_relics(void)
{
    wah_progress p;
    wah_loadout lo;
    wah_relic_effect re;
    wah_battle b;
    wah_battle b2;
    wah_mission m;
    wah_walk w;
    wah_game g;
    int i;

    CHECK(wah_walk_init(&w, &MAP) == 1);
    game_init(&g, 42u, 0u);
    wah_progress_init(&p);
    CHECK(wah_relic_unlock(&p, 31) == 1); /* Данте: +20% XP/HP/AR (T-0121) */
    CHECK(wah_relic_unlock(&p, 39) == 1); /* Первый Капитан: -50% нагрев */
    CHECK(wah_relic_unlock(&p, 11) == 1); /* Охладитель плазмы: +8% остывание */
    CHECK(wah_relic_unlock(&p, 26) == 1); /* Грозовой коготь: крит +10% (T-0122) */
    CHECK(wah_relic_unlock(&p, 24) == 1); /* Катафракт: -10% урон по броне */
    CHECK(wah_relic_unlock(&p, 20) == 1); /* Клинок Чемпиона: парир. окно */
    wah_loadout_default(&lo, WAH_RANK_SCOUT);

    /* T-0121: баффов урона у реликвий нет — Данте (+20% XP/HP/AR) урон не
     * меняет: 16 урона, как без реликвии. */
    wah_loadout_relic_effect(&p, 31, &re);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(b.relic_damage_pct == 0);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 4, 1, 30);
    fix_mob(&b, &m, 0, 100);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    CHECK(wah_battle_try_fire(&b, &m, &g, WAH_AIM_HIT) == 1);
    CHECK(b.hp[0] == 84u); /* 100 − 16 */

    /* Нагрев -50%: 6 -> 3. */
    wah_loadout_relic_effect(&p, 39, &re);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(b.relic_heat_pct == -50);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 4, 1, 30);
    fix_mob(&b, &m, 0, 100);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    CHECK(wah_battle_try_fire(&b, &m, &g, WAH_AIM_HIT) == 1);
    CHECK(b.shots == 1 && b.heat == 3.0);

    /* T-0127: охлаждение +20% (8 -> 9.6/с) и нагрев −15%; 50 − 9.6 = 40.4 */
    wah_loadout_relic_effect(&p, 11, &re);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    b.heat = 50.0;
    for (i = 0; i < 10; i++) {
        (void)wah_battle_update(&b, &m, &w, NULL, 100.0, 1, 1);
    }
    CHECK(b.heat > 38.0 && b.heat < 41.0);
    /* без реликвии — 42.0 */
    memset(&re, 0, sizeof(re));
    wah_battle_init(&b2, &MAP, 1u);
    wah_battle_apply_loadout(&b2, &lo, &re);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    b2.heat = 50.0;
    for (i = 0; i < 10; i++) {
        (void)wah_battle_update(&b2, &m, &w, NULL, 100.0, 1, 1);
    }
    CHECK(b2.heat > 41.5 && b2.heat < 42.5);

    /* T-0127/T-0144/T-0148 + T-0145 (Скаут: окно ИДЕАЛА +25%):
     * Грозовой коготь +12% окна крита: crit_ms 300 → 336, окно ИДЕАЛА
     * 7 % × 1.25 = 8.75 %; с реликвией 8.75 × 1.12 = 9.8 %. При позиции
     * ползунка 59 % (|pos−50| = 9) с реликвией ИДЕАЛ, без — попадание. */
    wah_loadout_relic_effect(&p, 26, &re);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(b.crit_ms > 335.0 && b.crit_ms < 337.0);
    CHECK(wah_battle_aim_ideal_pct(&b) > 9.5 && wah_battle_aim_ideal_pct(&b) < 10.0);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 4, 1, 30);
    fix_mob(&b, &m, 0, 100);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    b.aim_ms = 885.0; /* позиция 59 % */
    CHECK(wah_battle_aim_acc(&b) == WAH_AIM_IDEAL);
    CHECK(wah_battle_try_fire(&b, &m, &g, wah_battle_aim_acc(&b)) == 1);
    CHECK(b.shots == 1 && b.crits == 1u && b.hp[0] == 76u); /* 100 − 24 */
    /* без реликвии при той же позиции — попадание */
    memset(&re, 0, sizeof(re));
    wah_battle_init(&b2, &MAP, 1u);
    wah_battle_apply_loadout(&b2, &lo, &re);
    CHECK(wah_battle_aim_ideal_pct(&b2) == WAH_BATTLE_AIM_IDEAL_PCT * 1.25);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 4, 1, 30);
    fix_mob(&b2, &m, 0, 100);
    (void)wah_battle_update(&b2, &m, &w, &g, 10.0, 1, 1);
    b2.aim_ms = 885.0;
    CHECK(wah_battle_aim_acc(&b2) == WAH_AIM_HIT);
    CHECK(wah_battle_try_fire(&b2, &m, &g, wah_battle_aim_acc(&b2)) == 1);
    CHECK(b2.shots == 1 && b2.crits == 0u && b2.hp[0] == 84u);

    /* Броня -10%: урон генокрада (8..12) меньше, тот же seed. */
    wah_loadout_relic_effect(&p, 24, &re);
    game_init(&g, 42u, 0u);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(wah_mission_init(&m, &MAP, 1, 3u) == 1);
    put_mob(&m, 0, 2, 4, 30);
    fix_mob(&b, &m, 0, 5000);
    b2 = b;
    for (i = 0; i < 10; i++) {
        b.parry_active = 1u;
        b.parry_target = 0;
        b.parry_ms = 100.0;
        (void)wah_battle_update(&b, &m, &w, &g, 100.0, 1, 4);
    }
    game_init(&g, 42u, 0u);
    wah_battle_init(&b2, &MAP, 1u);
    memset(&re, 0, sizeof(re));
    wah_battle_apply_loadout(&b2, &lo, &re);
    CHECK(wah_mission_init(&m, &MAP, 1, 3u) == 1);
    put_mob(&m, 0, 2, 4, 30);
    fix_mob(&b2, &m, 0, 5000);
    for (i = 0; i < 10; i++) {
        b2.parry_active = 1u;
        b2.parry_target = 0;
        b2.parry_ms = 100.0;
        (void)wah_battle_update(&b2, &m, &w, &g, 100.0, 1, 4);
    }
    CHECK(b.dmg_taken > 0u && b2.dmg_taken > 0u);
    CHECK(b.dmg_taken < b2.dmg_taken);

    /* T-0121: парирование больше не восстанавливает AR (реликвия 20 — окно
     * парирования на радаре, в миссии пусто): броня после парирования та же. */
    wah_loadout_relic_effect(&p, 20, &re);
    game_init(&g, 42u, 0u);
    {
        uint16_t mar = wah_max_armor(&g.progress, &g.marine);
        g.marine.armor = (uint16_t)(mar > 20u ? (mar - 20u) : 0u);
    }
    {
        uint16_t before = g.marine.armor;
        wah_battle_init(&b, &MAP, 1u);
        wah_battle_apply_loadout(&b, &lo, &re);
        CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
        put_mob(&m, 0, 2, 4, 30);
        fix_mob(&b, &m, 0, 200);
        b.parry_active = 1u;
        b.parry_target = 0;
        b.parry_ms = 400.0;
        CHECK(wah_battle_press_b(&b, &m, &g) == 1);
        CHECK(g.marine.armor == before);
    }
}

static void test_battle_melee(void)
{
    wah_loadout lo;
    wah_relic_effect re;
    wah_battle b;
    wah_mission m;
    wah_walk w;
    wah_game g;
    int i;

    memset(&re, 0, sizeof(re));
    CHECK(wah_walk_init(&w, &MAP) == 1);
    game_init(&g, 42u, 0u);
    wah_loadout_default(&lo, WAH_RANK_SCOUT);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 2, 4, 30);

    /* Удар ножом 18, задержка 300 мс: второй удар в окне не проходит. */
    fix_mob(&b, &m, 0, 100);
    b.parry_active = 1u;
    b.parry_target = 0;
    b.parry_ms = 400.0;
    CHECK(wah_battle_press_b(&b, &m, &g) == 1);
    CHECK(b.hp[0] == 82u && b.melee_hits == 1u);
    CHECK(b.melee_cd_ms == 300.0);
    b.parry_active = 1u;
    b.parry_target = 0;
    b.parry_ms = 400.0;
    CHECK(wah_battle_press_b(&b, &m, &g) == 0);
    CHECK(b.hp[0] == 82u && b.melee_hits == 1u);
    CHECK(b.parries == 2u && b.parry_active == 0u);
    /* 300 мс прошло — удар снова проходит. */
    for (i = 0; i < 3; i++) {
        (void)wah_battle_update(&b, &m, &w, &g, 100.0, 1, 4);
    }
    CHECK(b.melee_cd_ms == 0.0);
    b.parry_active = 1u;
    b.parry_target = 0;
    b.parry_ms = 400.0;
    CHECK(wah_battle_press_b(&b, &m, &g) == 1);
    CHECK(b.hp[0] == 64u && b.melee_hits == 2u);

    /* Гвардия: только глефа (двуруч.), автоогня нет, удар 38 / 420 мс. */
    wah_loadout_default(&lo, WAH_RANK_SANGUINARY_GUARD);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(b.w_range == 0 && b.w_damage == 0);
    CHECK(b.w_melee_damage == 38 && b.w_melee_delay_ms == 420.0);
    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 6, 1, 30);
    fix_mob(&b, &m, 0, 100);
    for (i = 0; i < 10; i++) {
        (void)wah_battle_update(&b, &m, &w, &g, 100.0, 1, 1);
    }
    CHECK(b.shots == 0 && b.kills == 0u);
    put_mob(&m, 0, 2, 4, 30);
    fix_mob(&b, &m, 0, 100);
    b.parry_active = 1u;
    b.parry_target = 0;
    b.parry_ms = 400.0;
    CHECK(wah_battle_press_b(&b, &m, &g) == 1);
    CHECK(b.hp[0] == 62u);

    /* Дредноут: фикс — штурм-пушка (очередь 3) + кулак. */
    wah_loadout_default(&lo, WAH_RANK_DREADNOUGHT_FURIOSO);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(b.w_damage == 20 && b.w_burst == 3 && b.w_range == WAH_BATTLE_RANGE_TILES && b.w_heat == 8);
    CHECK(b.w_melee_damage == 32 && b.w_melee_delay_ms == 450.0);
}


/* T-0115: тяжёлый болтер — heat 20 за выстрел, очередь 2 выстрела через 600 мс. */
static void test_battle_heavy_t0115(void)
{
    wah_loadout lo;
    wah_relic_effect re;
    wah_battle b;
    wah_mission m;
    wah_walk w;
    wah_game g;

    memset(&re, 0, sizeof(re));
    CHECK(wah_walk_init(&w, &MAP) == 1);
    game_init(&g, 42u, 0u);
    wah_loadout_default(&lo, WAH_RANK_DEVASTATOR);
    CHECK(wah_loadout_kit_apply(&lo, 0) == 1);
    wah_battle_init(&b, &MAP, 1u);
    wah_battle_apply_loadout(&b, &lo, &re);
    CHECK(b.w_damage == 26 && b.w_burst == 2 &&
          b.w_range == WAH_BATTLE_RANGE_TILES && b.w_heat == 20);
    CHECK(b.w_burst_ms == (int)WAH_BATTLE_HEAVY_BURST_MS);

    CHECK(wah_mission_init(&m, &MAP, 1, 1u) == 1);
    put_mob(&m, 0, 4, 1, 30); /* dx=3 — в радиусе 3, спереди (facing E) */
    fix_mob(&b, &m, 0, 500);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    b.hp[0] = 500u;
    /* T-0144: ручной выстрел ИДЕАЛОМ — 26×1.5 = 39; точность уходит в очередь. */
    CHECK(wah_battle_try_fire(&b, &m, &g, WAH_AIM_IDEAL) == 1);
    CHECK(b.shots == 1);
    CHECK(b.heat == 20.0);
    CHECK(b.burst_left == 1);
    CHECK(b.burst_acc == (uint8_t)WAH_AIM_IDEAL);
    CHECK(b.hp[0] == (uint16_t)(500u - 39u));

    /* Второй выстрел очереди — через 600 мс, не раньше. */
    for (int i = 0; i < 59; i++) {
        (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
        m.mobs[0].x = 4u;
        m.mobs[0].y = 1u;
    }
    CHECK(b.shots == 1);
    (void)wah_battle_update(&b, &m, &w, &g, 10.0, 1, 1);
    m.mobs[0].x = 4u;
    m.mobs[0].y = 1u;
    CHECK(b.shots == 2);
    CHECK(b.burst_left == 0);
    CHECK(b.hp[0] == (uint16_t)(500u - 78u)); /* 39 (ИДЕАЛ) + 39 (очередь, та же точность) */
    CHECK(b.heat > 30.0 && b.heat <= 40.0);
}

int main(void)
{
    test_catalog();
    test_pools();
    test_defaults_and_hands();
    test_kits();
    test_relics();
    test_battle_scout();
    test_battle_bolter_burst();
    test_battle_relics();
    test_battle_melee();
    test_battle_heavy_t0115();
    printf("%s: checks=%d fails=%d\n", fails == 0 ? "PASS" : "FAIL", checks, fails);
    return fails == 0 ? 0 : 1;
}
