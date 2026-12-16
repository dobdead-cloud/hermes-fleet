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

static int line_exists(const char *id)
{
    size_t i;
    for (i = 0; i < WCH_LINES_COUNT; i++) {
        if (wch_lines[i].id != NULL && strcmp(wch_lines[i].id, id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int sector_exists(const char *id)
{
    size_t i;
    for (i = 0; i < WCH_SECTORS_COUNT; i++) {
        if (wch_sectors[i].id != NULL && strcmp(wch_sectors[i].id, id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int enemy_exists(const char *id)
{
    size_t i;
    for (i = 0; i < WCH_ENEMIES_COUNT; i++) {
        if (wch_enemies[i].id != NULL && strcmp(wch_enemies[i].id, id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int boss_exists(const char *id)
{
    size_t i;
    for (i = 0; i < WCH_BOSSES_COUNT; i++) {
        if (wch_bosses[i].id != NULL && strcmp(wch_bosses[i].id, id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int relic_exists(const char *id)
{
    size_t i;
    for (i = 0; i < WCH_RELICS_COUNT; i++) {
        if (wch_relics[i].id != NULL && strcmp(wch_relics[i].id, id) == 0) {
            return 1;
        }
    }
    return 0;
}

static int branch_exists(const char *id)
{
    size_t i;
    for (i = 0; i < WCH_BRANCHES_COUNT; i++) {
        if (wch_branches[i].id != NULL && strcmp(wch_branches[i].id, id) == 0) {
            return 1;
        }
    }
    return 0;
}

int main(void)
{
    const wah_content_index *idx = wah_content_get();
    size_t i, j;

    CHECK(idx != NULL);
    CHECK(idx->schema_version == WAH_CONTENT_SCHEMA_VERSION);
    CHECK(idx->schema_version == 1u);
    CHECK(idx->orders_count == WCH_ORDERS_COUNT && WCH_ORDERS_COUNT == 4u);
    CHECK(idx->sectors_count == WCH_SECTORS_COUNT && WCH_SECTORS_COUNT == 6u);
    CHECK(idx->enemies_count == WCH_ENEMIES_COUNT && WCH_ENEMIES_COUNT == 10u);
    CHECK(idx->equipment_count == WCH_EQUIPMENT_COUNT && WCH_EQUIPMENT_COUNT == 3u);
    CHECK(idx->events_count == WCH_EVENTS_COUNT && WCH_EVENTS_COUNT == 31u);
    CHECK(idx->day_orders_count == WCH_DAY_ORDERS_COUNT && WCH_DAY_ORDERS_COUNT == 10u);
    CHECK(idx->lines_count == WCH_LINES_COUNT && WCH_LINES_COUNT == 336u);
    CHECK(idx->relics_count == WCH_RELICS_COUNT && WCH_RELICS_COUNT == 12u);
    CHECK(idx->achievements_count == WCH_ACHIEVEMENTS_COUNT && WCH_ACHIEVEMENTS_COUNT == 20u);
    CHECK(idx->bosses_count == WCH_BOSSES_COUNT && WCH_BOSSES_COUNT == 2u);
    CHECK(idx->branches_count == WCH_BRANCHES_COUNT && WCH_BRANCHES_COUNT == 7u);

    /* Ордена: ровно 1 орден, 3 скина, ссылки на базу и реплики живут. */
    {
        size_t base_orders = 0, skins = 0;
        for (i = 0; i < WCH_ORDERS_COUNT; i++) {
            const wah_content_order *o = &wch_orders[i];
            CHECK(o->id != NULL && o->name != NULL && o->description != NULL);
            CHECK(o->palette != NULL);
            CHECK(o->palette[0] != 0u || o->palette[1] != 0u);
            if (o->kind == WCH_ORDER_ORDER) {
                base_orders++;
                CHECK(o->base_order_id == NULL && o->line_ids == NULL);
            } else {
                skins++;
                CHECK(o->base_order_id != NULL && o->line_ids != NULL);
                CHECK(o->line_count >= 3u && o->line_count <= 4u);
                for (j = 0; j < o->line_count; j++) {
                    CHECK(line_exists(o->line_ids[j]));
                }
            }
            for (j = i + 1; j < WCH_ORDERS_COUNT; j++) {
                CHECK(strcmp(o->id, wch_orders[j].id) != 0);
            }
        }
        CHECK(base_orders == 1u);
        CHECK(skins == 3u);
    }

    /* Отсеки: порядок 1..6, враги/боссы/фоны существуют, босс числится за отсеком. */
    for (i = 0; i < WCH_SECTORS_COUNT; i++) {
        const wah_content_sector *s = &wch_sectors[i];
        CHECK(s->id != NULL && s->name != NULL && s->summary != NULL);
        CHECK(s->order == (uint8_t)(i + 1u));
        CHECK(s->hazard <= WCH_HAZARD_WARP);
        CHECK(s->injury_milli >= 500u && s->injury_milli <= 3000u);
        CHECK(s->enemy_count >= 1u && s->enemy_ids != NULL);
        for (j = 0; j < s->enemy_count; j++) {
            CHECK(enemy_exists(s->enemy_ids[j]));
        }
        if (s->boss_id != NULL) {
            const wah_content_boss *b = NULL;
            CHECK(boss_exists(s->boss_id));
            for (j = 0; j < WCH_BOSSES_COUNT; j++) {
                if (strcmp(wch_bosses[j].id, s->boss_id) == 0) {
                    b = &wch_bosses[j];
                }
            }
            CHECK(b != NULL && b->sector_id != NULL && strcmp(b->sector_id, s->id) == 0);
        }
        CHECK(s->loot_mask != 0u);
        CHECK(s->blip_mask != 0u);
        CHECK(s->background_id != NULL);
    }
    for (i = 0; i < WCH_SECTORS_COUNT; i++) {
        for (j = i + 1; j < WCH_SECTORS_COUNT; j++) {
            CHECK(strcmp(wch_sectors[i].id, wch_sectors[j].id) != 0);
        }
    }

    /* Враги. */
    for (i = 0; i < WCH_ENEMIES_COUNT; i++) {
        const wah_content_enemy *e = &wch_enemies[i];
        CHECK(e->id != NULL && e->name != NULL && e->description != NULL);
        CHECK(e->kind <= 3u);
        CHECK(e->threat >= 1u && e->threat <= 10u);
        CHECK(e->blip_kind <= WCH_BLIP_WARP);
        CHECK(e->reaction_window_sec >= 3u && e->reaction_window_sec <= 5u);
        CHECK(e->attack_type <= 2u);
        for (j = i + 1; j < WCH_ENEMIES_COUNT; j++) {
            CHECK(strcmp(e->id, wch_enemies[j].id) != 0);
        }
    }

    /* Снаряжение: порядок профилей как в SPEC §4.2. */
    CHECK(wch_equipment[0].profile == 0u);
    CHECK(wch_equipment[1].profile == 1u);
    CHECK(wch_equipment[2].profile == 2u);
    for (i = 0; i < WCH_EQUIPMENT_COUNT; i++) {
        const wah_content_equipment *q = &wch_equipment[i];
        CHECK(q->id != NULL && q->name != NULL && q->summary != NULL);
        CHECK(q->modifiers.ranged <= 100u && q->modifiers.melee <= 100u);
        CHECK(q->modifiers.armor <= 100u && q->modifiers.mobility <= 100u);
        CHECK(q->modifiers.blip_window_mod_sec >= -2 && q->modifiers.blip_window_mod_sec <= 2);
    }
    CHECK((wch_equipment[2].special_mask & 8u) != 0u); /* shield_block */

    /* Приказы дня. */
    for (i = 0; i < WCH_DAY_ORDERS_COUNT; i++) {
        const wah_content_day_order *d = &wch_day_orders[i];
        CHECK(d->id != NULL && d->title != NULL && d->text != NULL);
        CHECK(d->text_count >= 1u && d->text_count <= 5u);
        CHECK(d->modifiers.xp_milli >= 500 && d->modifiers.xp_milli <= 2000);
        CHECK(d->modifiers.req_milli >= 500 && d->modifiers.req_milli <= 2000);
        CHECK(d->modifiers.injury_milli >= 500 && d->modifiers.injury_milli <= 2000);
        CHECK(d->modifiers.blip_milli >= 500 && d->modifiers.blip_milli <= 2000);
    }

    /* События: 23 обычных + 8 срочных, варианты и ссылки целы. */
    {
        size_t regular = 0, urgent = 0;
        for (i = 0; i < WCH_EVENTS_COUNT; i++) {
            const wah_content_event *e = &wch_events[i];
            CHECK(e->id != NULL && e->title != NULL && e->text != NULL);
            CHECK(e->text_count >= 1u && e->text_count <= 5u);
            CHECK(e->choice_count >= 2u && e->choice_count <= 3u);
            CHECK(e->choices != NULL);
            if (e->category == WCH_ECAT_URGENT) {
                urgent++;
            } else {
                regular++;
            }
            for (j = 0; j < e->choice_count; j++) {
                const wah_content_choice *c = &e->choices[j];
                size_t k;
                CHECK(c->id != NULL && c->label != NULL);
                CHECK(c->effect_count <= 4u);
                for (k = 0; k < j; k++) {
                    CHECK(strcmp(e->choices[k].id, c->id) != 0);
                }
                for (k = 0; k < c->effect_count; k++) {
                    const wah_content_effect *ef = &c->effects[k];
                    if (ef->op == 3u) { /* relic_grant */
                        CHECK(ef->relic_id != NULL && relic_exists(ef->relic_id));
                    }
                }
            }
            if (e->conditions.sector_id != NULL) {
                CHECK(sector_exists(e->conditions.sector_id));
            }
        }
        CHECK(regular == 23u);
        CHECK(urgent == 8u);
    }

    /* Реплики: 336, лимит строк, условия на существующие отсеки/боссов. */
    for (i = 0; i < WCH_LINES_COUNT; i++) {
        const wah_content_line *ln = &wch_lines[i];
        CHECK(ln->id != NULL && ln->text != NULL);
        CHECK(ln->text_count >= 1u && ln->text_count <= 5u);
        CHECK(ln->category <= WCH_LCAT_EVENT);
        if (ln->conditions.sector_id != NULL) {
            CHECK(sector_exists(ln->conditions.sector_id));
        }
        if (ln->conditions.boss_id != NULL) {
            CHECK(boss_exists(ln->conditions.boss_id));
        }
        for (j = i + 1; j < WCH_LINES_COUNT; j++) {
            CHECK(strcmp(ln->id, wch_lines[j].id) != 0);
        }
    }

    /* Реликвии. */
    for (i = 0; i < WCH_RELICS_COUNT; i++) {
        const wah_content_relic *r = &wch_relics[i];
        CHECK(r->id != NULL && r->name != NULL && r->summary != NULL);
        CHECK(r->kind <= 4u && r->rarity <= 2u);
        CHECK(r->sector_id != NULL && sector_exists(r->sector_id));
        CHECK(r->passive.melee_bonus <= 20u && r->passive.armor_bonus <= 20u);
        CHECK(r->flavor != NULL && r->flavor_count >= 1u && r->flavor_count <= 3u);
    }

    /* Достижения: у sector_clear/boss_defeated цель обязана существовать. */
    for (i = 0; i < WCH_ACHIEVEMENTS_COUNT; i++) {
        const wah_content_achievement *a = &wch_achievements[i];
        CHECK(a->id != NULL && a->name != NULL && a->description != NULL);
        if (a->type == WCH_ACH_SECTOR_CLEAR) {
            CHECK(a->target != NULL && sector_exists(a->target));
        } else if (a->type == WCH_ACH_BOSS_DEFEATED) {
            CHECK(a->target != NULL && boss_exists(a->target));
        }
    }

    /* Боссы: 2, Магус (hp 60) и Патриарх (hp 100), награды и враги на месте. */
    CHECK(WCH_BOSSES_COUNT == 2u);
    CHECK(wch_bosses[0].kind == WCH_BOSS_KIND_MAGUS);
    CHECK(wch_bosses[1].kind == WCH_BOSS_KIND_PATRIARCH);
    for (i = 0; i < WCH_BOSSES_COUNT; i++) {
        const wah_content_boss *b = &wch_bosses[i];
        CHECK(b->id != NULL && b->name != NULL);
        CHECK(b->sector_id != NULL && sector_exists(b->sector_id));
        CHECK(b->enemy_id != NULL && enemy_exists(b->enemy_id));
        CHECK(b->hp >= 20u && b->hp <= 200u);
        CHECK(b->turn_limit >= 5u && b->turn_limit <= 10u);
        CHECK(b->attack_count >= 2u && b->attack_count <= 4u && b->attacks != NULL);
        CHECK(b->intro != NULL && b->intro_count >= 1u && b->intro_count <= 5u);
        CHECK(b->reward_relic_id != NULL && relic_exists(b->reward_relic_id));
        CHECK(b->reward_xp > 0u && b->reward_requisition > 0u);
    }
    CHECK(wch_bosses[0].hp == 60u);
    CHECK(wch_bosses[1].hp == 100u);

    /* Ветки: стадии из диапазона, exclusive_with — существующие ветки. */
    for (i = 0; i < WCH_BRANCHES_COUNT; i++) {
        const wah_content_branch *b = &wch_branches[i];
        CHECK(b->id != NULL && b->name != NULL && b->description != NULL);
        CHECK(b->kind <= 2u);
        CHECK(b->to_stage >= WCH_STAGE_NEOPHYTE && b->to_stage <= WCH_STAGE_DREAD_LIBRARIAN);
        for (j = 0; j < b->exclusive_count; j++) {
            CHECK(b->exclusive_with[j] != NULL);
            CHECK(branch_exists(b->exclusive_with[j]));
            CHECK(strcmp(b->exclusive_with[j], b->id) != 0);
        }
        CHECK(b->flavor != NULL && b->flavor_count >= 1u && b->flavor_count <= 3u);
    }

    return 0;
}
