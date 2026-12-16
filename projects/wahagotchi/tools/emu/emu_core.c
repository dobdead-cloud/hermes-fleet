#include "emu.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "combat.h"
#include "content.h"
#include "core.h"
#include "curse.h"
#include "events.h"
#include "save.h"
#include "tick.h"

static const double EMU_TICK_RATES[3] = { 1.0 / 60.0, 1.0, 10.0 };

static int iwrap(int v, int n)
{
    if (n <= 0) {
        return 0;
    }
    v %= n;
    if (v < 0) {
        v += n;
    }
    return v;
}

static int iclamp(int v, int lo, int hi)
{
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

static void copy_str(char *dst, size_t cap, const char *src)
{
    if (cap == 0u) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, cap, "%s", src);
}

static void set_toast(Emu *e, const char *msg)
{
    copy_str(e->toast, sizeof(e->toast), msg);
    e->toast_until_ms = e->now_ms + 900.0;
}

static int state_is_tickable(uint8_t st)
{
    switch (st) {
    case ST_SLEEP:
    case ST_BOOT:
    case ST_DEATH:
    case ST_MEMORIAL:
    case ST_NEW_RECRUIT:
    case ST_RUBICON:
        return 0;
    default:
        return 1;
    }
}

int emu_save(Emu *e)
{
    uint8_t buf[WAH_SAVE_BLOB_MAX];
    size_t sz;
    FILE *fp;

    if (e == NULL || e->no_save || e->save_path[0] == '\0') {
        return -1;
    }
    sz = save_serialize(&e->g, buf, sizeof(buf));
    if (sz == 0u) {
        return -1;
    }
    fp = fopen(e->save_path, "wb");
    if (fp == NULL) {
        return -1;
    }
    if (fwrite(buf, 1u, sz, fp) != sz) {
        fclose(fp);
        return -1;
    }
    fclose(fp);
    return 0;
}

void emu_finish_boot(Emu *e)
{
    if (e == NULL || e->boot_done) {
        return;
    }
    fsm_boot(&e->g, e->has_save);
    e->boot_done = 1;
    e->state_start_ms = e->now_ms;
    e->sub_mode = EMU_SUB_NONE;
    e->radar_confirm = 0;
    e->card_active = 0;
    e->new_recruit_cursor = 0;
    e->radar_acc_ms = 0.0;
    e->last_activity_ms = e->now_ms;
    e->dim_radar = 0;
    if (e->g.state == ST_RADAR) {
        e->last_blip_id = (int)e->g.mission.blips_spawned;
        if (e->g.mission.blip_active) {
            e->last_blip_id = (int)e->g.mission.blips_spawned;
        }
    }
    if (e->g.state == ST_MAIN || e->g.state == ST_RADAR || e->g.state == ST_DEATH ||
        e->g.state == ST_RUBICON) {
        e->dc_seen = e->g.fighter.flag_black_rage ? 1 : 0;
    }
}

void emu_init(Emu *e, uint64_t seed, const char *save_path, int fresh)
{
    uint8_t buf[WAH_SAVE_BLOB_MAX];
    size_t len = 0u;
    FILE *fp = NULL;

    if (e == NULL) {
        return;
    }
    memset(e, 0, sizeof(*e));
    e->no_save = (save_path == NULL) ? 1 : 0;
    if (save_path != NULL) {
        copy_str(e->save_path, sizeof(e->save_path), save_path);
    }
    e->setting_sound = 1;
    e->setting_brightness_idx = 0;
    e->setting_screen_sleep = 1;
    e->setting_tick_rate_idx = 1;
    e->tick_rate = EMU_TICK_RATES[1];
    e->battery_pct = 100;
    e->radar_speed = 1.0;
    e->brief_duration_idx = 0;
    e->last_blip_id = 0;
    e->flash_blip_id = -1;
    e->now_ms = 0.0;
    e->boot_start_ms = 0.0;
    e->last_activity_ms = 0.0;

    if (!fresh && save_path != NULL && save_path[0] != '\0') {
        fp = fopen(save_path, "rb");
        if (fp != NULL) {
            len = fread(buf, 1u, sizeof(buf), fp);
            fclose(fp);
            if (len > 0u && save_deserialize(&e->g, buf, len) == 0) {
                e->has_save = 1;
            } else {
                e->has_save = 0;
            }
        }
    }
    if (!e->has_save) {
        game_init(&e->g, seed, WAH_SKIN_BLOOD_ANGELS);
    }
    e->g.state = ST_BOOT;
    e->boot_done = 0;
    e->dc_seen = e->g.fighter.flag_black_rage ? 1 : 0;
}

void emu_reset_progress(Emu *e, uint64_t seed)
{
    if (e == NULL) {
        return;
    }
    if (!e->no_save && e->save_path[0] != '\0') {
        (void)remove(e->save_path);
    }
    game_init(&e->g, seed, WAH_SKIN_BLOOD_ANGELS);
    e->has_save = 0;
    e->g.state = ST_NEW_RECRUIT;
    e->pending_dc_card = 0;
    e->dc_seen = 0;
    e->card_active = 0;
    e->sub_mode = EMU_SUB_NONE;
    e->radar_confirm = 0;
    e->new_recruit_cursor = 0;
    e->sub_cursor = 0;
    e->sub_scroll = 0;
    e->state_start_ms = e->now_ms;
}

void emu_show_card(Emu *e, const char *title, const char *const *lines, int line_count,
                   const char *const *choices, int choice_count, int action)
{
    int i;

    if (e == NULL) {
        return;
    }
    memset(&e->card, 0, sizeof(e->card));
    copy_str(e->card.title, sizeof(e->card.title), title);
    if (lines != NULL) {
        if (line_count > EMU_CARD_LINES) {
            line_count = EMU_CARD_LINES;
        }
        for (i = 0; i < line_count; i++) {
            copy_str(e->card.lines[i], sizeof(e->card.lines[i]), lines[i]);
        }
        e->card.line_count = line_count;
    }
    if (choices != NULL) {
        if (choice_count > EMU_CARD_CHOICES) {
            choice_count = EMU_CARD_CHOICES;
        }
        for (i = 0; i < choice_count; i++) {
            copy_str(e->card.choices[i], sizeof(e->card.choices[i]), choices[i]);
        }
        e->card.choice_count = choice_count;
    }
    e->card.cursor = 0;
    e->card.action = action;
    e->card_active = 1;
    e->g.state = ST_CARD;
    e->state_start_ms = e->now_ms;
}

void emu_to_main(Emu *e)
{
    if (e == NULL) {
        return;
    }
    fsm_to_main(&e->g);
    if (e->g.fighter.flag_black_rage && e->g.state == ST_ORDER) {
        /* Рота Смерти не слушает приказов. */
        e->g.state = ST_MAIN;
    }
    e->card_active = 0;
    e->radar_confirm = 0;
    e->sub_mode = EMU_SUB_NONE;
    e->state_start_ms = e->now_ms;
}

static void card_single(Emu *e, const char *title, const char *l1, const char *l2,
                        const char *l3)
{
    const char *lines[3];
    static const char *const choices[1] = { "ПРОДОЛЖИТЬ" };
    int n = 0;

    if (l1 != NULL) {
        lines[n++] = l1;
    }
    if (l2 != NULL) {
        lines[n++] = l2;
    }
    if (l3 != NULL) {
        lines[n++] = l3;
    }
    emu_show_card(e, title, lines, n, choices, 1, EMU_CARD_ACT_NONE);
}

static void action_card_feed(Emu *e, int rc)
{
    if (rc == 0) {
        card_single(e, "КОРМЛЕНИЕ", "БОЕЦ НАКОРМЛЕН.",
                    "+25 СЫТОСТИ, +12 ЭНЕРГИИ.", "РЕКВИЗИЦИЯ: -10.");
    } else if (rc == -2) {
        card_single(e, "КОРМЛЕНИЕ", "РОТА СМЕРТИ НЕ ПРИНИМАЕТ ПИЩУ.", NULL, NULL);
    } else {
        card_single(e, "КОРМЛЕНИЕ", "МАЛО РЕКВИЗИЦИИ. НУЖНО 10.", NULL, NULL);
    }
}

static void action_card_heal(Emu *e, int rc, uint8_t injuries_before)
{
    if (rc == 0) {
        if (injuries_before > 0u) {
            card_single(e, "АПОТЕКАРИЙ", "ТРАВМЫ ЗАЛЕЧЕНЫ.", "СЫТОСТЬ: +10.", NULL);
        } else {
            card_single(e, "АПОТЕКАРИЙ", "ОСМОТР ПРОЙДЕН.", "СЫТОСТЬ: +25.", NULL);
        }
    } else if (rc == -2) {
        card_single(e, "АПОТЕКАРИЙ", "РОТА СМЕРТИ НЕ ЛЕЧИТСЯ.", NULL, NULL);
    } else {
        card_single(e, "АПОТЕКАРИЙ", "МАЛО РЕКВИЗИЦИИ.", NULL, NULL);
    }
}

static void action_card_art(Emu *e, int rc)
{
    if (rc == 0) {
        card_single(e, "ИСКУССТВО", "ЖАЖДА: -20, ЯРОСТЬ: -10.",
                    "ТРАДИЦИЯ: +15, СНАРЯЖЕНИЕ: +12.", "ПРОШЁЛ ИГРОВОЙ ЧАС.");
    } else {
        card_single(e, "ИСКУССТВО", "РОТА СМЕРТИ НЕ ТВОРИТ.", NULL, NULL);
    }
}

static void action_card_chalice(Emu *e, int rc)
{
    if (rc == 0) {
        card_single(e, "КРАСНАЯ ЧАША", "РИТУАЛ СОВЕРШЁН.",
                    "ЯРОСТЬ: -25, ТРАДИЦИЯ: +10.", "СЛЕДУЮЩАЯ ЧАША - ЧЕРЕЗ СУТКИ.");
    } else if (rc == -2) {
        card_single(e, "КРАСНАЯ ЧАША", "РОТА СМЕРТИ НЕ ПЬЁТ ИЗ ЧАШИ.", NULL, NULL);
    } else {
        card_single(e, "КРАСНАЯ ЧАША", "ЧАША УЖЕ БЫЛА СЕГОДНЯ.", "ЖДИ СЛЕДУЮЩЕГО ДНЯ.", NULL);
    }
}

static void action_card_train(Emu *e, int rc, uint8_t stat)
{
    char line[EMU_CARD_TEXT];

    if (rc == 0) {
        snprintf(line, sizeof(line), "%s: +1, ЖАЖДА: +3, ЭНЕРГИЯ: -15.",
                 wah_stat_name(stat));
        card_single(e, "ТРЕНИРОВКА", "ОБЕТ ИСПОЛНЕН.", line, NULL);
    } else if (rc == -2) {
        card_single(e, "ТРЕНИРОВКА", "РОТА СМЕРТИ НЕ ТРЕНИРУЕТСЯ.", NULL, NULL);
    } else {
        card_single(e, "ТРЕНИРОВКА", "МАЛО ЭНЕРГИИ. НУЖНО 15.", NULL, NULL);
    }
}

static void show_dc_card(Emu *e)
{
    static const char *const lines[5] = {
        "КРАСНАЯ ЖАЖДА ПОГЛОТИЛА РАЗУМ.",
        "БРОНЯ ЧЕРНЕЕТ. КРЕСТЫ АЛЫ.",
        "БОЕЦ БОЛЬШЕ НЕ СЛЫШИТ ПРИКАЗОВ.",
        "КАЖДАЯ ВЫЛАЗКА МОЖЕТ СТАТЬ ПОСЛЕДНЕЙ.",
        "ПУТЬ НАЗАД ЗАКРЫТ."
    };
    static const char *const choices[2] = { "ПРИНЯТЬ ЯРОСТЬ", "МОЛЧАТЬ" };

    emu_show_card(e, "ЧЁРНАЯ ЯРОСТЬ", lines, 5, choices, 2, EMU_CARD_ACT_NONE);
}

static void menu_select(Emu *e)
{
    wah_game *g = &e->g;
    uint8_t item = fsm_menu_current_item(g);
    int rc;
    uint8_t injuries_before;

    switch (item) {
    case WAH_MENU_ORDER:
        if (fsm_menu_is_visible(g, item)) {
            e->order_cursor = 0;
            fsm_enter_order(g);
            e->state_start_ms = e->now_ms;
        }
        break;
    case WAH_MENU_MISSION:
        e->sub_mode = EMU_SUB_SECTOR;
        e->sub_cursor = (int)g->selected_sector;
        e->sub_scroll = 0;
        fsm_enter_sub(g);
        e->state_start_ms = e->now_ms;
        break;
    case WAH_MENU_FEED:
        rc = game_action_feed(g);
        action_card_feed(e, rc);
        break;
    case WAH_MENU_HEAL:
        injuries_before = g->fighter.injury_count;
        rc = game_action_heal(g);
        action_card_heal(e, rc, injuries_before);
        break;
    case WAH_MENU_ART:
        rc = game_action_art(g);
        action_card_art(e, rc);
        break;
    case WAH_MENU_CHALICE:
        rc = game_action_chalice(g);
        action_card_chalice(e, rc);
        break;
    case WAH_MENU_TRAIN:
        e->sub_mode = EMU_SUB_TRAIN;
        e->sub_cursor = 0;
        fsm_enter_sub(g);
        e->state_start_ms = e->now_ms;
        break;
    case WAH_MENU_UNIT_CARD:
        e->sub_mode = EMU_SUB_UNIT_CARD;
        e->sub_scroll = 0;
        e->sub_cursor = 0;
        fsm_enter_sub(g);
        e->state_start_ms = e->now_ms;
        break;
    case WAH_MENU_RELIQUARY:
        e->sub_mode = EMU_SUB_RELIQUARY;
        e->sub_scroll = 0;
        e->sub_cursor = 0;
        fsm_enter_sub(g);
        e->state_start_ms = e->now_ms;
        break;
    case WAH_MENU_CHRONICLE:
        e->sub_mode = EMU_SUB_CHRONICLE;
        e->sub_scroll = 0;
        e->sub_cursor = 0;
        e->chron_tab = 0;
        fsm_enter_sub(g);
        e->state_start_ms = e->now_ms;
        break;
    case WAH_MENU_SETTINGS:
        e->sub_mode = EMU_SUB_SETTINGS;
        e->settings_cursor = 0;
        e->sub_scroll = 0;
        e->sub_cursor = 0;
        fsm_enter_sub(g);
        e->state_start_ms = e->now_ms;
        break;
    case WAH_MENU_BACK:
    default:
        g->state = ST_MAIN;
        e->sub_mode = EMU_SUB_NONE;
        e->state_start_ms = e->now_ms;
        break;
    }
}

static void settings_apply(Emu *e)
{
    switch (e->settings_cursor) {
    case EMU_SET_SOUND:
        e->setting_sound = !e->setting_sound;
        set_toast(e, e->setting_sound ? "ЗВУК: ВКЛ" : "ЗВУК: ВЫКЛ");
        break;
    case EMU_SET_BRIGHTNESS:
        e->setting_brightness_idx = (e->setting_brightness_idx + 1) % 3;
        break;
    case EMU_SET_SCREEN_SLEEP:
        e->setting_screen_sleep = !e->setting_screen_sleep;
        break;
    case EMU_SET_TICK_RATE:
        e->setting_tick_rate_idx = (e->setting_tick_rate_idx + 1) % 3;
        e->tick_rate = EMU_TICK_RATES[e->setting_tick_rate_idx];
        break;
    case EMU_SET_RESET: {
        static const char *const lines[2] = {
            "СБРОСИТЬ БОЙЦА И ПРОГРЕСС?",
            "СЕЙВ БУДЕТ УДАЛЁН."
        };
        static const char *const choices[2] = { "ДА, СБРОСИТЬ", "НЕТ" };
        emu_show_card(e, "СБРОС", lines, 2, choices, 2, EMU_CARD_ACT_RESET_CONFIRM);
        break;
    }
    default:
        break;
    }
}

static void on_vol(Emu *e, int dir)
{
    wah_game *g = &e->g;
    int max;

    e->last_activity_ms = e->now_ms;
    e->dim_radar = 0;

    switch (g->state) {
    case ST_NEW_RECRUIT:
        e->new_recruit_cursor = iwrap(e->new_recruit_cursor + dir, WAH_SKIN_COUNT);
        break;
    case ST_MENU:
        (void)fsm_menu_move(g, dir);
        break;
    case ST_SUB:
        switch (e->sub_mode) {
        case EMU_SUB_SECTOR:
            e->sub_cursor = iwrap(e->sub_cursor + dir, 6);
            break;
        case EMU_SUB_EQUIPMENT:
            e->sub_cursor = iwrap(e->sub_cursor + dir, 3);
            break;
        case EMU_SUB_DURATION:
            e->sub_cursor = iwrap(e->sub_cursor + dir, 3);
            break;
        case EMU_SUB_TRAIN:
            e->sub_cursor = iwrap(e->sub_cursor + dir, WAH_STAT_COUNT);
            break;
        case EMU_SUB_UNIT_CARD:
            e->sub_scroll = iclamp(e->sub_scroll + dir, 0, 20);
            break;
        case EMU_SUB_RELIQUARY:
            max = (int)g->fighter.relic_count - 1;
            if (max < 0) {
                max = 0;
            }
            e->sub_scroll = iclamp(e->sub_scroll + dir, 0, max);
            break;
        case EMU_SUB_CHRONICLE:
            if (e->chron_tab == 0) {
                max = (int)g->chronicle_count - 8;
            } else {
                max = (int)WCH_ACHIEVEMENTS_COUNT - 8;
            }
            if (max < 0) {
                max = 0;
            }
            e->sub_scroll = iclamp(e->sub_scroll + dir, 0, max);
            break;
        case EMU_SUB_SETTINGS:
            e->settings_cursor = iwrap(e->settings_cursor + dir, EMU_SET_COUNT);
            break;
        default:
            break;
        }
        break;
    case ST_MISSION_BRIEF:
        e->brief_duration_idx = iwrap(e->brief_duration_idx + dir, 3);
        g->selected_duration_idx = (uint8_t)e->brief_duration_idx;
        break;
    case ST_ORDER:
        e->order_cursor = iwrap(e->order_cursor + dir, 3);
        break;
    case ST_RUBICON:
        e->rubicon_cursor = iwrap(e->rubicon_cursor + dir, 2);
        break;
    case ST_CARD:
        if (e->card.choice_count > 0) {
            e->card.cursor = iwrap(e->card.cursor + dir, e->card.choice_count);
        }
        break;
    case ST_RADAR:
        if (e->radar_confirm) {
            e->confirm_cursor = iwrap(e->confirm_cursor + dir, 2);
        }
        break;
    case ST_MEMORIAL:
        max = (int)g->memorial_count - 1;
        if (max < 0) {
            max = 0;
        }
        e->memorial_cursor = iclamp(e->memorial_cursor + dir, 0, max);
        break;
    default:
        break;
    }
}

static void on_boot_short(Emu *e)
{
    wah_game *g = &e->g;
    int rc;

    e->last_activity_ms = e->now_ms;
    e->dim_radar = 0;

    switch (g->state) {
    case ST_BOOT:
        emu_finish_boot(e);
        break;
    case ST_NEW_RECRUIT:
        fsm_confirm_recruit(g, (uint8_t)e->new_recruit_cursor);
        e->state_start_ms = e->now_ms;
        e->sub_mode = EMU_SUB_NONE;
        (void)emu_save(e);
        break;
    case ST_MAIN:
        fsm_open_menu(g);
        if (g->state == ST_MENU) {
            e->menu_scroll = 0;
            e->state_start_ms = e->now_ms;
        }
        break;
    case ST_MENU:
        menu_select(e);
        (void)emu_save(e);
        break;
    case ST_SUB:
        switch (e->sub_mode) {
        case EMU_SUB_SECTOR:
            g->selected_sector = (uint8_t)e->sub_cursor;
            e->sub_mode = EMU_SUB_EQUIPMENT;
            e->sub_cursor = (int)g->selected_equipment;
            break;
        case EMU_SUB_EQUIPMENT:
            g->selected_equipment = (uint8_t)e->sub_cursor;
            e->sub_mode = EMU_SUB_DURATION;
            e->sub_cursor = (int)g->selected_duration_idx;
            break;
        case EMU_SUB_DURATION: {
            uint8_t dur = game_duration_minutes((uint8_t)e->sub_cursor);
            if (dur != 0u) {
                fsm_enter_mission_brief(g, g->selected_sector, g->selected_equipment, dur);
                e->brief_duration_idx = e->sub_cursor;
                e->state_start_ms = e->now_ms;
            }
            break;
        }
        case EMU_SUB_TRAIN:
            rc = game_action_train(g, (uint8_t)e->sub_cursor);
            action_card_train(e, rc, (uint8_t)e->sub_cursor);
            break;
        case EMU_SUB_UNIT_CARD:
        case EMU_SUB_RELIQUARY:
            break;
        case EMU_SUB_CHRONICLE:
            e->chron_tab = 1 - e->chron_tab;
            e->sub_scroll = 0;
            break;
        case EMU_SUB_SETTINGS:
            settings_apply(e);
            break;
        default:
            break;
        }
        (void)emu_save(e);
        break;
    case ST_MISSION_BRIEF:
        g->selected_duration_idx = (uint8_t)e->brief_duration_idx;
        if (fsm_launch_mission(g) == 0) {
            e->radar_acc_ms = 0.0;
            e->last_activity_ms = e->now_ms;
            e->dim_radar = 0;
            e->radar_confirm = 0;
            e->last_blip_id = (int)g->mission.blips_spawned;
            e->flash_blip_id = -1;
            e->state_start_ms = e->now_ms;
            (void)emu_save(e);
        } else {
            set_toast(e, "НЕ УДАЛОСЬ НАЧАТЬ");
        }
        break;
    case ST_RADAR:
        if (e->radar_confirm) {
            if (e->confirm_cursor == 1) {
                e->radar_confirm = 0;
                fsm_radar_retreat(g);
                e->state_start_ms = e->now_ms;
                (void)emu_save(e);
            } else {
                e->radar_confirm = 0;
            }
        } else {
            rc = fsm_radar_dozor(g);
            if (rc == 1) {
                e->flash_blip_id = e->last_blip_id;
                e->blip_flash_until_ms = e->now_ms + 350.0;
                set_toast(e, "ДОЗОР!");
            } else if (rc == 0) {
                set_toast(e, "ПУСТОЙ ДОЗОР");
            }
            if (g->state != ST_RADAR) {
                e->state_start_ms = e->now_ms;
            }
            (void)emu_save(e);
        }
        break;
    case ST_CARD:
        if (e->card.choice_count > 0) {
            int choice = e->card.cursor;
            int action = e->card.action;
            e->card_active = 0;
            if (action == EMU_CARD_ACT_RESET_CONFIRM) {
                if (choice == 0) {
                    uint64_t seed = 0x57A6u ^ (uint64_t)(e->now_ms * 1000.0);
                    emu_reset_progress(e, seed);
                } else {
                    g->state = ST_SUB;
                    e->sub_mode = EMU_SUB_SETTINGS;
                    e->state_start_ms = e->now_ms;
                }
            } else {
                emu_to_main(e);
            }
            (void)emu_save(e);
        }
        break;
    case ST_ORDER:
        if (events_choose_day_order(g, (uint8_t)e->order_cursor) == 0) {
            emu_to_main(e);
            (void)emu_save(e);
        }
        break;
    case ST_RESULT:
        fsm_result_ack(g);
        if (g->fighter.flag_black_rage && g->state == ST_ORDER) {
            g->state = ST_MAIN;
        }
        e->card_active = 0;
        e->radar_confirm = 0;
        e->state_start_ms = e->now_ms;
        (void)emu_save(e);
        break;
    case ST_RUBICON:
        (void)progression_resolve_rubicon(g, (uint8_t)e->rubicon_cursor);
        e->state_start_ms = e->now_ms;
        (void)emu_save(e);
        break;
    case ST_DEATH:
        fsm_death_ack(g);
        e->memorial_cursor = 0;
        e->sub_scroll = 0;
        e->state_start_ms = e->now_ms;
        (void)emu_save(e);
        break;
    case ST_MEMORIAL:
        fsm_memorial_successor(g);
        e->new_recruit_cursor = 0;
        e->state_start_ms = e->now_ms;
        (void)emu_save(e);
        break;
    case ST_SLEEP:
    case ST_AMBUSH:
    case ST_MINIGAME:
    case ST_BOSS:
    default:
        break;
    }
}

static void on_boot_long(Emu *e)
{
    wah_game *g = &e->g;

    e->last_activity_ms = e->now_ms;
    e->dim_radar = 0;

    switch (g->state) {
    case ST_MAIN:
        fsm_sleep(g);
        e->state_start_ms = e->now_ms;
        break;
    case ST_MENU:
        g->state = ST_MAIN;
        e->state_start_ms = e->now_ms;
        break;
    case ST_SUB:
        g->state = ST_MENU;
        e->sub_mode = EMU_SUB_NONE;
        e->state_start_ms = e->now_ms;
        break;
    case ST_MISSION_BRIEF:
        fsm_enter_sub(g);
        e->sub_mode = EMU_SUB_DURATION;
        e->sub_cursor = e->brief_duration_idx;
        e->state_start_ms = e->now_ms;
        break;
    case ST_RADAR:
        if (e->radar_confirm) {
            e->radar_confirm = 0;
        } else {
            e->radar_confirm = 1;
            e->confirm_cursor = 0;
        }
        break;
    case ST_ORDER:
        g->state = ST_MAIN;
        e->state_start_ms = e->now_ms;
        break;
    case ST_MINIGAME:
    case ST_BOSS:
        emu_to_main(e);
        break;
    case ST_DEATH:
    case ST_MEMORIAL:
    case ST_RUBICON:
    case ST_NEW_RECRUIT:
    case ST_CARD:
    case ST_RESULT:
    case ST_AMBUSH:
    case ST_BOOT:
    case ST_SLEEP:
    default:
        break;
    }
}

void emu_button_down(Emu *e, int button)
{
    if (e == NULL || button < 0 || button >= EMU_BTN_COUNT) {
        return;
    }
    if (e->btn[button].down) {
        return;
    }
    e->last_activity_ms = e->now_ms;
    e->dim_radar = 0;
    e->btn[button].down = 1;
    e->btn[button].down_ms = e->now_ms;
    e->btn[button].next_repeat_ms = e->now_ms + 400.0;
    e->btn[button].long_fired = 0;
    e->btn[button].suppress = 0;

    if (e->g.state == ST_SLEEP) {
        fsm_wake(&e->g);
        e->state_start_ms = e->now_ms;
        e->btn[button].suppress = 1;
        e->btn[button].long_fired = 1;
        return;
    }
    if (e->g.state == ST_BOOT) {
        emu_finish_boot(e);
        e->btn[button].suppress = 1;
        e->btn[button].long_fired = 1;
        return;
    }
    if (button == EMU_BTN_VOLM) {
        on_vol(e, -1);
    } else if (button == EMU_BTN_VOLP) {
        on_vol(e, 1);
    }
}

void emu_button_up(Emu *e, int button)
{
    double dur;

    if (e == NULL || button < 0 || button >= EMU_BTN_COUNT) {
        return;
    }
    if (!e->btn[button].down) {
        return;
    }
    dur = e->now_ms - e->btn[button].down_ms;
    e->btn[button].down = 0;
    e->last_activity_ms = e->now_ms;
    if (e->btn[button].suppress) {
        e->btn[button].suppress = 0;
        return;
    }
    if (button == EMU_BTN_BOOT && !e->btn[button].long_fired) {
        if (dur >= 700.0) {
            on_boot_long(e);
        } else {
            on_boot_short(e);
        }
    }
}

void emu_update(Emu *e, double dt_ms)
{
    int b;
    int pending_minutes;

    if (e == NULL) {
        return;
    }
    if (dt_ms < 0.0) {
        dt_ms = 0.0;
    }
    e->now_ms += dt_ms;
    e->frames++;

    /* Удержание/автоповтор трёх кнопок. */
    for (b = 0; b < EMU_BTN_COUNT; b++) {
        if (!e->btn[b].down || e->btn[b].suppress) {
            continue;
        }
        if (b == EMU_BTN_BOOT) {
            if (!e->btn[b].long_fired && e->now_ms - e->btn[b].down_ms >= 700.0) {
                e->btn[b].long_fired = 1;
                on_boot_long(e);
            }
        } else {
            int guard = 0;
            while (e->now_ms >= e->btn[b].next_repeat_ms && guard++ < 40) {
                on_vol(e, b == EMU_BTN_VOLM ? -1 : 1);
                e->btn[b].next_repeat_ms += 120.0;
            }
        }
    }

    if (e->g.state == ST_BOOT) {
        if (e->now_ms - e->boot_start_ms >= 1200.0) {
            emu_finish_boot(e);
        }
        return;
    }

    if (e->g.state == ST_AMBUSH) {
        int skip = (e->btn[EMU_BTN_BOOT].down && !e->btn[EMU_BTN_BOOT].suppress &&
                    e->now_ms - e->btn[EMU_BTN_BOOT].down_ms >= 1000.0);
        if (e->now_ms - e->state_start_ms >= 1000.0 || skip) {
            fsm_ambush_ack(&e->g);
            e->btn[EMU_BTN_BOOT].suppress = e->btn[EMU_BTN_BOOT].down ? 1 : 0;
            e->state_start_ms = e->now_ms;
            e->radar_acc_ms = 0.0;
            if (e->g.state == ST_RADAR && e->g.mission.blip_active) {
                e->last_blip_id = (int)e->g.mission.blips_spawned;
            }
            (void)emu_save(e);
        }
    }

    /* Тик ядра: 1 игровая минута, идёт кроме экранов, где время стоит. */
    if (state_is_tickable(e->g.state)) {
        e->tick_acc += dt_ms * e->tick_rate / 1000.0;
        pending_minutes = (int)e->tick_acc;
        if (pending_minutes > 0) {
            e->tick_acc -= (double)pending_minutes;
            tick_advance(&e->g, (uint32_t)pending_minutes);
        }
    }

    if (e->g.fighter.flag_black_rage && !e->dc_seen) {
        e->dc_seen = 1;
        e->pending_dc_card = 1;
    }

    if (e->g.state == ST_RADAR && !e->radar_confirm) {
        double step_f = dt_ms * e->radar_speed;
        uint32_t step;

        e->radar_acc_ms += step_f;
        if (e->radar_acc_ms >= 1.0) {
            step = (uint32_t)e->radar_acc_ms;
            e->radar_acc_ms -= (double)step;
            fsm_radar_advance(&e->g, step);
            if (e->g.state != ST_RADAR) {
                if (e->g.state == ST_AMBUSH) {
                    e->ambush_start_ms = e->now_ms;
                }
                e->state_start_ms = e->now_ms;
                e->radar_confirm = 0;
                (void)emu_save(e);
            } else {
                if (e->g.mission.blip_active &&
                    (int)e->g.mission.blips_spawned != e->last_blip_id) {
                    e->last_blip_id = (int)e->g.mission.blips_spawned;
                    e->last_activity_ms = e->now_ms;
                    e->dim_radar = 0;
                }
                if (!e->dim_radar && e->now_ms - e->last_activity_ms >= 30000.0) {
                    e->dim_radar = 1;
                }
            }
        }
    }

    if (e->g.state == ST_MAIN && e->pending_dc_card && !e->card_active) {
        e->pending_dc_card = 0;
        show_dc_card(e);
    }
}
