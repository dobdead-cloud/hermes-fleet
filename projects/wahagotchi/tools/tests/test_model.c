#include <stdio.h>
#include <string.h>

#include "content.h"
#include "model.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                        \
        }                                                                    \
    } while (0)

int main(void)
{
    static const uint32_t expect_xp[35] = {
        0u, 150u, 300u, 450u, 650u, 850u, 1050u, 1250u, 1500u, 1750u,
        2050u, 2350u, 2650u, 3000u, 3400u, 3800u, 4250u, 4700u, 5200u, 5700u,
        6250u, 6850u, 7500u, 8200u, 8900u, 9600u, 10400u, 11300u, 12200u, 13200u,
        14200u, 15300u, 16400u, 17600u, 18800u
    };
    wah_progress p;
    wah_marine m;
    wah_rng rng;
    int i;

    /* LEVEL_XP и level = по xp */
    for (i = 0; i < 35; i++) {
        CHECK(wah_level_xp[i] == expect_xp[i]);
        CHECK(wah_level_xp_for((uint8_t)(i + 1)) == expect_xp[i]);
        CHECK(wah_level_for_xp(expect_xp[i]) == (uint8_t)(i + 1));
        if (i > 0) {
            CHECK(wah_level_for_xp(expect_xp[i] - 1u) == (uint8_t)i);
        }
    }
    CHECK(wah_level_for_xp(20000u) == 35u);
    CHECK(wah_level_for_xp(999999u) == 35u);
    CHECK(wah_level_for_xp(0u) == 1u);

    /* 7 ступеней: ранги каждые 5 уровней (T-0097) */
    CHECK(wah_rank_for_level(1u) == WAH_RANK_SCOUT);
    CHECK(wah_rank_for_level(5u) == WAH_RANK_SCOUT);
    CHECK(wah_rank_for_level(6u) == WAH_RANK_DEVASTATOR);
    CHECK(wah_rank_for_level(10u) == WAH_RANK_DEVASTATOR);
    CHECK(wah_rank_for_level(11u) == WAH_RANK_STORMTROOPER);
    CHECK(wah_rank_for_level(15u) == WAH_RANK_STORMTROOPER);
    CHECK(wah_rank_for_level(16u) == WAH_RANK_TACTICAL);
    CHECK(wah_rank_for_level(20u) == WAH_RANK_TACTICAL);
    CHECK(wah_rank_for_level(21u) == WAH_RANK_SERGEANT);
    CHECK(wah_rank_for_level(25u) == WAH_RANK_SERGEANT);
    CHECK(wah_rank_for_level(26u) == WAH_RANK_TERMINATOR);
    CHECK(wah_rank_for_level(30u) == WAH_RANK_TERMINATOR);
    CHECK(wah_rank_for_level(31u) == WAH_RANK_SANGUINARY_GUARD);
    CHECK(wah_rank_for_level(35u) == WAH_RANK_SANGUINARY_GUARD);
    CHECK(strcmp(wah_rank_name(WAH_RANK_SCOUT), "Скаут") == 0);
    CHECK(strcmp(wah_rank_name(WAH_RANK_SANGUINARY_GUARD), "Сангвинарная гвардия") == 0);
    CHECK(strcmp(wah_rank_name(WAH_RANK_DEATH_COMPANY), "Рота Смерти") == 0);
    CHECK(strcmp(wah_rank_name(WAH_RANK_DREADNOUGHT_FURIOSO), "Дредноут Фуриозо") == 0);
    CHECK(strcmp(wah_rank_name(WAH_RANK_DREADNOUGHT_LIB), "Библиарий-дредноут") == 0);

    /* T-0117: пол Ярости отменён — всегда 0 */
    CHECK(wah_min_rage(1u) == 0u);
    CHECK(wah_min_rage(2u) == 0u);
    CHECK(wah_min_rage(3u) == 0u);
    CHECK(wah_min_rage(10u) == 0u);
    CHECK(wah_min_rage(20u) == 0u);
    CHECK(wah_min_rage(35u) == 0u);

    /* Прогресс по умолчанию */
    wah_progress_init(&p);
    CHECK(p.saveVersion == WAH_SAVE_VERSION); /* T-0146: v10 */
    CHECK(p.timeScale == 1u);
    CHECK(p.lastNameIndex == 0xFFu);
    CHECK(wah_relic_count(&p) == 0u);
    CHECK(wah_achievement_has(&p, 0u) == 0);

    /* Реликвии: 40 бит */
    CHECK(wah_relic_unlock(&p, 0u) == 1);
    CHECK(wah_relic_unlock(&p, 5u) == 1);
    CHECK(wah_relic_unlock(&p, 39u) == 1);
    CHECK(wah_relic_unlock(&p, 39u) == 0);
    CHECK(wah_relic_has(&p, 0u) && wah_relic_has(&p, 5u) && wah_relic_has(&p, 39u));
    CHECK(!wah_relic_has(&p, 6u));
    CHECK(wah_relic_unlock(&p, 40u) == 0);
    CHECK(wah_relic_count(&p) == 3u);
    CHECK(wah_relic_count_tier(&p, 1u) == 2u);
    CHECK(wah_relic_count_tier(&p, 4u) == 1u);

    /* Макс. HP/AR и бонусы реликвий */
    wah_progress_init(&p);
    wah_rng_seed(&rng, 42u);
    wah_marine_init_scout(&m, &p, &rng);
    CHECK(strncmp(m.name, "Брат ", 5) == 0);
    CHECK(m.rank == WAH_RANK_SCOUT);
    CHECK(m.level == 1u);
    CHECK(m.xp == 0u);
    CHECK(m.hp == 100u);
    CHECK(m.armor == 40u);
    CHECK(m.thirst == 15u);
    CHECK(m.rage == 0u);
    CHECK(m.dcDaysSurvived == 0u && m.dcSortiesSurvived == 0u);
    CHECK(m.activeActionType == WAH_ACTION_NONE);
    CHECK(m.hadBlackRage == 0u);
    CHECK(wah_max_hp(&p, &m) == 100u);
    CHECK(wah_max_armor(&p, &m) == 40u);

    /* T-0127: #18 +15 HP, #29 +20 HP/+20 AR, #32 +20% HP/AR, #6 +10 AR, #13 +15 AR */
    CHECK(wah_relic_unlock(&p, 17u) == 1);
    CHECK(wah_relic_unlock(&p, 28u) == 1);
    CHECK(wah_relic_unlock(&p, 31u) == 1);
    CHECK(wah_relic_unlock(&p, 5u) == 1);
    CHECK(wah_relic_unlock(&p, 12u) == 1);
    /* HP: (100+15+20)*1.2 = 162; AR (скаут): (40+20+10+15)*1.2 = 102 */
    CHECK(wah_max_hp(&p, &m) == 162u);
    CHECK(wah_max_armor(&p, &m) == 102u);
    m.rank = WAH_RANK_DEVASTATOR;
    /* AR (силовой доспех): (100+45)*1.2 = 174 */
    CHECK(wah_max_armor(&p, &m) == 174u);
    CHECK(wah_relic_param_sum(&p, WCH_RP_HP_MAX_PCT) == 20);
    CHECK(wah_relic_param_sum(&p, WCH_RP_ARMOR_MAX_BONUS) == 45);
    CHECK(wah_relic_param_has(&p, WCH_RP_GUARD_KEY) == 0);

    /* Имена: без повтора подряд, 24 имени из контента */
    {
        char prev[WAH_NAME_MAX];
        prev[0] = '\0';
        for (i = 0; i < 200; i++) {
            char nm[WAH_NAME_MAX];
            wah_marine_new_name(nm, &p, &rng);
            CHECK(strncmp(nm, "Брат ", 5) == 0);
            CHECK(strlen(nm) > 6u);
            CHECK(strcmp(nm, prev) != 0);
            strcpy(prev, nm);
        }
        CHECK(p.lastNameIndex < WCH_NAMES_COUNT);
    }

    /* Достижения: 12 бит */
    CHECK(wah_achievement_unlock(&p, 0u) == 1);
    CHECK(wah_achievement_unlock(&p, 11u) == 1);
    CHECK(wah_achievement_unlock(&p, 11u) == 0);
    CHECK(wah_achievement_has(&p, 0u) && wah_achievement_has(&p, 11u));
    CHECK(!wah_achievement_has(&p, 5u));

    /* base_rank для Роты Смерти и Дредноута */
    m.rank = WAH_RANK_DEATH_COMPANY;
    m.level = 10u;
    CHECK(wah_marine_base_rank(&m) == WAH_RANK_DEVASTATOR); /* T-0097: ур.10 → Опустошитель */
    m.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
    CHECK(wah_marine_base_rank(&m) == WAH_RANK_SANGUINARY_GUARD);

    /* clamp: пол Ярости, потолки */
    m.rank = WAH_RANK_TACTICAL;
    m.level = 10u;
    m.rage = 1u;
    m.hp = 999u;
    m.armor = 999u;
    wah_marine_clamp(&m, &p);
    CHECK(m.rage == 1u); /* T-0117: пол Ярости отменён */
    CHECK(m.hp == wah_max_hp(&p, &m));
    CHECK(m.armor == wah_max_armor(&p, &m));

    /* T-0106: рост maxHP/maxAR с уровнем — 100 + 2·(уровень−1) */
    {
        wah_progress p0;
        wah_marine m0;
        int lv;

        wah_progress_init(&p0);
        wah_marine_init_scout(&m0, &p0, &rng);
        m0.rank = WAH_RANK_DEVASTATOR;
        m0.level = 1u;
        CHECK(wah_max_hp(&p0, &m0) == 100u && wah_max_armor(&p0, &m0) == 100u);
        m0.level = 6u;
        CHECK(wah_max_hp(&p0, &m0) == 110u && wah_max_armor(&p0, &m0) == 110u);
        m0.level = 35u;
        CHECK(wah_max_hp(&p0, &m0) == 168u && wah_max_armor(&p0, &m0) == 168u);
        for (lv = 1; lv <= 35; lv++) {
            m0.level = (uint8_t)lv;
            CHECK(wah_max_hp(&p0, &m0) == (uint16_t)(100 + 2 * (lv - 1)));
            CHECK(wah_max_armor(&p0, &m0) == (uint16_t)(100 + 2 * (lv - 1)));
        }
        /* Скаут: 40 + 2·(ур−1); дредноуты — фиксированные */
        m0.rank = WAH_RANK_SCOUT;
        m0.level = 1u;
        CHECK(wah_max_armor(&p0, &m0) == 40u);
        m0.level = 5u;
        CHECK(wah_max_armor(&p0, &m0) == 48u);
        m0.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
        m0.level = 20u;
        CHECK(wah_max_hp(&p0, &m0) == WAH_DREAD_FUR_HP &&
              wah_max_armor(&p0, &m0) == WAH_DREAD_FUR_AR);
        m0.rank = WAH_RANK_DREADNOUGHT_LIB;
        CHECK(wah_max_hp(&p0, &m0) == WAH_DREAD_LIB_HP &&
              wah_max_armor(&p0, &m0) == WAH_DREAD_LIB_AR);
        /* Реликвии (T-0127): PCT 20%, FLAT +35 HP (#18 +15, #29 +20) на ур.35 */
        wah_progress_init(&p0);
        (void)wah_relic_unlock(&p0, 17u); /* +15 HP (T-0127) */
        (void)wah_relic_unlock(&p0, 28u); /* +20 HP/+20 AR (T-0127) */
        (void)wah_relic_unlock(&p0, 31u); /* +20% HP/AR */
        m0.rank = WAH_RANK_DEVASTATOR;
        m0.level = 35u;
        /* HP: (168+35)*1.2 = 243.6 → 244; AR: (168+20)*1.2 = 225.6 → 226 */
        CHECK(wah_max_hp(&p0, &m0) == 244u);
        CHECK(wah_max_armor(&p0, &m0) == 226u);
    }

    return 0;
}
