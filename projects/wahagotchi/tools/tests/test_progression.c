#include <stdio.h>
#include <string.h>

#include "game.h"
#include "progression.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                        \
        }                                                                    \
    } while (0)

int main(void)
{
    wah_game g;
    wah_fighter *f;
    int i;

    /* Карьера: Неофит → Тактический → (ветка) Штурмовик/Терминатор → Сангвинарная гвардия. */
    game_init(&g, 21u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    f = &g.fighter;
    CHECK(f->career_stage == 1u);
    progression_add_xp(&g, 299u);
    CHECK(f->career_stage == 1u);
    progression_add_xp(&g, 1u);
    CHECK(f->career_stage == 2u);
    CHECK(progression_choose_branch(&g, WAH_BRANCH_STORMTROOPER) == -3);
    progression_add_xp(&g, 599u);
    CHECK(f->career_stage == 2u);
    CHECK(f->pending_branch == 0u);
    progression_add_xp(&g, 1u);
    CHECK(f->pending_branch == 1u);
    CHECK(progression_choose_branch(&g, 9u) == -1);
    CHECK(progression_choose_branch(&g, WAH_BRANCH_STORMTROOPER) == 0);
    CHECK(f->career_stage == 3u);
    CHECK(f->branch == WAH_BRANCH_STORMTROOPER);
    CHECK(f->pending_branch == 0u);
    progression_add_xp(&g, 899u);
    CHECK(f->career_stage == 3u);
    progression_add_xp(&g, 1u);
    CHECK(f->career_stage == 4u);

    /* Ветка Терминатор. */
    game_init(&g, 22u, WAH_SKIN_FLESH_TEARERS);
    g.state = ST_MAIN;
    progression_add_xp(&g, 900u);
    CHECK(progression_choose_branch(&g, WAH_BRANCH_TERMINATOR) == 0);
    CHECK(g.fighter.branch == WAH_BRANCH_TERMINATOR);
    CHECK(g.fighter.career_stage == 3u);

    /* Рота Смерти не даёт стать Сангвинарной гвардией. */
    game_init(&g, 23u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    f = &g.fighter;
    f->career_stage = 3u;
    f->branch = WAH_BRANCH_STORMTROOPER;
    f->flag_black_rage = 1u;
    f->xp = 1799u;
    progression_add_xp(&g, 1u);
    CHECK(f->career_stage == 3u);
    f->career_stage = 2u; /* проверяем также запрет выбора ветки в Роте Смерти */
    f->xp = 900u;
    CHECK(progression_choose_branch(&g, WAH_BRANCH_STORMTROOPER) == -2);

    /* Травмы: падение статов и стоимость лечения. */
    game_init(&g, 24u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    f = &g.fighter;
    {
        uint8_t will0 = f->stats.will;
        CHECK(progression_add_injury(&g, WAH_INJURY_TBI, WAH_SEVERITY_LIGHT) == 0);
        CHECK(f->stats.will == will0 - 1u);
    }
    (void)progression_add_injury(&g, WAH_INJURY_BURN, WAH_SEVERITY_HEAVY);
    CHECK(f->injury_count == 2u);
    CHECK(progression_heal_cost(f) == 70u);
    progression_clear_injuries(f);
    CHECK(f->injury_count == 0u);
    CHECK(progression_heal_cost(f) == 10u);
    CHECK(progression_add_injury(&g, 99u, 99u) >= 0); /* санитизация вида/тяжести */

    /* Рубикон: Примарис, дредноут (Фуриозо/Библиарий), смерть. */
    {
        int saw_primaris = 0;
        int saw_death = 0;
        for (i = 0; i < 40 && !(saw_primaris && saw_death); i++) {
            game_init(&g, 500u + (uint32_t)i, WAH_SKIN_BLOOD_ANGELS);
            g.state = ST_MAIN;
            g.fighter.pending_rubicon = 1;
            g.fighter.injury_count = 2;
            g.fighter.stats.will = 30;
            {
                int out = progression_resolve_rubicon(&g, 0u);
                if (out == WAH_RUBICON_PRIMARIS) {
                    CHECK(g.fighter.primaris == 1u);
                    CHECK(g.fighter.injury_count == 0u);
                    CHECK(g.fighter.pending_rubicon == 0u);
                    CHECK(g.fighter.stats.will == 35u);
                    CHECK(g.state == ST_MAIN);
                    saw_primaris = 1;
                } else {
                    CHECK(out == WAH_RUBICON_DEATH);
                    CHECK(g.pending_death == 1u);
                    CHECK(g.death_cause == WAH_DEATH_CAUSE_RUBICON);
                    CHECK(g.state == ST_DEATH);
                    saw_death = 1;
                }
            }
        }
        CHECK(saw_primaris && saw_death);
    }
    game_init(&g, 31u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    g.fighter.pending_rubicon = 1;
    g.fighter.stats.will = 30;
    CHECK(progression_resolve_rubicon(&g, 1u) == WAH_RUBICON_DREADNOUGHT);
    CHECK(g.fighter.dreadnought == WAH_DREAD_FURIOSO);
    CHECK(g.fighter.pending_rubicon == 0u);
    CHECK(g.state == ST_MAIN);

    game_init(&g, 32u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    g.fighter.pending_rubicon = 1;
    g.fighter.stats.will = 70;
    CHECK(progression_resolve_rubicon(&g, 1u) == WAH_RUBICON_DREADNOUGHT);
    CHECK(g.fighter.dreadnought == WAH_DREAD_LIBRARIAN);
    CHECK(progression_resolve_rubicon(&g, 0u) == -1); /* уже нет pending */

    /* Гибель, мемориал, наследник с реликвией и геносеменем. */
    game_init(&g, 33u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    f = &g.fighter;
    f->missions = 7u;
    f->gene_seed = 7u;
    f->relic_count = 1u;
    f->relic_ids[0] = 42u;
    {
        char old_name[WAH_NAME_MAX];
        snprintf(old_name, sizeof(old_name), "%s", f->name);
        progression_die(&g, WAH_DEATH_CAUSE_MISSION);
        CHECK(g.pending_death == 1u);
        CHECK(g.state == ST_DEATH);
        CHECK(g.memorial_count == 1u);
        CHECK(strcmp(g.memorial[0].name, old_name) == 0);
        CHECK(g.memorial[0].missions == 7u);
    }
    progression_successor(&g, WAH_SKIN_ANGELS_VERMILLION);
    CHECK(g.pending_death == 0u);
    CHECK(g.state == ST_MAIN);
    CHECK(g.fighter.skin == WAH_SKIN_ANGELS_VERMILLION);
    CHECK(g.fighter.career_stage == 1u);
    CHECK(g.fighter.gene_seed == 7u);
    CHECK(g.fighter.relic_count == 1u);
    CHECK(g.fighter.relic_ids[0] == 42u);
    CHECK(g.fighter.stats.will == 37u);    /* 30 + 2 (реликвия) + 5 (скин) */
    CHECK(g.fighter.stats.endurance == 27u); /* 30 + 2 - 5 */
    CHECK(g.fighter.curse.thirst == 0u && g.fighter.curse.rage == 0u);
    CHECK(g.fighter.injury_count == 0u);
    CHECK(g.memorial_count == 1u);

    return 0;
}
