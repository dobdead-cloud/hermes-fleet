#include <stdio.h>
#include <string.h>

#include "content.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                        \
        }                                                                    \
    } while (0)

static int find_relic(const char *id)
{
    size_t i;
    for (i = 0; i < WCH_RELICS_COUNT; i++) {
        if (strcmp(wch_relics[i].id, id) == 0) return (int)i;
    }
    return -1;
}

static int relic_has_param(const wah_content_relic *r, uint8_t key, int16_t value)
{
    size_t i;
    for (i = 0; i < r->param_count; i++) {
        if (r->params[i].key == key && r->params[i].value == value) return 1;
    }
    return 0;
}

static int place_exists(const char *id)
{
    size_t i;
    for (i = 0; i < WCH_PLACES_COUNT; i++) {
        if (strcmp(wch_places[i].id, id) == 0) return 1;
    }
    return 0;
}

static int enemy_exists(const char *id)
{
    size_t i;
    for (i = 0; i < WCH_ENEMIES_COUNT; i++) {
        if (strcmp(wch_enemies[i].id, id) == 0) return 1;
    }
    return 0;
}

int main(void)
{
    const wah_content_index *idx = wah_content_get();
    size_t i, j;

    CHECK(idx != NULL);
    CHECK(idx->schema_version == WAH_CONTENT_SCHEMA_VERSION);
    CHECK(idx->schema_version == 3u);
    CHECK(idx->names_count == WCH_NAMES_COUNT && WCH_NAMES_COUNT == 24u);
    CHECK(idx->ranks_count == WCH_RANKS_COUNT && WCH_RANKS_COUNT == 7u);
    CHECK(idx->places_count == WCH_PLACES_COUNT && WCH_PLACES_COUNT == 6u);
    CHECK(idx->enemies_count == WCH_ENEMIES_COUNT && WCH_ENEMIES_COUNT == 5u);
    CHECK(idx->relics_count == WCH_RELICS_COUNT && WCH_RELICS_COUNT == 40u);
    CHECK(idx->achievements_count == WCH_ACHIEVEMENTS_COUNT && WCH_ACHIEVEMENTS_COUNT == 12u);
    CHECK(idx->day_orders_count == WCH_DAY_ORDERS_COUNT && WCH_DAY_ORDERS_COUNT == 10u);
    CHECK(idx->lines_count == WCH_LINES_COUNT && WCH_LINES_COUNT >= 300u);

    /* Имена: 24, уникальны, без пустых. */
    for (i = 0; i < WCH_NAMES_COUNT; i++) {
        CHECK(wch_names[i] != NULL && wch_names[i][0] != '\0');
        for (j = i + 1; j < WCH_NAMES_COUNT; j++) {
            CHECK(strcmp(wch_names[i], wch_names[j]) != 0);
        }
    }
    CHECK(strcmp(wch_names[0], "Лоренцо") == 0);
    CHECK(strcmp(WCH_NAME_PREFIX, "Брат ") == 0);

    /* Ранги/экипировка: 7 ступеней 0..6, уровни покрывают 1..20. */
    for (i = 0; i < WCH_RANKS_COUNT; i++) {
        const wah_content_rank *r = &wch_ranks[i];
        CHECK(r->id != NULL && r->name != NULL && r->equipment != NULL && r->summary != NULL);
        CHECK(r->rank == (uint8_t)i);
        CHECK(r->level_min >= 1u && r->level_max <= 35u && r->level_min <= r->level_max);
        CHECK(r->xp_min <= r->xp_max && r->xp_max <= 21000u);
        CHECK(r->active_mask != 0u && (r->active_mask & ~7u) == 0u);
        CHECK(r->patrol_mask != 0u && (r->patrol_mask & ~7u) == 0u);
    }
    CHECK(wch_ranks[0].level_min == 1u && wch_ranks[6].level_max == 35u);
    CHECK(wch_ranks[1].level_min == 6u && wch_ranks[5].level_max == 30u);
    CHECK((wch_ranks[2].active_mask & 1u) != 0u); /* штурмовик 2 мин */
    CHECK((wch_ranks[4].patrol_mask & 4u) != 0u); /* сержант: патруль 3 ч */

    /* Места: 6 декоративных названий, уникальны. */
    for (i = 0; i < WCH_PLACES_COUNT; i++) {
        CHECK(wch_places[i].id != NULL && wch_places[i].name != NULL);
        for (j = i + 1; j < WCH_PLACES_COUNT; j++) {
            CHECK(strcmp(wch_places[i].id, wch_places[j].id) != 0);
            CHECK(strcmp(wch_places[i].name, wch_places[j].name) != 0);
        }
    }

    /* Враги: 5 типов, Патриарх 100 HP 2 фазы 5×20, вентиляция. */
    {
        int kinds[5] = {0, 0, 0, 0, 0};
        const wah_content_enemy *pat = NULL;
        for (i = 0; i < WCH_ENEMIES_COUNT; i++) {
            const wah_content_enemy *e = &wch_enemies[i];
            CHECK(e->id != NULL && e->name != NULL && e->description != NULL);
            CHECK(e->kind <= WCH_ENEMY_PATRIARCH);
            CHECK(e->hp >= 1u && e->hp <= 200u);
            CHECK(e->start_ring <= WCH_RING_INNER);
            kinds[e->kind]++;
            if (strcmp(e->id, "patriarch") == 0) pat = e;
            for (j = i + 1; j < WCH_ENEMIES_COUNT; j++) {
                CHECK(strcmp(e->id, wch_enemies[j].id) != 0);
            }
        }
        for (i = 0; i < 5u; i++) CHECK(kinds[i] == 1);
        CHECK(pat != NULL);
        CHECK(pat->hp == 100u && pat->phase_count == 2u);
        CHECK(pat->phase2_threshold_hp == 50u && pat->vent_skip_turns == 1u);
        CHECK(pat->hits_normal == 5u && pat->hit_damage == 20u);
        CHECK(pat->boss_start_sec == 270u && pat->boss_duration_sec == 300u);
        CHECK(pat->center_damage_pct == 35u);
    }

    /* Реликвии: 40, 4 тира × 10, параметры и правки ТЗ. */
    for (i = 0; i < WCH_RELICS_COUNT; i++) {
        const wah_content_relic *r = &wch_relics[i];
        CHECK(r->id != NULL && r->name != NULL && r->effect != NULL);
        CHECK(r->tier >= 1u && r->tier <= 4u);
        CHECK(r->tier == (uint8_t)(i / 10u + 1u));
        CHECK(r->params != NULL && r->param_count >= 1u);
        for (j = i + 1; j < WCH_RELICS_COUNT; j++) {
            CHECK(strcmp(r->id, wch_relics[j].id) != 0);
        }
    }
    {
        int idx_blade = find_relic("company_champion_blade");
        int idx_feather = find_relic("primarch_wing_feather");
        int idx_dante = find_relic("dante_armor_fragment");
        CHECK(idx_blade >= 0 && idx_feather >= 0 && idx_dante >= 0);
        CHECK(wch_relics[idx_blade].tier == 3u);
        /* T-0121: Клинок Чемпиона — окно парирования +15% (парир. AR убрано) */
        CHECK(relic_has_param(&wch_relics[idx_blade], WCH_RP_PARRY_WINDOW_PCT, 15));
        CHECK(wch_relics[idx_feather].tier == 4u);
        CHECK(relic_has_param(&wch_relics[idx_feather], WCH_RP_GUARD_KEY, 1));
        CHECK(wch_relics[idx_dante].tier == 4u);
        /* T-0121: Данте — XP/HP/AR +20%, бафф урона убран */
        CHECK(relic_has_param(&wch_relics[idx_dante], WCH_RP_HP_MAX_PCT, 20));
        CHECK(relic_has_param(&wch_relics[idx_dante], WCH_RP_ARMOR_MAX_PCT, 20));
        CHECK(relic_has_param(&wch_relics[idx_dante], WCH_RP_XP_BONUS_PCT, 20));
        CHECK(!relic_has_param(&wch_relics[idx_dante], WCH_RP_DAMAGE_BONUS_PCT, 20));
    }
    /* T-0121: новые параметры RELICS_V2 в контенте. */
    {
        /* T-0127 (владелец 24.12, T-0122): числа обновлены по утверждённой таблице */
        CHECK(relic_has_param(&wch_relics[1], WCH_RP_AUSPEX_COOLDOWN_PCT, -30));
        CHECK(relic_has_param(&wch_relics[26], WCH_RP_CRIT_WINDOW_BONUS_PCT, 12));
        CHECK(relic_has_param(&wch_relics[34], WCH_RP_DIM_NO_MISS, 1));
        CHECK(relic_has_param(&wch_relics[3], WCH_RP_TIMER_REPAIR_PCT, -15));
        CHECK(relic_has_param(&wch_relics[6], WCH_RP_TIMER_HEAL_PCT, -15));
        CHECK(relic_has_param(&wch_relics[10], WCH_RP_MELEE_BLOCK_PCT, 15)); /* Печать чистоты */
        CHECK(relic_has_param(&wch_relics[13], WCH_RP_TIMER_PRAYER_PCT, -10));
        CHECK(relic_has_param(&wch_relics[16], WCH_RP_EVAC_CHANCE_PCT, 15)); /* Медальон */
        CHECK(relic_has_param(&wch_relics[18], WCH_RP_PATROL_DAMAGE_REDUCE_PCT, -10));
        CHECK(relic_has_param(&wch_relics[22], WCH_RP_RELIC_FIND_MISSION_PCT, 8)); /* T-0150: 3 → 8 */
        CHECK(relic_has_param(&wch_relics[29], WCH_RP_RELIC_FIND_MISSION_PCT, 15)); /* T-0150: 5 → 15 */
        CHECK(relic_has_param(&wch_relics[29], WCH_RP_TIER3_LOOT_BONUS_PCT, 15)); /* T-0150: вес тира III */
        CHECK(relic_has_param(&wch_relics[23], WCH_RP_PRAYER_RAGE_EXTRA, 2)); /* Чаша жреца */
        CHECK(relic_has_param(&wch_relics[38], WCH_RP_INSTANT_FINISH_PCT, 15)); /* Хроника */
        /* T-0127: новые ключи #12 (нагрев), #31 (Ярость в бою), #40 (магазин) */
        CHECK(relic_has_param(&wch_relics[11], WCH_RP_HEAT_GAIN_PCT, -15));
        CHECK(relic_has_param(&wch_relics[30], WCH_RP_COMBAT_RAGE_ALL_PCT, -25));
        CHECK(relic_has_param(&wch_relics[39], WCH_RP_AMMO_MAX_BONUS, 5));
    }

    /* Достижения: 12, ссылка на Патриарха жива. */
    for (i = 0; i < WCH_ACHIEVEMENTS_COUNT; i++) {
        const wah_content_achievement *a = &wch_achievements[i];
        CHECK(a->id != NULL && a->name != NULL && a->description != NULL);
        CHECK(a->trigger <= WCH_ACH_DAY_ORDERS_DONE);
        if (strcmp(a->id, "ach_patriarch_slayer") == 0) {
            CHECK(a->trigger == WCH_ACH_PATRIARCH_KILLED);
            CHECK(a->target != NULL && enemy_exists(a->target));
        }
    }

    /* Приказы дня: 10, тексты и модификаторы. */
    for (i = 0; i < WCH_DAY_ORDERS_COUNT; i++) {
        const wah_content_day_order *d = &wch_day_orders[i];
        CHECK(d->id != NULL && d->title != NULL && d->text != NULL);
        CHECK(d->text_count >= 1u && d->text_count <= 5u);
        CHECK(d->modifiers.xp_milli >= 500 && d->modifiers.xp_milli <= 2000);
        CHECK(d->modifiers.req_milli >= 500 && d->modifiers.req_milli <= 2000);
        CHECK(d->modifiers.blip_rate_milli >= 500 && d->modifiers.blip_rate_milli <= 2000);
    }

    /* Реплики: >=300, категории/условия валидны. */
    for (i = 0; i < WCH_LINES_COUNT; i++) {
        const wah_content_line *ln = &wch_lines[i];
        CHECK(ln->id != NULL && ln->text != NULL);
        CHECK(ln->text_count >= 1u && ln->text_count <= WCH_LINE_TEXT_MAX);
        CHECK(ln->category <= WCH_LCAT_RANK_SANGUINARY_GUARD);
        if (ln->conditions.place_id != NULL) {
            CHECK(place_exists(ln->conditions.place_id));
        }
        if (ln->conditions.enemy_id != NULL) {
            CHECK(enemy_exists(ln->conditions.enemy_id));
        }
        CHECK(ln->conditions.rank >= -1 && ln->conditions.rank <= 6);
        for (j = i + 1; j < WCH_LINES_COUNT; j++) {
            CHECK(strcmp(ln->id, wch_lines[j].id) != 0);
        }
    }

    return 0;
}
