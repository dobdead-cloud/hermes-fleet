#include "fsm.h"

#include <string.h>

#include "events.h"
#include "game.h"
#include "progression.h"
#include "radar.h"

const char *fsm_state_name(uint8_t st)
{
    switch (st) {
    case ST_BOOT:
        return "ST_BOOT";
    case ST_MAIN:
        return "ST_MAIN";
    case ST_MENU:
        return "ST_MENU";
    case ST_SUB:
        return "ST_SUB";
    case ST_MISSION_BRIEF:
        return "ST_MISSION_BRIEF";
    case ST_RADAR:
        return "ST_RADAR";
    case ST_AMBUSH:
        return "ST_AMBUSH";
    case ST_MINIGAME:
        return "ST_MINIGAME";
    case ST_BOSS:
        return "ST_BOSS";
    case ST_CARD:
        return "ST_CARD";
    case ST_ORDER:
        return "ST_ORDER";
    case ST_RESULT:
        return "ST_RESULT";
    case ST_RUBICON:
        return "ST_RUBICON";
    case ST_DEATH:
        return "ST_DEATH";
    case ST_MEMORIAL:
        return "ST_MEMORIAL";
    case ST_NEW_RECRUIT:
        return "ST_NEW_RECRUIT";
    case ST_SLEEP:
        return "ST_SLEEP";
    default:
        return "ST_?";
    }
}

const char *fsm_menu_item_name(uint8_t item)
{
    switch (item) {
    case WAH_MENU_ORDER:
        return "Приказ дня";
    case WAH_MENU_MISSION:
        return "Зачистка";
    case WAH_MENU_FEED:
        return "Кормить";
    case WAH_MENU_HEAL:
        return "Лечить";
    case WAH_MENU_ART:
        return "Искусство";
    case WAH_MENU_CHALICE:
        return "Красная чаша";
    case WAH_MENU_TRAIN:
        return "Тренировка";
    case WAH_MENU_UNIT_CARD:
        return "Карточка бойца";
    case WAH_MENU_RELIQUARY:
        return "Реликварий";
    case WAH_MENU_CHRONICLE:
        return "Хроника";
    case WAH_MENU_SETTINGS:
        return "Настройки";
    case WAH_MENU_BACK:
        return "Назад";
    default:
        return "?";
    }
}

void fsm_set_state(wah_game *g, uint8_t st)
{
    if (g == NULL || st >= ST_COUNT) {
        return;
    }
    g->state = st;
}

void fsm_sync_priorities(wah_game *g)
{
    if (g == NULL) {
        return;
    }
    if (g->pending_death) {
        g->state = ST_DEATH;
    } else if (g->fighter.pending_rubicon) {
        g->state = ST_RUBICON;
    }
}

void fsm_boot(wah_game *g, int has_save)
{
    if (g == NULL) {
        return;
    }
    if (!has_save) {
        g->state = ST_NEW_RECRUIT;
        return;
    }
    if (g->mission.status == WAH_MISSION_ACTIVE && !g->mission.result_applied) {
        g->state = ST_RADAR;
        return;
    }
    g->state = ST_MAIN;
    fsm_sync_priorities(g);
}

void fsm_to_main(wah_game *g)
{
    if (g == NULL) {
        return;
    }
    g->state = ST_MAIN;
    fsm_sync_priorities(g);
    if (g->state == ST_MAIN && g->order_pending && g->day_order_id == WAH_DAY_ORDER_NONE) {
        g->state = ST_ORDER;
    }
}

void fsm_open_menu(wah_game *g)
{
    if (g == NULL || g->state != ST_MAIN) {
        return;
    }
    g->state = ST_MENU;
    g->menu_cursor = 0;
    if (fsm_menu_visible_count(g) == 0u) {
        g->state = ST_MAIN;
    }
}

int fsm_menu_is_visible(const wah_game *g, uint8_t item)
{
    if (g == NULL || item >= WAH_MENU_COUNT) {
        return 0;
    }
    if (g->fighter.flag_black_rage) {
        /* Рота Смерти: остаются Зачистка, Реликварий, Хроника, Настройки, Назад. */
        return (item == WAH_MENU_MISSION || item == WAH_MENU_RELIQUARY ||
                item == WAH_MENU_CHRONICLE || item == WAH_MENU_SETTINGS ||
                item == WAH_MENU_BACK)
                   ? 1
                   : 0;
    }
    if (item == WAH_MENU_ORDER) {
        if (g->day_order_id < WAH_DAY_ORDERS_COUNT && g->order_day == g->day) {
            return 0; /* приказ на сегодня уже выдан */
        }
    }
    return 1;
}

uint16_t fsm_menu_visible_mask(const wah_game *g)
{
    uint16_t mask = 0;
    uint8_t i;

    if (g == NULL) {
        return 0;
    }
    for (i = 0; i < WAH_MENU_COUNT; i++) {
        if (fsm_menu_is_visible(g, i)) {
            mask = (uint16_t)(mask | (uint16_t)(1u << i));
        }
    }
    return mask;
}

uint8_t fsm_menu_visible_count(const wah_game *g)
{
    uint8_t i;
    uint8_t n = 0;

    if (g == NULL) {
        return 0;
    }
    for (i = 0; i < WAH_MENU_COUNT; i++) {
        if (fsm_menu_is_visible(g, i)) {
            n++;
        }
    }
    return n;
}

uint8_t fsm_menu_item_at(const wah_game *g, uint8_t visible_index)
{
    uint8_t i;
    uint8_t seen = 0;

    if (g == NULL) {
        return WAH_MENU_BACK;
    }
    for (i = 0; i < WAH_MENU_COUNT; i++) {
        if (fsm_menu_is_visible(g, i)) {
            if (seen == visible_index) {
                return i;
            }
            seen++;
        }
    }
    return WAH_MENU_BACK;
}

int fsm_menu_move(wah_game *g, int delta)
{
    int count;
    int cur;

    if (g == NULL) {
        return -1;
    }
    count = (int)fsm_menu_visible_count(g);
    if (count <= 0) {
        return -1;
    }
    cur = (int)g->menu_cursor;
    if (cur < 0 || cur >= count) {
        cur = 0;
    }
    cur = (cur + delta) % count;
    if (cur < 0) {
        cur += count;
    }
    g->menu_cursor = (uint8_t)cur;
    return cur;
}

uint8_t fsm_menu_current_item(const wah_game *g)
{
    if (g == NULL) {
        return WAH_MENU_BACK;
    }
    return fsm_menu_item_at(g, g->menu_cursor);
}

void fsm_enter_order(wah_game *g)
{
    if (g == NULL || g->fighter.flag_black_rage) {
        return;
    }
    g->state = ST_ORDER;
}

void fsm_enter_sub(wah_game *g)
{
    if (g == NULL) {
        return;
    }
    g->state = ST_SUB;
    g->sub_cursor = 0;
}

void fsm_enter_mission_brief(wah_game *g, uint8_t sector, uint8_t equipment, uint8_t duration_min)
{
    uint8_t idx;

    if (g == NULL || sector >= 6u || equipment >= 3u) {
        return;
    }
    idx = game_duration_index(duration_min);
    if (idx == 0xFFu) {
        return;
    }
    g->selected_sector = sector;
    g->selected_equipment = equipment;
    g->selected_duration_idx = idx;
    g->state = ST_MISSION_BRIEF;
}

int fsm_launch_mission(wah_game *g)
{
    uint8_t dur;

    if (g == NULL) {
        return -1;
    }
    if (g->state != ST_MISSION_BRIEF && g->state != ST_SUB) {
        return -1;
    }
    dur = game_duration_minutes(g->selected_duration_idx);
    if (dur == 0u) {
        return -2;
    }
    radar_start(g, g->selected_sector, g->selected_equipment, dur);
    return 0;
}

void fsm_radar_advance(wah_game *g, uint32_t ms)
{
    if (g == NULL || g->state != ST_RADAR) {
        return;
    }
    radar_advance(g, ms);
    if (g->state == ST_RADAR && g->mission.status == WAH_MISSION_ACTIVE &&
        g->mission.ambush_pending > 0u) {
        g->state = ST_AMBUSH;
    }
}

int fsm_radar_dozor(wah_game *g)
{
    if (g == NULL || g->state != ST_RADAR) {
        return -1;
    }
    return radar_press_dozor(g);
}

void fsm_radar_retreat(wah_game *g)
{
    if (g == NULL) {
        return;
    }
    if (g->state != ST_RADAR && g->state != ST_AMBUSH) {
        return;
    }
    radar_retreat(g);
}

void fsm_ambush_ack(wah_game *g)
{
    if (g == NULL || g->state != ST_AMBUSH) {
        return;
    }
    if (g->mission.ambush_pending > 0u) {
        g->mission.ambush_pending--;
    }
    if (g->pending_death) {
        g->state = ST_DEATH;
    } else if (g->fighter.pending_rubicon) {
        g->state = ST_RUBICON;
    } else if (g->mission.status == WAH_MISSION_ACTIVE) {
        g->state = ST_RADAR;
    } else if (g->state == ST_AMBUSH) {
        g->state = ST_RESULT;
    }
}

void fsm_result_ack(wah_game *g)
{
    if (g == NULL || g->state != ST_RESULT) {
        return;
    }
    fsm_to_main(g);
}

void fsm_death_ack(wah_game *g)
{
    if (g == NULL || g->state != ST_DEATH) {
        return;
    }
    g->state = ST_MEMORIAL;
}

void fsm_memorial_successor(wah_game *g)
{
    if (g == NULL || g->state != ST_MEMORIAL) {
        return;
    }
    g->state = ST_NEW_RECRUIT;
}

void fsm_confirm_recruit(wah_game *g, uint8_t skin)
{
    if (g == NULL || g->state != ST_NEW_RECRUIT) {
        return;
    }
    if (g->pending_death) {
        progression_successor(g, skin);
        return;
    }
    wah_fighter_init(&g->fighter, skin, &g->rng);
    g->pending_death = 0;
    g->death_cause = WAH_DEATH_CAUSE_NONE;
    g->day_order_id = WAH_DAY_ORDER_NONE;
    g->order_day = 0;
    g->order_pending = 1;
    events_offer_day_orders(g);
    g->state = ST_MAIN;
}

void fsm_sleep(wah_game *g)
{
    if (g == NULL || g->state != ST_MAIN) {
        return;
    }
    g->state = ST_SLEEP;
}

void fsm_wake(wah_game *g)
{
    if (g == NULL || g->state != ST_SLEEP) {
        return;
    }
    g->state = ST_MAIN;
}

int fsm_push_modal(wah_game *g, uint8_t state)
{
    if (g == NULL || g->modal_count >= WAH_MODAL_QUEUE_MAX) {
        return -1;
    }
    g->modal_queue[g->modal_count++] = state;
    return 0;
}

int fsm_pop_modal(wah_game *g)
{
    uint8_t st;
    uint8_t i;

    if (g == NULL || g->modal_count == 0u) {
        return 0;
    }
    st = g->modal_queue[0];
    for (i = 1; i < g->modal_count; i++) {
        g->modal_queue[i - 1] = g->modal_queue[i];
    }
    g->modal_count--;
    return (int)st;
}
