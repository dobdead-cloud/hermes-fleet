#include "fsm.h"

#include <stdio.h>
#include <string.h>

#include "curse.h"
#include "game.h"
#include "patrol.h"
#include "progression.h"
#include "radar.h"
#include "tick.h"

const char *fsm_state_name(uint8_t st)
{
    switch (st) {
    case ST_BOOT:
        return "BOOT";
    case ST_TITLE:
        return "TITLE";
    case ST_MAIN:
        return "MAIN";
    case ST_LIST:
        return "LIST";
    case ST_ORDER:
        return "ORDER";
    case ST_SORTIE:
        return "SORTIE";
    case ST_RESULT:
        return "RESULT";
    case ST_DEATH:
        return "DEATH";
    case ST_MEMORIAL:
        return "MEMORIAL";
    case ST_NEW_RECRUIT:
        return "NEW_RECRUIT";
    case ST_SLEEP:
        return "SLEEP";
    case ST_PATROL_AWAY:
        return "PATROL_AWAY";
    case ST_DEATH_COMPANY:
        return "DEATH_COMPANY";
    case ST_BURIAL:
        return "BURIAL";
    default:
        return "?";
    }
}

void fsm_set_state(wah_game *g, uint8_t st)
{
    if (g == NULL) {
        return;
    }
    g->state = st;
}

void fsm_boot(wah_game *g, int has_save)
{
    if (g == NULL) {
        return;
    }
    (void)has_save;
    /* Первое включение, перезагрузка по питанию и выход из Deep Sleep — всегда TITLE. */
    g->state = ST_TITLE;
}

void fsm_title_enter(wah_game *g)
{
    fsm_set_state(g, ST_TITLE);
}

int fsm_title_press_b(wah_game *g)
{
    uint8_t st;

    if (g == NULL) {
        return -1;
    }
    if (g->marine.activeActionType == WAH_ACTION_SORTIE) {
        st = ST_SORTIE;
    } else if (g->marine.activeActionType == WAH_ACTION_RESULT) {
        st = ST_RESULT;
    } else {
        st = ST_MAIN;
    }
    g->state = st;
    if (st == ST_MAIN) {
        /* T-0112: вход на баржу с заголовка — проверка Ярости (загруженный сейв). */
        (void)wah_curse_check_rage_online(g);
    }
    return (int)st;
}

int fsm_title_input(wah_game *g, uint8_t key)
{
    if (g == NULL) {
        return -1;
    }
    if (key == WAH_KEY_B) {
        return fsm_title_press_b(g);
    }
    /* [A]/[C] на экране заголовка заблокированы */
    return -1;
}

void fsm_to_main(wah_game *g)
{
    fsm_set_state(g, ST_MAIN);
    /* T-0112: возврат на баржу — Ярость 100 проверяется здесь, не в бою. */
    (void)wah_curse_check_rage_online(g);
}

void fsm_open_list(wah_game *g)
{
    fsm_set_state(g, ST_LIST);
}

void fsm_open_order(wah_game *g)
{
    fsm_set_state(g, ST_ORDER);
}

void fsm_sleep(wah_game *g, uint32_t nowEpoch)
{
    if (g == NULL) {
        return;
    }
    g->state = ST_SLEEP;
    g->sleepStartEpoch = nowEpoch;
    g->marine.lastUpdateEpoch = nowEpoch;
}

void fsm_wake(wah_game *g, uint32_t nowEpoch)
{
    if (g == NULL) {
        return;
    }
    wah_tick_advance_ex(g, nowEpoch, 1u, NULL);
    g->state = ST_TITLE;
}

static int duration_bit(uint8_t duration_min)
{
    if (duration_min == 2u) {
        return 0;
    }
    if (duration_min == 3u) {
        return 1;
    }
    if (duration_min == 5u) {
        return 2;
    }
    return -1;
}

int fsm_start_sortie(wah_game *g, uint8_t duration_min, uint32_t nowEpoch)
{
    int bit;
    uint8_t mask;

    if (g == NULL) {
        return -1;
    }
    bit = duration_bit(duration_min);
    if (bit < 0) {
        return -1;
    }
    mask = game_active_mask(g);
    if ((mask & (uint8_t)(1u << bit)) == 0u) {
        return -1;
    }
    if (g->marine.activeActionType != WAH_ACTION_NONE) {
        return -2;
    }
    wah_radar_start(g, duration_min, nowEpoch);
    g->state = ST_SORTIE;
    return 0;
}

int fsm_start_patrol(wah_game *g, uint8_t hours, uint32_t nowEpoch)
{
    int rc;

    if (g == NULL) {
        return -1;
    }
    rc = wah_patrol_start(g, hours, nowEpoch);
    if (rc != 0) {
        return rc;
    }
    g->state = ST_PATROL_AWAY;
    return 0;
}

void fsm_result_ack(wah_game *g)
{
    if (g == NULL) {
        return;
    }
    g->report.valid = 0u;
    g->report.relic = -1;
    if (g->marine.activeActionType == WAH_ACTION_RESULT) {
        g->marine.activeActionType = WAH_ACTION_NONE;
    }
    if (g->pendingDeath) {
        /* T-0071: после сводки погибшего — Мемориал, затем новобранец. */
        g->state = ST_MEMORIAL;
        return;
    }
    g->state = ST_MAIN;
    /* T-0112: после вылазки/миссии/патруля — проверка Ярости на барже.
     * экран Роты Смерти поднимется через pendingDcScreen. */
    (void)wah_curse_check_rage_online(g);
}

void fsm_death_ack(wah_game *g)
{
    if (g == NULL) {
        return;
    }
    if (g->pendingBurial) {
        fsm_set_state(g, ST_BURIAL);
        return;
    }
    if (g->report.valid) {
        fsm_set_state(g, ST_RESULT); /* T-0071: сначала сводка, потом Мемориал */
        return;
    }
    fsm_set_state(g, ST_MEMORIAL);
}

void fsm_burial_ack(wah_game *g)
{
    if (g == NULL) {
        return;
    }
    g->pendingBurial = 0u;
    if (g->report.valid) {
        fsm_set_state(g, ST_RESULT);
    } else {
        fsm_set_state(g, ST_MAIN);
    }
}

void fsm_dc_screen_ack(wah_game *g)
{
    if (g == NULL) {
        return;
    }
    g->pendingDcScreen = 0u;
    if (g->report.valid) {
        fsm_set_state(g, ST_RESULT);
    } else if (g->radar.status == WAH_RADAR_ACTIVE) {
        fsm_set_state(g, ST_SORTIE);
    } else {
        fsm_set_state(g, ST_MAIN);
    }
}

void fsm_memorial_successor(wah_game *g)
{
    fsm_set_state(g, ST_NEW_RECRUIT);
}

void fsm_new_recruit_ack(wah_game *g)
{
    if (g == NULL) {
        return;
    }
    g->newRecruit = 0u;
    g->pendingDeath = 0u;
    g->report.valid = 0u;
    g->marine.activeActionType = WAH_ACTION_NONE;
    g->state = ST_MAIN;
}

void fsm_sync_priorities(wah_game *g)
{
    if (g == NULL) {
        return;
    }
    if (g->state == ST_BOOT) {
        g->state = ST_TITLE;
    }
}

int fsm_indicator_x5(const wah_game *g)
{
    if (g == NULL) {
        return 0;
    }
    /* T-0132: маркер [X5] при включённом «УСКОРЕНИЕ ×5». */
    return g->progress.timeScale == 5u;
}

void fsm_title_status(const wah_game *g, char *out, size_t cap)
{
    if (out == NULL || cap == 0u) {
        return;
    }
    if (g == NULL || g->newRecruit || g->marine.name[0] == '\0') {
        snprintf(out, cap, "%s", "НОВЫЙ РЕКРУТ");
        return;
    }
    snprintf(out, cap, "%s · Ур. %u", g->marine.name, (unsigned)g->marine.level);
}
