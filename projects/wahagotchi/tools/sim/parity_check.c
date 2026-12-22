/* C-харнесс сверки ключевых чисел ядра «Вахагочи» v3 с SPEC/симулятором (T-0069).
 *
 * Сборка и запуск (из корня проекта):
 *   clang -std=c99 -Wall -Wextra -Werror -pedantic -Icore \
 *       tools/sim/parity_check.c core/(все .c) -o build/parity_check.exe
 *   ./build/parity_check.exe > build/parity_c.json
 *
 * Печатает один JSON-объект: пороги/шансы/тики (статистика по сидам) и
 * замер реальной 2-мин активной вылазки ботом ядра (радар v3).
 */
#include <stdio.h>
#include <string.h>

#include "combat.h"
#include "curse.h"
#include "game.h"
#include "model.h"
#include "progression.h"
#include "radar.h"
#include "tick.h"

#define N_FALL 4000
#define N_DREAD 2000
#define N_PROBE 300

static double pct(int num, int den)
{
    return den > 0 ? (100.0 * (double)num) / (double)den : 0.0;
}

static double rate_fall(int use_foliant)
{
    wah_game g;
    int i;
    int fell = 0;

    for (i = 1; i <= N_FALL; i++) {
        game_init(&g, (uint64_t)i * 7919u + 13u, 0u);
        if (use_foliant) {
            (void)wah_relic_unlock(&g.progress, 25u); /* Фолиант Библиариума #26 */
        }
        g.marine.level = 1u;
        g.marine.rage = 100u;
        if (wah_curse_roll(&g) == WAH_RAGE_FELL) {
            fell++;
        }
    }
    return pct(fell, N_FALL);
}

static double rate_dread(uint8_t rank, uint8_t relic_a, uint8_t relic_b)
{
    wah_game g;
    int i;
    int saved = 0;

    for (i = 1; i <= N_DREAD; i++) {
        game_init(&g, (uint64_t)i * 2654435761u + 11u, 0u);
        if (relic_a < 40u) {
            (void)wah_relic_unlock(&g.progress, relic_a);
        }
        if (relic_b < 40u) {
            (void)wah_relic_unlock(&g.progress, relic_b);
        }
        g.marine.rank = rank;
        g.marine.level = (rank == WAH_RANK_SCOUT) ? 1u : 15u;
        g.marine.hp = 0u;
        g.marine.rage = 10u;
        if (wah_progression_handle_zero_hp(&g) == 1) {
            saved++;
        }
    }
    return pct(saved, N_DREAD);
}

static double rate_dread_shock_roll(uint8_t rank)
{
    wah_game g;
    int i;
    int shocked = 0;

    for (i = 1; i <= N_DREAD; i++) {
        game_init(&g, (uint64_t)i * 99991u + 3u, 0u);
        g.marine.rank = rank;
        g.marine.level = 18u;
        g.marine.rage = 100u;
        if (wah_curse_roll(&g) == WAH_RAGE_SHOCK) {
            shocked++;
        }
    }
    return pct(shocked, N_DREAD);
}

/* T-0079a: RG=100 у Фуриозо — сразу Рота Смерти, без пси-шока. */
static int check_furioso_rg100_dc(void)
{
    wah_game g;

    game_init(&g, 77u, 0u);
    g.marine.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
    g.marine.level = 18u;
    g.marine.rage = 100u;
    g.marine.hp = 220u;
    (void)wah_curse_roll(&g);
    return g.marine.rank == WAH_RANK_DEATH_COMPANY && g.marine.hp == 220u;
}

static int check_dc_survival(void)
{
    wah_game g;
    int k;

    game_init(&g, 55u, 0u);
    g.marine.rage = 100u;
    wah_curse_enter_dc(&g);
    if (g.marine.rank != WAH_RANK_DEATH_COMPANY) {
        return 0;
    }
    for (k = 0; k < 4; k++) {
        wah_progression_dc_survived_sortie(&g);
    }
    if (g.marine.rank != WAH_RANK_DEATH_COMPANY ||
        g.marine.dcSortiesSurvived != 4u || g.newRecruit != 0u) {
        return 0;
    }
    g.marine.hp = 0u;
    if (wah_progression_handle_zero_hp(&g) != 2) {
        return 0;
    }
    return g.newRecruit == 1u && g.marine.rank == WAH_RANK_SCOUT &&
           g.memorialCount == 1u && g.memorial[0].dcSortiesSurvived == 4u;
}

static int check_guard_gate(int had_black_rage, int n_tier4, int include_key)
{
    static const uint8_t t4_other[3] = {30u, 31u, 33u};
    wah_game g;
    int i;

    game_init(&g, 77u, 0u);
    for (i = 0; i < n_tier4 && i < 3; i++) {
        (void)wah_relic_unlock(&g.progress, t4_other[i]);
    }
    if (include_key) {
        (void)wah_relic_unlock(&g.progress, 32u); /* Перо из крыла Примарха (#33) */
    }
    g.marine.hadBlackRage = had_black_rage ? 1u : 0u;
    g.marine.xp = 12500u;
    wah_progression_add_xp(&g, 0u);
    return (int)g.marine.rank;
}

static int check_dread_subtype(uint8_t rage, uint8_t *out_rank)
{
    wah_game g;

    game_init(&g, 1234u, 0u);
    (void)wah_relic_unlock(&g.progress, 36u); /* Саркофаг Фуриозо — 100% */
    g.marine.rank = WAH_RANK_SCOUT;
    g.marine.level = 1u;
    g.marine.hp = 0u;
    g.marine.rage = rage;
    if (wah_progression_handle_zero_hp(&g) != 1) {
        return 0;
    }
    *out_rank = g.marine.rank;
    return (int)g.marine.hp == 220 && (int)g.marine.armor == 140;
}

static int check_no_second_save(void)
{
    wah_game g;

    game_init(&g, 9u, 0u);
    (void)wah_relic_unlock(&g.progress, 36u);
    g.marine.rank = WAH_RANK_SCOUT;
    g.marine.hp = 0u;
    g.marine.rage = 60u;
    if (wah_progression_handle_zero_hp(&g) != 1) {
        return 0;
    }
    if (g.marine.rank != WAH_RANK_DREADNOUGHT_FURIOSO) {
        return 0;
    }
    g.marine.hp = 0u;
    return wah_progression_handle_zero_hp(&g) == 2 && g.newRecruit == 1u;
}

typedef struct {
    int trials;
    double avg_kills;
    double avg_missed;
    double avg_th_gain;
    double avg_rg_gain;
    double avg_hp_dmg;
    double avg_ar_dmg;
    int deaths;
    int dread_saves;
    int fell_dc;
} probe_stat;

static void radar_probe(uint8_t rank, uint8_t level, uint8_t minutes, int trials, int fire_every, probe_stat *out)
{
    wah_game g;
    int i;
    long sum_kills = 0;
    long sum_missed = 0;
    long sum_th = 0;
    long sum_rg = 0;
    long sum_hp = 0;
    long sum_ar = 0;
    int deaths = 0;
    int saves = 0;
    int fell = 0;

    memset(out, 0, sizeof(*out));
    for (i = 1; i <= trials; i++) {
        uint32_t t0;
        uint8_t th0;
        uint8_t rg0;
        int guard = 0;

        game_init(&g, (uint64_t)i * 104729u + 17u, 0u);
        g.marine.rank = rank;
        g.marine.level = level;
        g.marine.xp = wah_level_xp_for(level);
        g.marine.hp = wah_max_hp(&g.progress, &g.marine);
        g.marine.armor = wah_max_armor(&g.progress, &g.marine);
        t0 = g.marine.lastUpdateEpoch;
        th0 = g.marine.thirst;
        rg0 = g.marine.rage;
        wah_radar_start(&g, minutes, t0);
        while (g.radar.status == WAH_RADAR_ACTIVE && guard++ < 20000) {
            const wah_blip *vis;
            wah_radar_advance(&g, 100u);
            if (g.radar.status != WAH_RADAR_ACTIVE) {
                break;
            }
            if (g.radar.jammed) {
                int k;
                for (k = 0; k < 8; k++) {
                    if (wah_radar_press_a(&g) != 1) {
                        break;
                    }
                }
            } else if ((vis = wah_radar_first_visible(&g)) != NULL) {
                /* fire_every=1 — идеальный бот; 8 — «нормальный» темп 800 мс */
                if (fire_every <= 1 || (guard % fire_every) == 0) {
                    (void)wah_radar_press_b(&g);
                }
            }
        }
        sum_kills += g.radar.kills;
        sum_missed += g.radar.missed;
        sum_hp += g.radar.hp_dmg;
        sum_ar += g.radar.ar_dmg;
        if (g.newRecruit) {
            deaths++;
        } else if (g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
                   g.marine.rank == WAH_RANK_DREADNOUGHT_LIB) {
            saves++;
        }
        if (g.marine.rank == WAH_RANK_DEATH_COMPANY) {
            fell++;
        }
        if (g.marine.thirst >= th0) {
            sum_th += (long)g.marine.thirst - (long)th0;
        }
        if (g.marine.rage >= rg0) {
            sum_rg += (long)g.marine.rage - (long)rg0;
        }
    }
    out->trials = trials;
    out->avg_kills = (double)sum_kills / (double)trials;
    out->avg_missed = (double)sum_missed / (double)trials;
    out->avg_th_gain = (double)sum_th / (double)trials;
    out->avg_rg_gain = (double)sum_rg / (double)trials;
    out->avg_hp_dmg = (double)sum_hp / (double)trials;
    out->avg_ar_dmg = (double)sum_ar / (double)trials;
    out->deaths = deaths;
    out->dread_saves = saves;
    out->fell_dc = fell;
}

static void print_probe(const char *name, const probe_stat *p, int last)
{
    printf("    \"%s\": {\"trials\": %d, \"avg_kills\": %.2f, \"avg_missed\": %.2f, "
           "\"avg_th_gain\": %.2f, \"avg_rg_gain\": %.2f, \"avg_ar_dmg\": %.2f, "
           "\"avg_hp_dmg\": %.2f, \"deaths\": %d, \"dread_saves\": %d, \"fell_dc\": %d}%s\n",
           name, p->trials, p->avg_kills, p->avg_missed, p->avg_th_gain,
           p->avg_rg_gain, p->avg_ar_dmg, p->avg_hp_dmg, p->deaths,
           p->dread_saves, p->fell_dc, last ? "" : ",");
}

int main(void)
{
    wah_game g;
    probe_stat p_scout;
    probe_stat p_term;
    probe_stat p_guard;
    probe_stat p_mid3;
    probe_stat p_vet5;
    probe_stat p_scout_h;
    uint8_t sub_rank;
    int th_after_30m;
    int th_after_30m_lib;
    int rg_spill;
    int rg_offline;
    int rg_online;
    int rg_furioso;
    int rg_lib;
    int rg_lib_frac;
    uint32_t storm2;
    uint32_t storm8;
    uint32_t scout2;
    uint32_t scout8;
    int ok_dc = check_dc_survival();
    int ok_nosave = check_no_second_save();
    int ok_sub50 = check_dread_subtype(50u, &sub_rank) && sub_rank == WAH_RANK_DREADNOUGHT_FURIOSO;
    int ok_sub49 = check_dread_subtype(49u, &sub_rank) && sub_rank == WAH_RANK_DREADNOUGHT_LIB;
    int gate_none;
    int gate_ok;
    int gate_black;
    int gate_two;
    int gate_no_key;

    /* Пассивный тик 30 мин: TH 15 -> 17; перелив TH=100 -> RG +3 */
    game_init(&g, 1u, 0u);
    g.marine.thirst = 15u;
    g.marine.rage = 0u;
    wah_tick_advance_ex(&g, 3600u, 0u, NULL);
    th_after_30m = (int)g.marine.thirst;

    game_init(&g, 1u, 0u);
    g.marine.thirst = 15u;
    g.marine.rage = 0u;
    g.marine.rank = WAH_RANK_DREADNOUGHT_LIB;
    g.marine.level = 1u;
    wah_tick_advance_ex(&g, 3600u, 0u, NULL);
    th_after_30m_lib = (int)g.marine.thirst;

    game_init(&g, 1u, 0u);
    g.marine.thirst = 100u;
    g.marine.rage = 0u;
    wah_tick_advance_ex(&g, 3600u, 0u, NULL);
    rg_spill = (int)g.marine.rage;

    game_init(&g, 1u, 0u);
    g.marine.thirst = 100u;
    g.marine.rage = 98u;
    wah_tick_advance_ex(&g, 3600u, 0u, NULL);
    rg_online = (int)g.marine.rage;

    game_init(&g, 1u, 0u);
    g.marine.thirst = 100u;
    g.marine.rage = 98u;
    wah_tick_advance_ex(&g, 3600u, 1u, NULL);
    rg_offline = (int)g.marine.rage;

    game_init(&g, 1u, 0u);
    g.marine.thirst = 100u;
    g.marine.rage = 10u;
    g.marine.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
    g.marine.level = 1u;
    wah_tick_advance_ex(&g, 3600u, 0u, NULL);
    rg_furioso = (int)g.marine.rage;

    game_init(&g, 1u, 0u);
    g.marine.thirst = 100u;
    g.marine.rage = 10u;
    g.marine.rank = WAH_RANK_DREADNOUGHT_LIB;
    g.marine.level = 1u;
    wah_tick_advance_ex(&g, 3600u, 0u, NULL);
    rg_lib = (int)g.marine.rage;
    rg_lib_frac = (int)g.marine.rageFrac;

    game_init(&g, 1u, 0u);
    g.marine.rank = WAH_RANK_STORMTROOPER;
    g.marine.level = 6u;
    storm2 = wah_combat_th_gain(&g, 2u);
    storm8 = wah_combat_th_gain(&g, 8u);
    game_init(&g, 1u, 0u);
    g.marine.rank = WAH_RANK_SCOUT;
    g.marine.level = 1u;
    scout2 = wah_combat_th_gain(&g, 2u);
    scout8 = wah_combat_th_gain(&g, 8u);

    gate_none = check_guard_gate(0, 0, 0);
    gate_ok = check_guard_gate(0, 1, 1);   /* 2 рел. IV, одна — Перо */
    gate_black = check_guard_gate(1, 1, 1);
    gate_two = check_guard_gate(0, 0, 1);  /* только Перо — мало */
    gate_no_key = check_guard_gate(0, 2, 0); /* 2 без Пера — мало */

    radar_probe(WAH_RANK_SCOUT, 1u, 2u, N_PROBE, 1, &p_scout);
    radar_probe(WAH_RANK_TERMINATOR, 15u, 2u, N_PROBE, 1, &p_term);
    radar_probe(WAH_RANK_SANGUINARY_GUARD, 18u, 2u, N_PROBE, 1, &p_guard);
    radar_probe(WAH_RANK_SCOUT, 1u, 2u, 50, 8, &p_scout_h);
    radar_probe(WAH_RANK_TACTICAL, 9u, 3u, 50, 8, &p_mid3);
    radar_probe(WAH_RANK_TERMINATOR, 15u, 5u, 50, 8, &p_vet5);

    printf("{\n");
    printf("  \"rage_floor\": {\"1\": %u, \"5\": %u, \"10\": %u, \"20\": %u},\n",
           (unsigned)wah_min_rage(1u), (unsigned)wah_min_rage(5u),
           (unsigned)wah_min_rage(10u), (unsigned)wah_min_rage(20u));
    printf("  \"fall_base_pct\": %.2f,\n", rate_fall(0));
    printf("  \"fall_foliant_pct\": %.2f,\n", rate_fall(1));
    printf("  \"dread_base_pct\": {\"scout\": %.2f, \"devastator\": %.2f, \"stormtrooper\": %.2f, "
           "\"tactical\": %.2f, \"sergeant\": %.2f, \"terminator\": %.2f, \"guard\": %.2f},\n",
           rate_dread(WAH_RANK_SCOUT, 99u, 99u),
           rate_dread(WAH_RANK_DEVASTATOR, 99u, 99u),
           rate_dread(WAH_RANK_STORMTROOPER, 99u, 99u),
           rate_dread(WAH_RANK_TACTICAL, 99u, 99u),
           rate_dread(WAH_RANK_SERGEANT, 99u, 99u),
           rate_dread(WAH_RANK_TERMINATOR, 99u, 99u),
           rate_dread(WAH_RANK_SANGUINARY_GUARD, 99u, 99u));
    printf("  \"dread_skull_pct\": %.2f,\n", rate_dread(WAH_RANK_SCOUT, 21u, 99u));
    printf("  \"dread_sarcophagus_pct\": %.2f,\n", rate_dread(WAH_RANK_SCOUT, 36u, 99u));
    printf("  \"dread_subtype_50_furioso\": %s,\n", ok_sub50 ? "true" : "false");
    printf("  \"dread_subtype_49_librarian\": %s,\n", ok_sub49 ? "true" : "false");
    printf("  \"dread_no_second_save\": %s,\n", ok_nosave ? "true" : "false");
    printf("  \"dread_psy_shock_pct\": %.2f,\n", rate_dread_shock_roll(WAH_RANK_DREADNOUGHT_LIB));
    printf("  \"dread_rg100_furioso_dc\": %s,\n", check_furioso_rg100_dc() ? "true" : "false");
    printf("  \"dc_no_3_limit\": %s,\n", ok_dc ? "true" : "false");
    printf("  \"guard_gate\": {\"no_relics_rank\": %d, \"ok_rank\": %d, "
           "\"hadBlackRage_rank\": %d, \"two_relics_rank\": %d, \"no_key_rank\": %d},\n",
           gate_none, gate_ok, gate_black, gate_two, gate_no_key);
    printf("  \"passive\": {\"th_15_to_30m\": %d, \"th_lib_15_to_30m\": %d, "
           "\"rg_spill_0_to\": %d, \"rg_spill_98_online\": %d, \"rg_spill_98_offline\": %d, "
           "\"rg_furioso_10_to\": %d, \"rg_lib_10_to\": %d, \"rg_lib_frac\": %d},\n",
           th_after_30m, th_after_30m_lib, rg_spill, rg_online, rg_offline,
           rg_furioso, rg_lib, rg_lib_frac);
    printf("  \"combat_th_gain\": {\"storm_2\": %u, \"storm_8\": %u, \"scout_2\": %u, \"scout_8\": %u},\n",
           (unsigned)storm2, (unsigned)storm8, (unsigned)scout2, (unsigned)scout8);
    printf("  \"radar_probe_2min\": {\n");
    print_probe("scout", &p_scout, 0);
    print_probe("terminator", &p_term, 0);
    print_probe("guard", &p_guard, 1);
    printf("  },\n");
    printf("  \"radar_probe_human_2min\": {\n");
    print_probe("scout_L1_normal_800ms", &p_scout_h, 1);
    printf("  },\n");
    printf("  \"radar_probe_3min\": {\n");
    print_probe("tactical_L9_normal_800ms", &p_mid3, 1);
    printf("  },\n");
    printf("  \"radar_probe_5min\": {\n");
    print_probe("terminator_L15_normal_800ms", &p_vet5, 1);
    printf("  }\n");
    printf("}\n");
    return 0;
}
