/* T-0147 (TZ_V10 §2): дамп констант баланса из ядра для стенда bench.py.
 * Собирается и запускается только стендом (tools/balance/bench.py); в прошивку
 * не входит. Печатает строки «ключ значение ...» — bench.py разбирает их и
 * считает таблицу docs/BALANCE.md.
 *
 * Пример: cc -std=c99 -Icore tools/balance/dump_params.c core/[all].c -o dump */
#include <stdio.h>

#include "balance.h"
#include "loadout.h"
#include "mapbattle.h"
#include "mapmission.h"
#include "model.h"
#include "rankperk.h"

static const char *perk_name(int t)
{
    switch (t) {
    case WAH_PERK_NONE: return "none";
    case WAH_PERK_AIM_WINDOW_PCT: return "aim_window_pct";
    case WAH_PERK_BURST: return "burst";
    case WAH_PERK_MELEE_CLEAVE: return "melee_cleave";
    case WAH_PERK_IDEAL_STREAK_CRIT: return "ideal_streak_crit";
    case WAH_PERK_PARRY_REPLY_PCT: return "parry_reply_pct";
    case WAH_PERK_ARMOR_TAKEN_PCT: return "armor_taken_pct";
    case WAH_PERK_MELEE_COMBO: return "melee_combo";
    default: return "?";
    }
}

int main(void)
{
    int m;
    int r;
    int i;

    printf("mob_hp %d\n", WAH_BAL_MOB_HP);
    printf("bite_min %d\n", WAH_BAL_BITE_MIN);
    printf("bite_max %d\n", WAH_BAL_BITE_MAX);
    printf("aim_ms %.0f\n", WAH_BATTLE_AIM_MS);
    printf("mob_step_ms %.0f\n", WAH_BATTLE_MOB_STEP_MS);
    printf("perk_ranks %d\n", WAH_PERK_RANKS);

    for (i = 0; i < wah_loadout_weapon_count(); i++) {
        const wah_weapon_def *w = wah_loadout_weapon_at(i);

        if (w == NULL) {
            continue;
        }
        printf("weapon %d %s %d %d %d %d\n", i, w->id, (int)w->damage,
               (int)w->burst, (int)w->heat, (int)w->range);
    }

    /* Ранг 0..6: уровень входа в ранг (мин. уровень полосы 5 уровней),
     * HP/AR по этому уровню, ствол набора 0 (СБОР по умолчанию) и перк. */
    for (r = 0; r < WAH_PERK_RANKS; r++) {
        wah_loadout lo;
        const wah_weapon_def *wr = NULL;
        const wah_weapon_def *wm = NULL;
        int lvl = 1 + 5 * r;
        wah_marine mar;

        wah_loadout_default(&lo, r);
        if (lo.w[WAH_LSLOT_MAIN] >= 0) {
            wr = wah_loadout_weapon_at((int)lo.w[WAH_LSLOT_MAIN]);
        } else if (lo.w[WAH_LSLOT_PISTOL] >= 0) {
            wr = wah_loadout_weapon_at((int)lo.w[WAH_LSLOT_PISTOL]);
        }
        if (lo.w[WAH_LSLOT_MELEE] >= 0) {
            wm = wah_loadout_weapon_at((int)lo.w[WAH_LSLOT_MELEE]);
        }
        mar.level = (uint8_t)lvl;
        mar.rank = (uint8_t)r;
        printf("rank %d %s %d %d %d %d %s %d %d %s %d %s %d %s %d\n",
               r, wah_rank_name((uint8_t)r), lvl,
               (int)wah_max_hp(NULL, &mar), (int)wah_max_armor(NULL, &mar),
               (int)wah_rank_for_level((uint8_t)lvl),
               wr != NULL ? wr->id : "-", wr != NULL ? (int)wr->damage : 0,
               wr != NULL ? (int)wr->burst : 0,
               wm != NULL ? wm->id : "-", wm != NULL ? (int)wm->damage : 0,
               perk_name((int)wah_rank_perk[r].type),
               (int)wah_rank_perk[r].param,
               perk_name((int)wah_rank_perk[r].type2),
               (int)wah_rank_perk[r].param2);
    }

    for (m = 1; m <= WAH_MISSION_COUNT; m++) {
        printf("mission %d %d %d %d %d %d\n", m, wah_bal_total(m),
               wah_bal_wave(m), wah_bal_start_extra(m), wah_bal_ambush(m),
               (int)wah_mission_level_gate(m));
    }
    return 0;
}
