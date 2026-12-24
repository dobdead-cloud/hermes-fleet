/* T-0131: отзыв автономного патруля (1–3 ч) — награды 0, штрафы как при
 * эвакуации: TH +5 (ЭВАК), RG +3 (ЭВАК), HP = min(текущее, 20% maxHP);
 * таймер снят, отчёт-сводка «ТЯЖЁЛОЕ РАНЕНИЕ — ЭВАКУИРОВАН», после сводки
 * боец свободен и снова может в патруль/вылазку. */
#include <stdio.h>
#include <string.h>

#include "content.h"
#include "curse.h"
#include "fsm.h"
#include "game.h"
#include "model.h"
#include "patrol.h"
#include "progression.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            return 1;                                                        \
        }                                                                    \
    } while (0)

int main(void)
{
    wah_game g;
    uint16_t maxhp;
    uint16_t cap;
    uint32_t req0;
    uint32_t xp0;
    uint32_t kills0;
    uint32_t sorties0;
    uint32_t now = 5000u;

    /* 1. Отзыв 1-ч патруля: награды 0, штрафы эвакуации, HP срезан до 20%. */
    game_init(&g, 77u, 1000u);
    g.marine.hp = 80u;
    g.marine.armor = 50u;
    g.marine.thirst = 20u;
    g.marine.rage = 10u;
    g.progress.requisitionPoints = 7u;
    g.marine.xp = 0u;
    g.marine.killsTotal = 0u;
    g.marine.sortiesDone = 0u;
    CHECK(wah_patrol_cancel(&g) == -1); /* нет активного патруля */
    CHECK(wah_patrol_start(&g, 1u, now) == 0);
    CHECK(g.marine.activeActionType == WAH_ACTION_PATROL);
    req0 = g.progress.requisitionPoints;
    xp0 = g.marine.xp;
    kills0 = g.marine.killsTotal;
    sorties0 = g.marine.sortiesDone;
    maxhp = wah_max_hp(&g.progress, &g.marine);
    cap = (uint16_t)(maxhp * WAH_PATROL_CANCEL_HP_PCT / 100u);
    if (maxhp > 0u && cap == 0u) {
        cap = 1u;
    }
    CHECK(cap == 20u); /* Скаут 1 ур. — maxHP 100 */
    CHECK(wah_patrol_cancel(&g) == 0);
    CHECK(wah_patrol_cancel(&g) == -1); /* повторно — уже не активен */
    CHECK(g.marine.activeActionType == WAH_ACTION_RESULT);
    CHECK(g.marine.actionParam == 0u);
    CHECK(g.marine.actionEndEpoch == g.marine.lastUpdateEpoch);
    CHECK(g.marine.thirst == 25u);
    CHECK(g.marine.rage == 13u);
    CHECK(wah_curse_th_src_centi(&g, WAH_CURSE_SRC_EVAC) == 500);
    CHECK(wah_curse_rg_src(&g, WAH_CURSE_SRC_EVAC) == 3);
    CHECK(g.marine.hp == 20u && g.marine.hp <= cap);
    CHECK(g.progress.requisitionPoints == req0);
    CHECK(g.marine.xp == xp0);
    CHECK(g.marine.killsTotal == kills0);
    CHECK(g.marine.sortiesDone == sorties0);
    CHECK(g.report.valid == 1u);
    CHECK(g.report.kind == WAH_REPORT_PATROL_CANCEL);
    CHECK(g.report.evac == 1u);
    CHECK(g.report.died == 0u);
    CHECK(g.report.duration_h == 1u);
    CHECK(g.report.kills == 0u && g.report.missed == 0u);
    CHECK(g.report.ar_dmg == 0u && g.report.hp_dmg == 0u);
    CHECK(g.report.xp == 0u && g.report.req == 0u);
    CHECK(g.report.relic == -1);

    /* После сводки боец свободен и снова может в патруль / вылазку. */
    g.state = ST_RESULT;
    fsm_result_ack(&g);
    CHECK(g.marine.activeActionType == WAH_ACTION_NONE);
    CHECK(g.state == ST_MAIN);
    CHECK(fsm_start_patrol(&g, 1u, now + 10u) == 0);
    CHECK(wah_patrol_cancel(&g) == 0);
    g.state = ST_RESULT;
    fsm_result_ack(&g);
    CHECK(g.marine.activeActionType == WAH_ACTION_NONE);
    CHECK(fsm_start_sortie(&g, 2u, now + 20u) == 0);
    CHECK(g.marine.activeActionType == WAH_ACTION_SORTIE);

    /* 2. HP ниже потолка не поднимается: min(10, 20) = 10. */
    game_init(&g, 78u, 1000u);
    g.marine.hp = 10u;
    g.marine.thirst = 0u;
    g.marine.rage = 0u;
    CHECK(wah_patrol_start(&g, 1u, now) == 0);
    CHECK(wah_patrol_cancel(&g) == 0);
    CHECK(g.marine.hp == 10u);
    CHECK(g.marine.thirst == 5u);
    CHECK(g.marine.rage == 3u);
    fsm_result_ack(&g);
    CHECK(g.marine.activeActionType == WAH_ACTION_NONE);

    /* 3. 2-ч патруль (Опустошитель): счётчик часов в сводке, таймер снят. */
    game_init(&g, 79u, 1000u);
    g.marine.rank = WAH_RANK_DEVASTATOR;
    g.marine.hp = 90u;
    g.marine.level = 5u;
    CHECK(wah_patrol_start(&g, 2u, now) == 0);
    CHECK(g.marine.actionEndEpoch > now);
    maxhp = wah_max_hp(&g.progress, &g.marine);
    cap = (uint16_t)(maxhp * WAH_PATROL_CANCEL_HP_PCT / 100u);
    if (maxhp > 0u && cap == 0u) {
        cap = 1u;
    }
    CHECK(wah_patrol_cancel(&g) == 0);
    CHECK(g.report.duration_h == 2u);
    CHECK(g.marine.actionEndEpoch == g.marine.lastUpdateEpoch);
    CHECK(g.marine.hp == cap);

    return 0;
}
