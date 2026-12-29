#include "patriarch.h"

#include <string.h>

/* T-0143: финальный бой с Патриархом. Состояние — чистая функция от времени и
 * нажатий [B], без привязки к карте/эмулятору: интеграция (миссия 20, HUD,
 * реликвия, ачивка) вызывает update() каждый тик и press_b() на [B]. */

static int pct_of(int val, int pct)
{
    /* Округление вниз, как pct_apply в mapbattle. */
    int r = (val * pct) / 100;

    return r;
}

static void enter_rhythm(wah_patriarch *p)
{
    p->state = WAH_PAT_RHYTHM;
    p->t_ms = 0.0;
    p->swing_left = 0u;
    p->seq_ok = 0u;
    p->double_swing = (p->phase >= 2u) ? 1u : 0u;
}

static void begin_sequence(wah_patriarch *p)
{
    p->double_swing = (p->phase >= 2u) ? 1u : 0u;
    p->swing_left = p->double_swing ? 2u : 1u;
    p->seq_ok = 1u;
    p->state = WAH_PAT_WINDUP;
    p->t_ms = 0.0;
}

/* Серия замахов продолжится (двойной замах) или уйдём в ритм. */
static void after_swing(wah_patriarch *p)
{
    if (p->seq_ok && p->swing_left > 1u) {
        p->swing_left--;
        p->state = WAH_PAT_WINDUP;
        p->t_ms = 0.0;
        return;
    }
    enter_rhythm(p);
}

void wah_patriarch_init(wah_patriarch *p, int hp)
{
    if (p == NULL) {
        return;
    }
    memset(p, 0, sizeof(*p));
    p->hp_max = (hp > 0) ? hp : WAH_PATRIARCH_HP;
    p->hp = p->hp_max;
    p->phase = 1u;
    p->state = WAH_PAT_WAIT;
    p->double_swing = 0u;
}

void wah_patriarch_start(wah_patriarch *p)
{
    if (p == NULL || p->state != WAH_PAT_WAIT) {
        return;
    }
    p->phase = (uint8_t)wah_patriarch_phase_for_hp(p);
    enter_rhythm(p);
}

int wah_patriarch_phase_for_hp(const wah_patriarch *p)
{
    if (p == NULL || p->hp_max <= 0) {
        return 1;
    }
    if (p->hp <= 0) {
        return 3;
    }
    /* Сравнение без деления: 66% от 120 = 79.2 → HP 80 ещё фаза 1, 79 — уже 2. */
    if (p->hp * 100 <= WAH_PATRIARCH_PHASE3_HP_PCT * p->hp_max) {
        return 3;
    }
    if (p->hp * 100 <= WAH_PATRIARCH_PHASE2_HP_PCT * p->hp_max) {
        return 2;
    }
    return 1;
}

double wah_patriarch_rhythm_ms(const wah_patriarch *p)
{
    int phase = (p != NULL) ? (int)p->phase : 1;

    if (phase >= 3) {
        return WAH_PATRIARCH_RHYTHM_P3_MS;
    }
    if (phase == 2) {
        return WAH_PATRIARCH_RHYTHM_P2_MS;
    }
    return WAH_PATRIARCH_RHYTHM_P1_MS;
}

int wah_patriarch_combo_pct(const wah_patriarch *p)
{
    int step;

    if (p == NULL) {
        return 100;
    }
    step = (int)p->combo;
    if (step >= WAH_PATRIARCH_COMBO_STEPS) {
        step = WAH_PATRIARCH_COMBO_STEPS - 1;
    }
    return 100 + WAH_PATRIARCH_COMBO_STEP_PCT * step;
}

int wah_patriarch_hit_dmg(const wah_patriarch *p)
{
    return pct_of(WAH_PATRIARCH_HIT_DMG, wah_patriarch_combo_pct(p));
}

int wah_patriarch_update(wah_patriarch *p, double dt_ms)
{
    int dmg_out = 0;
    int guard = 0;

    if (p == NULL || dt_ms <= 0.0) {
        return 0;
    }
    if (p->state == WAH_PAT_WAIT || p->state == WAH_PAT_DEAD ||
        p->state == WAH_PAT_FAILED) {
        return 0;
    }
    p->t_ms += dt_ms;
    while (guard++ < 64) {
        if (p->state == WAH_PAT_RHYTHM) {
            if (p->t_ms < wah_patriarch_rhythm_ms(p)) {
                break;
            }
            p->t_ms -= wah_patriarch_rhythm_ms(p);
            begin_sequence(p);
            continue;
        }
        if (p->state == WAH_PAT_WINDUP) {
            if (p->t_ms < WAH_PATRIARCH_WINDUP_MS) {
                break;
            }
            p->t_ms -= WAH_PATRIARCH_WINDUP_MS;
            p->state = WAH_PAT_PARRY;
            continue;
        }
        if (p->state == WAH_PAT_PARRY) {
            if (p->t_ms < WAH_PATRIARCH_PARRY_MS) {
                break;
            }
            /* Промах парирования: 20 урона игроку, комбо = 0, серия рвётся. */
            p->t_ms -= WAH_PATRIARCH_PARRY_MS;
            p->parry_misses++;
            p->combo = 0u;
            p->seq_ok = 0u;
            dmg_out += WAH_PATRIARCH_MISS_DMG;
            after_swing(p);
            continue;
        }
        if (p->state == WAH_PAT_REPLY) {
            if (p->t_ms < WAH_PATRIARCH_REPLY_MS) {
                break;
            }
            /* Пропущено окно удара: комбо = 0. */
            p->t_ms -= WAH_PATRIARCH_REPLY_MS;
            p->reply_misses++;
            p->combo = 0u;
            after_swing(p);
            continue;
        }
        break;
    }
    return dmg_out;
}

int wah_patriarch_press_b(wah_patriarch *p)
{
    if (p == NULL) {
        return 0;
    }
    if (p->state == WAH_PAT_PARRY) {
        p->parries++;
        p->state = WAH_PAT_REPLY;
        p->t_ms = 0.0;
        return 2;
    }
    if (p->state == WAH_PAT_REPLY) {
        int dmg = wah_patriarch_hit_dmg(p);

        p->last_hit_dmg = dmg;
        p->hp -= dmg;
        p->hits++;
        p->series_done++;
        if (p->combo + 1u < (uint8_t)WAH_PATRIARCH_COMBO_STEPS) {
            p->combo++;
        }
        if (p->hp <= 0) {
            p->hp = 0;
            p->state = WAH_PAT_DEAD;
            p->t_ms = 0.0;
            p->phase = 3u;
            return 1;
        }
        p->phase = (uint8_t)wah_patriarch_phase_for_hp(p);
        after_swing(p);
        return 1;
    }
    return 0;
}

int wah_patriarch_victory(const wah_patriarch *p)
{
    return (p != NULL && p->state == WAH_PAT_DEAD) ? 1 : 0;
}

void wah_patriarch_player_dead(wah_patriarch *p)
{
    if (p == NULL || p->state == WAH_PAT_DEAD) {
        return;
    }
    if (p->state != WAH_PAT_WAIT) {
        p->state = WAH_PAT_FAILED;
        p->t_ms = 0.0;
    }
}

int wah_patriarch_failed(const wah_patriarch *p)
{
    return (p != NULL && p->state == WAH_PAT_FAILED) ? 1 : 0;
}

const char *wah_patriarch_victory_text(void)
{
    return "ПАТРИАРХ ПОВЕРЖЕН";
}

const char *wah_patriarch_lore_text(void)
{
    return "ГРЕХ ПРОКЛЯТИЯ ЗАЧИЩЕН";
}
