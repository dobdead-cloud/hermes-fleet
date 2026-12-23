#include <string.h>

#include "cgo_games.h"

/* Арена V18.1: 5 волн по 12 с, в волне 3 обмена по 4 с.
 * В каждом обмене ровно один замах, выпад и брешь в случайном порядке.
 * Первое верное действие в окне волны даёт очко (первая граница входит,
 * последняя — нет). До inactive_ms кнопки не действуют; раннее нажатие после
 * этого — ошибка. Замах: A — уклон. Выпад: B — парирование (первые 75% окна)
 * или A — уклон. Брешь: C — удар. Продолжения — правой кнопкой (C):
 * замах/выпад — «Ответ» (до answer_deadline), затем «Добей» (до
 * finisher_deadline); брешь — сразу «Добей». Правые нажатия — через
 * combo_min..combo_max мс после предыдущего действия. Полная связка даёт
 * +1 щита (после парирования +2), только за победу над боссом, не более
 * shield_max за бой. Волны 1..4 требуют 2 из 3, 5-я (босс) — 3 из 3. */

static uint8_t arena_required(const cgo_arena *a, uint8_t wave)
{
    if (wave < 8u) {
        return a->required[wave];
    }
    return 0u;
}

static void arena_shuffle_order(cgo_arena *a, cgo_game *g)
{
    uint8_t i;
    uint8_t j;
    uint8_t t;

    a->order[0] = (uint8_t)CGO_ARENA_SIG_SWING;
    a->order[1] = (uint8_t)CGO_ARENA_SIG_THRUST;
    a->order[2] = (uint8_t)CGO_ARENA_SIG_BREACH;
    for (i = 2u; i > 0u; i--) {
        j = (uint8_t)cgo_rng_bounded(&g->rng, (uint32_t)i + 1u);
        t = a->order[i];
        a->order[i] = a->order[j];
        a->order[j] = t;
    }
    a->waveSuccess = 0u;
}

static void arena_begin_exchange(cgo_arena *a)
{
    a->exchangeMs = 0u;
    a->sig = a->order[a->exchangeInWave < 3u ? a->exchangeInWave : 0u];
    a->answered = 0u;
    a->exchangeSuccess = 0u;
    a->firstKind = 0u;
    a->comboStep = 0u;
    a->prevActionMs = 0u;
}

static void arena_window(cgo_arena *a)
{
    int wave = (int)a->wave;
    int from_key = CGI_RULE_RESPONSE_FROM_MS_0 + wave;
    int to_key = CGI_RULE_RESPONSE_TO_MS_0 + wave;
    int permille = cgo_rule(CGI_GAME_ARENA, CGI_RULE_PARRY_PERMILLE);

    if (wave > 4) {
        from_key = CGI_RULE_RESPONSE_FROM_MS_4;
        to_key = CGI_RULE_RESPONSE_TO_MS_4;
    }
    a->respFrom = (uint32_t)cgo_rule(CGI_GAME_ARENA, from_key);
    a->respTo = (uint32_t)cgo_rule(CGI_GAME_ARENA, to_key);
    if (a->respTo <= a->respFrom) {
        a->respTo = a->respFrom + 1u;
    }
    if (a->respTo > a->exchangeSpanMs) {
        a->respTo = a->exchangeSpanMs;
    }
    if (a->respFrom >= a->respTo) {
        a->respFrom = (a->respTo > 0u) ? a->respTo - 1u : 0u;
    }
    a->parryUntil = a->respFrom +
        ((a->respTo - a->respFrom) * (uint32_t)permille) / 1000u;
    if (a->parryUntil > a->respTo) {
        a->parryUntil = a->respTo;
    }
}

void cgo_arena_start(cgo_arena *a, cgo_game *g)
{
    static const int keys[5] = {
        CGI_RULE_REQUIRED_ANSWERS_0, CGI_RULE_REQUIRED_ANSWERS_1,
        CGI_RULE_REQUIRED_ANSWERS_2, CGI_RULE_REQUIRED_ANSWERS_3,
        CGI_RULE_REQUIRED_ANSWERS_4
    };
    uint8_t i;

    memset(a, 0, sizeof(*a));
    a->waves = (uint8_t)cgo_rule(CGI_GAME_ARENA, CGI_RULE_WAVES);
    a->exchangesPerWave = (uint8_t)cgo_rule(CGI_GAME_ARENA, CGI_RULE_EXCHANGES_PER_WAVE);
    a->exchangeSpanMs = (uint32_t)cgo_rule(CGI_GAME_ARENA, CGI_RULE_EXCHANGE_MS);
    a->inactiveMs = (uint32_t)cgo_rule(CGI_GAME_ARENA, CGI_RULE_INACTIVE_MS);
    a->comboMinMs = (uint32_t)cgo_rule(CGI_GAME_ARENA, CGI_RULE_COMBO_MIN_MS);
    a->comboMaxMs = (uint32_t)cgo_rule(CGI_GAME_ARENA, CGI_RULE_COMBO_MAX_MS);
    a->answerDeadlineMs = (uint32_t)cgo_rule(CGI_GAME_ARENA, CGI_RULE_ANSWER_DEADLINE_MS);
    a->finisherDeadlineMs = (uint32_t)cgo_rule(CGI_GAME_ARENA, CGI_RULE_FINISHER_DEADLINE_MS);
    a->comboShieldNormal = (uint8_t)cgo_rule(CGI_GAME_ARENA, CGI_RULE_COMBO_SHIELD);
    a->comboShieldParry = (uint8_t)cgo_rule(CGI_GAME_ARENA, CGI_RULE_PARRY_COMBO_SHIELD);
    a->shieldMax = (uint8_t)cgo_rule(CGI_GAME_ARENA, CGI_RULE_SHIELD_MAX);
    a->limitMs = (uint32_t)cgi_content_get()->games[CGI_GAME_ARENA].seconds * 1000u;

    if (a->waves > 8u) {
        a->waves = 8u;
    }
    if (a->exchangesPerWave == 0u || a->exchangesPerWave > 3u) {
        a->exchangesPerWave = (a->exchangesPerWave == 0u) ? 1u : 3u;
    }
    if (a->exchangeSpanMs == 0u) {
        a->exchangeSpanMs = 1u;
    }
    for (i = 0u; i < a->waves && i < 5u; i++) {
        a->required[i] = (uint8_t)cgo_rule(CGI_GAME_ARENA, keys[i]);
    }
    a->wave = 0u;
    a->exchangeInWave = 0u;
    arena_window(a);
    arena_shuffle_order(a, g);
    arena_begin_exchange(a);
}

static uint32_t arena_miss(cgo_arena *a, cgo_game *g, uint32_t at_ms)
{
    a->answered = 1u;
    a->exchangeSuccess = 0u;
    if (cgo_rage_save_try(g, &a->rageUsed)) {
        /* «Ярость спасает выпад»: попытка засчитана, но без связки. */
        a->exchangeSuccess = 1u;
        a->comboStep = 4u;
        a->waveSuccess++;
        a->successTotal++;
        a->feedbackMs = at_ms;
        return CGO_EV_HIT | CGO_EV_RAGE_SAVE;
    }
    a->comboStep = 4u;
    a->feedbackMs = at_ms;
    return CGO_EV_MISS;
}

void cgo_arena_step(cgo_arena *a, cgo_game *g, uint32_t dt_ms)
{
    uint32_t dt = dt_ms;

    if (a->done) {
        return;
    }
    for (;;) {
        uint32_t next;
        uint32_t take;

        if (a->done) {
            break;
        }
        if (a->exchangeMs >= a->exchangeSpanMs) {
            if (!a->answered) {
                (void)arena_miss(a, g, a->respTo);
            }
            a->exchangeInWave++;
            if (a->exchangeInWave >= a->exchangesPerWave) {
                if (a->waveSuccess < arena_required(a, a->wave)) {
                    a->done = 1u;
                    a->won = 0u;
                    a->perfect = 0u;
                    break;
                }
                a->wave++;
                if (a->wave >= a->waves) {
                    a->done = 1u;
                    a->won = 1u;
                    a->perfect = (a->successTotal >=
                                  (uint8_t)(a->waves * a->exchangesPerWave) &&
                                  !a->rageUsed) ? 1u : 0u;
                    break;
                }
                arena_window(a);
                arena_shuffle_order(a, g);
                a->exchangeInWave = 0u;
            }
            arena_begin_exchange(a);
            continue;
        }
        if (!a->answered && a->exchangeMs >= a->respTo) {
            (void)arena_miss(a, g, a->respTo);
        }
        if (dt == 0u) {
            break;
        }
        next = a->exchangeSpanMs;
        if (!a->answered && a->respTo < next) {
            next = a->respTo;
        }
        if (next <= a->exchangeMs) {
            break;
        }
        take = next - a->exchangeMs;
        if (take > dt) {
            take = dt;
        }
        a->exchangeMs += take;
        a->elapsedMs += take;
        dt -= take;
    }
}

uint32_t cgo_arena_input(cgo_arena *a, cgo_game *g, uint8_t button, uint8_t down)
{
    uint32_t t;

    if (!down || a->done) {
        return 0u;
    }
    t = a->exchangeMs;
    if (t < a->inactiveMs) {
        return 0u;   /* до 350 мс кнопки не действуют */
    }
    if (!a->answered) {
        if (t < a->respFrom) {
            return arena_miss(a, g, t);   /* раннее нажатие после 350 мс — ошибка */
        }
        if (t >= a->respTo) {
            return 0u;   /* окно закрыто: промах зафиксирует шаг */
        }
        switch (a->sig) {
        case CGO_ARENA_SIG_SWING:
            if (button == (uint8_t)CGO_BTN_A) {
                a->firstKind = 1u;
            } else {
                return arena_miss(a, g, t);
            }
            break;
        case CGO_ARENA_SIG_THRUST:
            if (button == (uint8_t)CGO_BTN_A) {
                a->firstKind = 1u;
            } else if (button == (uint8_t)CGO_BTN_B && t < a->parryUntil) {
                a->firstKind = 2u;
            } else {
                return arena_miss(a, g, t);
            }
            break;
        case CGO_ARENA_SIG_BREACH:
            if (button == (uint8_t)CGO_BTN_C) {
                a->firstKind = 3u;
            } else {
                return arena_miss(a, g, t);
            }
            break;
        default:
            return 0u;
        }
        a->answered = 1u;
        a->exchangeSuccess = 1u;
        a->waveSuccess++;
        a->successTotal++;
        a->comboStep = (a->sig == (uint8_t)CGO_ARENA_SIG_BREACH) ? 2u : 1u;
        a->prevActionMs = t;
        a->feedbackMs = a->elapsedMs;
        return CGO_EV_HIT;
    }
    /* Продолжение связки — только правой кнопкой, через 140..859 мс. */
    if (a->comboStep == 1u || a->comboStep == 2u) {
        uint32_t delta;

        if (button != (uint8_t)CGO_BTN_C) {
            a->comboStep = 4u;
            return 0u;
        }
        delta = t - a->prevActionMs;
        if (delta < a->comboMinMs || delta > a->comboMaxMs) {
            a->comboStep = 4u;
            return 0u;
        }
        if (a->comboStep == 1u) {
            if (t > a->answerDeadlineMs) {
                a->comboStep = 4u;
                return 0u;
            }
            a->comboStep = 2u;
            a->prevActionMs = t;
            a->feedbackMs = a->elapsedMs;
            return CGO_EV_HIT;
        }
        if (t > a->finisherDeadlineMs) {
            a->comboStep = 4u;
            return 0u;
        }
        a->comboStep = 3u;
        a->prevActionMs = t;
        a->combos++;
        {
            uint32_t bonus = (a->firstKind == 2u) ? a->comboShieldParry : a->comboShieldNormal;
            uint32_t sum = (uint32_t)a->comboShield + bonus;
            if (sum > a->shieldMax) {
                sum = a->shieldMax;
            }
            a->comboShield = (uint8_t)sum;
        }
        a->feedbackMs = a->elapsedMs;
        return CGO_EV_HIT;
    }
    return 0u;
}
