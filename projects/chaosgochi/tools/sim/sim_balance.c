/* sim_balance — headless-симулятор баланса Chaosgochi (этап 6 SPEC §15).
 *
 * Часть A: полные прогоны жизни героя на настоящем ядре (файлы core):
 *   каждый день «активный игрок» проводит игры и берёт добычу; бот проходит
 *   мини-игры через cgo_session_* (Ритуал/Кузница/Арена), предметы и помощь —
 *   через cgo_use_item / cgo_help_apply, время — через cgo_advance.
 *   Меряем: день достижения Лорда (3000 XP при капе 120 XP/сутки), день
 *   готовности условий обряда (без возраста), день успешного Вознесения.
 *   Стратегия (как в книге V16): до Раптора 4 Ритуала + Кузница = 120 XP;
 *   с Раптора 1 Арена (босс) + 2 Ритуала + Кузница = 120 XP; подношения
 *   держат Хаос ~55 перед сном (18 часовых тиков), перед обрядом Хаос
 *   поднимается до 95..99 подбором ресурсов без перелива в 100.
 *
 * Часть B: сходимость шанса 5% обряда Вознесения на настоящем ядре
 *   (cgo_ascend_start/tick/input): старт в день 41 (возраст 40 полных суток),
 *   по одной попытке в сутки (кулдаун 24 ч), верный ввод знаков; считаем
 *   долю успехов на попытку, распределение попыток/дней, сверяем таблицу
 *   ровно из SPEC §10: 1−0.95^n и медиану 14 / среднее 20.
 *
 * Сборка: bash tools/sim/build_sim.sh
 * Запуск:  ./build/sim_balance [--runs N] [--roll-trials N] [--seed S]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cgo_games.h"

/* ---------- боты мини-игр (те же приёмы, что в test_games.c) ---------- */

static void ritual_bot(cgo_session *s, cgo_game *g)
{
    while (!s->finished) {
        cgo_ritual *r = &s->ritual;

        if (r->phase == 0u) {
            uint32_t total = (uint32_t)r->chainLen * r->showMs;
            uint32_t d = total - r->showElapsed;
            if (d > 0u) {
                cgo_session_step(s, g, d);
            }
            continue;
        }
        while (!s->finished && r->phase == 1u) {
            uint8_t want = r->signs[r->chain][r->pos];
            cgo_session_input(s, g, want, 1u);
        }
    }
}

static void forge_attempt(cgo_session *s, cgo_game *g)
{
    int guard;

    for (guard = 0; guard < 1000 && !s->finished && !s->forge.running; guard++) {
        cgo_session_step(s, g, 10u);
    }
    for (guard = 0; guard < 5000 && !s->finished; guard++) {
        cgo_forge *f = &s->forge;
        int inside = (f->pos >= (double)f->zoneStart &&
                      f->pos <= (double)(f->zoneStart + f->zoneWidth)) ? 1 : 0;
        if (inside) {
            cgo_session_input(s, g, (uint8_t)CGO_BTN_B, 1u);
            return;
        }
        cgo_session_step(s, g, 10u);
    }
}

static void forge_bot(cgo_session *s, cgo_game *g)
{
    int i;

    for (i = 0; i < 5 && !s->finished; i++) {
        forge_attempt(s, g);
    }
}

static void arena_finish_exchange(cgo_session *s, cgo_game *g)
{
    if (!s->finished && s->arena.exchangeMs < s->arena.exchangeSpanMs) {
        cgo_session_step(s, g, s->arena.exchangeSpanMs - s->arena.exchangeMs);
    }
}

/* Верное первое действие (уклон/удар/уклон), без связок: 15/15 → победа. */
static void arena_bot(cgo_session *s, cgo_game *g)
{
    int r;

    for (r = 0; r < 15 && !s->finished; r++) {
        cgo_arena *a = &s->arena;
        uint32_t t;
        uint8_t btn;

        if (s->finished) {
            break;
        }
        if (a->sig == (uint8_t)CGO_ARENA_SIG_SWING) {
            btn = (uint8_t)CGO_BTN_A;
        } else if (a->sig == (uint8_t)CGO_ARENA_SIG_THRUST) {
            btn = (uint8_t)CGO_BTN_A;
        } else {
            btn = (uint8_t)CGO_BTN_C;
        }
        t = a->respFrom + 100u;
        if (t >= a->respTo) {
            t = a->respFrom;
        }
        if (t > a->exchangeMs) {
            cgo_session_step(s, g, t - a->exchangeMs);
        }
        if (s->finished) {
            break;
        }
        cgo_session_input(s, g, btn, 1u);
        arena_finish_exchange(s, g);
    }
}

/* ---------- вспомогательное ---------- */

static int min_int(int a, int b)
{
    return a < b ? a : b;
}

/* Набор ресурсов, повышающий Хаос в [lo, hi] без перелива в 100.
 * Возвращает 1 и кладёт counts, либо 0. Приоритет — Энергия, Душа, Эссенция
 * (эссенция портит Волю/Скверну, поэтому берётся последней). */
static int plan_items(const cgo_game *g, int lo, int hi, int counts[3])
{
    int e, s, es;
    int best_sum = 1000;
    int best_e = 0, best_s = 0, best_es = 0;
    int have[3];
    int max_e, max_s, max_es;

    if (lo <= 0 && g->hero.chaos <= 99u) {
        counts[0] = counts[1] = counts[2] = 0;
        return 1;
    }
    if (g->hero.chaos > 99u) {
        return 0;
    }
    if (hi > 99 - (int)g->hero.chaos) {
        hi = 99 - (int)g->hero.chaos;
    }
    if (lo < 0) {
        lo = 0;
    }
    if (lo > hi) {
        return 0;
    }
    if (g->hero.stock[CGI_ITEM_ENERGY] > 0u) {
        have[0] = (int)g->hero.stock[CGI_ITEM_ENERGY];
    } else {
        have[0] = 0;
    }
    if (g->hero.stock[CGI_ITEM_SOUL] > 0u) {
        have[1] = (int)g->hero.stock[CGI_ITEM_SOUL];
    } else {
        have[1] = 0;
    }
    if (g->hero.stock[CGI_ITEM_ESSENCE] > 0u) {
        have[2] = (int)g->hero.stock[CGI_ITEM_ESSENCE];
    } else {
        have[2] = 0;
    }
    max_e = min_int(have[0], 12);
    max_s = min_int(have[1], 6);
    max_es = min_int(have[2], 4);
    for (e = 0; e <= max_e; e++) {
        for (s = 0; s <= max_s; s++) {
            for (es = 0; es <= max_es; es++) {
                int sum = 10 * e + 20 * s + 35 * es;
                if (sum >= lo && sum <= hi && sum < best_sum) {
                    best_sum = sum;
                    best_e = e;
                    best_s = s;
                    best_es = es;
                }
            }
        }
    }
    if (best_sum > hi) {
        return 0;
    }
    counts[0] = best_e;
    counts[1] = best_s;
    counts[2] = best_es;
    return 1;
}

static int apply_counts(cgo_game *g, const int counts[3])
{
    int i, k;

    for (i = 0; i < 3; i++) {
        for (k = 0; k < counts[i]; k++) {
            if (cgo_use_item(g, i) != CGO_USE_OK) {
                return -1;
            }
        }
    }
    return 0;
}

/* Поднять Хаос до 95..99 (подбором ресурсов, без 100). */
static int raise_chaos_95(cgo_game *g)
{
    int counts[3];
    int lo = 95 - (int)g->hero.chaos;
    int hi = 99 - (int)g->hero.chaos;

    if (lo <= 0) {
        return g->hero.chaos <= 99u ? 1 : 0;
    }
    if (!plan_items(g, lo, hi, counts)) {
        return 0;
    }
    if (apply_counts(g, counts) != 0) {
        return 0;
    }
    return (g->hero.chaos >= 95u && g->hero.chaos <= 99u) ? 1 : 0;
}

/* Хватило ли Хаоса на игру; при нехватке — подбор ресурсов (не более 99). */
static int ensure_play_chaos(cgo_game *g, int game)
{
    int need = cgi_content_get()->games[game].chaos_cost;
    int counts[3];

    if (game == CGI_GAME_FORGE && g->hero.chaos == 0u) {
        need = 1;
    }
    if ((int)g->hero.chaos >= need) {
        return 1;
    }
    if (need <= 0) {
        return g->hero.chaos > 0u;
    }
    if (!plan_items(g, need - (int)g->hero.chaos, 99 - (int)g->hero.chaos, counts)) {
        return 0;
    }
    if (apply_counts(g, counts) != 0) {
        return 0;
    }
    return (int)g->hero.chaos >= need;
}

/* Держим Хаос ~55 перед 18 часовыми тиками: 55−36=19 > 15, HP не теряем. */
static void feed_idle(cgo_game *g)
{
    while (g->hero.chaos < 55u) {
        int ok = 0;
        int k;

        /* Сначала Энергия, потом Душа, потом Эссенция; сумму не выше 99. */
        for (k = 0; k < 3 && !ok; k++) {
            if (g->hero.stock[k] > 0u && (int)g->hero.chaos + (k == 0 ? 10 : k == 1 ? 20 : 35) <= 99) {
                if (cgo_use_item(g, k) == CGO_USE_OK) {
                    ok = 1;
                }
            }
        }
        if (!ok) {
            break;
        }
    }
    /* Помощь §5, если ресурсов нет и Хаос просел ниже 15. */
    if (g->hero.chaos < 15u && cgo_help_ready(g, 0)) {
        (void)cgo_help_apply(g, 0);
    }
    if (g->hero.hp < 25u && g->hero.stock[CGI_ITEM_HEART] > 0u) {
        (void)cgo_use_item(g, CGI_ITEM_HEART);
    } else if (g->hero.hp < 25u && cgo_help_ready(g, 1)) {
        (void)cgo_help_apply(g, 1);
    }
}

static void advance_rel(cgo_game *g, uint32_t *rel, uint32_t target)
{
    cgo_tick_result tr;

    if (target > *rel && cgo_alive(g)) {
        cgo_advance(g, target, 0u, &tr);
        *rel = target;
    }
}

/* Условия обряда, кроме возраста и Хаоса (для статистики готовности). */
static int cond_no_age(const cgo_game *g)
{
    const cgi_tuning *t = cgo_tuning();

    return (g->hero.xp >= cgi_content_get()->ranks[CGI_RANK_LORD].xp &&
            g->hero.bosses >= t->asc_bosses &&
            g->hero.favor >= t->asc_favor &&
            g->hero.glory >= t->asc_glory &&
            g->hero.will >= t->asc_will &&
            g->hero.corruption <= t->asc_corruption_max &&
            g->hero.essence >= t->asc_essence &&
            g->hero.stock[CGI_ITEM_RELIC] >= t->asc_relics);
}

static int cooldown_ok(const cgo_game *g)
{
    const cgi_tuning *t = cgo_tuning();

    if (g->hero.ascendAt == 0u) {
        return 1;
    }
    return (uint64_t)g->hero.time >=
           (uint64_t)g->hero.ascendAt + (uint64_t)t->asc_cooldown_hours * 3600ull;
}

/* ---------- Часть A: полный прогон ---------- */

typedef struct {
    int lord_day;
    int ready_day;
    int asc_day;
    int attempts;
    int died;
    int skipped;
    int losses;
    int prep_fail;
} run_result;

static void play_one(cgo_session *s, cgo_game *g, int game)
{
    if (game == CGI_GAME_RITUAL) {
        ritual_bot(s, g);
    } else if (game == CGI_GAME_FORGE) {
        forge_bot(s, g);
    } else if (game == CGI_GAME_ARENA) {
        arena_bot(s, g);
    }
}

static void run_life(uint64_t seed, run_result *out)
{
    cgo_game g;
    cgo_session s;
    uint32_t rel = 0u;
    int day;
    const cgi_tuning *t = cgo_tuning();
    const cgi_content *c = cgi_content_get();

    memset(out, 0, sizeof(*out));
    memset(&s, 0, sizeof(s));
    cgo_init(&g, seed);
    g.prog.lastUpdateEpoch = 0u;

    for (day = 1; day <= 600; day++) {
        int plan[5];
        int plan_n = 0;
        int rank;
        int i;

        advance_rel(&g, &rel, (uint32_t)(day - 1) * 86400u);
        if (!cgo_alive(&g)) {
            out->died = 1;
            break;
        }
        /* Ежедневный план: ровно 120 XP при капе. */
        rank = cgo_hero_rank(&g);
        if (rank < CGI_RANK_RAPTOR) {
            plan[0] = CGI_GAME_RITUAL;
            plan[1] = CGI_GAME_RITUAL;
            plan[2] = CGI_GAME_RITUAL;
            plan[3] = CGI_GAME_RITUAL;
            plan[4] = CGI_GAME_FORGE;
            plan_n = 5;
        } else {
            plan[0] = CGI_GAME_ARENA;
            plan[1] = CGI_GAME_RITUAL;
            plan[2] = CGI_GAME_RITUAL;
            plan[3] = CGI_GAME_FORGE;
            plan_n = 4;
        }
        for (i = 0; i < plan_n; i++) {
            int game = plan[i];
            int rc;

            if (g.hero.todayXp >= t->daily_xp_cap) {
                break;
            }
            if (!ensure_play_chaos(&g, game)) {
                out->skipped++;
                continue;
            }
            memset(&s, 0, sizeof(s));
            rc = cgo_session_start(&s, &g, game);
            if (rc != CGO_START_OK) {
                out->skipped++;
                continue;
            }
            play_one(&s, &g, game);
            if (!s.finished) {
                cgo_session_cancel(&s, &g);
                out->skipped++;
                continue;
            }
            if (!s.won) {
                out->losses++;
            }
            advance_rel(&g, &rel, rel + (uint32_t)c->games[game].seconds);
        }
        if (out->lord_day == 0 && g.hero.xp >= c->ranks[CGI_RANK_LORD].xp) {
            out->lord_day = day;
        }
        if (out->ready_day == 0 && cond_no_age(&g)) {
            out->ready_day = day;
        }
        if (!cgo_alive(&g)) {
            out->died = 1;
            break;
        }

        /* Вознесение: после игр, если возраст/условия/кулдаун сошлись. */
        if (!g.hero.ascended && cond_no_age(&g) && cooldown_ok(&g) &&
            cgo_age_days(&g) >= (uint32_t)t->asc_min_days) {
            int prepared = 1;
            if (g.hero.chaos < 95u || g.hero.chaos > 99u) {
                prepared = raise_chaos_95(&g);
            }
            if (!prepared) {
                out->prep_fail++;
            } else if (cgo_ascend_ready(&g)) {
                if (cgo_ascend_start(&g) == CGO_ASC_START_OK) {
                    int k;
                    int rc;

                    out->attempts++;
                    cgo_ascend_tick(&g, 3000u);
                    rc = CGO_ASC_INPUT_CONTINUE;
                    for (k = 0; k < g.ritual.signCount; k++) {
                        rc = cgo_ascend_input(&g, g.ritual.signs[k]);
                        if (rc != CGO_ASC_INPUT_CONTINUE) {
                            break;
                        }
                    }
                    if (rc == CGO_ASC_INPUT_SUCCESS) {
                        out->asc_day = day;
                        break;
                    }
                }
            }
        }

        /* Перед сном держим Хаос ~55, чтобы часовые тики не били по HP. */
        feed_idle(&g);
        if (!cgo_alive(&g)) {
            out->died = 1;
            break;
        }
    }
}

/* ---------- Часть B: сходимость 5% и дни до Вознесения ---------- */

static void set_ready_state(cgo_game *g, uint64_t seed)
{
    const cgi_tuning *t = cgo_tuning();

    cgo_init(g, seed);
    g->prog.lastUpdateEpoch = 0u;
    g->hero.xp = cgi_content_get()->ranks[CGI_RANK_LORD].xp;
    g->hero.time = CGO_START_TIME_SEC + (uint32_t)t->asc_min_days * 86400u;
    g->hero.bosses = (uint16_t)t->asc_bosses;
    g->hero.favor = (uint8_t)t->asc_favor;
    g->hero.glory = (uint8_t)t->asc_glory;
    g->hero.will = (uint8_t)t->asc_will;
    g->hero.corruption = 0u;
    g->hero.essence = (uint8_t)t->asc_essence;
    g->hero.stock[CGI_ITEM_RELIC] = (uint16_t)t->asc_relics;
    g->hero.chaos = 96u;
    g->hero.hp = 100u;
    g->hero.dead = 0u;
    g->hero.ascendAt = 0u;
    g->hero.ascendRoll = -1;
    g->hero.ascended = 0u;
}

static int one_attempt(cgo_game *g)
{
    int k;
    int rc;

    cgo_ascend_tick(g, 3000u);
    rc = CGO_ASC_INPUT_CONTINUE;
    for (k = 0; k < g->ritual.signCount; k++) {
        rc = cgo_ascend_input(g, g->ritual.signs[k]);
        if (rc != CGO_ASC_INPUT_CONTINUE) {
            break;
        }
    }
    return rc;
}

typedef struct {
    long trials;
    long total_attempts;
    long runs_success;
    long first_success;
    int max_attempts;
    long hist[1002];
} roll_stats;

static void roll_study(long trials, int max_attempts, uint64_t seed, roll_stats *st)
{
    long i;
    int k;

    memset(st, 0, sizeof(*st));
    st->trials = trials;
    st->max_attempts = max_attempts;
    for (i = 0; i < trials; i++) {
        cgo_game g;
        int attempts = 0;
        int ok = 0;

        set_ready_state(&g, seed + (uint64_t)i * 7919ull + 1ull);
        for (k = 1; k <= max_attempts; k++) {
            int rc;
            g.hero.chaos = 96u;
            if (g.hero.ascended) {
                break;
            }
            if (cgo_ascend_start(&g) != CGO_ASC_START_OK) {
                break;
            }
            attempts++;
            rc = one_attempt(&g);
            if (rc == CGO_ASC_INPUT_SUCCESS) {
                ok = 1;
                break;
            }
            /* Провал: кулдаун 24 ч с начала попытки; на следующий день
             * Хаос снова поднят до 96 (траты на подношение не моделируем). */
            g.hero.time += 86400u;
        }
        if (ok) {
            st->runs_success++;
            st->total_attempts += attempts;
            if (attempts == 1) {
                st->first_success++;
            }
            if (attempts >= 0 && attempts <= 1000) {
                st->hist[attempts]++;
            }
        } else {
            st->hist[1001]++;
        }
    }
}

static double formula_prob(int n)
{
    double q = 1.0;
    int i;

    for (i = 0; i < n; i++) {
        q *= 0.95;
    }
    return 1.0 - q;
}

static int cmp_int(const void *a, const void *b)
{
    int va = *(const int *)a;
    int vb = *(const int *)b;
    return (va > vb) - (va < vb);
}

int main(int argc, char **argv)
{
    long runs = 1000;
    long trials = 100000;
    uint64_t seed = 12345ull;
    int i;
    int fails = 0;
    long lord_vals[2000];
    long ready_vals[2000];
    long asc_vals[2000];
    long att_vals[2000];
    long died = 0, skipped = 0, losses = 0, prep_fail = 0;
    roll_stats st;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--runs") == 0 && i + 1 < argc) {
            runs = strtol(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--roll-trials") == 0 && i + 1 < argc) {
            trials = strtol(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
            seed = (uint64_t)strtoull(argv[++i], NULL, 10);
        } else {
            fprintf(stderr, "usage: %s [--runs N] [--roll-trials N] [--seed S]\n", argv[0]);
            return 2;
        }
    }
    if (runs > 2000) {
        runs = 2000;
    }
    if (trials > 2000000) {
        trials = 2000000;
    }

    printf("# Chaosgochi — симулятор баланса (этап 6 SPEC §15)\n");
    printf("ядро: core/*.c; боты: Ритуал/Кузница/Арена через cgo_session_*; "
           "возраст: %d суток; кап XP: %d/сутки\n",
           (int)cgo_tuning()->asc_min_days, (int)cgo_tuning()->daily_xp_cap);
    printf("seed=%llu, полных прогонов=%ld, попыток обряда=%ld\n\n",
           (unsigned long long)seed, runs, trials);

    /* ---- Часть A: полные прогоны ---- */
    for (i = 0; i < (int)runs; i++) {
        run_result r;

        run_life(seed + (uint64_t)i * 104729ull, &r);
        lord_vals[i] = r.lord_day ? r.lord_day : 999999;
        ready_vals[i] = r.ready_day ? r.ready_day : 999999;
        asc_vals[i] = r.asc_day ? r.asc_day : 999999;
        att_vals[i] = r.attempts;
        if (r.died) {
            died++;
        }
        if (r.skipped) {
            skipped += r.skipped;
        }
        if (r.losses) {
            losses += r.losses;
        }
        if (r.prep_fail) {
            prep_fail += r.prep_fail;
        }
    }
    if (runs > 0) {
        qsort(lord_vals, (size_t)runs, sizeof(long), cmp_int);
        qsort(ready_vals, (size_t)runs, sizeof(long), cmp_int);
        qsort(asc_vals, (size_t)runs, sizeof(long), cmp_int);
        qsort(att_vals, (size_t)runs, sizeof(long), cmp_int);
    }
    {
        long sum_lord = 0, sum_asc = 0, sum_att = 0;
        long asc_ok = 0;
        long lord_ok = 0;
        long p05, p50, p95;

        for (i = 0; i < (int)runs; i++) {
            if (lord_vals[i] < 999999) {
                sum_lord += lord_vals[i];
                lord_ok++;
            }
            if (asc_vals[i] < 999999) {
                sum_asc += asc_vals[i];
                asc_ok++;
            }
            sum_att += att_vals[i];
        }
        p05 = runs ? asc_vals[(runs - 1) * 5 / 100] : 0;
        p50 = runs ? asc_vals[(runs - 1) * 50 / 100] : 0;
        p95 = runs ? asc_vals[(runs - 1) * 95 / 100] : 0;
        printf("## A. Полные прогоны жизни (%ld)\n", runs);
        printf("До Лорда (3000 XP, кап 120/сутки): медиана %ld дн., среднее %.2f, "
               "min %ld, max %ld; теоретический минимум = 25 дн.\n",
               runs ? lord_vals[(runs - 1) / 2] : 0,
               lord_ok ? (double)sum_lord / (double)lord_ok : 0.0,
               runs ? lord_vals[0] : 0, runs ? lord_vals[runs - 1] : 0);
        printf("Условия обряда без возраста (XP/боссы/Слава/Воля/Скверна/Сущность/реликвии): "
               "медиана %ld дн., min %ld, max %ld\n",
               runs ? ready_vals[(runs - 1) / 2] : 0, runs ? ready_vals[0] : 0,
               runs ? ready_vals[runs - 1] : 0);
        printf("Вознесение: успех %ld/%ld, день успеха: медиана %ld, 5%%..95%% = %ld..%ld, "
               "среднее %.2f (старт попыток не раньше дня 41); попыток на прогон в среднем %.2f\n",
               asc_ok, runs, p50, p05, p95,
               asc_ok ? (double)sum_asc / (double)asc_ok : 0.0,
               runs ? (double)sum_att / (double)runs : 0.0);
        printf("Сбои стратегии: гибелей %ld, пропусков игр %ld, проигрышей ботам %ld, "
               "неудач поднять Хаос до 95..99 %ld\n\n", died, skipped, losses, prep_fail);

        /* Ожидаемые медиана/среднее дней от 41 при 5% в сутки:
         * медиана попыток 14 → 41+13=54; среднее попыток 20 → 41+19=60. */
        if (runs > 0) {
            if (died != 0) {
                printf("CHECK FAIL: есть гибели (%ld)\n", died);
                fails++;
            }
            if (runs > 20) {
                long med = lord_vals[(runs - 1) / 2];
                if (med != 25) {
                    printf("CHECK FAIL: медиана дней до Лорда %ld != 25\n", med);
                    fails++;
                }
                if (asc_ok != runs) {
                    printf("CHECK FAIL: не все прогоны вознеслись (%ld/%ld)\n", asc_ok, runs);
                    fails++;
                }
                if (asc_vals[0] < 41) {
                    printf("CHECK FAIL: Вознесение раньше 41-го дня (%ld)\n", asc_vals[0]);
                    fails++;
                }
            }
        }
    }

    /* ---- Часть B: сходимость 5% ---- */
    roll_study(trials, 1000, seed + 7777777ull, &st);
    printf("## B. Сходимость шанса 5%% (обряд Вознесения, ядро, старт день 41)\n");
    {
        double p_attempt = 0.0;
        double mean_att = 0.0;
        long med = 0;
        long cum_hist = 0;
        long n_check[] = {1, 5, 14, 20, 30, 45, 59, 100};
        int ncn = (int)(sizeof(n_check) / sizeof(n_check[0]));
        int ci;

        if (st.runs_success > 0) {
            p_attempt = (double)st.runs_success / (double)st.total_attempts;
            mean_att = (double)st.total_attempts / (double)st.runs_success;
        }
        for (ci = 1; ci <= 1000; ci++) {
            cum_hist += st.hist[ci];
            if (med == 0 && cum_hist * 2 >= st.runs_success && st.runs_success > 0) {
                med = ci;
            }
        }
        printf("Триалов: %ld; успешно вознеслись: %ld; всего попыток: %ld\n",
               st.trials, st.runs_success, st.total_attempts);
        printf("Вероятность успеха на попытку: %.4f%% (теория 5.0000%%), "
               "успех с 1-й попытки: %.3f%%\n",
               100.0 * p_attempt, 100.0 * (double)st.first_success / (double)st.trials);
        printf("Попыток до успеха: медиана %ld (книга 14), среднее %.2f (книга 20.0)\n",
               med, mean_att);
        printf("Вероятность успеха за n попыток (эмпирика / 1−0.95^n):\n");
        for (ci = 0; ci < ncn; ci++) {
            int n = (int)n_check[ci];
            double emp;

            {
                long k;
                long cnt = 0;
                for (k = 1; k <= n && k <= 1000; k++) {
                    cnt += st.hist[k];
                }
                emp = st.runs_success ? (double)cnt / (double)st.runs_success : 0.0;
            }
            printf("  n=%3d: %.4f / %.4f\n", n, emp, formula_prob(n));
            if (st.runs_success > 20 && emp - formula_prob(n) > 0.02) {
                printf("CHECK FAIL: n=%d эмпирика %.4f > формулы+0.02 (%.4f)\n",
                       n, emp, formula_prob(n));
                fails++;
            }
            if (st.runs_success > 20 && formula_prob(n) - emp > 0.02) {
                printf("CHECK FAIL: n=%d эмпирика %.4f < формулы−0.02 (%.4f)\n",
                       n, emp, formula_prob(n));
                fails++;
            }
        }
        if (st.runs_success > 0) {
            if (p_attempt < 0.047 || p_attempt > 0.053) {
                printf("CHECK FAIL: успех на попытку %.4f вне [0.047, 0.053]\n", p_attempt);
                fails++;
            }
            if (med != 14) {
                printf("CHECK FAIL: медиана попыток %ld != 14\n", med);
                fails++;
            }
            if (mean_att < 18.5 || mean_att > 21.5) {
                printf("CHECK FAIL: среднее попыток %.2f вне [18.5, 21.5]\n", mean_att);
                fails++;
            }
        }
        printf("Дни до Вознесения при попытке раз в сутки с дня 41: "
               "медиана ~%ld, среднее ~%.1f\n", 41 + med - 1, 41.0 + mean_att - 1.0);
    }

    printf("\n%s: %d проверок-условий не выполнено\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
