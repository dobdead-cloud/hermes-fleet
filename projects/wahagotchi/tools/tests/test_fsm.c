#include <stdio.h>
#include <string.h>

#include "content.h"
#include "game.h"
#include "patrol.h"
#include "progression.h"
#include "radar.h"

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
    char status[64];
    int i;

    /* Имена состояний */
    for (i = 0; i < (int)ST_COUNT; i++) {
        CHECK(fsm_state_name((uint8_t)i) != NULL);
        CHECK(strcmp(fsm_state_name((uint8_t)i), "?") != 0);
    }
    CHECK(strcmp(fsm_state_name(ST_TITLE), "TITLE") == 0);
    CHECK(strcmp(fsm_state_name(ST_MAIN), "MAIN") == 0);
    CHECK(strcmp(fsm_state_name(ST_PATROL_AWAY), "PATROL_AWAY") == 0);
    CHECK(STATE_TITLE == ST_TITLE);
    CHECK(STATE_BARGE == ST_MAIN);

    /* Загрузка → STATE_TITLE */
    game_init(&g, 1u, 1000u);
    CHECK(g.state == ST_TITLE);
    g.state = ST_BOOT;
    fsm_boot(&g, 0);
    CHECK(g.state == ST_TITLE);
    g.state = ST_BOOT;
    fsm_boot(&g, 1);
    CHECK(g.state == ST_TITLE);

    /* [A]/[C] на заголовке заблокированы; [B] → рабочее состояние */
    CHECK(fsm_title_input(&g, WAH_KEY_A) == -1);
    CHECK(g.state == ST_TITLE);
    CHECK(fsm_title_input(&g, WAH_KEY_C) == -1);
    CHECK(g.state == ST_TITLE);
    CHECK(fsm_title_input(&g, WAH_KEY_B) == ST_MAIN);
    CHECK(g.state == ST_MAIN);
    CHECK(g.marine.level == 1u); /* ресурсы не тратятся */

    /* Короткое [B] при активной вылазке → ST_SORTIE */
    game_init(&g, 2u, 1000u);
    CHECK(fsm_start_sortie(&g, 2u, 1000u) == 0);
    CHECK(g.state == ST_SORTIE);
    CHECK(g.marine.activeActionType == WAH_ACTION_SORTIE);
    fsm_title_enter(&g);
    CHECK(g.state == ST_TITLE);
    CHECK(fsm_title_press_b(&g) == ST_SORTIE);
    CHECK(g.state == ST_SORTIE);

    /* Короткое [B] при идущем патруле → ST_MAIN (с таймером) */
    game_init(&g, 3u, 1000u);
    CHECK(fsm_start_patrol(&g, 1u, 1000u) == 0);
    CHECK(g.state == ST_PATROL_AWAY);
    CHECK(g.marine.activeActionType == WAH_ACTION_PATROL);
    fsm_title_enter(&g);
    CHECK(fsm_title_press_b(&g) == ST_MAIN);
    CHECK(g.state == ST_MAIN);
    /* пока идёт патруль — новая вылазка недоступна */
    CHECK(fsm_start_sortie(&g, 2u, 1000u) == -2);
    CHECK(fsm_start_patrol(&g, 1u, 1000u) == -2);

    /* Патруль завершился оффлайн → [B] с заголовка ведёт в отчёт */
    fsm_title_enter(&g);
    fsm_sleep(&g, 1000u);
    CHECK(g.state == ST_SLEEP);
    CHECK(g.marine.lastUpdateEpoch == 1000u);
    fsm_wake(&g, 1000u + 3601u);
    CHECK(g.state == ST_TITLE);
    CHECK(g.report.valid == 1u);
    CHECK(g.marine.activeActionType == WAH_ACTION_RESULT);
    CHECK(fsm_title_press_b(&g) == ST_RESULT);
    fsm_result_ack(&g);
    CHECK(g.state == ST_MAIN);
    CHECK(g.report.valid == 0u);
    CHECK(g.marine.activeActionType == WAH_ACTION_NONE);

    /* После любого сна — снова STATE_TITLE */
    fsm_to_main(&g);
    CHECK(g.state == ST_MAIN);
    fsm_sleep(&g, 5000u);
    CHECK(g.state == ST_SLEEP);
    fsm_wake(&g, 5100u);
    CHECK(g.state == ST_TITLE);

    /* Ограничения длительностей по рангу */
    /* T-0097: зачистка одна — 2 мин, без ограничений; 3/5 мин больше нет. */
    game_init(&g, 4u, 1000u);
    CHECK(fsm_start_sortie(&g, 5u, 1000u) == -1);
    CHECK(fsm_start_sortie(&g, 3u, 1000u) == -1);
    CHECK(fsm_start_sortie(&g, 2u, 1000u) == 0);
    game_init(&g, 5u, 1000u);
    g.marine.rank = WAH_RANK_DEVASTATOR;
    g.marine.level = 6u;
    CHECK(fsm_start_sortie(&g, 3u, 1000u) == -1);
    CHECK(fsm_start_sortie(&g, 2u, 1000u) == 0);
    game_init(&g, 6u, 1000u);
    g.marine.rank = WAH_RANK_SERGEANT;
    g.marine.level = 21u;
    CHECK(fsm_start_sortie(&g, 5u, 1000u) == -1);
    CHECK(fsm_start_sortie(&g, 2u, 1000u) == 0);
    CHECK(g.radar.rings == 3u);
    CHECK(g.radar.duration_ms == 120000u);

    /* Цепочка смерти: MEMORIAL → NEW_RECRUIT → MAIN */
    fsm_death_ack(&g);
    CHECK(g.state == ST_MEMORIAL);
    fsm_memorial_successor(&g);
    CHECK(g.state == ST_NEW_RECRUIT);
    g.newRecruit = 1u;
    fsm_new_recruit_ack(&g);
    CHECK(g.state == ST_MAIN);
    CHECK(g.newRecruit == 0u);
    CHECK(g.pendingDeath == 0u);

    /* Строка статуса на заголовке */
    game_init(&g, 7u, 1000u);
    fsm_title_status(&g, status, sizeof(status));
    CHECK(strstr(status, g.marine.name) != NULL);
    CHECK(strstr(status, "Ур. 1") != NULL);
    g.newRecruit = 1u;
    fsm_title_status(&g, status, sizeof(status));
    CHECK(strcmp(status, "НОВЫЙ РЕКРУТ") == 0);

    /* Условие индикатора [X5] и переключение timeScale (T-0132: 1 ↔ 5) */
    CHECK(fsm_indicator_x5(&g) == 0);
    game_set_time_scale(&g, 5u, 9000u);
    CHECK(fsm_indicator_x5(&g) == 1);
    CHECK(g.marine.lastUpdateEpoch == 9000u);
    game_set_time_scale(&g, 1u, 9500u);
    CHECK(fsm_indicator_x5(&g) == 0);

    /* sync_priorities: BOOT → TITLE */
    g.state = ST_BOOT;
    fsm_sync_priorities(&g);
    CHECK(g.state == ST_TITLE);

    return 0;
}
