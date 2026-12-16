#ifndef WAH_FSM_H
#define WAH_FSM_H

#include <stdint.h>

#define WAH_MODAL_QUEUE_MAX 3

typedef enum {
    ST_BOOT = 0,
    ST_MAIN,
    ST_MENU,
    ST_SUB,
    ST_MISSION_BRIEF,
    ST_RADAR,
    ST_AMBUSH,
    ST_MINIGAME,
    ST_BOSS,
    ST_CARD,
    ST_ORDER,
    ST_RESULT,
    ST_RUBICON,
    ST_DEATH,
    ST_MEMORIAL,
    ST_NEW_RECRUIT,
    ST_SLEEP,
    ST_COUNT
} wah_fsm_state;

typedef enum {
    WAH_MENU_ORDER = 0,
    WAH_MENU_MISSION,
    WAH_MENU_FEED,
    WAH_MENU_HEAL,
    WAH_MENU_ART,
    WAH_MENU_CHALICE,
    WAH_MENU_TRAIN,
    WAH_MENU_UNIT_CARD,
    WAH_MENU_RELIQUARY,
    WAH_MENU_CHRONICLE,
    WAH_MENU_SETTINGS,
    WAH_MENU_BACK,
    WAH_MENU_COUNT
} wah_menu_item;

struct wah_game;

const char *fsm_state_name(uint8_t st);
const char *fsm_menu_item_name(uint8_t item);
void fsm_set_state(struct wah_game *g, uint8_t st);
void fsm_boot(struct wah_game *g, int has_save);
void fsm_sync_priorities(struct wah_game *g);
void fsm_to_main(struct wah_game *g);
void fsm_open_menu(struct wah_game *g);
int fsm_menu_is_visible(const struct wah_game *g, uint8_t item);
uint16_t fsm_menu_visible_mask(const struct wah_game *g);
uint8_t fsm_menu_visible_count(const struct wah_game *g);
uint8_t fsm_menu_item_at(const struct wah_game *g, uint8_t visible_index);
int fsm_menu_move(struct wah_game *g, int delta);
uint8_t fsm_menu_current_item(const struct wah_game *g);
void fsm_enter_order(struct wah_game *g);
void fsm_enter_sub(struct wah_game *g);
void fsm_enter_mission_brief(struct wah_game *g, uint8_t sector, uint8_t equipment, uint8_t duration_min);
int fsm_launch_mission(struct wah_game *g);
void fsm_radar_advance(struct wah_game *g, uint32_t ms);
int fsm_radar_dozor(struct wah_game *g);
void fsm_radar_retreat(struct wah_game *g);
void fsm_ambush_ack(struct wah_game *g);
void fsm_result_ack(struct wah_game *g);
void fsm_death_ack(struct wah_game *g);
void fsm_memorial_successor(struct wah_game *g);
void fsm_confirm_recruit(struct wah_game *g, uint8_t skin);
void fsm_sleep(struct wah_game *g);
void fsm_wake(struct wah_game *g);
int fsm_push_modal(struct wah_game *g, uint8_t state);
int fsm_pop_modal(struct wah_game *g);

#endif /* WAH_FSM_H */
