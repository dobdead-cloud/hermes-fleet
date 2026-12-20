#ifndef WAH_FSM_H
#define WAH_FSM_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    ST_BOOT = 0,
    ST_TITLE,
    ST_MAIN,
    ST_LIST,
    ST_ORDER,
    ST_SORTIE,
    ST_RESULT,
    ST_DEATH,
    ST_MEMORIAL,
    ST_NEW_RECRUIT,
    ST_SLEEP,
    ST_PATROL_AWAY,
    ST_DEATH_COMPANY,   /* T-0072: экран перехода в Роту Смерти */
    ST_BURIAL,          /* T-0071: экран «Погребение в саркофаг» */
    ST_COUNT
} wah_fsm_state;

#define STATE_TITLE ST_TITLE
#define STATE_BARGE ST_MAIN
#define STATE_PATROL_AWAY ST_PATROL_AWAY

typedef enum {
    WAH_KEY_A = 0,
    WAH_KEY_B = 1,
    WAH_KEY_C = 2
} wah_key;

struct wah_game;

const char *fsm_state_name(uint8_t st);
void fsm_set_state(struct wah_game *g, uint8_t st);
void fsm_boot(struct wah_game *g, int has_save);
void fsm_title_enter(struct wah_game *g);
int fsm_title_press_b(struct wah_game *g);
int fsm_title_input(struct wah_game *g, uint8_t key);
void fsm_to_main(struct wah_game *g);
void fsm_open_list(struct wah_game *g);
void fsm_open_order(struct wah_game *g);
void fsm_sleep(struct wah_game *g, uint32_t nowEpoch);
void fsm_wake(struct wah_game *g, uint32_t nowEpoch);
int fsm_start_sortie(struct wah_game *g, uint8_t duration_min, uint32_t nowEpoch);
int fsm_start_patrol(struct wah_game *g, uint8_t hours, uint32_t nowEpoch);
void fsm_result_ack(struct wah_game *g);
void fsm_death_ack(struct wah_game *g);
void fsm_burial_ack(struct wah_game *g);
void fsm_dc_screen_ack(struct wah_game *g);
void fsm_memorial_successor(struct wah_game *g);
void fsm_new_recruit_ack(struct wah_game *g);
void fsm_sync_priorities(struct wah_game *g);
int fsm_indicator_60x(const struct wah_game *g);
void fsm_title_status(const struct wah_game *g, char *out, size_t cap);

#endif /* WAH_FSM_H */
