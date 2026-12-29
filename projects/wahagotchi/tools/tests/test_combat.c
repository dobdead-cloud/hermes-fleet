#include <stdio.h>
#include <string.h>

#include "combat.h"
#include "content.h"
#include "curse.h"
#include "game.h"
#include "progression.h"
#include "radar.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                        \
        }                                                                    \
    } while (0)

static void clear_blips(wah_game *g)
{
    int i;
    for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
        memset(&g->radar.blips[i], 0, sizeof(g->radar.blips[i]));
    }
    g->radar.blip_count = 0u;
}

static void no_spawns(wah_game *g)
{
    g->radar.next_spawn_ms = 100000000u;
    g->radar.boss_at_ms = 0u;
    g->radar.boss_spawned = 1u;
}

static void add_blip(wah_game *g, uint8_t kind, uint8_t ring, uint16_t hp, uint32_t lit_age)
{
    wah_blip *b = &g->radar.blips[0];
    memset(b, 0, sizeof(*b));
    b->active = 1u;
    b->kind = kind;
    b->ring = ring;
    b->hp = hp;
    b->max_hp = hp;
    b->phase = (kind == WAH_BLIP_PATRIARCH) ? 1u : 0u;
    b->lit = 1u;
    b->lit_age_ms = lit_age;
    b->next_move_ms = g->radar.elapsed_ms +
                      ((kind == WAH_BLIP_SHOOTER) ? g->radar.beam_period_ms
                                                  : g->radar.beam_period_ms / 4u);
    g->radar.blip_count = 1u;
}

static int start_radar(wah_game *g, uint8_t dur)
{
    g->state = ST_SORTIE;
    wah_radar_start(g, dur, 1000u);
    clear_blips(g);
    no_spawns(g);
    return g->radar.status == WAH_RADAR_ACTIVE;
}

int main(void)
{
    wah_game g;
    int i;
    static const uint8_t exp_dmg[7] = {20u, 20u, 22u, 22u, 24u, 30u, 28u};
    static const uint8_t exp_shots[7] = {1u, 2u, 1u, 1u, 1u, 1u, 1u};
    static const uint8_t exp_heat[7] = {8u, 14u, 8u, 9u, 10u, 12u, 8u};
    static const uint8_t exp_cool[7] = {12u, 8u, 11u, 10u, 10u, 6u, 12u};
    static const uint16_t exp_crit[7] = {225u, 250u, 260u, 350u, 280u, 240u, 300u};
    static const uint8_t exp_jam[7] = {3u, 3u, 3u, 3u, 3u, 5u, 3u};

    /* Таблица оружия/рангов */
    for (i = 0; i < 7; i++) {
        const wah_weapon *w = wah_combat_weapon((uint8_t)i);
        CHECK(w->damage == exp_dmg[i]);
        CHECK(w->shots == exp_shots[i]);
        CHECK(w->heat == exp_heat[i]);
        CHECK(w->cooling == exp_cool[i]);
        CHECK(w->crit_ms == exp_crit[i]);
        CHECK(w->jam_clear == exp_jam[i]);
    }

    /* Окно крита и реликвии (T-0127: числа утверждены владельцем) */
    game_init(&g, 1u, 1000u);
    CHECK(wah_combat_crit_window_ms(&g) == 225u);
    CHECK(wah_combat_cooling_pct(&g) == 12u);
    (void)wah_relic_unlock(&g.progress, 15u); /* #16 Катализатор: +8% окно (T-0127) */
    (void)wah_relic_unlock(&g.progress, 26u); /* #27 Коготь: +12% окно (T-0127) */
    CHECK(wah_combat_crit_window_ms(&g) == 270u); /* 225 × 1.20, округл. вверх */
    (void)wah_relic_unlock(&g.progress, 11u); /* #12 +20% охлаждение (T-0127) */
    CHECK(wah_combat_cooling_pct(&g) == 15u); /* 12 × 1.20 = 14.4 → вверх 15 */
    (void)wah_relic_unlock(&g.progress, 37u); /* #38 луч +15%, затухание +15% */
    CHECK(wah_combat_beam_period_ms(&g) == 6500u * 100u / 115u);
    CHECK(wah_combat_fade_ms(&g) == 1495u); /* T-0133: база 1300 ×1.15 (было 1000×1.15) */
    (void)wah_relic_unlock(&g.progress, 39u); /* #40 −50% нагрев */
    CHECK(wah_combat_beam_period_ms(&g) > 5000u && wah_combat_beam_period_ms(&g) < 6500u);
    g.marine.rank = WAH_RANK_TERMINATOR;
    CHECK(wah_combat_jam_clear(&g) == 5u);

    /* Старт вылазки, кольца, длительность */
    game_init(&g, 2u, 1000u);
    CHECK(start_radar(&g, 2u));
    CHECK(g.radar.rings == 3u);
    CHECK(g.radar.duration_ms == 120000u);
    CHECK(g.marine.activeActionType == WAH_ACTION_SORTIE);
    CHECK(g.marine.actionEndEpoch == 1000u + 120u);
    CHECK(g.radar.status == WAH_RADAR_ACTIVE);
    memset(&g.radar, 0, sizeof(g.radar));
    wah_radar_reset_state(&g.radar);
    wah_radar_start(&g, 5u, 1000u);
    CHECK(g.radar.rings == 4u);
    CHECK(g.radar.duration_ms == 300000u);

    /* T-0124: клин и прочистка 3×A — на стрельбе по цели в луче.
     * T-0149 (владелец 29.12): без цели в луче — выстрел в пустоту: патрон,
     * жар, missed++, Жажда +0.5 TH, Ярость +1 RG. */
    game_init(&g, 3u, 1000u);
    CHECK(start_radar(&g, 2u));
    CHECK(wah_radar_press_b(&g) == 0); /* T-0149: выстрел в пустоту = промах */
    CHECK(g.radar.heat == 8u);
    CHECK(g.marine.rage == 1u);
    CHECK(g.marine.thirst == 15u && g.marine.thirstFrac == 50u); /* +0.5 TH */
    CHECK(g.radar.ammo == g.radar.ammo_max - 1u);
    CHECK(g.radar.missed == 1u);
    CHECK(g.radar.shot_flash_ms == WAH_RADAR_TRACER_MS);
    CHECK(g.radar.shot_angle == (uint16_t)(g.radar.beam_angle % 360u));
    CHECK(g.radar.shot_pos_milli == 0u); /* трассер по лучу до внешнего кольца */
    add_blip(&g, WAH_BLIP_SINGLE, 0u, 10000u, 0u);
    g.radar.heat = 80u;
    for (i = 0; i < 3; i++) {
        (void)wah_radar_press_b(&g); /* 80 + 8×3 = 104 → кламп 100, клин */
    }
    CHECK(g.radar.heat == 100u);
    CHECK(g.radar.jammed == 1u);
    CHECK(g.radar.jammed_any == 1u);
    CHECK(wah_radar_press_b(&g) == -2);
    CHECK(wah_radar_press_a(&g) == 1);
    CHECK(wah_radar_press_a(&g) == 1);
    CHECK(g.radar.jammed == 1u);
    CHECK(wah_radar_press_a(&g) == 2);
    CHECK(g.radar.jammed == 0u);
    CHECK(g.radar.heat == 0u);
    CHECK(g.radar.jam_clicks == 0u);
    /* T-0104: к сбросу перегрева добавлена перезарядка магазина. */
    CHECK(g.radar.ammo == 0u &&
          g.radar.reload_until_ms == g.radar.elapsed_ms + g.radar.reload_ms);

    /* Форс-сброс [A]: −50% тепла и блокировка стрельбы 1.0 с */
    g.radar.heat = 40u;
    g.marine.rage = 0u;
    CHECK(wah_radar_press_a(&g) == 3);
    CHECK(g.radar.heat == 20u);
    CHECK(g.radar.shoot_block_until_ms == g.radar.elapsed_ms + 1000u);
    CHECK(wah_radar_press_b(&g) == -2);
    CHECK(g.radar.heat == 20u);
    CHECK(g.radar.elapsed_ms == 0u);
    wah_radar_advance(&g, 1000u);
    CHECK(g.radar.elapsed_ms == 1000u);
    CHECK(wah_radar_press_b(&g) == -2); /* T-0104: перезарядка идёт; T-0111: 2.3 с */
    wah_radar_advance(&g, 1000u);
    CHECK(g.radar.elapsed_ms == 2000u);
    CHECK(g.radar.ammo == 0u); /* T-0111: на 2.0 с магазин ещё не готов */
    wah_radar_advance(&g, 300u);
    CHECK(g.radar.elapsed_ms == 2300u);
    CHECK(g.radar.ammo == g.radar.ammo_max && g.radar.reload_until_ms == 0u);
    add_blip(&g, WAH_BLIP_SINGLE, 0u, 10000u, 0u); /* T-0124: стрелять только по цели в луче */
    g.radar.beam_angle = 0u;
    CHECK(wah_radar_press_b(&g) >= 1);
    CHECK(g.radar.heat == 28u); /* 20 + 8 за выстрел */

    /* T-0149: выстрел в пустоту бьёт по Жажде/Ярости; Знамя Осады Терры
     * (#36 index 35) снимает Ярость за промах (T-0127) — TH и жар как обычно. */
    game_init(&g, 4u, 1000u);
    (void)wah_relic_unlock(&g.progress, 35u);
    CHECK(start_radar(&g, 2u));
    CHECK(wah_radar_press_b(&g) == 0);
    CHECK(g.radar.heat == 8u);
    CHECK(g.marine.rage == 0u); /* #36: ПРОМАХ БЕЗ ЯРОСТИ */
    CHECK(g.marine.thirst == 15u && g.marine.thirstFrac == 50u);

    /* Крит/обычное попадание, награды за фраг */
    game_init(&g, 5u, 1000u);
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SINGLE, 0u, 30u, 0u);
    CHECK(wah_radar_press_b(&g) == 1); /* крит 40 ≥ 30 */
    CHECK(g.radar.kills == 1u);
    CHECK(g.radar.blips[0].active == 0u);
    CHECK(g.radar.heat == 8u);
    CHECK(g.radar.xp_frag == 1u); /* T-0126: плоский фраг 1 XP (не растёт с рангом) */
    CHECK(g.radar.req_frag == 1u);
    CHECK(g.marine.killsTotal == 1u);
    CHECK(g.marine.thirst == 15u && g.marine.thirstFrac == 5u); /* T-0112: фраг +0.05 TH */
    CHECK(wah_achievement_has(&g.progress, 0u)); /* Первая кровь */

    game_init(&g, 6u, 1000u);
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SINGLE, 0u, 30u, 225u); /* окно крита истекло */
    CHECK(wah_radar_press_b(&g) == 2);
    CHECK(g.radar.blips[0].active == 1u);
    CHECK(g.radar.blips[0].hp == 10u);
    CHECK(g.radar.kills == 0u);
    CHECK(wah_radar_press_b(&g) == 2);
    CHECK(g.radar.kills == 1u);
    CHECK(g.radar.heat == 16u);

    /* T-0079c: блип горит, пока идёт к внутреннему кольцу; сгорел — «еле видно».
     * T-0149: по «еле видно» (в луче нет цели) — выстрел в пустоту: патрон,
     * жар, missed++ (раньше T-0124 — холостой 4). */
    game_init(&g, 7u, 1000u);
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SINGLE, 0u, 30u, 20000u);
    CHECK(wah_radar_blip_state(&g.radar, &g.radar.blips[0]) == 0u);
    CHECK(wah_radar_press_b(&g) == 0); /* T-0149: выстрел в пустоту */
    CHECK(g.radar.heat == 8u);
    CHECK(g.radar.ammo == g.radar.ammo_max - 1u);
    CHECK(g.radar.missed == 1u);

    /* Опустошитель: очередь 2 выстрела, нагрев за каждый */
    game_init(&g, 8u, 1000u);
    g.marine.rank = WAH_RANK_DEVASTATOR;
    g.marine.level = 3u;
    g.marine.hp = 100u;
    g.marine.armor = 100u;
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SINGLE, 0u, 60u, 300u);
    CHECK(wah_radar_press_b(&g) == 2);
    CHECK(g.radar.blips[0].hp == 20u); /* 60 − 20 − 20 */
    CHECK(g.radar.heat == 28u);

    /* T-0121: баффов урона у реликвий нет — Катализатор лазпушки (#16, index 15)
     * даёт только +3% к окну крита, урон по Стае обычный (20). */
    game_init(&g, 9u, 1000u);
    (void)wah_relic_unlock(&g.progress, 15u);
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SWARM, 0u, 50u, 500u);
    CHECK(wah_radar_press_b(&g) == 2);
    CHECK(g.radar.blips[0].hp == 30u); /* 50 − 20 */

    /* Рота Смерти: урон ×1.5 */
    game_init(&g, 10u, 1000u);
    g.marine.rank = WAH_RANK_DEATH_COMPANY;
    g.marine.level = 16u; /* T-0097: ур.16 — базовый ранг Тактик, урон 22 */
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SWARM, 0u, 50u, 500u);
    CHECK(wah_radar_press_b(&g) == 2);
    CHECK(g.radar.blips[0].hp == 17u); /* 50 − 33 (22 ×1.5 Рота) */

    /* Урон по центру: AR → HP, протечка при AR<50%, AR=0 весь в HP */
    game_init(&g, 11u, 0u);
    g.marine.rank = WAH_RANK_DEVASTATOR;
    g.marine.level = 3u;
    g.marine.armor = 100u;
    g.marine.hp = 100u;
    wah_combat_damage_apply(&g, 20u);
    CHECK(g.marine.armor == 80u && g.marine.hp == 100u);
    g.marine.armor = 40u; /* < 50% от 100 */
    g.marine.hp = 100u;
    wah_combat_damage_apply(&g, 20u);
    CHECK(g.marine.armor == 30u && g.marine.hp == 90u);
    g.marine.armor = 0u;
    g.marine.hp = 100u;
    wah_combat_damage_apply(&g, 20u);
    CHECK(g.marine.hp == 80u);

    /* Касание центра: урон AR, +3 TH +4 RG, ПРОПУЩЕНО (T-0112) */
    game_init(&g, 12u, 1000u);
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SINGLE, 2u, 30u, 0u);
    wah_combat_center_attack(&g, 0u);
    CHECK(g.marine.armor == 25u); /* 40 − 15 */
    CHECK(g.marine.hp == 100u);
    CHECK(g.marine.thirst == 17u); /* T-0117: прорыв +2 TH */
    CHECK(g.marine.rage == 2u);    /* T-0117: прорыв +2 RG */
    CHECK(g.radar.missed == 1u);
    CHECK(g.radar.blips[0].active == 0u);

    /* Штурмовик: парирование 0.4 с, +4 TH (×1.2 = 5), без урона (T-0112) */
    game_init(&g, 13u, 1000u);
    g.marine.rank = WAH_RANK_STORMTROOPER;
    g.marine.level = 6u;
    g.marine.xp = 1100u;
    g.marine.armor = 100u;
    g.marine.hp = 100u;
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SINGLE, 2u, 30u, 0u);
    wah_combat_center_attack(&g, 0u);
    CHECK(g.radar.parry_active == 1u);
    CHECK(g.radar.parry_deadline_ms == g.radar.elapsed_ms + 400u);
    CHECK(g.marine.armor == 100u);
    CHECK(g.radar.blips[0].active == 1u);
    CHECK(wah_radar_press_b(&g) == 3);
    CHECK(g.radar.parry_active == 0u);
    CHECK(g.radar.blips[0].active == 0u);
    CHECK(g.marine.armor == 100u);
    CHECK(g.marine.hp == 100u);
    CHECK(g.marine.thirst == 17u); /* T-0117: 15 + 2 (1 × 1.2 вверх) */
    CHECK(g.radar.kills == 1u);
    CHECK(g.radar.xp_frag == 1u); /* T-0126: плоский фраг 1 XP — ранг 2 не влияет */

    /* Парирование: истекло окно — удар по центру */
    game_init(&g, 14u, 1000u);
    g.marine.rank = WAH_RANK_STORMTROOPER;
    g.marine.level = 6u;
    g.marine.armor = 100u;
    g.marine.hp = 100u;
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SINGLE, 2u, 30u, 0u);
    wah_combat_center_attack(&g, 0u);
    CHECK(g.radar.parry_active == 1u);
    wah_radar_advance(&g, 400u);
    CHECK(g.radar.parry_active == 0u);
    CHECK(g.radar.blips[0].active == 0u);
    CHECK(g.marine.armor == 85u);
    CHECK(g.marine.thirst == 18u); /* T-0117: 15 + 2×1.2 (вверх) → +3 */
    CHECK(g.marine.rage == 2u);    /* T-0117: пол Ярости отменён, прорыв +2 RG */
    CHECK(g.radar.missed == 1u);

    /* T-0121: Клинок Чемпиона роты (#21 index 20) — +15% к окну парирования
     * (400 → 460 мс); бонусов AR и «без Жажды» у реликвий больше нет. */
    game_init(&g, 15u, 1000u);
    g.marine.rank = WAH_RANK_STORMTROOPER;
    g.marine.level = 6u;
    g.marine.armor = 50u;
    g.marine.hp = 100u;
    (void)wah_relic_unlock(&g.progress, 20u);
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SINGLE, 2u, 30u, 0u);
    wah_combat_center_attack(&g, 0u);
    CHECK(g.radar.parry_active == 1u);
    CHECK(g.radar.parry_deadline_ms == g.radar.elapsed_ms + 460u);
    CHECK(wah_combat_parry_window_ms(&g) == 460u);
    CHECK(wah_radar_press_b(&g) == 3);
    CHECK(g.marine.armor == 50u); /* AR не восстанавливается */
    CHECK(g.marine.thirst == 17u); /* парирование +1 TH ×1.2 (Штурмовик) → +2 */

    /* Фуриозо: автоказнь при касании центра; осколок Энкармина (#34) — одиночек */
    game_init(&g, 16u, 1000u);
    g.marine.rank = WAH_RANK_DREADNOUGHT_FURIOSO;
    g.marine.level = 18u;
    g.marine.armor = 100u;
    g.marine.hp = 100u;
    CHECK(start_radar(&g, 5u));
    add_blip(&g, WAH_BLIP_SWARM, 2u, 50u, 0u);
    wah_combat_center_attack(&g, 0u);
    CHECK(g.radar.blips[0].active == 0u);
    CHECK(g.marine.armor == 100u && g.marine.hp == 100u);
    CHECK(g.radar.kills == 1u);

    game_init(&g, 17u, 1000u);
    (void)wah_relic_unlock(&g.progress, 33u); /* #34 */
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SINGLE, 2u, 30u, 0u);
    wah_combat_center_attack(&g, 0u);
    CHECK(g.radar.blips[0].active == 0u);
    CHECK(g.marine.armor == 40u);

    /* Культист-стрелок: стоит на среднем кольце, через 2 оборота стреляет по AR */
    game_init(&g, 18u, 1000u);
    g.marine.rank = WAH_RANK_DEVASTATOR;
    g.marine.level = 3u;
    g.marine.armor = 100u;
    g.marine.hp = 100u;
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SHOOTER, 1u, 25u, 0u);
    wah_radar_advance(&g, g.radar.beam_period_ms);
    CHECK(g.marine.armor == 100u);
    g.radar.blips[0].lit = 1u;
    g.radar.blips[0].lit_age_ms = 0u;
    wah_radar_advance(&g, g.radar.beam_period_ms);
    CHECK(g.marine.armor == 90u); /* выстрел 10 по AR */

    /* Ауспекс-импульс: с Сержанта, 3 с, кулдаун 45 с (36 с с реликвией) */
    game_init(&g, 19u, 1000u);
    g.marine.rank = WAH_RANK_SERGEANT;
    g.marine.level = 12u;
    g.marine.xp = 4800u;
    CHECK(start_radar(&g, 2u));
    CHECK(wah_radar_press_c_short(&g) == 1);
    CHECK(g.radar.auspex_ms == 3000u);
    CHECK(g.radar.auspex_ready_ms == 45000u);
    CHECK(wah_radar_press_c_short(&g) == 0);
    CHECK(wah_radar_visible_count(&g) == 0u);
    add_blip(&g, WAH_BLIP_SINGLE, 0u, 30u, 9999u);
    g.radar.blips[0].lit = 0u;
    CHECK(wah_radar_visible_count(&g) == 1u);
    wah_radar_advance(&g, 2999u);
    CHECK(g.radar.auspex_ms == 1u);
    wah_radar_advance(&g, 2u);
    CHECK(g.radar.auspex_ms == 0u);

    game_init(&g, 20u, 1000u);
    g.marine.rank = WAH_RANK_SCOUT;
    CHECK(start_radar(&g, 2u));
    CHECK(wah_radar_press_c_short(&g) == 0);
    CHECK(g.radar.auspex_ms == 0u);

    game_init(&g, 21u, 1000u);
    (void)wah_relic_unlock(&g.progress, 27u); /* #28 Сердце Реактора −35% (T-0127) */
    g.marine.rank = WAH_RANK_SERGEANT;
    g.marine.level = 12u;
    CHECK(start_radar(&g, 2u));
    CHECK(wah_radar_press_c_short(&g) == 1);
    CHECK(g.radar.auspex_ready_ms == 29250u); /* T-0127: −35% (45 с → 29.25 с) */

    /* Эвакуация удержанием [C] 3 с: 30% XP, без рекв., +15% RG */
    game_init(&g, 22u, 1000u);
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SINGLE, 0u, 30u, 0u);
    CHECK(wah_radar_press_b(&g) == 1);
    CHECK(g.radar.xp_frag == 1u);
    wah_radar_press_c_hold_begin(&g);
    wah_radar_advance(&g, 2999u);
    CHECK(g.radar.status == WAH_RADAR_ACTIVE);
    wah_radar_advance(&g, 1u);
    CHECK(g.radar.status == WAH_RADAR_EVAC);
    CHECK(g.report.valid == 1u);
    CHECK(g.report.kind == WAH_REPORT_EVAC);
    CHECK(g.report.evac == 1u);
    CHECK(g.report.kills == 1u);
    CHECK(g.report.xp == 1u); /* T-0126: 30% от 1 с округлением вверх */
    CHECK(g.report.req == 0u);
    CHECK(g.progress.requisitionPoints == 0u);
    CHECK(g.marine.xp == 1u);
    CHECK(g.marine.rage == 3u); /* T-0117: эвакуация +3 RG */
    CHECK(g.marine.activeActionType == WAH_ACTION_RESULT);
    wah_radar_press_c_hold_end(&g);

    /* T-0117: победа на радаре больше НЕ снижает RG (2/3/5 мин) */
    {
        game_init(&g, 24u, 1000u);
        no_spawns(&g);
        g.marine.rage = 10u;
        CHECK(start_radar(&g, 2u));
        wah_radar_advance(&g, 2u * 60000u);
        CHECK(g.radar.status == WAH_RADAR_DONE);
        CHECK(g.marine.rage == 10u);
    }
    {
        game_init(&g, 25u, 1000u);
        no_spawns(&g);
        g.marine.rank = WAH_RANK_TACTICAL;
        g.marine.level = 9u;
        g.marine.rage = 20u;
        CHECK(start_radar(&g, 3u));
        wah_radar_advance(&g, 3u * 60000u);
        CHECK(g.radar.status == WAH_RADAR_DONE);
        CHECK(g.marine.rage == 20u);
    }
    {
        game_init(&g, 26u, 1000u);
        no_spawns(&g);
        g.marine.rank = WAH_RANK_TERMINATOR;
        g.marine.level = 15u;
        g.marine.rage = 30u;
        CHECK(start_radar(&g, 5u));
        wah_radar_advance(&g, 5u * 60000u);
        CHECK(g.radar.status == WAH_RADAR_DONE);
        CHECK(g.marine.rage == 30u);
    }

    /* Короткое удержание [C] — не эвакуация */
    game_init(&g, 23u, 1000u);
    CHECK(start_radar(&g, 2u));
    wah_radar_press_c_hold_begin(&g);
    wah_radar_advance(&g, 1000u);
    wah_radar_press_c_hold_end(&g);
    CHECK(g.radar.status == WAH_RADAR_ACTIVE);

    /* Охлаждение за оборот луча */
    game_init(&g, 24u, 1000u);
    CHECK(start_radar(&g, 2u));
    g.radar.heat = 50u;
    wah_radar_advance(&g, g.radar.beam_period_ms);
    CHECK(g.radar.heat == 38u);

    /* Завершение вылазки: бонус XP/рекв., отчёт */
    game_init(&g, 25u, 1000u);
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SINGLE, 0u, 30u, 0u);
    CHECK(wah_radar_press_b(&g) == 1);
    wah_radar_advance(&g, 120000u);
    CHECK(g.radar.status == WAH_RADAR_DONE);
    CHECK(g.report.valid == 1u);
    CHECK(g.report.kind == WAH_REPORT_SORTIE);
    CHECK(g.report.evac == 0u);
    CHECK(g.report.died == 0u);
    CHECK(g.report.kills == 1u);
    CHECK(g.report.xp == 26u);  /* T-0126: 1 + 25 (плоско) */
    CHECK(g.report.req == 52u); /* T-0071: (1 + 25) × 2 */
    CHECK(g.progress.requisitionPoints == 52u);
    CHECK(g.marine.sortiesDone == 1u);
    CHECK(g.marine.xp == 26u);
    CHECK(g.marine.activeActionType == WAH_ACTION_RESULT);
    CHECK(wah_achievement_has(&g.progress, 2u)); /* Холодный ствол */

    /* T-0132: «УСКОРЕНИЕ ×5» — вылазка 2 мин остаётся 120000 мс (радар ×1), XP ×5 */
    game_init(&g, 26u, 1000u);
    game_set_time_scale(&g, 5u, 1000u);
    CHECK(start_radar(&g, 2u));
    CHECK(g.radar.duration_ms == 120000u);
    CHECK(g.marine.actionEndEpoch == 1000u + 120u);
    add_blip(&g, WAH_BLIP_SINGLE, 0u, 30u, 0u);
    CHECK(wah_radar_press_b(&g) == 1);
    CHECK(g.radar.xp_frag == 5u); /* T-0126: 1×5 */
    wah_radar_advance(&g, 120000u);
    CHECK(g.report.valid == 1u);
    CHECK(g.report.xp == 130u); /* T-0126: 5 + 25×5 */

    /* T-0097 (доработка): XP зачистки плоский — 1-й и 6-й ранг дают одинаково.
     * T-0126: 5 фрагов: 5×1 + 25 = 30 XP на любом ранге. */
    {
        uint32_t xp_scout;
        uint32_t xp_dev;
        int i;

        game_init(&g, 28u, 1000u);
        CHECK(start_radar(&g, 2u));
        for (i = 0; i < 5; i++) {
            add_blip(&g, WAH_BLIP_SINGLE, 0u, 30u, 0u);
            CHECK(wah_radar_press_b(&g) == 1);
        }
        wah_radar_advance(&g, 120000u);
        xp_scout = g.report.xp;
        CHECK(xp_scout == 30u); /* T-0126: 5×1 + 25 */

        game_init(&g, 28u, 1000u);
        g.marine.rank = WAH_RANK_DEVASTATOR;
        g.marine.level = 6u;
        CHECK(start_radar(&g, 2u));
        for (i = 0; i < 5; i++) {
            add_blip(&g, WAH_BLIP_SINGLE, 0u, 30u, 0u);
            CHECK(wah_radar_press_b(&g) == 1);
        }
        wah_radar_advance(&g, 120000u);
        xp_dev = g.report.xp;
        CHECK(xp_dev == xp_scout); /* T-0097: не растёт с рангом */
    }

    /* Патриарх: 100 HP, 2 фазы, вентиляция, фаза 1 — удар −35% и отскок */
    game_init(&g, 27u, 1000u);
    g.marine.rank = WAH_RANK_SERGEANT;
    g.marine.level = 12u;
    g.marine.xp = 4800u;
    g.marine.armor = 100u;
    g.marine.hp = 100u;
    CHECK(start_radar(&g, 5u));
    CHECK(g.radar.rings == 4u);
    add_blip(&g, WAH_BLIP_PATRIARCH, 0u, 100u, 0u);
    CHECK(wah_radar_press_b(&g) == 1); /* крит 40 */
    CHECK(g.radar.blips[0].hp == 60u);
    CHECK(g.radar.blips[0].phase == 1u);
    CHECK(wah_radar_press_b(&g) == 1); /* ещё 40 → 20, фаза 2 */
    CHECK(g.radar.blips[0].hp == 20u);
    CHECK(g.radar.blips[0].phase == 2u);
    /* Фаза 2: «вентиляция» — пропуск 1 оборота, выход на среднем кольце */
    g.radar.blips[0].vent_used = 0u;
    g.radar.blips[0].venting = 0u;
    wah_combat_pass_event(&g, 0u);
    CHECK(g.radar.blips[0].venting == 1u);
    CHECK(g.radar.blips[0].lit == 0u);
    wah_combat_pass_event(&g, 0u);
    CHECK(g.radar.blips[0].venting == 0u);
    CHECK(g.radar.blips[0].ring == 1u);
    CHECK(g.radar.blips[0].lit == 1u);
    /* Добивание */
    g.radar.blips[0].lit_age_ms = 0u;
    CHECK(wah_radar_press_b(&g) == 1);
    CHECK(g.radar.blips[0].active == 0u);
    CHECK(g.radar.patriarch_killed == 1u);
    CHECK(wah_achievement_has(&g.progress, 4u)); /* Убийца Патриарха */

    /* Патриарх: удар по центру −35% AR/HP и отскок на внешнее кольцо */
    game_init(&g, 28u, 1000u);
    g.marine.rank = WAH_RANK_DEVASTATOR;
    g.marine.level = 3u;
    g.marine.armor = 100u;
    g.marine.hp = 100u;
    CHECK(start_radar(&g, 5u));
    add_blip(&g, WAH_BLIP_PATRIARCH, 3u, 100u, 0u);
    wah_combat_center_attack(&g, 0u);
    /* T-0106: ур.3 → maxAR/maxHP 104, прорыв −35% от максимума = 36 → 64. */
    CHECK(g.marine.armor == 64u);
    CHECK(g.marine.hp == 64u);
    CHECK(g.radar.blips[0].active == 1u);
    CHECK(g.radar.blips[0].ring == 0u);
    CHECK(g.marine.thirst == 17u); /* T-0117: +2 TH за прорыв */
    CHECK(g.marine.rage == 2u);    /* T-0117: +2 RG за прорыв */

    /* Патриарх появляется с отметки 04:30 5-минутной вылазки */
    game_init(&g, 29u, 1000u);
    g.marine.rank = WAH_RANK_SERGEANT;
    g.marine.level = 12u;
    g.marine.xp = 4800u;
    g.marine.armor = 100u;
    g.marine.hp = 100u;
    CHECK(start_radar(&g, 5u));
    g.radar.next_spawn_ms = 100000000u; /* без обычных блипов */
    g.radar.boss_at_ms = WAH_BOSS_SPAWN_BASE_MS;
    g.radar.boss_spawned = 0u;
    wah_radar_advance(&g, 269999u);
    CHECK(g.radar.boss_spawned == 0u);
    wah_radar_advance(&g, 1u);
    CHECK(g.radar.boss_spawned == 1u);
    {
        const wah_blip *boss = NULL;
        for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
            if (g.radar.blips[i].active && g.radar.blips[i].kind == WAH_BLIP_PATRIARCH) {
                boss = &g.radar.blips[i];
            }
        }
        CHECK(boss != NULL);
        CHECK(boss->hp == 100u);
        CHECK(boss->max_hp == 100u);
        CHECK(boss->phase == 1u);
    }


    /* T-0072: вампиризм Роты Смерти — успешное парирование +1 HP */
    game_init(&g, 66u, 1000u);
    g.marine.rank = WAH_RANK_DEATH_COMPANY;
    g.marine.level = 11u; /* T-0097: ур.11 — Штурмовик (парирование) */
    g.marine.hp = 50u;
    g.marine.armor = 100u;
    g.marine.rage = 100u;
    CHECK(start_radar(&g, 2u));
    add_blip(&g, WAH_BLIP_SINGLE, 2u, 30u, 0u);
    wah_combat_center_attack(&g, 0u);
    CHECK(g.radar.parry_active == 1u);
    CHECK(wah_radar_press_b(&g) == 3);
    CHECK(g.marine.hp == 52u); /* T-0075: парирование Роты +2 HP */

    /* T-0134 (отменяет исключение T-0129; поправка владельца 24.12): крестик и
     * огонь — только по цели в луче ВНЕ мили-зоны (T-0137: малое кольцо = мили-цели:
     * красный круг и [B]-мили, НЕ автоматически). Приоритет [B]: есть мили-цель —
     * мили-удар по ближайшей (без патронов/нагрева); нет — выстрел по крестику. */
    game_init(&g, 67u, 1000u);
    CHECK(start_radar(&g, 2u));
    g.radar.rings = 3u;
    memset(g.radar.blips, 0, sizeof(g.radar.blips));
    g.radar.blips[0].active = 1u;
    g.radar.blips[0].kind = WAH_BLIP_SINGLE;
    g.radar.blips[0].ring = 0u;      /* дальний в луче */
    g.radar.blips[0].angle = 0u;
    g.radar.blips[0].hp = 100u;
    g.radar.blips[0].max_hp = 100u;
    g.radar.blips[0].lit = 1u;
    g.radar.blips[0].next_move_ms = 100000000u;
    g.radar.blip_count = 1u;
    g.radar.beam_angle = 0u;
    CHECK(wah_combat_blip_in_beam(&g, &g.radar.blips[0]) == 1);
    CHECK(wah_combat_aim_target(&g) == 0);   /* крестик на дальней в луче */
    CHECK(wah_combat_melee_target(&g) == -1); /* ближних нет */
    g.radar.ammo = g.radar.ammo_max;
    g.radar.heat = 0u;
    CHECK(wah_radar_press_b(&g) >= 1);
    CHECK(g.radar.blips[0].hp < 100u);  /* выстрел бьёт дальнего в луче */
    /* добавляем ближнюю (малое кольцо, вне луча): мили-цель, приоритет у [B] */
    g.radar.blips[1].active = 1u;
    g.radar.blips[1].kind = WAH_BLIP_SINGLE;
    g.radar.blips[1].ring = 2u;
    g.radar.blips[1].angle = 180u;
    g.radar.blips[1].hp = 100u;
    g.radar.blips[1].max_hp = 100u;
    g.radar.blips[1].next_move_ms = 100000000u;
    g.radar.blip_count = 2u;
    CHECK(wah_radar_blip_point_blank(&g.radar, &g.radar.blips[1]) == 1u);
    CHECK(wah_combat_aim_target(&g) == 0);   /* крестик по-прежнему на дальней в луче */
    CHECK(wah_combat_melee_target(&g) == 1);
    {
        uint16_t hp0 = g.radar.blips[0].hp;
        uint16_t ammo0 = g.radar.ammo;
        uint16_t heat0 = g.radar.heat;

        CHECK(wah_radar_press_b(&g) == 2); /* мили-удар, не выстрел */
        CHECK(g.radar.blips[1].hp < 100u); /* ближняя ранена */
        CHECK(g.radar.blips[0].hp == hp0); /* дальняя цела */
        CHECK(g.radar.ammo == ammo0 && g.radar.heat == heat0);
    }
    /* ближняя в луче — всё равно мили-цель, не крестик: луч на ближнюю (180°),
     * дальняя в луче (угол 0) — при beam 180 не в секторе */
    g.radar.beam_angle = 180u;
    CHECK(wah_combat_blip_in_beam(&g, &g.radar.blips[1]) == 1);
    CHECK(wah_combat_aim_target(&g) == -1);
    CHECK(wah_combat_melee_target(&g) == 1);
    CHECK(wah_radar_press_b(&g) == 2);
    /* убиваем ближнюю — [B] уходит в стрельбу по крестику в луче */
    g.radar.blips[1].hp = 1u;
    CHECK(wah_radar_press_b(&g) == 2); /* добивает мили-ударом */
    CHECK(g.radar.blips[1].active == 0u);
    g.radar.beam_angle = 0u;
    g.radar.heat = 0u;
    g.radar.ammo = g.radar.ammo_max;
    g.radar.reload_until_ms = 0u;
    g.radar.blips[0].lit = 1u;
    g.radar.blips[0].lit_age_ms = 0u;
    CHECK(wah_combat_aim_target(&g) == 0 && wah_combat_melee_target(&g) == -1);
    {
        uint16_t hp0 = g.radar.blips[0].hp;

        CHECK(wah_radar_press_b(&g) >= 1);
        CHECK(g.radar.blips[0].hp < hp0);
        CHECK(g.radar.ammo == g.radar.ammo_max - 1u);
    }
    /* нет ни ближних, ни цели в луче — T-0149: выстрел в пустоту (патрон −1) */
    g.radar.beam_angle = 180u;
    g.radar.ammo = g.radar.ammo_max;
    CHECK(wah_combat_aim_target(&g) == -1 && wah_combat_melee_target(&g) == -1);
    CHECK(wah_radar_press_b(&g) == 0);
    CHECK(g.radar.ammo == g.radar.ammo_max - 1u);

    /* два ближних на малом кольце (ring 2, micro 0 и 2): крестика нет; [B] бьёт
     * ближайшую к центру (micro 2), после её гибели — следующую; патроны/нагрев целы */
    game_init(&g, 68u, 1000u);
    CHECK(start_radar(&g, 2u));
    g.radar.rings = 3u;
    memset(g.radar.blips, 0, sizeof(g.radar.blips));
    g.radar.blips[0].active = 1u;
    g.radar.blips[0].kind = WAH_BLIP_SINGLE;
    g.radar.blips[0].ring = 2u;
    g.radar.blips[0].micro = 0u;
    g.radar.blips[0].angle = 90u;
    g.radar.blips[0].hp = 100u;
    g.radar.blips[0].max_hp = 100u;
    g.radar.blips[0].next_move_ms = 100000000u;
    g.radar.blips[1].active = 1u;
    g.radar.blips[1].kind = WAH_BLIP_SINGLE;
    g.radar.blips[1].ring = 2u;
    g.radar.blips[1].micro = 2u;
    g.radar.blips[1].angle = 180u;
    g.radar.blips[1].hp = 100u;
    g.radar.blips[1].max_hp = 100u;
    g.radar.blips[1].next_move_ms = 100000000u;
    g.radar.blip_count = 2u;
    g.radar.beam_angle = 90u; /* луч на дальнюю из мили-целей — она не крестик */
    CHECK(wah_combat_aim_target(&g) == -1);
    CHECK(wah_combat_melee_target(&g) == 1); /* ближайшая к центру (micro 2) */
    g.radar.ammo = g.radar.ammo_max;
    g.radar.heat = 0u;
    CHECK(wah_radar_press_b(&g) == 2);
    CHECK(g.radar.blips[1].hp < 100u && g.radar.blips[0].hp == 100u);
    CHECK(g.radar.ammo == g.radar.ammo_max && g.radar.heat == 0u);
    g.radar.blips[1].hp = 1u;
    CHECK(wah_radar_press_b(&g) == 2);
    CHECK(g.radar.blips[1].active == 0u);
    CHECK(wah_combat_melee_target(&g) == 0); /* следующая — micro 0 */
    CHECK(wah_radar_press_b(&g) == 2);
    CHECK(g.radar.blips[0].hp < 100u && g.radar.heat == 0u);
    CHECK(g.radar.ammo == g.radar.ammo_max);

    return 0;
}
