/* T-0150: бонусы реликвий +8/+15 и «вес тира III» (Кровь +15) в радаре/патруле.
 * Проверяем: 1) params в контенте через ядро (сумма шансов), 2) тир III в радаре
 * и патруле 3 ч весит больше, когда Кровь (idx 29) есть, 3) тир IV не падает. */
#include <stdio.h>
#include <string.h>
#include "game.h"
#include "model.h"
#include "content.h"
#include "radar.h"
#include "patrol.h"
#include "progression.h"

static int fails = 0;
static int checks = 0;

static void ck(int cond, const char *what)
{
    checks++;
    if (!cond) {
        fails++;
        printf("FAIL %s\n", what);
    }
}

/* Сброс всех реликвий, кроме idx 29 (Кровь) — чтобы пул не выедался:
 * счётчик считает сами выпадения, а не уникальные слоты. */
static void clear_relics(wah_progress *p, int keep_blood)
{
    memset(p->relicsUnlocked, 0, sizeof(p->relicsUnlocked));
    if (keep_blood) {
        (void)wah_relic_unlock(p, 29u);
    }
}

static int relic_has_param(const wah_content_relic *r, uint8_t key, int val)
{
    uint8_t i;
    for (i = 0u; i < r->param_count; i++) {
        if (r->params[i].key == key) {
            return r->params[i].value == val;
        }
    }
    return 0;
}

/* 6000 вылазок на 31 уровне; возвращает число реликвий III тира. */
static int radar_runs(int with_blood, uint32_t seed)
{
    wah_game g;
    int k;
    int t3;
    game_init(&g, seed, 0u);
    g.marine.level = 31u;
    wah_marine_clamp(&g.marine, &g.progress);
    if (with_blood) {
        (void)wah_relic_unlock(&g.progress, 29u);
    }
    t3 = 0;
    for (k = 0; k < 6000; k++) {
        uint8_t before = wah_relic_count_tier(&g.progress, 3u);
        wah_radar_start(&g, 5u, 1000u + (uint32_t)k * 10000u);
        wah_radar_finish(&g, 0u, 0u);
        if (wah_relic_count_tier(&g.progress, 3u) > before) {
            t3++;
        }
        ck(wah_relic_count_tier(&g.progress, 4u) == 0u, "радар: тира IV нет");
        clear_relics(&g.progress, with_blood);
        g.progress.missionRelicTries[0] = 0u;
        g.marine.activeActionType = WAH_ACTION_NONE;
        g.marine.hp = wah_max_hp(&g.progress, &g.marine);
        g.marine.rage = 0u;
        g.marine.thirst = 0u;
    }
    return t3;
}

/* Патрули 3 ч; возвращает число реликвий III тира. */
static int patrol_runs(int with_blood, uint32_t seed)
{
    wah_game g;
    int k;
    int t3;
    game_init(&g, seed, 0u);
    g.marine.level = 31u;
    wah_marine_clamp(&g.marine, &g.progress);
    if (with_blood) {
        (void)wah_relic_unlock(&g.progress, 29u);
    }
    t3 = 0;
    for (k = 0; k < 4000; k++) {
        uint8_t before = wah_relic_count_tier(&g.progress, 3u);
        g.marine.actionParam = 3u;
        g.marine.armor = wah_max_armor(&g.progress, &g.marine);
        g.marine.hp = wah_max_hp(&g.progress, &g.marine);
        g.marine.rage = 0u;
        g.marine.thirst = 0u;
        if (g.marine.hp < 20u) {
            break;
        }
        wah_patrol_complete_ex(&g, 0u);
        if (wah_relic_count_tier(&g.progress, 3u) > before) {
            t3++;
        }
        ck(wah_relic_count_tier(&g.progress, 4u) == 0u, "патруль: тира IV нет");
        clear_relics(&g.progress, with_blood);
        if (g.marine.rank == WAH_RANK_DEATH_COMPANY) {
            break;
        }
    }
    return t3;
}

int main(void)
{
    wah_progress p;
    int base, with, i;
    int base_p, with_p;

    /* 1. Контент: Когитатор (22) +8 в миссиях / +3 в патруле,
     *    Кровь (29) +15 в миссиях / +5 в патруле и +15 веса тира III. */
    ck(relic_has_param(&wch_relics[22], WCH_RP_RELIC_FIND_MISSION_PCT, 8), "когитатор: миссии +8");
    ck(relic_has_param(&wch_relics[22], WCH_RP_PATROL_LOOT_BONUS_PCT, 3), "когитатор: патруль +3");
    ck(relic_has_param(&wch_relics[29], WCH_RP_RELIC_FIND_MISSION_PCT, 15), "кровь: миссии +15");
    ck(relic_has_param(&wch_relics[29], WCH_RP_PATROL_LOOT_BONUS_PCT, 5), "кровь: патруль +5");
    ck(relic_has_param(&wch_relics[29], WCH_RP_TIER3_LOOT_BONUS_PCT, 15), "кровь: вес тира III +15");

    /* 2. Сумма в ядре: 8 + 15 = 23 п.п. к шансу в миссиях. */
    memset(&p, 0, sizeof(p));
    (void)wah_relic_unlock(&p, 22u);
    ck(wah_relic_chance_sum(&p, WCH_RP_RELIC_FIND_MISSION_PCT) == 8, "ядро: +8");
    (void)wah_relic_unlock(&p, 29u);
    ck(wah_relic_chance_sum(&p, WCH_RP_RELIC_FIND_MISSION_PCT) == 23, "ядро: 8+15");
    ck(wah_relic_param_sum(&p, WCH_RP_TIER3_LOOT_BONUS_PCT) == 15, "ядро: вес тира III 15");

    /* 3. Радар и патруль: с Кровью III тира падает заметно больше. */
    base = radar_runs(0, 15001u);
    with = radar_runs(1, 15001u);
    printf("радар: III тир без крови %d, с кровью %d\n", base, with);
    ck(base > 0 && with > base, "радар: вес тира III вырос");
    ck(with * 100 >= base * 120, "радар: рост >= 20% (34/100 → 49/115)");

    base_p = patrol_runs(0, 15002u);
    with_p = patrol_runs(1, 15002u);
    printf("патруль: III тир без крови %d, с кровью %d\n", base_p, with_p);
    ck(base_p > 0 && with_p > base_p, "патруль: вес тира III вырос");
    ck(with_p * 100 >= base_p * 130, "патруль: рост >= 30% (20/100 → 35/115)");

    /* 4. Без Крови поведение не изменилось: те же числа, что до T-0150. */
    for (i = 0; i < 2; i++) {
        ck(base == radar_runs(0, 15001u), "радар: детерминизм сида");
    }

    printf("test_t0150: %s (checks=%d fails=%d)\n", fails == 0 ? "PASS" : "FAIL", checks, fails);
    return fails == 0 ? 0 : 1;
}
