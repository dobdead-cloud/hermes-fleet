#include <math.h>
#include <SDL.h>
#include "emu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "combat.h"
#include "content.h"
#include "events.h"
#include "core.h"
#include "curse.h"
#include "patrol.h"
#include "save.h"
#include "tick.h"
#include "maps_embed.h"
#include "sound.h"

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

void emu_toast(Emu *e, const char *msg)
{
    if (e == NULL) {
        return;
    }
    copy_str(e->toast, sizeof(e->toast), msg);
    e->toast_until_ms = e->now_ms + 1500.0;
}

void emu_flash(Emu *e, const char *text, uint16_t color, double ms)
{
    if (e == NULL) {
        return;
    }
    copy_str(e->flash_text, sizeof(e->flash_text), text);
    e->flash_color = color;
    e->flash_until_ms = e->now_ms + ms;
}

/* ==== T-0058: заставка «ВЫСАДКА» (дроп-под) перед стартом миссии ==== */

int emu_splash_active(const Emu *e)
{
    return (e != NULL && e->splash_active) ? 1 : 0;
}

double emu_splash_elapsed_ms(const Emu *e)
{
    if (e == NULL || !e->splash_active) {
        return 0.0;
    }
    return e->now_ms - e->splash_start_ms;
}

/* 0 — заставки нет; 1 — вход сверху; 2 — центр/искры; 3 — вспышка/затухание. */
int emu_splash_phase(const Emu *e)
{
    double t;

    if (e == NULL || !e->splash_active) {
        return 0;
    }
    t = e->now_ms - e->splash_start_ms;
    if (t < EMU_SPLASH_PHASE2_MS) {
        return 1;
    }
    if (t < EMU_SPLASH_PHASE3_MS) {
        return 2;
    }
    if (t < EMU_SPLASH_MS) {
        return 3;
    }
    return 0;
}

/* Подтверждение в модалке 2/7: не стартуем миссию сразу, а показываем заставку.
 * Ядро (таймеры/голод/жажда/патруль/сейв) до конца заставки не тикает. */
static void splash_begin(Emu *e, int is_patrol, int val)
{
    if (e == NULL) {
        return;
    }
    e->splash_active = 1;
    e->splash_done = 0;
    e->splash_is_patrol = is_patrol ? 1 : 0;
    e->splash_val = val;
    e->splash_start_ms = e->now_ms;
    e->splash_start_count = 0u;
    e->flash_until_ms = 0.0;
    e->flash_text[0] = '\0';
}

/* Завершение заставки (авто по таймеру или [B]-скип): ровно один fsm_start_*. */
static void splash_finish(Emu *e)
{
    int rc;
    int is_patrol;
    int lvl0;
    int rk0;
    int th0;
    int rg0;

    if (e == NULL || !e->splash_active || e->splash_done) {
        return;
    }
    e->splash_done = 1;
    is_patrol = e->splash_is_patrol;
    lvl0 = (int)e->g.marine.level;
    rk0 = (int)e->g.marine.rank;
    th0 = (int)e->g.marine.thirst;
    rg0 = (int)e->g.marine.rage;
    if (is_patrol) {
        rc = fsm_start_patrol(&e->g, (uint8_t)e->splash_val, e->epoch);
    } else {
        rc = fsm_start_sortie(&e->g, (uint8_t)e->splash_val, e->epoch);
    }
    if (rc == 0) {
        e->splash_start_count++;
        e->dirty = 1;
        e->mission_tracked = 1; /* T-0079b: снимок до вылазки — для «УРОВЕНЬ +1» */
        e->mission_level0 = lvl0;
        e->mission_rank0 = rk0;
        e->mission_th0 = th0; /* T-0079a: прирост TH/RG в сводке */
        e->mission_rg0 = rg0;
        if (!is_patrol) {
            /* T-0104: магазин радара — по стволу из СБОРа (основной, иначе
             * пистолет; нет ни того, ни другого — только ближний бой). */
            int wid = -1;
            if (e->loadout.w[WAH_LSLOT_MAIN] != WAH_LOADOUT_NONE) {
                wid = (int)e->loadout.w[WAH_LSLOT_MAIN];
            } else if (e->loadout.w[WAH_LSLOT_PISTOL] != WAH_LOADOUT_NONE) {
                wid = (int)e->loadout.w[WAH_LSLOT_PISTOL];
            }
            wah_combat_radar_loadout(&e->g, wid);
            /* T-0134 (доп. 24.12): ближний ствол из СБОРа — урон/задержка авто-мили. */
            wah_combat_radar_melee_loadout(&e->g, (int)e->loadout.w[WAH_LSLOT_MELEE]);
            e->page = EMU_PAGE_SORTIE;
        }
    } else if (rc == -2) {
        emu_toast(e, "БОЕЦ ЗАНЯТ");
    } else {
        emu_toast(e, "НЕДОСТУПНО");
    }
    e->splash_active = 0;
}

static void splash_update(Emu *e)
{
    if (e == NULL || !e->splash_active) {
        return;
    }
    if (e->now_ms - e->splash_start_ms >= EMU_SPLASH_MS) {
        splash_finish(e);
    }
}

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

static void select_death_phrase(Emu *e, uint8_t band)
{
    int base;
    int n;

    if (band >= 2u) {
        base = 14;
        n = 6;
    } else if (band == 1u) {
        base = 7;
        n = 7;
    } else {
        base = 0;
        n = 7;
    }
    e->death_phrase_idx = base + (int)(e->death_phrase_seq[band] % (unsigned)n);
    e->death_phrase_seq[band]++;
}

static void sync_after_core(Emu *e)
{
    if (e == NULL) {
        return;
    }
    if (e->g.pendingDcScreen) {
        if (e->g.state != ST_DEATH_COMPANY && e->g.state != ST_DEATH &&
            e->g.state != ST_BURIAL && e->g.state != ST_RESULT) {
            if (e->g.state != ST_DEATH_COMPANY) {
                e->dc_phrase_idx = (int)(e->dc_phrase_seq % 10u);
                e->dc_phrase_seq++;
                fsm_set_state(&e->g, ST_DEATH_COMPANY);
            }
            return;
        }
    }
    if (e->g.pendingDeath || e->g.pendingBurial) {
        if (e->g.state != ST_DEATH && e->g.state != ST_BURIAL &&
            e->g.state != ST_RESULT && e->g.state != ST_MEMORIAL &&
            e->g.state != ST_NEW_RECRUIT) {
            select_death_phrase(e, e->g.deathScreenBand);
            fsm_set_state(&e->g, ST_DEATH);
            return;
        }
        if (e->g.state == ST_DEATH) {
            return;
        }
    }
    if (e->g.report.valid && e->g.marine.activeActionType == WAH_ACTION_RESULT) {
        if (e->g.state == ST_SORTIE || e->g.state == ST_PATROL_AWAY) {
            fsm_set_state(&e->g, ST_RESULT);
        } else if (e->g.state == ST_MAIN || e->g.state == ST_LIST ||
                   e->g.state == ST_ORDER) {
            if (e->g.report.kind == WAH_REPORT_PATROL) {
                fsm_set_state(&e->g, ST_RESULT);
            }
        }
    }
    if (e->g.state == ST_SORTIE && e->g.radar.status != WAH_RADAR_ACTIVE &&
        !e->g.report.valid && !e->g.pendingDeath && !e->g.pendingBurial) {
        fsm_to_main(&e->g);
    }
}

/* T-0130: навигация — глубина «раздел / внутри».
 * Верхний уровень: ST_MAIN любой страницы (раздел меню). Подэкран: ST_LIST
 * (списки ВЫСАДКИ/миссии/ритуал/Досье/Реликварий/Хроника/Когитатор), бриф,
 * СБОР и список миссий кампании. */
int emu_nav_sub(const Emu *e)
{
    if (e == NULL) {
        return WAH_NAV_SUB_NONE;
    }
    if (e->mission_brief_active) {
        return WAH_NAV_SUB_BRIEF;
    }
    if (e->loadout_active) {
        return WAH_NAV_SUB_LOADOUT;
    }
    if (e->mission_menu_active) {
        return WAH_NAV_SUB_SORTIE_MISSIONS;
    }
    if (e->g.state != ST_LIST) {
        return WAH_NAV_SUB_NONE;
    }
    switch (e->page) {
    case EMU_PAGE_BRIDGE:
        return e->dossier_open ? WAH_NAV_SUB_DOSSIER : WAH_NAV_SUB_NONE;
    case EMU_PAGE_SORTIE:
        if (e->sortie_screen == 0) {
            return WAH_NAV_SUB_SORTIE_LIST;
        }
        if (e->sortie_screen == 2) {
            return WAH_NAV_SUB_SORTIE_MISSIONS;
        }
        return (e->sortie_mode == 0) ? WAH_NAV_SUB_SORTIE_RAID : WAH_NAV_SUB_SORTIE_PATROL;
    case EMU_PAGE_RITUAL:
        return WAH_NAV_SUB_RITUAL_SELECT;
    case EMU_PAGE_RELIQUARY:
        return WAH_NAV_SUB_RELIQUARY;
    case EMU_PAGE_CHRONICLE:
        return WAH_NAV_SUB_CHRONICLE;
    case EMU_PAGE_COGITATOR:
        return WAH_NAV_SUB_COGITATOR;
    default:
        return WAH_NAV_SUB_NONE;
    }
}

int emu_nav_depth(const Emu *e)
{
    return (emu_nav_sub(e) != WAH_NAV_SUB_NONE) ? 1 : 0;
}

int emu_nav_crumb(const Emu *e, char *out, size_t cap)
{
    int sub = emu_nav_sub(e);

    if (out != NULL && cap > 0u) {
        out[0] = '\0';
    }
    if (sub == WAH_NAV_SUB_NONE) {
        return 0;
    }
    wah_nav_crumbs(sub, out, cap);
    return 1;
}

/* T-0130: короткая шторка перехода (вход в подэкран / выход назад). */
int emu_nav_anim_active(const Emu *e)
{
    if (e == NULL || e->nav_anim_dir == 0) {
        return 0;
    }
    if (e->nav_prev_depth != emu_nav_depth(e)) {
        return 0; /* глубина сменилась без кадра — шторка стартует в emu_update */
    }
    return ((e->now_ms - e->nav_anim_start_ms) < EMU_NAV_ANIM_MS) ? 1 : 0;
}

int emu_save(Emu *e)
{
    uint8_t buf[WAH_SAVE_BLOB_MAX];
    size_t sz;
    FILE *fp;

    if (e == NULL) {
        return -1;
    }
    if (e->no_save || e->save_path[0] == '\0') {
        e->dirty = 0;
        return 0;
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
    e->had_save = 1;
    e->dirty = 0;
    e->last_save_ms = e->now_ms;
    return 0;
}

void emu_reset_progress(Emu *e)
{
    if (e == NULL) {
        return;
    }
    if (!e->no_save && e->save_path[0] != '\0') {
        (void)remove(e->save_path);
    }
    game_init(&e->g, e->seed, 0u);
    e->g.progress.dailyQuestType =
        (uint8_t)wah_rng_bounded(&e->g.rng, (uint32_t)WCH_DAY_ORDERS_COUNT);
    e->g.state = ST_TITLE;
    e->had_save = 0;
    e->epoch = 0u;
    e->epoch_acc_ms = 0.0;
    e->page = 0;
    e->sortie_cursor = 0;
    e->ritual_cursor = 0;
    e->ritual_card = 0;
    e->ritual_apoth_hp = 10;
    e->ritual_repair_ar = 10;
    e->dmg_flash_until_ms = 0.0;
    e->dmg_flashes = 0u;
    e->prev_battle_mob_hits = 0u;
    e->bite_until_ms = 0.0;
    e->mission_menu_active = 0;
    e->mission_cursor = 0;
    e->ritual_quick_kind = 0;
    e->ritual_quick_until_ms = 0.0;
    e->ritual_prayer_hours = 6;
    e->ritual_was_art = 0;
    e->trial_active = 0;
    e->trial_kind = 0;
    e->trial_hits = 0;
    e->trial_start_ms = 0.0;
    e->relic_tab = 0;
    e->relic_cursor = 0;
    e->chron_tab = 0;
    e->chron_scroll = 0;
    e->dossier_scroll = 0;
    e->cog_cursor = 0;
    e->cog_confirm = 0;
    e->patrol_cancel_confirm = 0;
    e->dossier_open = 0;
    e->nav_prev_depth = 0;
    e->nav_anim_dir = 0;
    e->nav_anim_start_ms = 0.0;
    e->memorial_cursor = 0;
    e->splash_active = 0;
    e->splash_done = 0;
    e->splash_is_patrol = 0;
    e->splash_val = 0;
    e->splash_start_ms = 0.0;
    e->splash_start_count = 0u;
    e->dirty = 0;
}

/* T-0139: фиксированный seed миссии (--selftest); 0 — от часов. */
static uint32_t g_mission_seed_override = 0u;

void emu_mission_seed_override(uint32_t seed)
{
    g_mission_seed_override = seed;
}

void emu_init(Emu *e, uint64_t seed, const char *save_path, int fresh)
{
    int loaded = 0;
    uint32_t now = 0u;

    if (e == NULL) {
        return;
    }
    memset(e, 0, sizeof(*e));
    e->seed = seed;
    e->mission_seed = g_mission_seed_override; /* T-0139: 0 — от часов */
    e->ritual_prayer_hours = 6; /* T-0119: Молитва по умолчанию 6 ч */
    e->time_mult = 1.0;
    e->sound_on = 1;
    e->no_save = (save_path == NULL || save_path[0] == '\0');
    if (!e->no_save) {
        copy_str(e->save_path, sizeof(e->save_path), save_path);
        if (fresh) {
            (void)remove(e->save_path);
        }
    }
    if (!e->no_save && !fresh) {
        FILE *fp = fopen(e->save_path, "rb");
        if (fp != NULL) {
            uint8_t buf[WAH_SAVE_BLOB_MAX + 16];
            size_t n = fread(buf, 1u, sizeof(buf), fp);
            fclose(fp);
            if (n > 0u) {
                if (save_deserialize(&e->g, buf, n) == 0) {
                    loaded = 1;
                    now = e->g.marine.lastUpdateEpoch;
                }
            }
        }
    }
    if (!loaded) {
        game_init(&e->g, seed, 0u);
        e->g.progress.dailyQuestType =
            (uint8_t)wah_rng_bounded(&e->g.rng, (uint32_t)WCH_DAY_ORDERS_COUNT);
        now = 0u;
    }
    e->had_save = loaded;
    e->epoch = now;
    e->epoch_acc_ms = 0.0;
    e->g.state = ST_BOOT;
    e->boot_ms = 0.0;
}

void emu_finish_boot(Emu *e)
{
    if (e == NULL) {
        return;
    }
    fsm_boot(&e->g, e->had_save);
    e->boot_ms = 0.0;
    e->last_state = e->g.state;
}

/* T-0097: зачистка одна — 2 мин, без ограничений; три поисковых патруля. */
int emu_sortie_choice_count(void)
{
    return 4;
}

int emu_sortie_choice_get(const Emu *e, int idx, EmuSortieOpt *out)
{
    int i;

    if (e == NULL || out == NULL || idx < 0 || idx >= 4) {
        return 0;
    }
    if (idx == 0) {
        out->is_patrol = 0;
        out->val = 2;
        out->available = ((game_active_mask(&e->g) & 1u) != 0u) ? 1 : 0;
        copy_str(out->label, sizeof(out->label), "ЗАТОПЛЕННЫЕ ТРЮМЫ");
    } else {
        i = idx - 1;
        out->is_patrol = 1;
        out->val = i + 1;
        out->available = ((game_patrol_mask(&e->g) & (uint8_t)(1u << i)) != 0u) ? 1 : 0;
        if (i == 0) copy_str(out->label, sizeof(out->label), "ЭВАКУАЦИЯ");
        else if (i == 1) copy_str(out->label, sizeof(out->label), "ШЁПОТ УЛЬЯ");
        else copy_str(out->label, sizeof(out->label), "РЕЛИКВАРИЙ");
    }
    return 1;
}

static int sortie_mode_base(int mode) { return (mode == 0) ? 0 : 1; }
static int sortie_mode_n(int mode) { return (mode == 0) ? 1 : 3; }

int emu_sortie_next_available(const Emu *e, int cur, int delta)
{
    int n = emu_sortie_choice_count();
    int idx;
    int k;
    EmuSortieOpt opt;

    if (n <= 0) {
        return 0;
    }
    if (cur < 0 || cur >= n) {
        idx = (delta >= 0) ? (n - 1) : 0;
    } else {
        idx = cur;
    }
    if (delta == 0) {
        delta = 1;
    }
    for (k = 0; k < n; k++) {
        idx = iwrap(idx + delta, n);
        if (emu_sortie_choice_get(e, idx, &opt) && opt.available) {
            return idx;
        }
    }
    return (cur >= 0 && cur < n) ? cur : 0;
}

/* T-0079b: два экрана ВЫСАДКИ — режим (3 миссии зачистки / 3 поисковые) и миссии. */
int emu_sortie_mode_available(const Emu *e, int mode)
{
    int i;
    EmuSortieOpt opt;
    int base;
    int n;

    if (e == NULL || mode < 0 || mode > 1) {
        return 0;
    }
    base = sortie_mode_base(mode);
    n = sortie_mode_n(mode);
    for (i = 0; i < n; i++) {
        if (emu_sortie_choice_get(e, base + i, &opt) && opt.available) {
            return 1;
        }
    }
    return 0;
}

int emu_sortie_next_in_mode(const Emu *e, int mode, int cur, int delta)
{
    int base;
    int n;
    int k;
    int idx;
    EmuSortieOpt opt;

    if (e == NULL || mode < 0 || mode > 1) {
        return cur;
    }
    base = sortie_mode_base(mode);
    n = sortie_mode_n(mode);
    if (delta == 0) {
        delta = 1;
    }
    if (cur < base || cur >= base + n) {
        idx = (delta >= 0) ? (base - 1) : (base + n);
    } else {
        idx = cur;
    }
    for (k = 0; k < n; k++) {
        idx = base + iwrap(idx - base + delta, n);
        if (emu_sortie_choice_get(e, idx, &opt) && opt.available) {
            return idx;
        }
    }
    return (cur >= base && cur < base + n) ? cur : base;
}

int emu_sortie_option_count(const Emu *e)
{
    int n = 0;
    int i;
    EmuSortieOpt opt;

    if (e == NULL) {
        return 0;
    }
    for (i = 0; i < emu_sortie_choice_count(); i++) {
        if (emu_sortie_choice_get(e, i, &opt) && opt.available) {
            n++;
        }
    }
    return n;
}

int emu_sortie_option_get(const Emu *e, int idx, EmuSortieOpt *out)
{
    int n = 0;
    int i;
    EmuSortieOpt opt;

    if (e == NULL || out == NULL || idx < 0) {
        return 0;
    }
    for (i = 0; i < emu_sortie_choice_count(); i++) {
        if (!emu_sortie_choice_get(e, i, &opt) || !opt.available) {
            continue;
        }
        if (n == idx) {
            *out = opt;
            return 1;
        }
        n++;
    }
    return 0;
}

int emu_ritual_active_kind(const Emu *e)
{
    if (e == NULL) {
        return 0;
    }
    if (e->ritual_quick_kind >= 1 && e->ritual_quick_kind <= 3) {
        return e->ritual_quick_kind;
    }
    if (e->g.marine.activeActionType == WAH_ACTION_RITUAL_ART) {
        return 4;
    }
    return 0;
}

/* T-0102: состояние подсказки блока в ближнем бою/засаде:
 * 0 — нет, 1 — ЖДИ ОКНО, 2 — ЖМИ [B]! (окно 0.8 с, T-0113), 3 — УКУС (после окна). */
int emu_melee_hint_state(const Emu *e)
{
    if (e == NULL || !e->map_active) {
        return 0;
    }
    if (e->battle.parry_active) {
        return 2;
    }
    if (e->now_ms < e->bite_until_ms) {
        return 3;
    }
    if (wah_battle_adjacent(&e->mission, (int)e->walk.x, (int)e->walk.y)) {
        return 1;
    }
    return 0;
}

double emu_ritual_remaining_ms(const Emu *e)
{
    int kind;

    if (e == NULL) {
        return 0.0;
    }
    kind = emu_ritual_active_kind(e);
    if (kind == 0) {
        return 0.0;
    }
    if (kind <= 3) {
        double rem = e->ritual_quick_until_ms - e->now_ms;
        if (rem < 0.0) {
            rem = 0.0;
        }
        return rem * (double)game_time_scale(&e->g); /* T-0102: игровое время */
    }
    {
        uint32_t end = e->g.marine.actionEndEpoch;
        uint32_t now = e->epoch;
        uint32_t sec = (end > now) ? (end - now) : 0u;
        return (double)sec * 1000.0;
    }
}

/* T-0103 (доп. 23.12): пока идёт процедура (апотекарион/ремонт/чаша/молитва)
 * активности закрыты. Функция без побочных эффектов: 1 — боец занят,
 * out = «ЗАНЯТ: АПОТЕКАРИОН (01:25)» с текущим остатком (тикает при каждом
 * обращении), 0 — свободен. */
int emu_busy_line(const Emu *e, char *out, size_t cap)
{
    static const char *const BUSY_NAMES[5] = {
        "", "РЕМОНТ", "АПОТЕКАРИОН", "КРАСНАЯ ЧАША", "МОЛИТВА"
    };
    int act;
    double rem;
    int sec;

    if (out != NULL && cap > 0u) {
        out[0] = '\0';
    }
    if (e == NULL) {
        return 0;
    }
    act = emu_ritual_active_kind(e);
    if (act < 1 || act > 4) {
        return 0;
    }
    if (out == NULL || cap == 0u) {
        return 1;
    }
    rem = emu_ritual_remaining_ms(e);
    if (rem < 0.0) {
        rem = 0.0;
    }
    sec = (int)((rem + 999.0) / 1000.0);
    if (sec >= 3600) {
        /* T-0119: Молитва 6/12 ч — часы, а не «(360:00)». */
        snprintf(out, cap, "ЗАНЯТ: %s (%d:%02d:%02d)", BUSY_NAMES[act], sec / 3600,
                 (sec % 3600) / 60, sec % 60);
    } else {
        snprintf(out, cap, "ЗАНЯТ: %s (%02d:%02d)", BUSY_NAMES[act], sec / 60, sec % 60);
    }
    return 1;
}

/* T-0103 (доп. 23.12): попытка начать активность во время процедуры —
 * тост «ЗАНЯТ: <имя> (ММ:СС)»; 1 — заблокировано, 0 — можно. */
static int emu_busy_toast(Emu *e)
{
    char buf[48];

    if (!emu_busy_line(e, buf, sizeof(buf))) {
        return 0;
    }
    emu_toast(e, buf);
    return 1;
}

/* T-0079d: ритуал-испытание на 3 импульса (Чаша kind=3, Молитва kind=4).
 * Полоса 0..1, маркер идёт слева направо за 800 мс; зона у каждого импульса
 * своя (RNG 0.15..0.85, полуширина 0.12). [B] в зоне — попадание; импульс,
 * который прошёл без нажатия, — промах. 3 импульса = 2.4 с. */
int emu_ritual_trial_active(const Emu *e)
{
    return (e != NULL) ? (e->trial_active != 0) : 0;
}

int emu_ritual_trial_kind(const Emu *e)
{
    return (e != NULL && e->trial_active) ? e->trial_kind : 0;
}

int emu_ritual_trial_hits(const Emu *e)
{
    return (e != NULL && e->trial_active) ? e->trial_hits : 0;
}

int emu_ritual_trial_impulse(const Emu *e)
{
    int imp;

    if (e == NULL || !e->trial_active) {
        return -1;
    }
    imp = (int)((e->now_ms - e->trial_start_ms) / EMU_TRIAL_IMPULSE_MS);
    if (imp < 0) {
        imp = 0;
    }
    if (imp >= EMU_TRIAL_IMPULSES) {
        imp = EMU_TRIAL_IMPULSES - 1;
    }
    return imp;
}

double emu_ritual_trial_pos(const Emu *e)
{
    double t;

    if (e == NULL || !e->trial_active) {
        return 0.0;
    }
    t = e->now_ms - e->trial_start_ms;
    if (t < 0.0) {
        t = 0.0;
    }
    t -= (double)emu_ritual_trial_impulse(e) * EMU_TRIAL_IMPULSE_MS;
    if (t < 0.0) {
        t = 0.0;
    }
    if (t > EMU_TRIAL_IMPULSE_MS) {
        t = EMU_TRIAL_IMPULSE_MS;
    }
    return t / EMU_TRIAL_IMPULSE_MS;
}

double emu_ritual_trial_zone_c(const Emu *e, int i)
{
    if (e == NULL || i < 0 || i >= EMU_TRIAL_IMPULSES) {
        return 0.5;
    }
    return e->trial_zone_c[i];
}

static void ritual_trial_resolve(Emu *e);
static void toast_ritual_rc(Emu *e, int rc);

static void ritual_trial_start(Emu *e, int kind)
{
    int i;
    char buf[48];

    e->trial_active = 1;
    e->trial_kind = kind;
    e->trial_hits = 0;
    e->trial_start_ms = e->now_ms;
    for (i = 0; i < EMU_TRIAL_IMPULSES; i++) {
        e->trial_resolved[i] = 0;
        /* 0.15..0.85, шаг 0.001 */
        e->trial_zone_c[i] = 0.15 + (double)wah_rng_bounded(&e->g.rng, 701u) / 1000.0;
    }
    e->ritual_card = 0;
    snprintf(buf, sizeof(buf), kind == 3 ? "ИСПЫТАНИЕ ЧАШИ" : "ИСПЫТАНИЕ МОЛИТВЫ");
    emu_toast(e, buf);
    e->dirty = 1;
}

static void ritual_trial_resolve(Emu *e)
{
    char buf[48];
    int kind = e->trial_kind;
    int hits = e->trial_hits;
    int rc;

    e->trial_active = 0;
    if (kind == 3) {
        rc = game_ritual_chalice_trial(&e->g, e->epoch, hits);
        if (rc == 0) {
            snprintf(buf, sizeof(buf), "КРАСНАЯ ЧАША: %d/3", hits);
            emu_toast(e, buf);
        }
    } else {
        rc = game_ritual_art_start_choice(&e->g, e->epoch,
                                          (uint8_t)e->ritual_prayer_hours, hits);
        if (rc == 0) {
            snprintf(buf, sizeof(buf), "МОЛИТВА %dЧ НАЧАТА %d/3",
                     e->ritual_prayer_hours, hits);
            emu_toast(e, buf);
        }
    }
    if (rc != 0) {
        toast_ritual_rc(e, rc);
    }
    e->dirty = 1;
}

static void ritual_trial_press(Emu *e)
{
    int imp = emu_ritual_trial_impulse(e);
    double pos = emu_ritual_trial_pos(e);
    double d;
    int i;
    int all = 1;

    if (imp < 0 || e->trial_resolved[imp]) {
        return;
    }
    d = pos - e->trial_zone_c[imp];
    if (d < 0.0) {
        d = -d;
    }
    e->trial_resolved[imp] = 1;
    if (d <= EMU_TRIAL_ZONE_HALF + 1e-9) {
        e->trial_hits++;
    }
    for (i = 0; i < EMU_TRIAL_IMPULSES; i++) {
        if (!e->trial_resolved[i]) {
            all = 0;
        }
    }
    e->dirty = 1;
    if (all) {
        ritual_trial_resolve(e);
    }
}

static void ritual_trial_update(Emu *e)
{
    if (e == NULL || !e->trial_active) {
        return;
    }
    if (e->now_ms - e->trial_start_ms >= EMU_TRIAL_DUR_MS) {
        ritual_trial_resolve(e); /* непройденные импульсы = промахи */
    }
}

void emu_advance_offline(Emu *e, uint32_t secs)
{
    if (e == NULL) {
        return;
    }
    e->epoch += secs;
    e->epoch_acc_ms = 0.0;
    wah_tick_advance_ex(&e->g, e->epoch, 1u, NULL);
    sync_after_core(e);
}

/* T-0085: реликвии для экрана СБОР. Позиция 0 — «НЕТ», далее найденные. */
static int loadout_relic_count(const Emu *e)
{
    int n = 1;
    int i;

    for (i = 0; i < (int)WCH_RELICS_COUNT; i++) {
        if (wah_relic_has(&e->g.progress, (uint8_t)i)) {
            n++;
        }
    }
    return n;
}

static int loadout_relic_at(const Emu *e, int pos)
{
    int k = 0;
    int i;

    if (pos <= 0) {
        return -1;
    }
    for (i = 0; i < (int)WCH_RELICS_COUNT; i++) {
        if (wah_relic_has(&e->g.progress, (uint8_t)i)) {
            k++;
            if (k == pos) {
                return i;
            }
        }
    }
    return -1;
}

static int loadout_relic_pos(const Emu *e)
{
    int n = loadout_relic_count(e);
    int i;

    if (e->loadout.relic < 0) {
        return 0;
    }
    for (i = 1; i < n; i++) {
        if (loadout_relic_at(e, i) == (int)e->loadout.relic) {
            return i;
        }
    }
    return 0;
}

int emu_loadout_open(Emu *e, const wah_map_def *def)
{
    if (e == NULL || def == NULL) {
        return 0;
    }
    wah_loadout_default(&e->loadout, (int)e->g.marine.rank);
    e->loadout.relic = (int16_t)wah_loadout_default_relic(&e->g.progress);
    e->loadout_active = 1;
    e->loadout_def = def;
    e->loadout_row = 0;
    e->loadout_ready = 0;
    e->dirty = 1;
    return 1;
}

void emu_loadout_close(Emu *e)
{
    if (e == NULL) {
        return;
    }
    e->loadout_active = 0;
    e->loadout_def = NULL;
    e->loadout_ready = 0;
    e->dirty = 1;
}

/* T-0088: кампания — 6 карт по таблице maps/CAMPAIGN.md (TZ_V6 §T-0083). */
static const char *const EMU_CAMPAIGN_IDS[WAH_MISSION_COUNT] = {
    "tut3", "cm1", "cmp01", "orig4", "cmp03", "cm5",
    "cmp17", "cmp18", "cmp19", "cmp20", "hist4_2", "cmp09",
    "hist3_4", "hist4_1", "cmp12", "cmp04", "hist3_3", "cmp10",
    "cmp11", "hist2_4"
};

int emu_mission_count(void)
{
    return WAH_MISSION_COUNT;
}

const wah_map_def *emu_mission_map(int mission_no)
{
    if (mission_no < 1 || mission_no > WAH_MISSION_COUNT) {
        return NULL;
    }
    return emu_map_find(EMU_CAMPAIGN_IDS[mission_no - 1]);
}

/* T-0125: имена миссий вместо id карт (TZ_V8 §T-0125). */
static const char *const EMU_MISSION_NAMES[WAH_MISSION_COUNT] = {
    "СЛЕДЫ В ТРЮМЕ", "ПЕЧАТЬ КАРАНТИНА", "ПЕЧАТЬ РЕЛИКВИИ",
    "СКЛАДЫ СЕРВИТОРОВ", "ИНКУБАТОР", "КАПИТАНСКИЙ МОСТИК",
    "ХОЛОДНЫЕ ТРЮМЫ", "НИЖНИЕ ПАЛУБЫ", "ГИБЕЛЬНЫЙ ГРУЗ", "СУХОЙ ДОК",
    "ГОСПИТАЛЬ", "РЕАКТОРНЫЙ КОРИДОР", "ОРУЖЕЙНАЯ", "ГЕНЕРАТОРНАЯ",
    "ХРЕБЕТ СКИТАЛЬЦА", "ВЕРФЬ", "ГНЕЗДО УЛЬЯ", "ТИХАЯ ПАЛУБА",
    "ВРАТА ГНЕЗДА", "ГНЕЗДО ПАТРИАРХА"
};

const char *emu_mission_name(int mission_no)
{
    if (mission_no < 1 || mission_no > WAH_MISSION_COUNT) {
        return "?";
    }
    return EMU_MISSION_NAMES[mission_no - 1];
}

int emu_mission_unlocked(const Emu *e, int mission_no)
{
    if (e == NULL) {
        return 0;
    }
    /* T-0141 (TZ_V10 §1E): в режиме «УСКОРЕНИЕ ×5» все миссии открыты. */
    return wah_mission_unlocked_game(&e->g, mission_no);
}

int emu_mission_menu_open(Emu *e)
{
    if (e == NULL || e->loadout_active || e->map_active) {
        return 0;
    }
    e->mission_menu_active = 1;
    if (e->mission_cursor < 0 || e->mission_cursor >= WAH_MISSION_COUNT) {
        e->mission_cursor = 0;
    }
    e->dirty = 1;
    return 1;
}

void emu_mission_menu_close(Emu *e)
{
    if (e == NULL) {
        return;
    }
    e->mission_menu_active = 0;
    e->mission_brief_active = 0; /* T-0105 */
    e->dirty = 1;
}

/* T-0105: брифинг миссии (после выбора, до старта): карта, цели, лимит,
 * [B] НАЧАТЬ, [C] НАЗАД. back: 0 — вернуться в меню миссий, 1 — в список. */
static void mission_brief_open(Emu *e, int back)
{
    e->mission_brief_active = 1;
    e->mission_brief_back = back;
    e->dirty = 1;
}

static void mission_brief_back_action(Emu *e)
{
    e->mission_brief_active = 0;
    if (e->mission_brief_back == 0) {
        e->mission_menu_active = 1;
    }
    e->dirty = 1;
}

/* T-0087: показать плашку взаимодействия и поставить карту на паузу (dt = 0). */
static void map_plaque(Emu *e, int kind, const char *title, const char *sub,
                       const char *hint)
{
    e->map_pause = 1;
    e->map_pause_kind = kind;
    e->map_pause_title = title;
    e->map_pause_sub = sub;
    e->map_pause_hint = (hint != NULL) ? hint : EMU_PLAQUE_HINT_CONTINUE;
    /* T-0101: анти-спам — [B], который уже удерживается/спамят в бою, плашку
     * не снимает: нужно новое нажатие после отпускания, не раньше 300 мс. */
    e->map_plaque_ms = e->now_ms;
    e->map_plaque_armed = 0;
    e->map_plaques++;
    e->dirty = 1;
}

static void map_plaque_clear(Emu *e)
{
    e->map_pause = 0;
    e->map_pause_kind = EMU_PLAQUE_NONE;
    e->map_pause_title = NULL;
    e->map_pause_sub = NULL;
    e->map_pause_hint = NULL;
    e->map_plaque_armed = 0;
    e->dirty = 1;
}

/* T-0101: снимок итогов миссии для экрана итогов (плашка done / ВРЕМЯ ВЫШЛО).
 * ok — 1 выполнена, 0 провал; rw — выданная награда (NULL при провале). */
static void map_results_capture(Emu *e, int ok, const wah_mission_reward *rw)
{
    const wah_mission *m = &e->mission;

    e->map_res_ok = ok;
    e->map_res_mission = (int)m->mission_no;
    e->map_res_map[0] = '\0';
    if (m->def != NULL && m->def->id != NULL) {
        snprintf(e->map_res_map, sizeof(e->map_res_map), "%s", m->def->id);
    }
    e->map_res_time_s = (m->time_total_ms - m->time_left_ms) / 1000.0;
    if (e->map_res_time_s < 0.0) {
        e->map_res_time_s = 0.0;
    }
    e->map_res_waves = m->waves_started;
    e->map_res_cleared = m->waves_cleared;
    e->map_res_kills = m->kills;
    e->map_res_dmg = e->battle.dmg_taken;
    e->map_res_hp = e->g.marine.hp;
    e->map_res_ar = e->g.marine.armor;
    e->map_res_req = (rw != NULL) ? rw->req : 0;
    e->map_res_xp = (rw != NULL) ? rw->xp : 0;
    e->map_res_relic = (rw != NULL) ? rw->relic : -1;
}

/* T-0082: вход/выход режима ходьбы по карте (TZ_V6 §T-0082). */
int emu_map_start(Emu *e, const wah_map_def *def)
{
    int i;

    if (e == NULL || def == NULL) {
        return 0;
    }
    if (!wah_walk_init(&e->walk, def)) {
        return 0;
    }
    /* T-0100: в миссиях дверей нет — '+' грузится полом (карты не меняются). */
    wah_walk_disable_doors(&e->walk);
    /* T-0139: seed миссии — от часов (новый при каждом старте миссии);
     * в --selftest e->mission_seed фиксированный (детерминизм). */
    {
        int mno = wah_mission_default_no(def->id);
        uint32_t mseed;

        if (mno < 1) {
            mno = 1;
        }
        if (mno > WAH_MISSION_COUNT) {
            mno = WAH_MISSION_COUNT;
        }
        if (e->mission_seed != 0u) {
            mseed = e->mission_seed;
        } else {
            mseed = wah_mission_seed_mix((uint64_t)SDL_GetTicks64(),
                                         (uint32_t)mno,
                                         (uint32_t)e->g.marine.level,
                                         (uint32_t)e->g.progress.missionsDone,
                                         e->mission_prev_seed);
        }
        e->mission_prev_seed = mseed;
        (void)wah_mission_init(&e->mission, def, mno, mseed);
    }
    /* T-0100: скрытые одноразовые засады на проходимых тайлах (K=4+(W+H)/20). */
    wah_mission_setup_traps(&e->mission, (int)e->walk.x, (int)e->walk.y);
    /* T-0105: цели-точки миссии (ОСМОТРЕТЬ/ВКЛЮЧИТЬ/ОТКЛЮЧИТЬ) + objects[] карты. */
    wah_mission_setup_goals(&e->mission, (int)e->walk.x, (int)e->walk.y);
    /* T-0142 (TZ_V10 §1C): стартовая плотность — по генокраду на спавн-точку
     * карты плюс m/3 из случайных проходимых тайлов, в пределах бюджета B(m). */
    (void)wah_mission_start_density(&e->mission, (int)e->walk.x, (int)e->walk.y);
    wah_battle_init(&e->battle, def, (uint32_t)(e->seed ^ 0xA5A5A5A5u));
    /* T-0085: сбор с экрана СБОР доходит до боя на карте. */
    if (e->loadout_ready) {
        wah_relic_effect re;
        uint16_t base_hp = wah_max_hp(&e->g.progress, &e->g.marine);
        uint16_t base_ar = wah_max_armor(&e->g.progress, &e->g.marine);
        int bhp;
        int bar;

        e->loadout_ready = 0;
        wah_loadout_relic_effect(&e->g.progress, (int)e->loadout.relic, &re);
        wah_battle_apply_loadout(&e->battle, &e->loadout, &re);
        bhp = re.hp_bonus + (int)((long)base_hp * (long)re.hp_pct / 100L);
        bar = re.ar_bonus + (int)((long)base_ar * (long)re.ar_pct / 100L);
        if (bhp < 0) {
            bhp = 0;
        }
        if (bar < 0) {
            bar = 0;
        }
        e->map_buff_hp = (uint16_t)bhp;
        e->map_buff_ar = (uint16_t)bar;
        if (bhp > 0) {
            int nhp = (int)e->g.marine.hp + bhp;
            if (nhp > (int)base_hp + bhp) {
                nhp = (int)base_hp + bhp;
            }
            e->g.marine.hp = (uint16_t)nhp;
        }
        if (bar > 0) {
            int nar = (int)e->g.marine.armor + bar;
            if (nar > (int)base_ar + bar) {
                nar = (int)base_ar + bar;
            }
            e->g.marine.armor = (uint16_t)nar;
        }
        e->map_has_loadout = 1;
        e->loadout_def = NULL;
    }
    e->map_active = 1;
    e->g.mapMission = 1u; /* T-0107: смерть в миссии — гибель, без Дредноута */
    e->map_idx = 0;
    /* T-0087: новая карта — без паузы и счётчика прошлых плашек. */
    e->map_pause = 0;
    e->map_pause_kind = EMU_PLAQUE_NONE;
    e->map_pause_title = NULL;
    e->map_pause_sub = NULL;
    e->map_pause_hint = NULL;
    e->map_in_exit = 0;
    e->map_plaques = 0;
    /* T-0101: новая карта — без экрана итогов и без старого анти-спама. */
    e->map_results = 0;
    e->wave_seen = 0u;
    e->wave_banner_until_ms = 0.0;
    e->wave_banners = 0u;
    e->dmg_flash_until_ms = 0.0;
    e->dmg_flashes = 0u;
    e->prev_battle_mob_hits = e->battle.mob_hits;
    e->bite_until_ms = 0.0;
    e->map_plaque_ms = 0.0;
    e->map_plaque_armed = 0;
    /* T-0086: звуковой трекер карты — старт с текущего состояния (без звука). */
    wah_snd_map_init(&e->snd, e);
    for (i = 0; i < emu_map_count(); i++) {
        if (emu_map_get(i) == def) {
            e->map_idx = i;
            break;
        }
    }
    e->dirty = 1;
    return 1;
}

void emu_map_stop(Emu *e)
{
    if (e == NULL) {
        return;
    }
    e->map_active = 0;
    e->g.mapMission = 0u; /* T-0107 */
    if (e->map_pause) {
        map_plaque_clear(e);
    }
    e->map_results = 0; /* T-0101: экран итогов живёт только внутри карты */
    if (e->map_has_loadout) {
        uint16_t mhp = wah_max_hp(&e->g.progress, &e->g.marine);
        uint16_t mar = wah_max_armor(&e->g.progress, &e->g.marine);
        if (e->g.marine.hp > mhp) {
            e->g.marine.hp = mhp;
        }
        if (e->g.marine.armor > mar) {
            e->g.marine.armor = mar;
        }
        e->map_has_loadout = 0;
        e->map_buff_hp = 0;
        e->map_buff_ar = 0;
    }
    e->dirty = 1;
}

static void loadout_press(Emu *e)
{
    if (e == NULL) {
        return;
    }
    /* T-0089 (§T-0085b): строки — набор 1, набор 2, реликвия, «В БОЙ». */
    if (e->loadout_row >= 0 && e->loadout_row <= 1) {
        if (!wah_loadout_kit_apply(&e->loadout, e->loadout_row)) {
            emu_toast(e, wah_loadout_rank_fixed((int)e->loadout.rank)
                             ? "ДРЕДНОУТ: ФИКС"
                             : "ОДИН НАБОР");
        }
        e->dirty = 1;
        return;
    }
    if (e->loadout_row == 2) {
        int n = loadout_relic_count(e);
        int pos = loadout_relic_pos(e);
        pos = (pos + 1) % n;
        e->loadout.relic = (int16_t)loadout_relic_at(e, pos);
        e->dirty = 1;
        return;
    }
    if (e->loadout_row == 3 && e->loadout_def != NULL) {
        const wah_map_def *def = e->loadout_def;
        e->loadout_active = 0;
        e->loadout_def = NULL;
        e->loadout_ready = 1;
        if (!emu_map_start(e, def)) {
            e->loadout_ready = 0;
            e->loadout_active = 1;
            e->loadout_def = def;
            emu_toast(e, "КАРТА НЕ ОТКРЫЛАСЬ");
        }
        e->dirty = 1;
    }
}

static void handle_short_ac(Emu *e, int button);
static void handle_short_b(Emu *e);
static int map_plaque_dismiss(Emu *e);
static void handle_long_b(Emu *e);

static void toast_ritual_rc(Emu *e, int rc)
{
    if (rc == 0) {
        return;
    }
    if (rc == -1) {
        emu_toast(e, "ЗАПРЕЩЕНО В РОТЕ СМЕРТИ");
    } else if (rc == -2) {
        emu_toast(e, "НЕ ХВАТАЕТ РЕКВИЗИЦИИ");
    } else if (rc == -3) {
        emu_toast(e, "УЖЕ ЗАПОЛНЕНО");
    } else if (rc == -4) {
        emu_toast(e, "БОЕЦ ЗАНЯТ");
    } else if (rc == -6) {
        uint32_t left = game_ritual_cooldown_left(&e->g, e->ritual_cursor, e->epoch);
        char buf[32];
        snprintf(buf, sizeof(buf), "ОТКАТ: %u:%02u", (unsigned)(left / 60u),
                 (unsigned)(left % 60u));
        emu_toast(e, buf);
    } else if (rc == -5) {
        emu_toast(e, "ПЛОТЬ ДРЕДНОУТА НЕ ЛЕЧИТСЯ"); /* T-0108 */
    }
}

/* Короткий таймер ритуала (v3.3): 3 с, при timeScale=60 — /60; эффект по завершении. */
static void ritual_quick_update(Emu *e)
{
    int kind;
    int rc = -1;

    if (e == NULL || e->ritual_quick_kind == 0) {
        return;
    }
    if (e->now_ms < e->ritual_quick_until_ms) {
        return;
    }
    kind = e->ritual_quick_kind;
    e->ritual_quick_kind = 0;
    if (kind == 1) {
        rc = game_ritual_repair_choice(&e->g, e->epoch, e->ritual_repair_ar);
        if (rc == 0) {
            emu_toast(e, "БРОНЯ ОТРЕМОНТИРОВАНА");
        }
    } else if (kind == 2) {
        rc = game_ritual_apothecary_choice(&e->g, e->epoch, e->ritual_apoth_hp);
        if (rc == 0) {
            emu_toast(e, "РАНЫ ЗАЛЕЧЕНЫ");
        }
    } else if (kind == 3) {
        rc = game_ritual_chalice(&e->g, e->epoch);
        if (rc == 0) {
            emu_toast(e, "КРАСНАЯ ЧАША ОСУШЕНА");
        }
    }
    if (rc != 0) {
        toast_ritual_rc(e, rc);
    }
    e->dirty = 1;
}

static int quick_ritual_precheck(Emu *e, int idx)
{
    if (e->g.marine.rank == WAH_RANK_DEATH_COMPANY && idx >= 2) {
        return -1; /* T-0072: Чаша и Молитва запрещены; ремонт и Апотекарион доступны */
    }
    if (e->g.marine.activeActionType == WAH_ACTION_SORTIE ||
        e->g.marine.activeActionType == WAH_ACTION_PATROL ||
        e->g.marine.activeActionType == WAH_ACTION_RITUAL_ART ||
        emu_ritual_active_kind(e) != 0 || e->trial_active) {
        return -4;
    }
    if (game_ritual_cooldown_left(&e->g, idx, e->epoch) > 0u) {
        return -6; /* T-0097: откат лечения */
    }
    if (idx == 0) {
        /* T-0103: Ремонт — выбор объёма AR шагом 10 (как Апотекарион). */
        uint16_t maxar = wah_max_armor(&e->g.progress, &e->g.marine);
        int ar = e->ritual_repair_ar;

        if (e->g.marine.armor >= maxar) {
            return -3;
        }
        if (ar < 10) {
            ar = 10;
        }
        if (game_ritual_repair_cost(&e->g, ar) > (int)e->g.progress.requisitionPoints) {
            return -2;
        }
    } else if (idx == 1) {
        uint16_t maxhp = wah_max_hp(&e->g.progress, &e->g.marine);
        int hp = e->ritual_apoth_hp;

        if (e->g.marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
            e->g.marine.rank == WAH_RANK_DREADNOUGHT_LIB) {
            return -5; /* T-0108: плоть Дредноута не лечится */
        }
        if (e->g.marine.hp >= maxhp) {
            return -3;
        }
        if (hp < 10) {
            hp = 10;
        }
        if (game_ritual_apothecary_cost(&e->g, hp) >
            (int)e->g.progress.requisitionPoints) {
            return -2;
        }
    } else if (idx == 2) {
        if (e->g.progress.requisitionPoints < 20u) {
            return -2;
        }
    }
    return 0;
}

static void ritual_apply_selected(Emu *e)
{
    int idx = e->ritual_cursor;
    int rc;

    if (idx < 0 || idx > 3) {
        return;
    }
    rc = quick_ritual_precheck(e, idx);
    if (rc != 0) {
        if (rc == -4 && emu_busy_toast(e)) {
            return; /* T-0103 (доп. 23.12): «ЗАНЯТ: ...» вместо сухого «БОЕЦ ЗАНЯТ» */
        }
        toast_ritual_rc(e, rc);
        return;
    }
    /* T-0079d: Чаша (2) и Молитва (3) — сначала испытание на 3 импульса;
     * эффект (чаша) или таймер 15–30 мин (молитва) — по итогу испытания. */
    if (idx == 2) {
        ritual_trial_start(e, 3);
        return;
    }
    if (idx == 3) {
        ritual_trial_start(e, 4);
        return;
    }
    if (idx == 0) {
        /* T-0103: Ремонт — время 60 с × (AR/10) от выбранного объёма. */
        int ar = e->ritual_repair_ar;

        if (ar < 10) {
            ar = 10;
        }
        e->ritual_repair_ar = ar;
        e->ritual_quick_kind = 1;
        {
            uint32_t sec = game_ritual_repair_sec(&e->g, ar);
            /* T-0121: «Хроника Девятого легиона» — шанс мгновенного завершения. */
            if (game_ritual_instant_roll(&e->g)) {
                sec = 0u;
            }
            e->ritual_quick_until_ms =
                e->now_ms + (double)sec * 1000.0 / (double)game_time_scale(&e->g);
        }
        e->ritual_card = 0;
        emu_toast(e, "РИТУАЛ НАЧАТ");
        e->dirty = 1;
        return;
    }
    if (idx == 1) {
        /* T-0102/T-0103: Апотекарион — время 60 с × (HP/10) от выбранного объёма. */
        int hp = e->ritual_apoth_hp;

        if (hp < 10) {
            hp = 10;
        }
        e->ritual_apoth_hp = hp;
        e->ritual_quick_kind = 2;
        {
            uint32_t sec = game_ritual_apothecary_sec(&e->g, hp);
            /* T-0121: «Хроника Девятого легиона» — шанс мгновенного завершения. */
            if (game_ritual_instant_roll(&e->g)) {
                sec = 0u;
            }
            e->ritual_quick_until_ms =
                e->now_ms + (double)sec * 1000.0 / (double)game_time_scale(&e->g);
        }
        e->ritual_card = 0;
        emu_toast(e, "РИТУАЛ НАЧАТ");
        e->dirty = 1;
        return;
    }
    e->ritual_quick_kind = idx + 1;
    e->ritual_quick_until_ms =
        e->now_ms + (double)EMU_RITUAL_QUICK_SEC * 1000.0 / (double)game_time_scale(&e->g);
    e->ritual_card = 0;
    emu_toast(e, "РИТУАЛ НАЧАТ");
    e->dirty = 1;
}

/* T-0131: отзыв активного патруля — подтверждение «ОТОЗВАТЬ? [B] ДА / [C] НЕТ».
 * Доступно на экране активного патруля (долгое [B]), в Логове на Мостике
 * (долгое [C]) и в списке ВЫСАДКИ, пока патруль идёт ([B] — ОТОЗВАТЬ). */
static void patrol_cancel_yes(Emu *e)
{
    if (e == NULL) {
        return;
    }
    e->patrol_cancel_confirm = 0;
    if (wah_patrol_cancel(&e->g) == 0) {
        fsm_set_state(&e->g, ST_RESULT);
        e->dirty = 1;
    }
    sync_after_core(e);
}

static void handle_long_c(Emu *e)
{
    if (e == NULL || e->patrol_cancel_confirm) {
        return;
    }
    if (e->g.state == ST_MAIN && e->g.marine.activeActionType == WAH_ACTION_PATROL) {
        e->patrol_cancel_confirm = 1;
        e->dirty = 1;
    }
}

static void handle_short_ac(Emu *e, int button)
{
    int delta = (button == EMU_BTN_A) ? -1 : 1;

    if (e == NULL) {
        return;
    }
    if (e->patrol_cancel_confirm) {
        /* Модалка отзыва: [C] НЕТ — закрыть, [A] игнорируется. */
        if (button == EMU_BTN_C) {
            e->patrol_cancel_confirm = 0;
            e->dirty = 1;
        }
        return;
    }
    if (e->rankup_active) {
        /* T-0101: окно «НОВЫЙ РАНГ» над финальным экраном — только [C] ПРИНЯТЬ СЛУЖБУ,
         * [B] там не работает (защита от спама [B] в бою). */
        if (button == EMU_BTN_C) {
            e->rankup_active = 0;
            e->mission_tracked = 0;
            fsm_result_ack(&e->g);
            e->dirty = 1;
        }
        return;
    }
    if (e->loadout_active) {
        e->loadout_row = iwrap(e->loadout_row + delta, 4);
        e->dirty = 1;
        return;
    }
    if (e->mission_menu_active) {
        e->mission_cursor = iwrap(e->mission_cursor + delta, WAH_MISSION_COUNT);
        e->dirty = 1;
        return;
    }
    if (e->mission_brief_active) {
        /* T-0105: брифинг — [C] НАЗАД (в меню миссий или список КАМПАНИИ). */
        if (button == EMU_BTN_C) {
            mission_brief_back_action(e);
        }
        return;
    }
    if (e->map_active) {
        if (e->map_results) {
            /* T-0101: экран итогов миссии — [C] ДАЛЬШЕ; [A] не работает.
             * T-0125: возврат в ВЫСАДКА → МИССИИ (список миссий), а не в КАМПАНИЮ. */
            if (button == EMU_BTN_C) {
                int no = e->map_res_mission;
                emu_map_stop(e);
                fsm_open_list(&e->g);
                /* T-0112: миссия закончилась — Ярость 100 проверяется на барже. */
                (void)wah_curse_check_rage_online(&e->g);
                e->page = EMU_PAGE_SORTIE;
                e->sortie_screen = 2;
                e->sortie_list_cursor = 0;
                if (no >= 1 && no <= WAH_MISSION_COUNT) {
                    e->mission_cursor = no - 1;
                }
                (void)emu_save(e);
                e->dirty = 1;
            }
            return;
        }
        /* T-0087: на паузе плашки ввод ходьбы заблокирован (в т.ч. [A] ОХЛАДИТЬ).
         * T-0102: плашку снимает [C] ПРОДОЛЖИТЬ / [C] ДАЛЬШЕ. */
        if (e->map_pause) {
            if (button == EMU_BTN_C) {
                (void)map_plaque_dismiss(e);
            }
            return;
        }
        /* T-0082: [A]/[C] — поворот на 90°; во время шага/волны ввод блокирован. */
        if (!wah_mission_walk_allowed(&e->mission)) {
            /* T-0084: [A] во время волны — рычаг 1, «ОХЛАДИТЬ» (автоогонь вкл/выкл). */
            if (button == EMU_BTN_A &&
                (e->mission.phase == WAH_WAVE_HUNT ||
                 e->mission.phase == WAH_WAVE_SPAWN)) {
                int on = wah_battle_toggle_cooling(&e->battle);
                emu_toast(e, on ? "ОХЛАДИТЬ: ВКЛ" : "ОГОНЬ: ВКЛ");
                e->dirty = 1;
            }
            return;
        }
        if (wah_walk_turn(&e->walk, delta)) {
            e->dirty = 1;
        }
        return;
    }
    if (e->splash_active) {
        return; /* T-0058: [A]/[C] на заставке «ВЫСАДКА» игнорируются */
    }
    if (e->trial_active) {
        return; /* T-0079d: во время испытания [A]/[C] не листают */
    }
    if (e->card_active) {
        const wah_card_event *ev = wah_card_event_get((uint8_t)e->card_event);
        if (ev != NULL && !e->card_done && ev->nchoices > 0u) {
            e->card_choice = iwrap(e->card_choice + delta, (int)ev->nchoices);
            e->dirty = 1;
        }
        return;
    }
    switch (e->g.state) {
    case ST_MAIN:
        e->page = iwrap(e->page + delta, EMU_PAGE_COUNT);
        break;
    case ST_LIST:
        switch (e->page) {
        case EMU_PAGE_SORTIE:
            if (e->sortie_screen == 0) {
                /* T-0125: список ВЫСАДКИ — выбор пункта (МИССИИ/ЗАЧИСТКА/ПОИСК). */
                e->sortie_list_cursor =
                    iwrap(e->sortie_list_cursor + delta, EMU_SORTIE_LIST_COUNT);
            } else if (e->sortie_screen == 2) {
                /* Список миссий кампании (бывшая КАМПАНИЯ): [A]/[C] — курсор. */
                e->mission_cursor = iwrap(e->mission_cursor + delta, WAH_MISSION_COUNT);
            } else {
                e->sortie_cursor = emu_sortie_next_in_mode(e, e->sortie_mode,
                                                           e->sortie_cursor, delta);
            }
            break;
        case EMU_PAGE_RITUAL: {
            int act = emu_ritual_active_kind(e);
            if (e->ritual_card) {
                /* T-0102/T-0103: карточки Ремонта и Апотекариона — [A]/[C] меняют
                 * объём шагом 10 (AR / HP). */
                if (e->ritual_cursor == 0) {
                    int maxc = game_ritual_repair_max_choice(&e->g);
                    int ar = e->ritual_repair_ar + delta * 10;

                    if (ar < 10) {
                        ar = 10;
                    }
                    if (maxc > 0 && ar > maxc) {
                        ar = maxc;
                    }
                    if (ar != e->ritual_repair_ar) {
                        e->ritual_repair_ar = ar;
                        e->dirty = 1;
                    }
                } else if (e->ritual_cursor == 1) {
                    int maxc = game_ritual_apothecary_max_choice(&e->g);
                    int hp = e->ritual_apoth_hp + delta * 10;

                    if (hp < 10) {
                        hp = 10;
                    }
                    if (maxc > 0 && hp > maxc) {
                        hp = maxc;
                    }
                    if (hp != e->ritual_apoth_hp) {
                        e->ritual_apoth_hp = hp;
                        e->dirty = 1;
                    }
                } else if (e->ritual_cursor == 3) {
                    /* T-0119: Молитва — выбор длительности 6/12 ч. */
                    e->ritual_prayer_hours = (e->ritual_prayer_hours == 12) ? 6 : 12;
                    e->dirty = 1;
                }
                break;
            }
            if (act != 0) {
                e->ritual_cursor = act - 1; /* остальные серые/недоступны */
            } else {
                e->ritual_cursor = iwrap(e->ritual_cursor + delta, 4);
            }
            break;
        }
        case EMU_PAGE_BRIDGE:
            /* T-0130: подэкран Досье — [A]/[C] листают сводку реликвий. */
            if (e->dossier_open) {
                e->dossier_scroll += delta;
                if (e->dossier_scroll < 0) {
                    e->dossier_scroll = 0;
                }
            }
            break;
        case EMU_PAGE_RELIQUARY:
            e->relic_cursor = iwrap(e->relic_cursor + delta, 10);
            break;
        case EMU_PAGE_CHRONICLE:
            if (delta < 0) {
                if (e->chron_scroll > 0) {
                    e->chron_scroll--;
                }
            } else if (e->chron_scroll < 40) {
                e->chron_scroll++;
            }
            break;
        case EMU_PAGE_COGITATOR:
            e->cog_cursor = iwrap(e->cog_cursor + delta, 4);
            e->cog_confirm = 0;
            break;
        default:
            break;
        }
        break;
    case ST_RESULT:
        /* T-0101: финальные экраны — только [C] (подписи «[C] ПРОДОЛЖИТЬ»/«[C] ДАЛЬШЕ»),
         * [B] не работает: спам [B] в бою не должен пролетать итоги. */
        if (button == EMU_BTN_C) {
            if (e->mission_tracked && e->g.report.valid &&
                e->g.marine.rank != (uint8_t)e->mission_rank0 &&
                e->g.marine.rank <= WAH_RANK_SANGUINARY_GUARD &&
                e->g.marine.level > (uint8_t)e->mission_level0) {
                /* T-0079b: переход на следующий ранг — окно «НОВЫЙ РАНГ» поверх сводки. */
                e->rankup_active = 1;
                e->rankup_rank = (int)e->g.marine.rank;
                e->rankup_phrase = (int)wah_rng_bounded(&e->g.rng, 2u);
            } else {
                e->mission_tracked = 0;
                fsm_result_ack(&e->g);
            }
            e->dirty = 1;
        }
        break;
    case ST_DEATH:
        if (button == EMU_BTN_C) {
            fsm_death_ack(&e->g);
            if (e->g.state == ST_MEMORIAL) {
                if (e->g.memorialCount > 0u) {
                    e->memorial_cursor = (int)e->g.memorialCount - 1;
                } else {
                    e->memorial_cursor = 0;
                }
            }
            e->dirty = 1;
        }
        break;
    case ST_BURIAL:
        if (button == EMU_BTN_C) {
            fsm_burial_ack(&e->g);
            if (e->g.state == ST_MAIN) {
                e->page = 0;
            }
            e->dirty = 1;
        }
        break;
    case ST_DEATH_COMPANY:
        if (button == EMU_BTN_C) {
            fsm_dc_screen_ack(&e->g);
            if (e->g.state == ST_MAIN) {
                e->page = 0;
            }
            e->dirty = 1;
        }
        break;
    case ST_MEMORIAL: {
        int n = (int)e->g.memorialCount;
        if (n > 0) {
            e->memorial_cursor = iwrap(e->memorial_cursor + delta, n);
        }
        break;
    }
    case ST_SORTIE:
        if (button == EMU_BTN_A && e->g.radar.status == WAH_RADAR_ACTIVE) {
            int rc = wah_radar_press_a(&e->g);
            if (rc == 2) {
                emu_flash(e, "КЛИН ПРОЧИЩЕН", EMU_COL_FG, 800.0);
            } else if (rc == 3) {
                emu_flash(e, "СБРОС ТЕПЛА", EMU_COL_BLUE, 700.0);
            } else if (rc == 1) {
                emu_toast(e, "ЕЩЁ [A]...");
            }
            sync_after_core(e);
        }
        break;
    default:
        break;
    }
}

/* T-0102: снятие плашки миссии/боя по [C] (раньше — [B], теперь [B] в бою —
 * рычаг 2). Возвращает 1, если плашка была и снята. */
static int map_plaque_dismiss(Emu *e)
{
    if (e == NULL || !e->map_pause) {
        return 0;
    }
    if (e->map_pause_kind == EMU_PLAQUE_DOOR_LOCKED) {
        int ax = wah_walk_ahead_x(&e->walk, 0);
        int ay = wah_walk_ahead_y(&e->walk, 0);
        int di = wah_walk_door_at(&e->walk, ax, ay);
        if (di >= 0) {
            e->walk.door_closed[di] = 0u;
        }
    }
    if (e->map_pause_kind == EMU_PLAQUE_AMBUSH) {
        /* T-0100: [C] ПРОДОЛЖИТЬ — засадники вплотную, ходьба закрыта. */
        int n = wah_mission_ambush_spawn(&e->mission, (int)e->walk.x,
                                         (int)e->walk.y);
        map_plaque_clear(e);
        if (n > 0) {
            emu_toast(e, "ЗАСАДА — БОЙ ВПЛОТНУЮ");
        } else {
            emu_toast(e, "ЗАСАДА ПУСТА");
        }
        return 1;
    }
    if (e->map_pause_kind == EMU_PLAQUE_WAVE) {
        /* T-0107: [C] ПРОДОЛЖИТЬ — волна стартует/идёт дальше (спавн, охота). */
        map_plaque_clear(e);
        return 1;
    }
    if (e->map_pause_kind == EMU_PLAQUE_TIME_UP) {
        /* T-0100/T-0101: провал по таймеру — плашка, затем экран итогов. */
        map_plaque_clear(e);
        e->map_results = 1;
        return 1;
    }
    if (e->map_pause_kind == EMU_PLAQUE_MISSION_DONE) {
        /* T-0101: done -> [C] ПРОДОЛЖИТЬ -> экран итогов миссии, не тупик. */
        map_plaque_clear(e);
        e->map_results = 1;
        return 1;
    }
    map_plaque_clear(e);
    return 1;
}

static void handle_short_b(Emu *e)
{
    if (e == NULL) {
        return;
    }
    if (e->patrol_cancel_confirm) {
        patrol_cancel_yes(e); /* [B] ДА — отозвать патруль */
        return;
    }
    if (e->loadout_active) {
        /* T-0103: во время процедуры миссия не начинается. */
        if (emu_busy_toast(e)) {
            return;
        }
        loadout_press(e);
        return;
    }
    if (e->mission_brief_active) {
        /* T-0105: [B] НАЧАТЬ — брифинг -> СБОР -> карта. */
        int no = e->mission_cursor + 1;
        const wah_map_def *md = emu_mission_map(no);

        if (emu_busy_toast(e)) {
            return; /* T-0103: боец занят процедурой */
        }
        e->mission_brief_active = 0;
        if (md == NULL) {
            e->mission_brief_active = 1;
            emu_toast(e, "КАРТА НЕ НАЙДЕНА");
        } else if (!emu_loadout_open(e, md)) {
            e->mission_brief_active = 1;
            emu_toast(e, "КАРТА НЕ ОТКРЫЛАСЬ");
        }
        e->dirty = 1;
        return;
    }
    if (e->mission_menu_active) {
        int no = e->mission_cursor + 1;
        if (emu_busy_toast(e)) {
            return; /* T-0103: боец занят процедурой */
        }
        if (!emu_mission_unlocked(e, no)) {
            emu_toast(e, "МИССИЯ ЗАКРЫТА");
            e->dirty = 1;
            return;
        }
        {
            const wah_map_def *md = emu_mission_map(no);
            if (md == NULL) {
                emu_toast(e, "КАРТА НЕ НАЙДЕНА");
            } else {
                /* T-0105: после выбора миссии — брифинг, до старта. */
                e->mission_menu_active = 0;
                mission_brief_open(e, 0);
            }
        }
        e->dirty = 1;
        return;
    }
    if (e->map_active) {
        if (e->map_results) {
            return; /* T-0101: на экране итогов миссии [B] не работает — только [C] */
        }
        /* T-0102: плашки миссии/боя снимает [C] ПРОДОЛЖИТЬ; [B] на них не
         * работает (в бою [B] — рычаг 2: блок/удар). */
        if (e->map_pause) {
            return;
        }
        /* T-0083: [B] на тайле цели — взаимодействие (улей/маркер/реликвия). */
        if (e->mission.mission_done) {
            return; /* T-0101: ходьба закрыта; экран итогов уже открыт (map_results) */
        }
        if (e->mission.failed) {
            return; /* T-0100: провал по таймеру — плашка ВРЕМЯ ВЫШЛО */
        }
        /* T-0143: [B] в дуэли с Патриархом — парирование/удар по окну. */
        if (wah_mission_patriarch_active(&e->mission)) {
            int prc = wah_mission_patriarch_press_b(&e->mission);

            if (prc == 2) {
                emu_toast(e, "ПАРИРОВАНО — ЖДИ ОКНО УДАРА");
            } else if (prc == 1) {
                emu_toast(e, "УДАР ПО ПАТРИАРХУ");
            } else {
                emu_toast(e, "ЖДИ ОКНО [B]");
            }
            e->dirty = 1;
            return;
        }
        /* T-0084/T-0100: [B] в бою (волна HUNT или засада) — рычаг 2, удар
         * в окно 0.8 с (T-0113). */
        if (wah_mission_combat_active(&e->mission)) {
            if (wah_battle_press_b(&e->battle, &e->mission, &e->g)) {
                wah_mission_alarm_melee(&e->mission); /* T-0140: мили +2 */
                emu_toast(e, "ПАРИРОВАНИЕ — УДАР БЛИЖНЕГО БОЯ");
                e->dirty = 1;
            } else if (wah_battle_adjacent(&e->mission, (int)e->walk.x,
                                           (int)e->walk.y)) {
                emu_toast(e, "ЖДИ ОКНО [B]");
            } else {
                /* T-0144: [B] — ручной выстрел по таймингу ползунка. */
                int acc = wah_battle_aim_acc(&e->battle);

                if (wah_battle_try_fire(&e->battle, &e->mission, &e->g, acc)) {
                    wah_mission_alarm_shot(&e->mission); /* T-0140: выстрел +3 */
                    emu_toast(e, (acc == WAH_AIM_IDEAL) ? "ИДЕАЛЬНО! x1.5"
                              : (acc == WAH_AIM_HIT) ? "ПОПАДАНИЕ"
                              : (acc == WAH_AIM_GRAZE) ? "ЗАЦЕП x0.5"
                                                       : "ПРОМАХ");
                    e->dirty = 1;
                } else if (e->battle.cooling) {
                    emu_toast(e, "ОХЛАДИТЬ — ОГОНЬ НЕ ИДЕТ");
                } else if (e->battle.overheat_ms > 0.0) {
                    emu_toast(e, "ПЕРЕГРЕВ — ЖДИ");
                } else {
                    emu_toast(e, "НЕТ ЦЕЛИ В ПРИЦЕЛЕ");
                }
            }
            return;
        }
        if (e->mission.phase != WAH_WAVE_IDLE) {
            emu_toast(e, "ВОЛНА идет — СТОЯТЬ");
            return;
        }
        {
            uint16_t got0 = e->mission.objects_got;
            int gp = wah_mission_goal_point_at(&e->mission, (int)e->walk.x,
                                               (int)e->walk.y);
            if (wah_mission_interact(&e->mission, (int)e->walk.x, (int)e->walk.y)) {
                /* T-0087: взаимодействие — плашка с паузой (TZ_V6 §T-0087).
                 * T-0105: цели-точки — «ОСМОТРЕНО 1/2» / «ТЕРМИНАЛ ВКЛЮЧЁН» /
                 * «ТЕРМИНАЛ ОТКЛЮЧЁН»; после ВСЕХ целей — «ВЫХОД ОТКРЫТ». */
                static char g_title[96];
                static char g_sub[96];
                int all = (e->mission.goal_point_count > 0u &&
                           wah_mission_objectives_done(&e->mission) >=
                               wah_mission_objectives_total(&e->mission));

                if (gp >= 0) {
                    /* T-0113: лорное имя точки и результат по миссии/типу
                     * (вместо «ОСМОТРЕНО 1/2» / «ТЕРМИНАЛ ВКЛЮЧЁН»). */
                    const wah_goal_lore *lore =
                        wah_mission_goal_lore((int)e->mission.mission_no,
                                              (int)e->mission.goal_point_type[gp]);
                    const char *gname = (lore != NULL) ? lore->name : "ЦЕЛЬ";
                    const char *gres = (lore != NULL) ? lore->result : "";

                    if (all) {
                        snprintf(g_title, sizeof(g_title), "%s", "ВЫХОД ОТКРЫТ");
                        snprintf(g_sub, sizeof(g_sub), "%s", gres);
                        map_plaque(e, EMU_PLAQUE_EXIT_OPEN, g_title, g_sub, NULL);
                    } else {
                        snprintf(g_title, sizeof(g_title), "%s", gname);
                        snprintf(g_sub, sizeof(g_sub), "%s", gres);
                        map_plaque(e, EMU_PLAQUE_GOAL_POINT, g_title, g_sub, NULL);
                    }
                    return;
                }
                {
                    int pkind = EMU_PLAQUE_RELIC;
                    const char *ptitle = EMU_PLAQUE_T_RELIC;

                    if (e->mission.goal == WAH_GOAL_SEAL_EXIT) {
                        pkind = EMU_PLAQUE_HIVE;
                        ptitle = EMU_PLAQUE_T_HIVE;
                    } else if (e->mission.goal == WAH_GOAL_MARKERS_EXIT) {
                        uint16_t fresh = (uint16_t)(e->mission.objects_got &
                                                    (uint16_t)~got0);
                        int idx = -1;
                        int bi;

                        for (bi = 0; bi < 16; bi++) {
                            if (fresh & (uint16_t)(1u << (unsigned)bi)) {
                                idx = bi;
                                break;
                            }
                        }
                        if (idx >= 0 && e->walk.def != NULL &&
                            idx < (int)e->walk.def->object_count &&
                            e->walk.def->objects[idx].subtype ==
                                EMU_PLAQUE_SUBTYPE_BROTHER) {
                            pkind = EMU_PLAQUE_BROTHER;
                            ptitle = EMU_PLAQUE_T_BROTHER;
                        } else {
                            pkind = EMU_PLAQUE_MARKERS;
                            ptitle = EMU_PLAQUE_T_MARKERS;
                        }
                    }
                    if (all) {
                        /* T-0105: последняя основная цель при живых точках —
                         * «ВЫХОД ОТКРЫТ», в подстроке — что именно сделано. */
                        snprintf(g_title, sizeof(g_title), "%s", "ВЫХОД ОТКРЫТ");
                        map_plaque(e, EMU_PLAQUE_EXIT_OPEN, g_title, ptitle, NULL);
                    } else {
                        map_plaque(e, pkind, ptitle, NULL, NULL);
                    }
                    return;
                }
            }
        }
        /* T-0095: [B] — обычный проход. Закрытая дверь впереди: открыть и
         * шагнуть в неё одним нажатием; на тайле двери — шаг вперёд.
         * Закрыть за собой — долгое [C] на тайле двери (ниже в тике). */
        {
            int rc = wah_walk_press_b(&e->walk);
            if (rc == WAH_WALK_B_DOOR_STEP) {
                emu_toast(e, "ДВЕРЬ ОТКРЫТА — ШАГ");
                e->dirty = 1;
            } else if (rc == WAH_WALK_B_STEP) {
                e->dirty = 1;
            } else {
                emu_toast(e, "ПРОХОД ЗАКРЫТ");
            }
        }
        return;
    }
    if (e->splash_active) {
        /* T-0058: [B] в любой момент — пропустить заставку и сразу стартовать миссию. */
        splash_finish(e);
        return;
    }
    if (e->trial_active) {
        ritual_trial_press(e); /* T-0079d: [B] — удар по зоне испытания */
        return;
    }
    if (e->card_active) {
        /* T-0079d: [B] на карточке события — подтвердить выбор / [B] ДАЛЕЕ. */
        const wah_card_event *ev = wah_card_event_get((uint8_t)e->card_event);
        if (e->card_done) {
            e->card_active = 0;
            e->card_done = 0;
        } else if (ev != NULL) {
            int ch = e->card_choice;
            if (ch < 0) {
                ch = 0;
            }
            if (ch >= (int)ev->nchoices) {
                ch = (int)ev->nchoices - 1;
            }
            (void)wah_card_apply(&e->g, (uint8_t)e->card_event, (uint8_t)ch,
                                 e->card_res, sizeof(e->card_res));
            e->card_done = 1;
        } else {
            e->card_active = 0;
        }
        e->dirty = 1;
        return;
    }
    if (e->rankup_active) {
        /* T-0101: окно «НОВЫЙ РАНГ» над финальным экраном — [B] не работает,
         * закрывается только [C] (см. handle_short_ac). */
        return;
    }
    switch (e->g.state) {
    case ST_BOOT:
        break;
    case ST_TITLE:
        (void)fsm_title_input(&e->g, WAH_KEY_B);
        if (e->g.state == ST_MAIN) {
            e->page = 0;
        }
        e->dirty = 1;
        break;
    case ST_MAIN:
        switch (e->page) {
        case EMU_PAGE_BRIDGE:
            /* T-0103 (доп. 23.12): пока идёт процедура — миссии недоступны. */
            if (emu_busy_toast(e)) {
                break;
            }
            /* T-0125: доступ в миссии с Мостика убран. [B] на Мостике — карточка
             * «Приказ дня», когда приказ активен/готов; иначе (доп. 24.12, владелец) —
             * открывается подэкран ДОСЬЕ (T-0130: раздел остаётся МОСТИК, назад —
             * на Мостик), без тоста. */
            if (!e->g.progress.dailyQuestClaimed && e->g.progress.dailyQuestProgress > 0u) {
                fsm_open_order(&e->g);
            } else {
                fsm_open_list(&e->g);
                e->dossier_open = 1;
                e->dossier_scroll = 0;
            }
            break;
        case EMU_PAGE_SORTIE: {
            EmuSortieOpt opt;
            /* T-0103 (доп. 23.12): высадки/патруль/поисковые — недоступны. */
            if (emu_busy_toast(e)) {
                break;
            }
            fsm_open_list(&e->g);
            e->sortie_screen = 0; /* T-0125: список пунктов ВЫСАДКИ (первый — МИССИИ) */
            e->sortie_list_cursor = 0;
            e->sortie_mode = 0;
            if (!emu_sortie_choice_get(e, e->sortie_cursor, &opt) || !opt.available) {
                e->sortie_cursor = emu_sortie_next_available(e, -1, 1);
            }
            break;
        }
        case EMU_PAGE_RITUAL: {
            int act = emu_ritual_active_kind(e);
            fsm_open_list(&e->g);
            e->ritual_card = 0;
            if (act != 0) {
                e->ritual_cursor = act - 1;
            } else {
                e->ritual_cursor = iwrap(e->ritual_cursor, 4);
            }
            break;
        }
        case EMU_PAGE_RELIQUARY:
        case EMU_PAGE_CHRONICLE:
        case EMU_PAGE_COGITATOR:
            fsm_open_list(&e->g);
            if (e->page == EMU_PAGE_COGITATOR) {
                e->cog_confirm = 0;
            }
            break;
        default:
            break;
        }
        e->dirty = 1;
        break;
    case ST_LIST:
        switch (e->page) {
        case EMU_PAGE_SORTIE: {
            EmuSortieOpt opt;
            if (e->sortie_screen == 2) {
                /* T-0125: список миссий кампании (бывшая КАМПАНИЯ) — [B] на
                 * открытой миссии → брифинг (T-0105) → СБОР → бой; закрытая — плашка. */
                int no = e->mission_cursor + 1;
                if (emu_busy_toast(e)) {
                    break; /* T-0103 (доп. 23.12): боец занят процедурой */
                }
                if (!emu_mission_unlocked(e, no)) {
                    emu_toast(e, "МИССИЯ ЗАКРЫТА");
                    break;
                }
                {
                    const wah_map_def *md = emu_mission_map(no);
                    if (md == NULL) {
                        emu_toast(e, "КАРТА НЕ НАЙДЕНА");
                    } else {
                        mission_brief_open(e, 1);
                    }
                }
                break;
            }
            if (e->sortie_screen == 0) {
                /* T-0125: список ВЫСАДКИ — [B] входит в выбранный пункт:
                 * 0 МИССИИ, 1 ЗАЧИСТКА СКИТАЛЬЦА (радар), 2 ПОИСКОВАЯ МИССИЯ (патруль). */
                if (e->g.marine.activeActionType == WAH_ACTION_PATROL) {
                    /* T-0131: активное задание — пункт «ОТОЗВАТЬ» (подтверждение). */
                    e->patrol_cancel_confirm = 1;
                    e->dirty = 1;
                    break;
                }
                if (emu_busy_toast(e)) {
                    break; /* T-0103 (доп. 23.12): высадки/поисковые закрыты */
                }
                if (e->sortie_list_cursor == 0) {
                    e->sortie_screen = 2;
                    if (e->mission_cursor < 0 || e->mission_cursor >= WAH_MISSION_COUNT) {
                        e->mission_cursor = 0;
                    }
                    e->dirty = 1;
                    break;
                }
                e->sortie_mode = (e->sortie_list_cursor == 1) ? 0 : 1;
                if (!emu_sortie_mode_available(e, e->sortie_mode)) {
                    emu_toast(e, "НЕДОСТУПНО");
                    break;
                }
                e->sortie_screen = 1;
                e->sortie_cursor = emu_sortie_next_in_mode(e, e->sortie_mode,
                                                           sortie_mode_base(e->sortie_mode) - 1, 1);
                e->dirty = 1;
                break;
            }
            if (emu_busy_toast(e)) {
                break; /* T-0103 (доп. 23.12): высадки/поисковые закрыты */
            }
            if (!emu_sortie_choice_get(e, e->sortie_cursor, &opt) || !opt.available) {
                e->sortie_cursor = emu_sortie_next_available(e, e->sortie_cursor, 1);
                if (!emu_sortie_choice_get(e, e->sortie_cursor, &opt)) {
                    break;
                }
            }
            if (!opt.available) {
                emu_toast(e, "НЕДОСТУПНО");
                break;
            }
            /* T-0058: подтверждение [B] в модалке 2/7 — сначала заставка «ВЫСАДКА»;
             * fsm_start_sortie/patrol вызовет splash_finish (авто ~2.3 с или [B]-скип). */
            splash_begin(e, opt.is_patrol, opt.val);
            break;
        }
        case EMU_PAGE_RITUAL: {
            if (e->ritual_card) {
                ritual_apply_selected(e);
            } else if (emu_busy_toast(e)) {
                /* T-0103 (доп. 23.12): «ЗАНЯТ: АПОТЕКАРИОН (01:25)» */
            } else {
                e->ritual_card = 1;
                if (e->ritual_cursor == 1) {
                    int maxc = game_ritual_apothecary_max_choice(&e->g);

                    e->ritual_apoth_hp = (maxc > 0 && maxc < 10) ? maxc : 10;
                } else if (e->ritual_cursor == 0) {
                    /* T-0103: Ремонт — свой выбор объёма AR, по умолчанию 10. */
                    int maxc = game_ritual_repair_max_choice(&e->g);

                    e->ritual_repair_ar = (maxc > 0 && maxc < 10) ? maxc : 10;
                }
                e->dirty = 1;
            }
            break;
        }
        case EMU_PAGE_BRIDGE:
            break; /* T-0130: подэкран Досье — [B] ничего не делает (долгое [B] — назад) */
        case EMU_PAGE_RELIQUARY:
            e->relic_tab = (e->relic_tab + 1) % 4;
            e->relic_cursor = 0;
            break;
        case EMU_PAGE_CHRONICLE:
            e->chron_tab = (e->chron_tab + 1) % 3;
            e->chron_scroll = 0;
            break;
        case EMU_PAGE_COGITATOR:
            switch (e->cog_cursor) {
            case 0:
                e->brightness_idx = (e->brightness_idx + 1) % EMU_BRIGHT_COUNT;
                emu_toast(e, "ЯРКОСТЬ ИЗМЕНЕНА");
                break;
            case 1:
                e->sound_on = !e->sound_on;
                emu_toast(e, e->sound_on ? "ЗВУК: ВКЛ" : "ЗВУК: ВЫКЛ");
                break;
            case 2: {
                /* T-0132: «УСКОРЕНИЕ ×5» — тот же переключатель, 1 ↔ 5. */
                uint8_t ts = (game_time_scale(&e->g) == 5u) ? 1u : 5u;
                game_set_time_scale(&e->g, ts, e->epoch);
                emu_toast(e, ts == 5u ? "УСКОРЕНИЕ: X5" : "УСКОРЕНИЕ: X1");
                (void)emu_save(e);
                break;
            }
            case 3:
                if (!e->cog_confirm) {
                    e->cog_confirm = 1;
                    emu_toast(e, "B ЕЩЁ РАЗ - СБРОС");
                } else {
                    e->cog_confirm = 0;
                    emu_reset_progress(e);
                    emu_toast(e, "ПРОГРЕСС СБРОШЕН");
                }
                break;
            default:
                break;
            }
            e->dirty = 1;
            break;
        default:
            break;
        }
        break;
    case ST_ORDER:
        if (!e->g.progress.dailyQuestClaimed && e->g.progress.dailyQuestProgress > 0u) {
            if (game_daily_claim(&e->g) == 0) {
                emu_toast(e, "ПРИКАЗ ВЫПОЛНЕН");
            }
        }
        fsm_to_main(&e->g);
        e->dirty = 1;
        break;
    case ST_SORTIE: {
        int res;
        if (e->g.radar.status != WAH_RADAR_ACTIVE) {
            break;
        }
        res = wah_combat_press_b(&e->g);
        if (res == 1) {
            emu_flash(e, "КРИТ!", EMU_COL_GOLD_BRIGHT, 500.0);
        } else if (res == 2) {
            emu_flash(e, "ПОПАДАНИЕ", EMU_COL_FG, 350.0);
        } else if (res == 3) {
            emu_flash(e, "ПАРИРОВАНИЕ!", EMU_COL_GOLD_BRIGHT, 750.0);
        } else if (res == 4) {
            /* T-0124: без крестика — холостой (ни патрона, ни нагрева, ни штрафа). */
            emu_flash(e, "ХОЛОСТОЙ", EMU_COL_FG, 250.0);
        } else if (res == 0) {
            emu_flash(e, "ПРОМАХ", EMU_COL_RED_BRIGHT, 400.0);
        } else if (res == -2) {
            if (wah_combat_radar_reloading(&e->g)) {
                emu_flash(e, "ПЕРЕЗАРЯДКА", EMU_COL_GOLD_BRIGHT, 400.0);
            } else {
                emu_flash(e, e->g.radar.jammed ? "JAM! [A]" : "БЛОК", EMU_COL_RED_BRIGHT, 350.0);
                if (e->g.radar.jammed) {
                    /* T-0096: попытка выстрела с клином — снова баннер по центру. */
                    e->radar_msg_kind = 1;
                    e->radar_msg_until_ms = e->now_ms + 1200.0;
                }
            }
        }
        e->dirty = 1;
        break;
    }
    case ST_RESULT:
    case ST_DEATH:
    case ST_BURIAL:
    case ST_DEATH_COMPANY:
        break; /* T-0101: финальные экраны — только [C], [B] здесь не работает */
    case ST_MEMORIAL:
        fsm_memorial_successor(&e->g);
        e->dirty = 1;
        break;
    case ST_NEW_RECRUIT:
        fsm_new_recruit_ack(&e->g);
        e->page = 0;
        e->dirty = 1;
        break;
    case ST_PATROL_AWAY:
        fsm_to_main(&e->g);
        e->page = 0;
        e->dirty = 1;
        break;
    case ST_SLEEP:
        fsm_wake(&e->g, e->epoch);
        e->dirty = 1;
        break;
    default:
        break;
    }
    sync_after_core(e);
}

static void handle_long_b(Emu *e)
{
    if (e == NULL) {
        return;
    }
    if (e->patrol_cancel_confirm) {
        return; /* T-0131: в модалке отзыва долгое [B] ничего не делает */
    }
    if (e->loadout_active) {
        emu_loadout_close(e);
        return;
    }
    if (e->mission_menu_active) {
        emu_mission_menu_close(e);
        return;
    }
    if (e->map_active) {
        /* T-0087: долгое [B] — шаг назад (медленнее); на паузе плашки и в волне ходить нельзя. */
        if (e->map_pause) {
            return;
        }
        if (wah_mission_walk_allowed(&e->mission)) {
            (void)wah_walk_step(&e->walk, 1);
        }
        return;
    }
    if (e->splash_active) {
        return; /* T-0058: долгое [B] на заставке ничего не делает */
    }
    if (e->rankup_active) {
        return; /* T-0079b: долгое [B] на окне «НОВЫЙ РАНГ» ничего не делает */
    }
    if (e->trial_active) {
        return; /* T-0079d: во время испытания долгое [B] не выходит из ритуала */
    }
    switch (e->g.state) {
    case ST_MAIN:
        if (e->page == EMU_PAGE_BRIDGE) {
            /* v3.3: долгое [B] на Мостике — сон. */
            fsm_sleep(&e->g, e->epoch);
            (void)emu_save(e);
            e->dirty = 1;
        }
        break;
    case ST_LIST:
        if (e->page == EMU_PAGE_BRIDGE && e->dossier_open) {
            /* T-0130: из Досье назад — на Мостик (раздел), а не в «меню Досье». */
            e->dossier_open = 0;
            e->dossier_scroll = 0;
            fsm_to_main(&e->g);
        } else if (e->page == EMU_PAGE_SORTIE && e->sortie_screen == 1) {
            /* T-0079b/T-0125: со второго экрана — назад к списку ВЫСАДКИ. */
            e->sortie_screen = 0;
            e->sortie_list_cursor = (e->sortie_mode == 0) ? 1 : 2;
        } else if (e->page == EMU_PAGE_SORTIE && e->sortie_screen == 2) {
            /* T-0125: из списка миссий — назад к списку ВЫСАДКИ (пункт МИССИИ). */
            e->sortie_screen = 0;
            e->sortie_list_cursor = 0;
        } else if (e->page == EMU_PAGE_RITUAL && e->ritual_card) {
            e->ritual_card = 0; /* из карточки — назад к селектору */
        } else {
            e->ritual_card = 0;
            e->sortie_screen = 0;
            fsm_to_main(&e->g);
        }
        e->dirty = 1;
        break;
    case ST_ORDER:
        fsm_to_main(&e->g);
        e->dirty = 1;
        break;
    case ST_RESULT:
        break; /* T-0101: итоги закрываются только [C] ДАЛЬШЕ, долгое [B] не работает */
    case ST_SLEEP:
        fsm_wake(&e->g, e->epoch);
        e->dirty = 1;
        break;
    case ST_PATROL_AWAY:
        /* T-0131: долгое [B] на экране активного патруля — «ОТОЗВАТЬ?» */
        if (e->g.marine.activeActionType == WAH_ACTION_PATROL) {
            e->patrol_cancel_confirm = 1;
        }
        e->dirty = 1;
        break;
    default:
        break;
    }
    sync_after_core(e);
}

void emu_button_down(Emu *e, int button)
{
    if (e == NULL || button < 0 || button >= EMU_BTN_COUNT) {
        return;
    }
    if (e->g.state == ST_BOOT) {
        emu_finish_boot(e);
    }
    if (e->g.state == ST_SLEEP) {
        e->btn_down[button] = 1;
        e->btn_suppress[button] = 1;
        e->btn_long_fired[button] = 1;
        e->btn_down_ms[button] = e->now_ms;
        fsm_wake(&e->g, e->epoch);
        sync_after_core(e);
        return;
    }
    e->btn_down[button] = 1;
    e->btn_suppress[button] = 0;
    e->btn_long_fired[button] = 0;
    e->btn_down_ms[button] = e->now_ms;
    e->btn_next_repeat_ms[button] = e->now_ms + 400.0;
    /* T-0101: анти-спам [B] на плашке — засчитывается только новое нажатие
     * (кнопка была отпущена) не раньше 300 мс после появления плашки. */
    if (button == EMU_BTN_B && e->map_active && e->map_pause &&
        !e->map_results && e->now_ms - e->map_plaque_ms >= 300.0) {
        e->map_plaque_armed = 1;
    }
    /* T-0086: клик кнопки (в карте и меню) — событие CLICK. */
    if (e->map_active) {
        wah_snd_event_note(&e->snd, WAH_SND_CLICK);
    }
    if (button == EMU_BTN_C && e->g.state == ST_SORTIE &&
        e->g.radar.status == WAH_RADAR_ACTIVE) {
        wah_radar_press_c_hold_begin(&e->g);
        e->btn_radar_c_hold[button] = 1;
    }
}

void emu_button_up(Emu *e, int button)
{
    if (e == NULL || button < 0 || button >= EMU_BTN_COUNT) {
        return;
    }
    if (!e->btn_down[button]) {
        return;
    }
    e->btn_down[button] = 0;
    if (e->btn_suppress[button]) {
        e->btn_suppress[button] = 0;
        e->btn_long_fired[button] = 0;
        return;
    }
    if (button == EMU_BTN_C && e->btn_radar_c_hold[button]) {
        e->btn_radar_c_hold[button] = 0;
        wah_radar_press_c_hold_end(&e->g);
        e->btn_long_fired[button] = 0;
        sync_after_core(e);
        return;
    }
    if (!e->btn_long_fired[button]) {
        if (button == EMU_BTN_B) {
            handle_short_b(e);
        } else {
            handle_short_ac(e, button);
        }
    }
    e->btn_long_fired[button] = 0;
    sync_after_core(e);
}

/* T-0079a: крестики убитых — место цели на радаре (x,y) и время до 2.5 с. */
static void radar_marks_add(Emu *e, int x, int y)
{
    int i = e->mark_next & 7;
    e->mark_x[i] = x;
    e->mark_y[i] = y;
    e->mark_until_ms[i] = (uint32_t)e->now_ms + 2500u;
    e->mark_next++;
}

static void radar_marks_update(Emu *e)
{
    const wah_radar *r = &e->g.radar;
    int i;
    int rings = (int)r->rings;
    double last, outer = 78.0, inner = 14.0;

    if (r->status != WAH_RADAR_ACTIVE) {
        e->mark_prev_kills = r->kills;
        for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
            e->mark_prev_active[i] = r->blips[i].active;
        }
        return;
    }
    if (r->kills == (uint16_t)(e->mark_prev_kills + 1u)) {
        for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
            if (e->mark_prev_active[i] && !r->blips[i].active) {
                double pos = (double)e->mark_prev_ring[i] +
                             (double)e->mark_prev_micro[i] / 4.0;
                double rad;
                double ang = (double)(e->mark_prev_angle[i] % 360u) * 3.14159265358979323846 / 180.0;
                if (rings < 2) {
                    rad = 24.0 - pos * 8.0;
                } else {
                    last = (double)(rings - 1);
                    rad = (pos <= last) ? outer + (inner - outer) * (pos / last)
                                        : inner * (1.0 - (pos - last));
                }
                if (rad < 0.0) {
                    rad = 0.0;
                }
                radar_marks_add(e, EMU_RADAR_CX + (int)(sin(ang) * rad + 0.5),
                                EMU_RADAR_CY - (int)(cos(ang) * rad + 0.5));
                break;
            }
        }
    }
    e->mark_prev_kills = r->kills;
    for (i = 0; i < (int)WAH_MAX_BLIPS; i++) {
        e->mark_prev_active[i] = r->blips[i].active;
        e->mark_prev_ring[i] = r->blips[i].ring;
        e->mark_prev_micro[i] = r->blips[i].micro;
        e->mark_prev_angle[i] = r->blips[i].angle;
    }
}

/* T-0079d: карточка дозор-события перед итогами поисковой миссии (патруля). */
static void event_card_update(Emu *e)
{
    if (e->card_active) {
        e->last_state = e->g.state;
        return;
    }
    if (e->last_state != ST_RESULT && e->g.state == ST_RESULT &&
        e->g.report.kind == WAH_REPORT_PATROL) {
        e->card_active = 1;
        /* T-0079d: архетип привязан к часам поисковой миссии (1/2/3 ч). */
        e->card_event = wah_card_event_pick_for(&e->g, e->g.report.duration_h);
        e->card_choice = 0;
        e->card_done = 0;
        e->card_res[0] = '\0';
        e->dirty = 1;
    }
    e->last_state = e->g.state;
}

void emu_update(Emu *e, double dt_ms)
{
    int i;

    if (e == NULL) {
        return;
    }
    if (dt_ms < 0.0) {
        dt_ms = 0.0;
    }
    e->now_ms += dt_ms;
    e->frames++;

    /* T-0130: глубина навигации сменилась — запустить шторку входа/выхода. */
    {
        int depth = emu_nav_depth(e);
        if (depth != e->nav_prev_depth) {
            e->nav_prev_depth = depth;
            e->nav_anim_dir = (depth > 0) ? 1 : -1;
            e->nav_anim_start_ms = e->now_ms;
            e->nav_anims++;
        }
    }

    ritual_quick_update(e);
    ritual_trial_update(e); /* T-0079d: 3 импульса испытания Чаши/Молитвы */

    /* T-0085: экран СБОР до миссии — игровое время и ядро стоят; долгое [B] —
     * назад (отмена СБОРа, карта не стартует). */
    if (e->loadout_active) {
        if (e->btn_down[EMU_BTN_B] && !e->btn_long_fired[EMU_BTN_B] &&
            !e->btn_suppress[EMU_BTN_B] &&
            e->now_ms - e->btn_down_ms[EMU_BTN_B] >= 1000.0) {
            e->btn_long_fired[EMU_BTN_B] = 1;
            emu_loadout_close(e);
        }
        return;
    }
    /* T-0088: экран выбора миссии кампании — игровое время стоит; долгое [B] — назад. */
    if (e->mission_menu_active) {
        if (e->btn_down[EMU_BTN_B] && !e->btn_long_fired[EMU_BTN_B] &&
            !e->btn_suppress[EMU_BTN_B] &&
            e->now_ms - e->btn_down_ms[EMU_BTN_B] >= 1000.0) {
            e->btn_long_fired[EMU_BTN_B] = 1;
            emu_mission_menu_close(e);
        }
        return;
    }
    /* T-0105: экран брифинга миссии — время стоит; долгое [B] — назад. */
    if (e->mission_brief_active) {
        if (e->btn_down[EMU_BTN_B] && !e->btn_long_fired[EMU_BTN_B] &&
            !e->btn_suppress[EMU_BTN_B] &&
            e->now_ms - e->btn_down_ms[EMU_BTN_B] >= 1000.0) {
            e->btn_long_fired[EMU_BTN_B] = 1;
            mission_brief_back_action(e);
        }
        return;
    }

    if (e->g.state == ST_BOOT) {
        e->boot_ms += dt_ms;
        if (e->boot_ms >= 600.0) {
            emu_finish_boot(e);
        }
        return;
    }

    /* T-0082: ходьба по карте — на реальных мс, ядро/голод/сейв не трогаем;
     * долгое [A] — выход из карты (в TZ долгое [B] занято шагом назад). */
    if (e->map_active) {
        int was_done;
        int prev_in_exit;
        int now_in_exit;

        /* T-0087: плашка взаимодействия — пауза: dt = 0 для ходьбы, волны, боя и heat. */
        if (e->map_pause) {
            return;
        }
        /* T-0101: экран итогов миссии — карта стоит, пока игрок не нажмёт [C]. */
        if (e->map_results) {
            return;
        }
        was_done = e->mission.mission_done;
        prev_in_exit = e->map_in_exit;
        {
            int ptx = (int)e->walk.x;
            int pty = (int)e->walk.y;

            wah_walk_update(&e->walk, dt_ms);
            /* T-0140 (TZ_V9 §2): шаг на новый тайл — ТРЕВОГА +0.4. */
            if (!e->mission.mission_done && !e->mission.failed &&
                ((int)e->walk.x != ptx || (int)e->walk.y != pty)) {
                wah_mission_alarm_step(&e->mission);
            }
        }
        /* T-0143: дуэль с Патриархом (миссия 20) — подход на манхэттен <= 2
         * запускает бой; урон промаха парирования идёт в HP бойца. */
        if (!e->mission.mission_done && !e->mission.failed &&
            wah_mission_patriarch_spawned(&e->mission)) {
            int pdmg = wah_mission_patriarch_update(&e->mission, dt_ms,
                                                    (int)e->walk.x,
                                                    (int)e->walk.y, &e->g);

            if (pdmg > 0) {
                e->dmg_flash_until_ms = e->now_ms + EMU_DMG_FLASH_MS;
                e->dmg_flashes++;
                emu_toast(e, "ПРОМАХ ПАРИРОВАНИЯ — 20 УРОНА");
            }
            if (e->g.marine.hp == 0u || e->g.pendingDeath) {
                emu_map_stop(e);
                sync_after_core(e);
                return;
            }
        }
        /* T-0100: встал на скрытую ловушку — пауза, плашка «ЗАСАДА», warning. */
        if (!e->mission.mission_done && !e->mission.failed &&
            !e->mission.ambush_active &&
            wah_mission_trap_check(&e->mission, (int)e->walk.x, (int)e->walk.y)) {
            wah_snd_event_note(&e->snd, WAH_SND_WARNING);
            map_plaque(e, EMU_PLAQUE_AMBUSH, EMU_PLAQUE_T_AMBUSH, NULL,
                       EMU_PLAQUE_HINT_CONTINUE);
            return; /* пауза: dt=0 для волн/боя/таймера */
        }
        {
            int was_failed = e->mission.failed;
            wah_mission_update(&e->mission, dt_ms, (int)e->walk.x, (int)e->walk.y);
            if (!was_failed && e->mission.failed) {
                /* T-0109: провал по таймеру — боец жив, HP = min(текущее,
                 * 20% от maxHP); миссия не засчитана, наград нет. */
                int hp = (int)e->g.marine.hp;
                int maxhp = (int)wah_max_hp(&e->g.progress, &e->g.marine);
                int cap = maxhp * WAH_MISSION_FAIL_HP_MAX_PCT / 100;
                if (hp > cap) {
                    hp = cap;
                }
                if (hp < 1) {
                    hp = 1;
                }
                e->g.marine.hp = (uint16_t)hp;
                map_results_capture(e, 0, NULL); /* T-0101: итоги провала */
                map_plaque(e, EMU_PLAQUE_TIME_UP, EMU_PLAQUE_T_TIME_UP,
                           EMU_PLAQUE_T_TIME_UP_SUB, NULL);
                return;
            }
        }
        /* T-0107: старт волны — плашка на полэкрана «КСЕНОСЫ АТАКУЮТ» (первая)
         * / «ВОЛНА N — ОХОТА» и пауза; снимается [C] ПРОДОЛЖИТЬ (как засада). */
        if (e->mission.waves_started > e->wave_seen) {
            const char *wt;

            e->wave_seen = e->mission.waves_started;
            e->wave_banners++;
            if (e->mission.waves_started <= 1u) {
                wt = EMU_PLAQUE_T_WAVE_FIRST;
            } else {
                snprintf(e->wave_title_buf, sizeof(e->wave_title_buf),
                         EMU_PLAQUE_T_WAVE_FMT, (unsigned)e->mission.waves_started);
                wt = e->wave_title_buf;
            }
            map_plaque(e, EMU_PLAQUE_WAVE, wt, NULL, EMU_PLAQUE_HINT_CONTINUE);
            e->dirty = 1;
            return; /* пауза: dt=0 для волн/боя/таймера до [C] */
        }
        /* T-0084: бой на карте — автоогонь, heat, BFS-генокрады, ближний бой. */
        wah_battle_update(&e->battle, &e->mission, &e->walk, &e->g, dt_ms,
                          (int)e->walk.x, (int)e->walk.y);
        /* T-0102: укус генокрада — красная вспышка экрана (~200 мс) и «УКУС». */
        if (e->battle.mob_hits > e->prev_battle_mob_hits) {
            e->prev_battle_mob_hits = e->battle.mob_hits;
            e->dmg_flash_until_ms = e->now_ms + EMU_DMG_FLASH_MS;
            e->dmg_flashes++;
            e->bite_until_ms = e->now_ms + EMU_BITE_SHOW_MS;
        }
        /* T-0086: звуковые события карты (выстрел/попадание/вопль/сирена/дверь/
         * шаг/писк радара) — счётчики и лог в e->snd; проигрывает звуковой слой. */
        (void)wah_snd_map_poll(&e->snd, e, dt_ms);
        if (e->g.marine.hp == 0u || e->g.pendingDeath || e->g.pendingBurial) {
            /* T-0107: боец погиб в миссии — сразу конец миссии и экран ГИБЕЛЬ,
             * без продолжения миссии (новым бойцом/Дредноутом). */
            emu_map_stop(e);
            sync_after_core(e);
            return;
        }
        now_in_exit = wah_mission_exit_zone_hit(e->walk.def, (int)e->walk.x, (int)e->walk.y);
        if (!was_done && e->mission.mission_done) {
            static char rsub[56];
            static char finalsub[96];
            wah_mission_reward rw;

            /* T-0083: пройдена — флаг missionsDone в прогрессе (бит миссии-1). */
            e->g.progress.missionsDone |=
                1u << (unsigned)(e->mission.mission_no > 0u
                                     ? e->mission.mission_no - 1u
                                     : 0u);
            /* T-0095: награда за миссию — реквизиция, XP, реликвия (запись
             * в прогресс/реликвию/хроники), строка в плашку. */
            rw.req = 0;
            rw.xp = 0;
            rw.relic = -1;
            if (wah_mission_grant_reward(&e->mission, &e->g, &rw)) {
                if (rw.relic >= 0) {
                    snprintf(rsub, sizeof(rsub), "РЕКВ +%d · XP +%d · РЕЛИКВИЯ",
                             rw.req, rw.xp);
                } else {
                    snprintf(rsub, sizeof(rsub), "РЕКВ +%d · XP +%d", rw.req, rw.xp);
                }
            } else {
                rsub[0] = '\0';
            }
            /* T-0143: финал кампании — ачивка Патриарха и экран
             * «ПАТРИАРХ ПОВЕРЖЕН» с лором «ГРЕХ ПРОКЛЯТИЯ ЗАЧИЩЕН». */
            if (e->mission.mission_no == WAH_MISSION_COUNT &&
                wah_patriarch_victory(&e->mission.patriarch)) {
                (void)wah_progression_unlock_trigger(&e->g,
                                                     WCH_ACH_PATRIARCH_KILLED);
                /* Строка лора одна: с «РЕКВ/XP» не влезает в 240 px. */
                snprintf(finalsub, sizeof(finalsub), "%s",
                         wah_patriarch_lore_text());
                map_results_capture(e, 1, &rw);
                map_plaque(e, EMU_PLAQUE_MISSION_DONE,
                           wah_patriarch_victory_text(), finalsub, NULL);
            } else {
                /* T-0087: плашка «МИССИЯ ВЫПОЛНЕНА» и пауза до [B]. */
                map_results_capture(e, 1, &rw); /* T-0101: снимок для экрана итогов */
                map_plaque(e, EMU_PLAQUE_MISSION_DONE, EMU_PLAQUE_T_DONE,
                           (rsub[0] != '\0') ? rsub : NULL, NULL);
            }
            (void)emu_save(e);
        } else if (now_in_exit && !prev_in_exit && !e->mission.mission_done) {
            /* T-0087: вход в exit-зону с невыполненной целью — плашка эвакдвери. */
            map_plaque(e, EMU_PLAQUE_EXIT_LOCKED, EMU_PLAQUE_T_EXIT,
                       EMU_PLAQUE_T_EXIT_CLOSED, NULL);
        }
        e->map_in_exit = now_in_exit;
        if (e->btn_down[EMU_BTN_B] && !e->btn_long_fired[EMU_BTN_B] &&
            !e->btn_suppress[EMU_BTN_B] &&
            e->now_ms - e->btn_down_ms[EMU_BTN_B] >= 1000.0) {
            e->btn_long_fired[EMU_BTN_B] = 1;
            if (wah_mission_walk_allowed(&e->mission)) {
                (void)wah_walk_step(&e->walk, 1); /* долгое [B] — шаг назад */
            }
        }
        if (e->btn_down[EMU_BTN_A] && !e->btn_long_fired[EMU_BTN_A] &&
            !e->btn_suppress[EMU_BTN_A] &&
            e->now_ms - e->btn_down_ms[EMU_BTN_A] >= 1000.0) {
            e->btn_long_fired[EMU_BTN_A] = 1;
            emu_map_stop(e);
        }
        /* T-0095: долгое [C] на тайле двери — закрыть дверь за собой. */
        if (e->btn_down[EMU_BTN_C] && !e->btn_long_fired[EMU_BTN_C] &&
            !e->btn_suppress[EMU_BTN_C] && !e->btn_radar_c_hold[EMU_BTN_C] &&
            e->now_ms - e->btn_down_ms[EMU_BTN_C] >= 1000.0) {
            e->btn_long_fired[EMU_BTN_C] = 1;
            if (wah_mission_walk_allowed(&e->mission)) {
                if (wah_walk_close_door(&e->walk)) {
                    emu_toast(e, "ДВЕРЬ ЗАКРЫТА");
                    e->dirty = 1;
                } else {
                    emu_toast(e, "НЕ НА ДВЕРИ");
                }
            }
        }
        return;
    }

    /* T-0058: заставка «ВЫСАДКА» идёт на реальных мс (dt_ms, не time_mult/timeScale);
     * ядро, таймеры миссии/голода/жажды/патруля и сейв до её конца не трогаем. */
    if (e->splash_active) {
        /* T-0092: звук высадки — космос (hulkfx_29) и приземление (hulkfx_39);
         * poll сам отслеживает переходы заставки и пишет события в e->snd. */
        (void)wah_snd_map_poll(&e->snd, e, dt_ms);
        splash_update(e);
        return;
    }

    /* Долгое B (1 с). */
    if (e->btn_down[EMU_BTN_B] && !e->btn_long_fired[EMU_BTN_B] &&
        e->now_ms - e->btn_down_ms[EMU_BTN_B] >= 1000.0 &&
        !e->btn_suppress[EMU_BTN_B]) {
        e->btn_long_fired[EMU_BTN_B] = 1;
        handle_long_b(e);
    }
    /* T-0131: долгое [C] (1 с) в Логове на Мостике — отзыв патруля. */
    if (e->g.state == ST_MAIN && e->btn_down[EMU_BTN_C] &&
        !e->btn_long_fired[EMU_BTN_C] &&
        e->now_ms - e->btn_down_ms[EMU_BTN_C] >= 1000.0 &&
        !e->btn_suppress[EMU_BTN_C]) {
        e->btn_long_fired[EMU_BTN_C] = 1;
        handle_long_c(e);
    }
    /* Автоповтор A/C. */
    for (i = 0; i < EMU_BTN_COUNT; i++) {
        if (i == EMU_BTN_B || !e->btn_down[i] || e->btn_suppress[i] ||
            e->btn_long_fired[i]) {
            continue;
        }
        if (i == EMU_BTN_C && e->g.state == ST_SORTIE) {
            continue; /* удержание C на радаре — эвакуация */
        }
        if (i == EMU_BTN_C && e->g.state == ST_MAIN) {
            continue;
        }
        if (i == EMU_BTN_A && e->g.state == ST_MAIN) {
            continue;
        }
        if (e->now_ms >= e->btn_next_repeat_ms[i]) {
            e->btn_next_repeat_ms[i] = e->now_ms + 120.0;
            if (e->g.state == ST_LIST || e->g.state == ST_MEMORIAL ||
                (e->g.state == ST_SORTIE && i == EMU_BTN_A)) {
                handle_short_ac(e, i);
            }
        }
    }

    if (e->g.state != ST_SLEEP && e->g.state != ST_DEATH &&
        e->g.state != ST_MEMORIAL && e->g.state != ST_NEW_RECRUIT &&
        e->g.state != ST_DEATH_COMPANY && e->g.state != ST_BURIAL) {
        double ms = dt_ms * e->time_mult;
        e->epoch_acc_ms += ms;
        while (e->epoch_acc_ms >= 1000.0) {
            e->epoch_acc_ms -= 1000.0;
            e->epoch++;
        }
        wah_tick_advance_ex(&e->g, e->epoch, 0u, NULL);
        /* T-0119: Молитва завершилась — тост, что сброшено. */
        {
            int art_now = (e->g.marine.activeActionType == WAH_ACTION_RITUAL_ART) ? 1 : 0;
            if (e->ritual_was_art && !art_now) {
                char abuf[64];
                snprintf(abuf, sizeof(abuf), "МОЛИТВА: ЖАЖДА В НОЛЬ, ЯРОСТЬ -%d",
                         game_prayer_rg_relief(&e->g, e->g.marine.prayerHours));
                emu_toast(e, abuf);
                e->dirty = 1;
            }
            e->ritual_was_art = art_now;
        }
        if (e->g.state == ST_SORTIE && e->g.radar.status == WAH_RADAR_ACTIVE) {
            uint32_t ma = (uint32_t)ms;
            if (ma == 0u && ms > 0.0) {
                ma = 1u;
            }
            if (ma > 0u) {
                wah_radar_advance(&e->g, ma);
            }
        }
        sync_after_core(e);
        if (e->patrol_cancel_confirm &&
            e->g.marine.activeActionType != WAH_ACTION_PATROL) {
            e->patrol_cancel_confirm = 0; /* патруль завершился сам — модалку закрыть */
            e->dirty = 1;
        }
        /* T-0096: клин/перегрев — крупное сообщение по центру радара на 1–2 с. */
        if (e->g.state == ST_SORTIE && e->g.radar.status == WAH_RADAR_ACTIVE) {
            if (e->g.radar.jammed && !e->radar_prev_jammed) {
                e->radar_msg_kind = 1;
                e->radar_msg_until_ms = e->now_ms + 1600.0;
            } else if (!e->g.radar.jammed && e->radar_prev_jammed) {
                e->radar_msg_kind = 2;
                e->radar_msg_until_ms = e->now_ms + 900.0;
            }
            e->radar_prev_jammed = e->g.radar.jammed;
        } else {
            e->radar_prev_jammed = 0u;
        }
        event_card_update(e);
        radar_marks_update(e);
        if (e->dirty && !e->no_save && e->now_ms - e->last_save_ms >= 1000.0) {
            (void)emu_save(e);
        }
    }
}
