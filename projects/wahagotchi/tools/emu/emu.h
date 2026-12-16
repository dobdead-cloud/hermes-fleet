#ifndef WAH_EMU_H
#define WAH_EMU_H

#include <stdint.h>

#include "fsm.h"
#include "game.h"
#include "model.h"
#include "progression.h"
#include "radar.h"

#define EMU_W 240
#define EMU_H 240
#define EMU_SCALE 3
#define EMU_FPS 30

#define EMU_CARD_LINES 5
#define EMU_CARD_TEXT 96
#define EMU_CARD_CHOICES 3
#define EMU_CARD_CHOICE_TEXT 48

typedef enum {
    EMU_BTN_VOLM = 0,
    EMU_BTN_VOLP = 1,
    EMU_BTN_BOOT = 2,
    EMU_BTN_COUNT = 3
} EmuButton;

typedef enum {
    EMU_SUB_NONE = 0,
    EMU_SUB_SECTOR,
    EMU_SUB_EQUIPMENT,
    EMU_SUB_DURATION,
    EMU_SUB_TRAIN,
    EMU_SUB_UNIT_CARD,
    EMU_SUB_RELIQUARY,
    EMU_SUB_CHRONICLE,
    EMU_SUB_SETTINGS
} EmuSubMode;

typedef enum {
    EMU_SET_SOUND = 0,
    EMU_SET_BRIGHTNESS,
    EMU_SET_SCREEN_SLEEP,
    EMU_SET_TICK_RATE,
    EMU_SET_RESET,
    EMU_SET_COUNT
} EmuSettingItem;

typedef enum {
    EMU_CARD_ACT_NONE = 0,
    EMU_CARD_ACT_RESET_CONFIRM = 1
} EmuCardAction;

typedef struct {
    char title[EMU_CARD_TEXT];
    char lines[EMU_CARD_LINES][EMU_CARD_TEXT];
    int line_count;
    char choices[EMU_CARD_CHOICES][EMU_CARD_CHOICE_TEXT];
    int choice_count;
    int cursor;
    int action;
} EmuCard;

typedef struct Emu {
    uint16_t fb[EMU_W * EMU_H];
    wah_game g;
    int has_save;
    int no_save;
    char save_path[512];

    /* Экранные подсостояния (не входят в сейв ядра). */
    int sub_mode;
    int sub_cursor;
    int sub_scroll;
    int chron_tab;
    int settings_cursor;
    int setting_sound;
    int setting_brightness_idx;
    int setting_screen_sleep;
    int setting_tick_rate_idx;
    double tick_rate;      /* игровых минут в реальную секунду */
    int new_recruit_cursor;
    int brief_duration_idx;
    int order_cursor;
    int rubicon_cursor;
    int memorial_cursor;
    int menu_scroll;
    int radar_confirm;
    int confirm_cursor;
    int last_blip_id;
    int flash_blip_id;
    int battery_pct;       /* заряд батареи 0..100 (по умолчанию 100; на железе — BSP) */
    EmuCard card;
    int card_active;
    int pending_dc_card;
    int dc_seen;

    /* Время и анимации (мс, виртуальное в самотесте). */
    double now_ms;
    double boot_start_ms;
    double state_start_ms;
    double ambush_start_ms;
    double last_activity_ms;
    double blip_flash_until_ms;
    double toast_until_ms;
    char toast[EMU_CARD_TEXT];
    double tick_acc;
    double radar_acc_ms;
    double radar_speed;    /* 1.0 — реальное время; >1 — ускорение самотеста */
    int dim_radar;

    /* Три кнопки: VOL-, VOL+, BOOT. */
    struct {
        int down;
        double down_ms;
        double next_repeat_ms;
        int long_fired;
        int suppress;
    } btn[EMU_BTN_COUNT];

    int boot_done;
    unsigned long frames;
} Emu;

void emu_init(Emu *e, uint64_t seed, const char *save_path, int fresh);
void emu_finish_boot(Emu *e);
void emu_update(Emu *e, double dt_ms);
void emu_button_down(Emu *e, int button);
void emu_button_up(Emu *e, int button);
int emu_save(Emu *e);
void emu_reset_progress(Emu *e, uint64_t seed);
void emu_show_card(Emu *e, const char *title, const char *const *lines, int line_count,
                   const char *const *choices, int choice_count, int action);
void emu_to_main(Emu *e);
void emu_render(Emu *e);

/* Отрисовка/утилиты (emu_render.c). */
int emu_utf8_chars(const char *s);
void emu_wrap_text(const char *src, int width_chars, char out[][EMU_CARD_TEXT],
                   int max_lines, int *out_lines);
int emu_career_stage_name(const wah_fighter *f, char *out, int cap);
int emu_death_cause_name(uint8_t cause, char *out, int cap);
void emu_save_bmp(const Emu *e, const char *path);

#endif /* WAH_EMU_H */
