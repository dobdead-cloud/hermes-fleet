/* Юнит-тесты мини-игр Chaosgochi (этап 3 SPEC §15).
 * Сборка: cc -std=c99 -Wall -Wextra -Werror -Icore tools/tests/test_games.c
 *         core/content_data.c core/cgo_*.c -o build/test_games.exe
 */
#include <stdio.h>
#include <string.h>

#include "cgo_games.h"

static int g_checks;
static int g_fails;

#define CHECK(cond) do { \
    g_checks++; \
    if (!(cond)) { \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        g_fails++; \
    } \
} while (0)

#define CHECK_EQ(a, b) do { \
    long long va_ = (long long)(a); \
    long long vb_ = (long long)(b); \
    g_checks++; \
    if (va_ != vb_) { \
        printf("FAIL %s:%d: %s == %s (%lld != %lld)\n", \
               __FILE__, __LINE__, #a, #b, va_, vb_); \
        g_fails++; \
    } \
} while (0)

static void fresh(cgo_game *g)
{
    cgo_init(g, 4242u);
}

static void session_reset(cgo_session *s, cgo_game *g)
{
    if (s->active && !s->finished) {
        cgo_session_cancel(s, g);
    }
    fresh(g);
}

static int stock_sum(const cgo_game *g)
{
    int s = 0;
    size_t i;

    for (i = 0; i < CGI_ITEM_COUNT; i++) {
        s += (int)g->hero.stock[i];
    }
    return s;
}

/* ---------- помощники розыгрыша ---------- */

static void duel_plan(cgo_session *s, cgo_game *g, const char *plan)
{
    int r;

    for (r = 0; r < 10; r++) {
        if (s->finished) {
            break;
        }
        if (plan[r] == 'H') {
            if (s->duel.phase == 0u && s->duel.roundMs < 1400u) {
                cgo_session_step(s, g, 1400u - s->duel.roundMs);
            }
            if (s->finished) {
                break;
            }
            if (s->duel.phase == 1u) {
                uint8_t btn = s->duel.dir ? (uint8_t)CGO_BTN_C : (uint8_t)CGO_BTN_A;
                cgo_session_input(s, g, btn, 1u);
                cgo_session_step(s, g, 100u);
                cgo_session_input(s, g, (uint8_t)CGO_BTN_B, 1u);
            }
        }
        if (!s->finished && !s->duel.done) {
            uint32_t rem = 3000u - s->duel.roundMs;
            if (rem > 0u) {
                cgo_session_step(s, g, rem);
            }
        }
    }
}

static void invasion_play(cgo_session *s, cgo_game *g, uint32_t skip_mask)
{
    int k;

    for (k = 0; k < 22 && !s->finished; k++) {
        uint32_t wt = s->invasion.prepMs + (uint32_t)k * s->invasion.periodMs +
                      s->invasion.landMs + 200u;
        if (s->invasion.elapsedMs < wt) {
            cgo_session_step(s, g, wt - s->invasion.elapsedMs);
        }
        if (s->finished) {
            break;
        }
        if (skip_mask & (1u << k)) {
            continue;
        }
        if (s->invasion.turn != (uint8_t)k || s->invasion.outcome[k] != 0u) {
            continue;
        }
        {
            uint8_t lane = s->invasion.lane[k];
            uint8_t btn = lane == 0u ? (uint8_t)CGO_BTN_A :
                          lane == 1u ? (uint8_t)CGO_BTN_B : (uint8_t)CGO_BTN_C;
            cgo_session_input(s, g, btn, 1u);
        }
    }
    if (!s->finished) {
        cgo_session_step(s, g, 2000u);
    }
}

static void ritual_play(cgo_session *s, cgo_game *g, int wrong_index)
{
    int global = 0;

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
            uint8_t btn = want;
            if (wrong_index == global) {
                btn = (uint8_t)((want + 1u) % 3u);
            }
            cgo_session_input(s, g, btn, 1u);
            global++;
            if (r->phase == 0u) {
                break;
            }
        }
    }
}

static void forge_attempt(cgo_session *s, cgo_game *g, int hit)
{
    int guard;

    for (guard = 0; guard < 1000 && !s->finished && !s->forge.running; guard++) {
        cgo_session_step(s, g, 10u);
    }
    for (guard = 0; guard < 5000 && !s->finished; guard++) {
        cgo_forge *f = &s->forge;
        int inside = (f->pos >= (double)f->zoneStart &&
                      f->pos <= (double)(f->zoneStart + f->zoneWidth)) ? 1 : 0;
        if ((hit && inside) || (!hit && !inside)) {
            cgo_session_input(s, g, (uint8_t)CGO_BTN_B, 1u);
            return;
        }
        cgo_session_step(s, g, 10u);
    }
}

static void forge_plan(cgo_session *s, cgo_game *g, const char *plan)
{
    int i;

    for (i = 0; i < 5 && !s->finished; i++) {
        forge_attempt(s, g, plan[i] == 'H');
    }
}

static uint8_t arena_first_button(const cgo_arena *a, int parry_on_thrust)
{
    if (a->sig == (uint8_t)CGO_ARENA_SIG_SWING) {
        return (uint8_t)CGO_BTN_A;
    }
    if (a->sig == (uint8_t)CGO_ARENA_SIG_THRUST) {
        return parry_on_thrust ? (uint8_t)CGO_BTN_B : (uint8_t)CGO_BTN_A;
    }
    return (uint8_t)CGO_BTN_C;
}

static void arena_finish_exchange(cgo_session *s, cgo_game *g)
{
    if (!s->finished && s->arena.exchangeMs < s->arena.exchangeSpanMs) {
        cgo_session_step(s, g, s->arena.exchangeSpanMs - s->arena.exchangeMs);
    }
}

/* mode 0 - провал (таймаут), 1 - верное первое действие без связки,
 * 2 - полная связка с парированием на выпаде, 3 - полная связка с уклоном. */
static void arena_play_exchange(cgo_session *s, cgo_game *g, int mode)
{
    cgo_arena *a = &s->arena;
    uint32_t t;
    uint8_t btn;

    if (s->finished) {
        return;
    }
    if (mode == 0) {
        if (a->respTo > a->exchangeMs) {
            cgo_session_step(s, g, a->respTo - a->exchangeMs + 1u);
        }
        arena_finish_exchange(s, g);
        return;
    }
    t = a->respFrom + 100u;
    if (t >= a->respTo) {
        t = a->respFrom;
    }
    if (t > a->exchangeMs) {
        cgo_session_step(s, g, t - a->exchangeMs);
    }
    if (s->finished) {
        return;
    }
    btn = arena_first_button(a, mode == 2);
    cgo_session_input(s, g, btn, 1u);
    if ((mode == 2 || mode == 3) && a->answered && a->exchangeSuccess) {
        t = a->prevActionMs + 200u;
        if (t > a->exchangeMs) {
            cgo_session_step(s, g, t - a->exchangeMs);
        }
        cgo_session_input(s, g, (uint8_t)CGO_BTN_C, 1u);
        if (a->sig != (uint8_t)CGO_ARENA_SIG_BREACH && a->comboStep == 2u) {
            t = a->prevActionMs + 200u;
            if (t > a->exchangeMs) {
                cgo_session_step(s, g, t - a->exchangeMs);
            }
            cgo_session_input(s, g, (uint8_t)CGO_BTN_C, 1u);
        }
    }
    arena_finish_exchange(s, g);
}

static void arena_perfect(cgo_session *s, cgo_game *g)
{
    int r;

    for (r = 0; r < 15 && !s->finished; r++) {
        arena_play_exchange(s, g, 1);
    }
}

static void arena_combos(cgo_session *s, cgo_game *g, int mode)
{
    int r;

    for (r = 0; r < 15 && !s->finished; r++) {
        arena_play_exchange(s, g, mode);
    }
}

static void control_hold(cgo_session *s, cgo_game *g, uint8_t btn)
{
    int i;

    cgo_session_input(s, g, btn, 1u);
    for (i = 0; i < 260 && !s->finished; i++) {
        cgo_session_step(s, g, 100u);
    }
}

/* ---------- тесты ---------- */

static void test_start_rules(void)
{
    cgo_game g;
    cgo_session s = {0};
    int rc;

    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, 99), CGO_START_BAD);
    CHECK_EQ(cgo_session_start(&s, &g, -3), CGO_START_BAD);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_INVASION), CGO_START_LOCKED);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_LOCKED);
    CHECK_EQ(g.hero.chaos, 55);

    g.hero.chaos = 1u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_NO_CHAOS);
    CHECK_EQ(g.hero.chaos, 1);
    g.hero.chaos = 0u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_FORGE), CGO_START_FORGE_CLOSED);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_NO_CHAOS);
    g.hero.chaos = 1u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_RITUAL), CGO_START_OK);
    CHECK_EQ(s.active, 1);
    CHECK_EQ(g.hero.chaos, 0);
    rc = cgo_session_start(&s, &g, CGI_GAME_DUEL);
    CHECK_EQ(rc, CGO_START_ACTIVE);
    cgo_session_cancel(&s, &g);
    CHECK_EQ(s.cancelled, 1);
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(g.hero.chaos, 0);      /* цена не вернулась */
    CHECK_EQ(g.hero.losses, 0);
    CHECK_EQ(g.hero.xp, 0);

    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_OK);
    CHECK_EQ(g.hero.chaos, 53);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_CONTROL), CGO_START_ACTIVE);
    CHECK_EQ(g.hero.chaos, 53);
    cgo_session_cancel(&s, &g);
    CHECK_EQ(g.hero.chaos, 53);
    CHECK_EQ(g.hero.xp, 0);
    CHECK_EQ(g.hero.losses, 0);
    CHECK_EQ(g.hero.wins, 0);

    /* Отражение вторжения с Легионера (200 XP), Арена с Раптора (500). */
    g.hero.xp = 200u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_INVASION), CGO_START_OK);
    cgo_session_cancel(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    cgo_session_cancel(&s, &g);

    /* Мёртвый герой. */
    fresh(&g);
    cgo_damage(&g, 999u, CGO_CAUSE_DAMAGE);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_DEAD);

    /* Экстренное Подавление: только при флаге. */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGO_SESSION_EMERGENCY), CGO_START_NOT_EMERGENCY);
    g.emergency = 1u;
    g.hero.chaos = 100u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_EMERGENCY_PENDING);
    CHECK_EQ(cgo_session_start(&s, &g, CGO_SESSION_EMERGENCY), CGO_START_OK);
    cgo_session_cancel(&s, &g);
    CHECK_EQ(g.emergency, 0);
}

static void test_duel(void)
{
    cgo_game g;
    cgo_session s = {0};
    int base_stock;

    /* Идеальная Дуэль: 10/10. */
    fresh(&g);
    base_stock = stock_sum(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_OK);
    CHECK_EQ(g.hero.chaos, 53);
    duel_plan(&s, &g, "HHHHHHHHHH");
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 1);
    CHECK_EQ(s.rage_used, 0);
    CHECK_EQ(s.died, 0);
    CHECK_EQ(s.xp_gained, 30);
    CHECK_EQ(g.hero.xp, 30);
    CHECK_EQ(g.hero.rage, 12);
    CHECK_EQ(g.hero.will, 70);
    CHECK_EQ(g.hero.wins, 1);
    CHECK_EQ(g.hero.winsByGame[CGI_GAME_DUEL], 1);
    CHECK_EQ(g.hero.perfect, 1);
    CHECK_EQ(g.hero.perfectByGame[CGI_GAME_DUEL], 1);
    CHECK_EQ(g.hero.glory, 1);       /* perfect_duel +1 слава */
    CHECK(s.loot_item >= 0 && s.loot_item < CGI_ITEM_COUNT);
    CHECK_EQ(stock_sum(&g), base_stock + 1);
    CHECK_EQ(s.damage_taken, 0);

    /* Ровно 6 попаданий: победа без идеала (славы нет). */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_OK);
    duel_plan(&s, &g, "HHHHHHMMMM");
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 0);
    CHECK_EQ(s.xp_gained, 30);
    CHECK_EQ(g.hero.perfect, 0);
    CHECK_EQ(g.hero.perfectByGame[CGI_GAME_DUEL], 0);
    CHECK_EQ(g.hero.glory, 0);
    CHECK_EQ(g.hero.wins, 1);

    /* Поражение: 0 попаданий — 8 XP и 6 урона (щит 70→64). */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_OK);
    duel_plan(&s, &g, "MMMMMMMMMM");
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 0);
    CHECK_EQ(s.perfect, 0);
    CHECK_EQ(s.xp_gained, 8);
    CHECK_EQ(g.hero.xp, 8);
    CHECK_EQ(g.hero.losses, 1);
    CHECK_EQ(g.hero.wins, 0);
    CHECK_EQ(g.hero.shield, 64);
    CHECK_EQ(s.damage_taken, 6);
    CHECK_EQ(s.loot_item, -1);
    CHECK_EQ(g.hero.glory, 0);

    /* Причины промахов: РАНО (после 300 мс), НЕ ТА КНОПКА, ПОЗДНО. */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_OK);
    cgo_session_step(&s, &g, 100u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_A, 1u), 0u);   /* <300 мс игнор */
    CHECK_EQ(s.duel.hits, 0);
    CHECK_EQ(s.duel.phase, 0);
    cgo_session_step(&s, &g, 300u);                         /* 400 мс */
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_A, 1u), CGO_EV_MISS);
    CHECK_EQ(s.duel.lastMiss, CGO_DUEL_MISS_EARLY);
    CHECK_EQ(s.duel.hits, 0);
    cgo_session_step(&s, &g, 2600u);                        /* конец раунда 1 */
    CHECK_EQ(s.duel.round, 1);
    /* Раунд 2: не та кнопка в окне БЛОК (1,4–1,8 с). */
    cgo_session_step(&s, &g, 1400u);
    CHECK_EQ(s.duel.phase, 1);
    {
        uint8_t wrong = s.duel.dir ? (uint8_t)CGO_BTN_A : (uint8_t)CGO_BTN_C;
        CHECK_EQ(cgo_session_input(&s, &g, wrong, 1u), CGO_EV_MISS);
        CHECK_EQ(s.duel.lastMiss, CGO_DUEL_MISS_WRONG);
    }
    cgo_session_step(&s, &g, 1600u);                        /* конец раунда 2 */
    CHECK_EQ(s.duel.round, 2);
    /* Раунд 3: ничего не нажали — ПОЗДНО на 1800 мс. */
    cgo_session_step(&s, &g, 1800u);
    CHECK_EQ(s.duel.lastMiss, CGO_DUEL_MISS_LATE);
    CHECK_EQ(s.duel.hits, 0);
    cgo_session_step(&s, &g, 1200u);                        /* конец раунда 3 */
    CHECK_EQ(s.duel.round, 3);
    /* Раунд 4: верный блок, затем не та кнопка в ОТВЕТ. */
    cgo_session_step(&s, &g, 1400u);
    {
        uint8_t right = s.duel.dir ? (uint8_t)CGO_BTN_C : (uint8_t)CGO_BTN_A;
        cgo_session_input(&s, &g, right, 1u);
        CHECK_EQ(s.duel.phase, 2);
        cgo_session_step(&s, &g, 100u);
        {
            uint8_t notb = (s.duel.round % 2) ? (uint8_t)CGO_BTN_A : (uint8_t)CGO_BTN_C;
            CHECK_EQ(cgo_session_input(&s, &g, notb, 1u), CGO_EV_MISS);
            CHECK_EQ(s.duel.lastMiss, CGO_DUEL_MISS_NEED_B);
        }
    }
    cgo_session_step(&s, &g, 1500u);
    CHECK_EQ(s.duel.round, 4);
    /* Раунд 5: верный блок, затем молчание — НЕТ ОТВЕТА через 700 мс. */
    cgo_session_step(&s, &g, 1400u);
    {
        uint8_t right = s.duel.dir ? (uint8_t)CGO_BTN_C : (uint8_t)CGO_BTN_A;
        cgo_session_input(&s, &g, right, 1u);
        cgo_session_step(&s, &g, 700u);
        CHECK_EQ(s.duel.lastMiss, CGO_DUEL_MISS_NO_ANSWER);
        CHECK_EQ(s.duel.hits, 0);
    }
    /* Добить игру таймаутами до конца. */
    cgo_session_step(&s, &g, 3000u);
    if (!s.finished) {
        cgo_session_step(&s, &g, 30000u);
    }
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 0);
    CHECK_EQ(g.hero.chaos, 53);

    /* Ярость-спасение: Ярость 80 → первая ошибка исправлена (−20), но не идеал. */
    fresh(&g);
    g.hero.rage = 80u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_OK);
    duel_plan(&s, &g, "MHHHHHHHHH");   /* первый раунд — таймаут */
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 0);
    CHECK_EQ(s.rage_used, 1);
    CHECK_EQ(s.duel.hits, 10);
    CHECK_EQ(g.hero.rage, 60 + 2);     /* −20 за спасение, +2 за победу */
    CHECK_EQ(g.hero.perfect, 0);
    CHECK_EQ(g.hero.perfectByGame[CGI_GAME_DUEL], 0);
    CHECK_EQ(g.hero.glory, 0);         /* идеальной Дуэли не было */

    /* Ярость 79 — спасение не срабатывает. */
    fresh(&g);
    g.hero.rage = 79u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_OK);
    duel_plan(&s, &g, "MMMMMMMMMM");
    CHECK_EQ(s.rage_used, 0);
    CHECK_EQ(s.duel.hits, 0);
    CHECK_EQ(g.hero.rage, 79);         /* поражение Ярость не меняет */
}

static void test_invasion(void)
{
    cgo_game g;
    cgo_session s = {0};

    memset(&s, 0, sizeof(s));
    int base_stock;

    /* Идеально: 22/22, 0 прорывов, бой идёт все 45 с. */
    session_reset(&s, &g);
    g.hero.xp = 200u;
    base_stock = stock_sum(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_INVASION), CGO_START_OK);
    CHECK_EQ(g.hero.chaos, 52);        /* 55 - 3 */
    CHECK_EQ(s.invasion.prepMs, 1000);
    CHECK_EQ(s.invasion.periodMs, 2000);
    CHECK_EQ(s.invasion.landMs, 600);
    invasion_play(&s, &g, 0u);
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 1);
    CHECK_EQ(s.invasion.hits, 22);
    CHECK_EQ(s.invasion.breaches, 0);
    CHECK_EQ(s.invasion.elapsedMs, 45000);
    CHECK_EQ(s.xp_gained, 40);
    CHECK_EQ(g.hero.xp, 240);
    CHECK_EQ(g.hero.rage, 13);         /* 10 + 3 */
    CHECK_EQ(g.hero.will, 70);
    CHECK_EQ(g.hero.glory, 0);
    CHECK_EQ(g.hero.winsByGame[CGI_GAME_INVASION], 1);
    CHECK_EQ(g.hero.perfectByGame[CGI_GAME_INVASION], 1);
    CHECK_EQ(stock_sum(&g), base_stock + 1);

    /* 20 из 22, два прорыва - победа без идеала. */
    session_reset(&s, &g);
    g.hero.xp = 200u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_INVASION), CGO_START_OK);
    invasion_play(&s, &g, (1u << 0) | (1u << 1));
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 0);
    CHECK_EQ(s.invasion.hits, 20);
    CHECK_EQ(s.invasion.breaches, 2);
    CHECK_EQ(s.xp_gained, 40);
    CHECK_EQ(g.hero.perfectByGame[CGI_GAME_INVASION], 0);

    /* Ничего не делаем: прорывы на 3000, 5000, 7000 мс - поражение. */
    session_reset(&s, &g);
    g.hero.xp = 200u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_INVASION), CGO_START_OK);
    {
        int i;
        for (i = 0; i < 20 && !s.finished; i++) {
            cgo_session_step(&s, &g, 1000u);
        }
    }
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 0);
    CHECK_EQ(s.invasion.breaches, 3);
    CHECK_EQ(s.invasion.elapsedMs, 7000);
    CHECK_EQ(s.xp_gained, 10);
    CHECK_EQ(g.hero.xp, 210);
    CHECK_EQ(g.hero.losses, 1);
    CHECK_EQ(g.hero.shield, 62);       /* 70 - 8 */
    CHECK_EQ(g.hero.chaos, 52);
    CHECK_EQ(g.hero.rage, 10);
    CHECK_EQ(s.loot_item, -1);

    /* Подготовка 1000 и высадка 600 мс: нажатия игнорируются; окно с 1600. */
    session_reset(&s, &g);
    g.hero.xp = 200u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_INVASION), CGO_START_OK);
    cgo_session_step(&s, &g, 500u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_A, 1u), 0u);
    CHECK_EQ(s.invasion.hits, 0);
    cgo_session_step(&s, &g, 1099u);   /* elapsed 1599: ещё высадка */
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_A, 1u), 0u);
    CHECK_EQ(s.invasion.hits, 0);
    cgo_session_step(&s, &g, 1u);      /* elapsed 1600: окно открылось */
    {
        uint8_t lane = s.invasion.lane[0];
        uint8_t btn = lane == 0u ? (uint8_t)CGO_BTN_A :
                      lane == 1u ? (uint8_t)CGO_BTN_B : (uint8_t)CGO_BTN_C;
        CHECK_EQ(cgo_session_input(&s, &g, btn, 1u), CGO_EV_HIT);
        CHECK_EQ(s.invasion.hits, 1);
        CHECK_EQ(s.invasion.outcome[0], 1);
    }

    /* Один выстрел на цель: неверная кнопка = прорыв, повтор игнорируется. */
    session_reset(&s, &g);
    g.hero.xp = 200u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_INVASION), CGO_START_OK);
    cgo_session_step(&s, &g, 1800u);
    {
        uint8_t lane = s.invasion.lane[0];
        uint8_t wrong = (uint8_t)((lane + 1u) % 3u);
        uint8_t wbtn = wrong == 0u ? (uint8_t)CGO_BTN_A :
                       wrong == 1u ? (uint8_t)CGO_BTN_B : (uint8_t)CGO_BTN_C;
        uint8_t cbtn = lane == 0u ? (uint8_t)CGO_BTN_A :
                       lane == 1u ? (uint8_t)CGO_BTN_B : (uint8_t)CGO_BTN_C;
        CHECK_EQ(cgo_session_input(&s, &g, wbtn, 1u), CGO_EV_MISS);
        CHECK_EQ(s.invasion.breaches, 1);
        CHECK_EQ(s.invasion.hits, 0);
        CHECK_EQ(s.invasion.outcome[0], 2);
        CHECK_EQ(cgo_session_input(&s, &g, cbtn, 1u), 0u);   /* повторно - мимо */
        CHECK_EQ(s.invasion.breaches, 1);
        CHECK_EQ(s.invasion.hits, 0);
    }

    /* 20 попаданий не обрывают бой: играем до последней капсулы. */
    session_reset(&s, &g);
    g.hero.xp = 200u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_INVASION), CGO_START_OK);
    {
        int k;
        for (k = 0; k < 20 && !s.finished; k++) {
            uint32_t wt = s.invasion.prepMs + (uint32_t)k * s.invasion.periodMs +
                          s.invasion.landMs + 200u;
            cgo_session_step(&s, &g, wt - s.invasion.elapsedMs);
            {
                uint8_t lane = s.invasion.lane[k];
                uint8_t btn = lane == 0u ? (uint8_t)CGO_BTN_A :
                              lane == 1u ? (uint8_t)CGO_BTN_B : (uint8_t)CGO_BTN_C;
                cgo_session_input(&s, &g, btn, 1u);
            }
        }
    }
    CHECK_EQ(s.invasion.hits, 20);
    CHECK_EQ(s.finished, 0);
    cgo_session_step(&s, &g, 7000u);   /* два оставшихся пропуска на 43000 и 45000 */
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 0);
    CHECK_EQ(s.invasion.hits, 20);
    CHECK_EQ(s.invasion.breaches, 2);
    CHECK_EQ(s.invasion.elapsedMs, 45000);
    CHECK_EQ(s.xp_gained, 40);

    /* Отмена: цена не возвращается, наград и поражения нет. */
    session_reset(&s, &g);
    g.hero.xp = 200u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_INVASION), CGO_START_OK);
    CHECK_EQ(g.hero.chaos, 52);
    cgo_session_cancel(&s, &g);
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 0);
    CHECK_EQ(g.hero.chaos, 52);
    CHECK_EQ(g.hero.xp, 200);
    CHECK_EQ(g.hero.losses, 0);
    CHECK_EQ(g.hero.wins, 0);
}

static void test_ritual(void)
{
    cgo_game g;
    cgo_session s = {0};
    int base_stock;

    /* Идеальный Ритуал: 12/12. */
    fresh(&g);
    base_stock = stock_sum(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_RITUAL), CGO_START_OK);
    CHECK_EQ(g.hero.chaos, 54);        /* 55 − 1 */
    ritual_play(&s, &g, -1);
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 1);
    CHECK_EQ(s.ritual.errors, 0);
    CHECK_EQ(s.ritual.chain, 3);
    CHECK_EQ(s.xp_gained, 25);
    CHECK_EQ(g.hero.xp, 25);
    CHECK_EQ(g.hero.will, 74);         /* 70 + 4 */
    CHECK_EQ(g.hero.favor, 3);
    CHECK_EQ(g.hero.corruption, 0);    /* −2 обрезано нулём */
    CHECK_EQ(g.hero.glory, 0);
    CHECK_EQ(g.hero.essence, 2);
    CHECK_EQ(g.hero.winsByGame[CGI_GAME_RITUAL], 1);
    CHECK_EQ(g.hero.perfectByGame[CGI_GAME_RITUAL], 1);
    CHECK_EQ(stock_sum(&g), base_stock + 1);

    /* Одна ошибка допустима: победа без идеала. */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_RITUAL), CGO_START_OK);
    ritual_play(&s, &g, 0);
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 0);
    CHECK_EQ(s.ritual.errors, 1);
    CHECK_EQ(s.xp_gained, 25);
    CHECK_EQ(g.hero.favor, 3);
    CHECK_EQ(g.hero.essence, 2);

    /* Вторая ошибка — поражение: 6 XP, 4 урона. */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_RITUAL), CGO_START_OK);
    /* Пропустить показ цепочки и дважды ошибиться вводом. */
    {
        uint32_t show = (uint32_t)s.ritual.chainLen * s.ritual.showMs;
        cgo_session_step(&s, &g, show);
        CHECK_EQ(s.ritual.phase, 1);
        cgo_session_input(&s, &g, (uint8_t)((s.ritual.signs[0][0] + 1u) % 3u), 1u);
        CHECK_EQ(s.ritual.errors, 1);
        CHECK_EQ(s.ritual.pos, 1);
        cgo_session_input(&s, &g, (uint8_t)((s.ritual.signs[0][1] + 1u) % 3u), 1u);
        CHECK_EQ(s.ritual.errors, 2);
        CHECK_EQ(s.finished, 1);
        CHECK_EQ(s.won, 0);
        CHECK_EQ(s.perfect, 0);
        CHECK_EQ(s.xp_gained, 6);
        CHECK_EQ(g.hero.xp, 6);
        CHECK_EQ(g.hero.shield, 66);   /* 70 − 4 */
        CHECK_EQ(g.hero.losses, 1);
        CHECK_EQ(g.hero.favor, 0);
        CHECK_EQ(g.hero.essence, 0);
        CHECK_EQ(s.damage_taken, 4);
    }

    /* Таймаут знака (2000 мс) считается ошибкой; второй таймаут — поражение. */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_RITUAL), CGO_START_OK);
    cgo_session_step(&s, &g, (uint32_t)s.ritual.chainLen * s.ritual.showMs);
    CHECK_EQ(s.ritual.phase, 1);
    cgo_session_step(&s, &g, 2000u);
    CHECK_EQ(s.ritual.errors, 1);
    CHECK_EQ(s.ritual.pos, 1);
    CHECK_EQ(s.finished, 0);
    cgo_session_step(&s, &g, 2000u);
    CHECK_EQ(s.ritual.errors, 2);
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 0);
    CHECK_EQ(g.hero.chaos, 54);

    /* Ввод до окончания показа игнорируется. */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_RITUAL), CGO_START_OK);
    cgo_session_step(&s, &g, 100u);
    CHECK_EQ(cgo_session_input(&s, &g, s.ritual.signs[0][0], 1u), 0u);
    CHECK_EQ(s.ritual.pos, 0);
    CHECK_EQ(s.ritual.errors, 0);
    cgo_session_cancel(&s, &g);

    /* Бездна: +1 благосклонности за успешный Ритуал (итого +4). */
    fresh(&g);
    g.hero.xp = 500u;
    g.hero.winsByGame[CGI_GAME_RITUAL] = 8u;
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_ABYSS), 0);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_RITUAL), CGO_START_OK);
    ritual_play(&s, &g, -1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 1);
    CHECK_EQ(g.hero.favor, 4);
    CHECK_EQ(g.hero.essence, 2);
    CHECK_EQ(s.xp_gained, 25);
}

static void test_forge(void)
{
    cgo_game g;
    cgo_session s = {0};

    /* Идеал: 5/5 — 20 XP, +25 щита, +1 воли, без урона. */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_FORGE), CGO_START_OK);
    CHECK_EQ(g.hero.chaos, 55);        /* цена 0 */
    forge_plan(&s, &g, "HHHHH");
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 1);
    CHECK_EQ(s.forge.hits, 5);
    CHECK_EQ(s.forge.attemptsDone, 5);
    CHECK_EQ(s.xp_gained, 20);
    CHECK_EQ(g.hero.xp, 20);
    CHECK_EQ(g.hero.shield, 95);       /* 70 + 25 */
    CHECK_EQ(g.hero.will, 71);
    CHECK_EQ(g.hero.rage, 10);
    CHECK_EQ(g.hero.glory, 0);         /* perfect_duel только за Дуэль */
    CHECK_EQ(g.hero.perfectByGame[CGI_GAME_FORGE], 1);
    CHECK(s.loot_item >= 0);

    /* 3 из 5 — победа без идеала. */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_FORGE), CGO_START_OK);
    forge_plan(&s, &g, "HMMHH");
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 0);
    CHECK_EQ(s.forge.hits, 3);
    CHECK_EQ(g.hero.shield, 95);
    CHECK_EQ(g.hero.will, 71);
    CHECK_EQ(s.xp_gained, 20);

    /* 2 из 5 — поражение: 5 XP, урона нет. */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_FORGE), CGO_START_OK);
    forge_plan(&s, &g, "HMMHM");
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 0);
    CHECK_EQ(s.forge.hits, 2);
    CHECK_EQ(s.xp_gained, 5);
    CHECK_EQ(g.hero.xp, 5);
    CHECK_EQ(g.hero.shield, 70);
    CHECK_EQ(g.hero.will, 70);
    CHECK_EQ(g.hero.losses, 1);
    CHECK_EQ(s.damage_taken, 0);
    CHECK_EQ(s.loot_item, -1);

    /* Таймаут 20 с без нажатий — поражение. */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_FORGE), CGO_START_OK);
    cgo_session_step(&s, &g, 19999u);
    CHECK_EQ(s.finished, 0);
    cgo_session_step(&s, &g, 1u);
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 0);
    CHECK_EQ(s.forge.attemptsDone, 0);
    CHECK_EQ(g.hero.xp, 5);

    /* Пауза 500 мс между попытками. */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_FORGE), CGO_START_OK);
    /* Нажать в первую же миллисекунду: pos=0; зона 0..79 — либо попадём (zoneStart=0), либо нет. */
    cgo_session_input(&s, &g, CGO_BTN_B, 1u);
    CHECK_EQ(s.forge.running, 0);
    CHECK_EQ(s.forge.attemptsDone, 1);
    CHECK_EQ(s.forge.pauseRemaining, 500);
    cgo_session_step(&s, &g, 499u);
    CHECK_EQ(s.forge.running, 0);
    cgo_session_step(&s, &g, 1u);
    CHECK_EQ(s.forge.running, 1);
    CHECK_EQ(s.forge.pauseRemaining, 0);
    {
        double p0 = s.forge.pos;
        cgo_session_step(&s, &g, 1000u);
        CHECK(s.forge.pos != p0);
    }
    cgo_session_cancel(&s, &g);

    /* Гордыня: +5 XP за идеальную Кузницу. */
    fresh(&g);
    g.hero.xp = 500u;
    g.hero.perfectByGame[CGI_GAME_DUEL] = 5u;
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_PRIDE), 0);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_FORGE), CGO_START_OK);
    forge_plan(&s, &g, "HHHHH");
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 1);
    CHECK_EQ(s.xp_gained, 25);         /* 20 + 5 */
    CHECK_EQ(g.hero.xp, 525);

    /* Щит не превышает 100. */
    fresh(&g);
    g.hero.shield = 90u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_FORGE), CGO_START_OK);
    forge_plan(&s, &g, "HHHHH");
    CHECK_EQ(g.hero.shield, 100);
    CHECK_EQ(s.shield_gain, 25);
}

static void test_arena(void)
{
    cgo_game g;
    cgo_session s = {0};

    memset(&s, 0, sizeof(s));

    /* Идеал: 15/15 без связок, босс повержен. */
    session_reset(&s, &g);
    g.hero.xp = 500u;                  /* Раптор */
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    CHECK_EQ(g.hero.chaos, 51);        /* 55 - 4 */
    CHECK_EQ(s.arena.waves, 5);
    CHECK_EQ(s.arena.exchangesPerWave, 3);
    CHECK_EQ(s.arena.exchangeSpanMs, 4000);
    CHECK_EQ(s.arena.inactiveMs, 350);
    CHECK_EQ(s.arena.respFrom, 1100);
    CHECK_EQ(s.arena.respTo, 2100);
    CHECK_EQ(s.arena.parryUntil, 1850);
    arena_perfect(&s, &g);
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 1);
    CHECK_EQ(s.boss_win, 1);
    CHECK_EQ(s.arena.successTotal, 15);
    CHECK_EQ(s.arena.wave, 5);
    CHECK_EQ(s.arena.elapsedMs, 60000);
    CHECK_EQ(s.arena.combos, 0);
    CHECK_EQ(s.arena.comboShield, 0);
    CHECK_EQ(s.xp_gained, 50);
    CHECK_EQ(g.hero.xp, 550);
    CHECK_EQ(g.hero.rage, 15);         /* 10 + 5 */
    CHECK_EQ(g.hero.will, 71);
    CHECK_EQ(g.hero.shield, 70);
    CHECK_EQ(g.hero.bosses, 1);
    CHECK_EQ(g.hero.favor, 2);         /* boss_win */
    CHECK_EQ(g.hero.glory, 2);
    CHECK_EQ(g.hero.essence, 2);
    CHECK_EQ(g.hero.perfectByGame[CGI_GAME_ARENA], 1);
    CHECK_EQ(g.hero.winsByGame[CGI_GAME_ARENA], 1);

    /* Волна 1 провалена (0 из 3) - поражение на 12000 мс. */
    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    {
        int r;
        for (r = 0; r < 3 && !s.finished; r++) {
            arena_play_exchange(&s, &g, 0);
        }
    }
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 0);
    CHECK_EQ(s.arena.elapsedMs, 12000);
    CHECK_EQ(g.hero.losses, 1);
    CHECK_EQ(g.hero.shield, 58);       /* 70 - 12 */
    CHECK_EQ(g.hero.xp, 512);          /* 500 + 12 */
    CHECK_EQ(g.hero.bosses, 0);
    CHECK_EQ(g.hero.favor, 0);
    CHECK_EQ(s.xp_gained, 12);

    /* В первых волнах достаточно 2 из 3. */
    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    arena_play_exchange(&s, &g, 1);
    arena_play_exchange(&s, &g, 1);
    arena_play_exchange(&s, &g, 0);    /* таймаут на 3-м обмене волны 1 */
    CHECK_EQ(s.arena.wave, 1);
    CHECK_EQ(s.arena.waveSuccess, 0);
    CHECK_EQ(s.finished, 0);
    cgo_session_cancel(&s, &g);

    /* Босс-волна требует 3 из 3: 2 из 3 - поражение в конце. */
    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    {
        int r;
        for (r = 0; r < 15 && !s.finished; r++) {
            arena_play_exchange(&s, &g, r == 14 ? 0 : 1);
        }
    }
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 0);
    CHECK_EQ(s.arena.wave, 4);
    CHECK_EQ(s.arena.elapsedMs, 60000);
    CHECK_EQ(g.hero.bosses, 0);
    CHECK_EQ(g.hero.chaos, 51);

    /* Ярость-спасение: 80 -> 60, первый таймаут спасён, связки и идеал потеряны. */
    session_reset(&s, &g);
    g.hero.xp = 500u;
    g.hero.rage = 80u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    {
        int r;
        for (r = 0; r < 15 && !s.finished; r++) {
            arena_play_exchange(&s, &g, r == 0 ? 0 : 1);
        }
    }
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 0);
    CHECK_EQ(s.rage_used, 1);
    CHECK_EQ(s.arena.successTotal, 15);
    CHECK_EQ(g.hero.rage, 80 - 20 + 5);
    CHECK_EQ(g.hero.perfectByGame[CGI_GAME_ARENA], 0);
    CHECK_EQ(g.hero.bosses, 1);

    /* Кровь: +3 ярости за победу на Арене (5 + 3 = 8). */
    session_reset(&s, &g);
    g.hero.xp = 500u;
    g.hero.winsByGame[CGI_GAME_DUEL] = 5u;
    g.hero.winsByGame[CGI_GAME_ARENA] = 5u;
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_BLOOD), 0);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    arena_perfect(&s, &g);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.rage_gain, 8);
    CHECK_EQ(g.hero.rage, 18);

    /* Связки: 15 полных, на выпадах парирование (+2) -> 20 (потолок) щита. */
    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    arena_combos(&s, &g, 2);
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 1);            /* связки идеал не портят */
    CHECK_EQ(s.arena.combos, 15);
    CHECK_EQ(s.arena.comboShield, 20);
    CHECK_EQ(s.shield_gain, 20);
    CHECK_EQ(g.hero.shield, 90);       /* 70 + 20 */

    /* Связки с уклоном на выпадах: 15 x 1 = 15 щита. */
    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    arena_combos(&s, &g, 3);
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.arena.combos, 15);
    CHECK_EQ(s.arena.comboShield, 15);
    CHECK_EQ(s.shield_gain, 15);
    CHECK_EQ(g.hero.shield, 85);

    /* Бонус связок не начисляется без победы над боссом. */
    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    {
        int r;
        for (r = 0; r < 15 && !s.finished; r++) {
            arena_play_exchange(&s, &g, r == 14 ? 0 : 2);
        }
    }
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 0);
    CHECK(s.arena.comboShield > 0);
    CHECK_EQ(s.shield_gain, 0);
    CHECK_EQ(g.hero.shield, 58);       /* 70 - 12 урона, без бонуса */

    /* До 350 мс кнопки не действуют; 350..1100 - раннее нажатие = ошибка. */
    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    cgo_session_step(&s, &g, 349u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_A, 1u), 0u);
    CHECK_EQ(s.arena.answered, 0);
    cgo_session_step(&s, &g, 1u);      /* 350 */
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_A, 1u), CGO_EV_MISS);
    CHECK_EQ(s.arena.answered, 1);
    CHECK_EQ(s.arena.exchangeSuccess, 0);

    /* Выпад: парирование B только первые 75% окна (1100..1850). */
    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    s.arena.sig = (uint8_t)CGO_ARENA_SIG_THRUST;
    s.arena.order[0] = (uint8_t)CGO_ARENA_SIG_THRUST;
    cgo_session_step(&s, &g, 1850u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_B, 1u), CGO_EV_MISS);
    CHECK_EQ(s.arena.exchangeSuccess, 0);

    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    s.arena.sig = (uint8_t)CGO_ARENA_SIG_THRUST;
    s.arena.order[0] = (uint8_t)CGO_ARENA_SIG_THRUST;
    cgo_session_step(&s, &g, 1849u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_B, 1u), CGO_EV_HIT);
    CHECK_EQ(s.arena.firstKind, 2);
    CHECK_EQ(s.arena.exchangeSuccess, 1);

    /* Уклон A на выпаде доступен всё окно, до последней мс. */
    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    s.arena.sig = (uint8_t)CGO_ARENA_SIG_THRUST;
    s.arena.order[0] = (uint8_t)CGO_ARENA_SIG_THRUST;
    cgo_session_step(&s, &g, 2099u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_A, 1u), CGO_EV_HIT);

    /* Верхняя граница окна не входит: 2100 - уже таймаут. */
    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    cgo_session_step(&s, &g, 2100u);
    CHECK_EQ(s.arena.answered, 1);
    CHECK_EQ(s.arena.exchangeSuccess, 0);
    CHECK_EQ(s.arena.comboStep, 4);

    /* Замах: верная A; связка 140..859 мс; 139 и 860 рвут её. */
    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    s.arena.sig = (uint8_t)CGO_ARENA_SIG_SWING;
    s.arena.order[0] = (uint8_t)CGO_ARENA_SIG_SWING;
    cgo_session_step(&s, &g, 1200u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_A, 1u), CGO_EV_HIT);
    cgo_session_step(&s, &g, 139u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_C, 1u), 0u);
    CHECK_EQ(s.arena.comboStep, 4);
    CHECK_EQ(s.arena.combos, 0);

    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    s.arena.sig = (uint8_t)CGO_ARENA_SIG_SWING;
    s.arena.order[0] = (uint8_t)CGO_ARENA_SIG_SWING;
    cgo_session_step(&s, &g, 1200u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_A, 1u), CGO_EV_HIT);
    cgo_session_step(&s, &g, 140u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_C, 1u), CGO_EV_HIT);
    CHECK_EQ(s.arena.comboStep, 2);
    cgo_session_step(&s, &g, 859u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_C, 1u), CGO_EV_HIT);
    CHECK_EQ(s.arena.comboStep, 3);
    CHECK_EQ(s.arena.combos, 1);
    CHECK_EQ(s.arena.comboShield, 1);

    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    s.arena.sig = (uint8_t)CGO_ARENA_SIG_SWING;
    s.arena.order[0] = (uint8_t)CGO_ARENA_SIG_SWING;
    cgo_session_step(&s, &g, 1200u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_A, 1u), CGO_EV_HIT);
    cgo_session_step(&s, &g, 860u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_C, 1u), 0u);
    CHECK_EQ(s.arena.comboStep, 4);

    /* Ответ не позже 2750 мс; Добей - не позже 3250 мс. */
    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    s.arena.sig = (uint8_t)CGO_ARENA_SIG_SWING;
    s.arena.order[0] = (uint8_t)CGO_ARENA_SIG_SWING;
    cgo_session_step(&s, &g, 2050u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_A, 1u), CGO_EV_HIT);
    cgo_session_step(&s, &g, 750u);    /* t = 2800 > 2750 */
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_C, 1u), 0u);
    CHECK_EQ(s.arena.comboStep, 4);

    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    s.arena.sig = (uint8_t)CGO_ARENA_SIG_SWING;
    s.arena.order[0] = (uint8_t)CGO_ARENA_SIG_SWING;
    cgo_session_step(&s, &g, 2050u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_A, 1u), CGO_EV_HIT);
    cgo_session_step(&s, &g, 450u);    /* t = 2500: Ответ */
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_C, 1u), CGO_EV_HIT);
    cgo_session_step(&s, &g, 400u);    /* t = 2900: Добей (<=3250) */
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_C, 1u), CGO_EV_HIT);
    CHECK_EQ(s.arena.combos, 1);

    /* Брешь: первая C - удар, затем только Добей (C). */
    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    s.arena.sig = (uint8_t)CGO_ARENA_SIG_BREACH;
    s.arena.order[0] = (uint8_t)CGO_ARENA_SIG_BREACH;
    cgo_session_step(&s, &g, 1200u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_A, 1u), CGO_EV_MISS);

    session_reset(&s, &g);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_ARENA), CGO_START_OK);
    s.arena.sig = (uint8_t)CGO_ARENA_SIG_BREACH;
    s.arena.order[0] = (uint8_t)CGO_ARENA_SIG_BREACH;
    cgo_session_step(&s, &g, 1200u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_C, 1u), CGO_EV_HIT);
    CHECK_EQ(s.arena.comboStep, 2);     /* сразу ждёт Добей, без Ответа */
    cgo_session_step(&s, &g, 200u);
    CHECK_EQ(cgo_session_input(&s, &g, CGO_BTN_C, 1u), CGO_EV_HIT);
    CHECK_EQ(s.arena.combos, 1);
    CHECK_EQ(s.arena.comboShield, 1);
}

static void test_control(void)
{
    cgo_game g;
    cgo_session s = {0};

    /* Обычное Подавление: держим тормоз [B] — сфера в круге все 25 с (идеал). */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_CONTROL), CGO_START_OK);
    CHECK_EQ(g.hero.chaos, 53);        /* 55 − 2 */
    control_hold(&s, &g, CGO_BTN_B);
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 1);
    CHECK_EQ(s.control.insideMs, 25000);
    CHECK_EQ(s.control.elapsedMs, 25000);
    CHECK_EQ(s.xp_gained, 25);
    CHECK_EQ(g.hero.xp, 25);
    CHECK_EQ(g.hero.will, 75);         /* 70 + 5 */
    CHECK_EQ(g.hero.favor, 1);         /* control_win */
    CHECK_EQ(g.hero.corruption, 0);
    CHECK_EQ(g.hero.winsByGame[CGI_GAME_CONTROL], 1);
    CHECK_EQ(g.hero.perfectByGame[CGI_GAME_CONTROL], 1);
    CHECK(s.loot_item >= 0);

    /* Уезжаем вправо [C] — вне круга, поражение без урона. */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_CONTROL), CGO_START_OK);
    control_hold(&s, &g, CGO_BTN_C);
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 0);
    CHECK_EQ(s.perfect, 0);
    CHECK(s.control.insideMs < 18000);
    CHECK_EQ(s.xp_gained, 6);
    CHECK_EQ(g.hero.xp, 6);
    CHECK_EQ(g.hero.shield, 70);       /* урона нет */
    CHECK_EQ(g.hero.will, 70);
    CHECK_EQ(g.hero.favor, 0);
    CHECK_EQ(g.hero.losses, 1);
    CHECK_EQ(s.damage_taken, 0);

    /* Отмена: цена списана, без наград/урона/записи поражения. */
    fresh(&g);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_CONTROL), CGO_START_OK);
    cgo_session_input(&s, &g, CGO_BTN_B, 1u);
    cgo_session_step(&s, &g, 1000u);
    cgo_session_cancel(&s, &g);
    CHECK_EQ(s.cancelled, 1);
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(g.hero.chaos, 53);
    CHECK_EQ(g.hero.xp, 0);
    CHECK_EQ(g.hero.losses, 0);
    CHECK_EQ(g.hero.will, 70);
    CHECK_EQ(s.loot_item, -1);

    /* Экстренное Подавление: победа — Хаос 75, Воля +5, +1 Благосклонность. */
    fresh(&g);
    g.hero.chaos = 100u;
    g.emergency = 1u;
    {
        int base_stock = stock_sum(&g);
        CHECK_EQ(cgo_session_start(&s, &g, CGO_SESSION_EMERGENCY), CGO_START_OK);
        CHECK_EQ(s.game, CGO_SESSION_EMERGENCY);
        CHECK_EQ(g.hero.chaos, 100);    /* вход бесплатный */
        control_hold(&s, &g, CGO_BTN_B);
        CHECK_EQ(s.finished, 1);
        CHECK_EQ(s.won, 1);
        CHECK_EQ(g.emergency, 0);
        CHECK_EQ(g.hero.chaos, 75);
        CHECK_EQ(g.hero.will, 75);
        CHECK_EQ(g.hero.favor, 1);
        CHECK_EQ(g.hero.corruption, 0);
        CHECK_EQ(g.hero.xp, 0);
        CHECK_EQ(stock_sum(&g), base_stock);
        CHECK_EQ(g.hero.losses, 0);
        CHECK_EQ(s.xp_gained, 0);
        CHECK_EQ(s.loot_item, -1);
    }

    /* Экстренное Подавление: провал — Хаос 85, урон 10, −2 Благосклонности, +5 Скверны. */
    fresh(&g);
    g.hero.chaos = 100u;
    g.emergency = 1u;
    CHECK_EQ(cgo_session_start(&s, &g, CGO_SESSION_EMERGENCY), CGO_START_OK);
    control_hold(&s, &g, CGO_BTN_C);
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 0);
    CHECK_EQ(g.emergency, 0);
    CHECK_EQ(g.hero.chaos, 85);
    CHECK_EQ(g.hero.shield, 60);
    CHECK_EQ(g.hero.favor, 0);
    CHECK_EQ(g.hero.corruption, 5);
    CHECK_EQ(g.hero.xp, 0);
    CHECK_EQ(g.hero.losses, 0);
    CHECK_EQ(s.xp_gained, 0);
    CHECK_EQ(s.died, 0);

    /* Отмена экстренного = поражение. */
    fresh(&g);
    g.hero.chaos = 100u;
    g.emergency = 1u;
    CHECK_EQ(cgo_session_start(&s, &g, CGO_SESSION_EMERGENCY), CGO_START_OK);
    cgo_session_cancel(&s, &g);
    CHECK_EQ(s.finished, 1);
    CHECK_EQ(s.won, 0);
    CHECK_EQ(g.hero.chaos, 85);
    CHECK_EQ(g.hero.shield, 60);
    CHECK_EQ(g.hero.corruption, 5);
    CHECK_EQ(g.hero.xp, 0);
    CHECK_EQ(s.loot_item, -1);
}

static void test_path_rewards(void)
{
    cgo_game g;
    cgo_session s = {0};

    /* Кровь: Дуэль +3 ярости к базовым +2 = 5. */
    fresh(&g);
    g.hero.xp = 500u;
    g.hero.winsByGame[CGI_GAME_DUEL] = 5u;
    g.hero.winsByGame[CGI_GAME_ARENA] = 5u;
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_BLOOD), 0);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_OK);
    duel_plan(&s, &g, "HHHHHHMMMM");    /* победа 6/10, не идеал */
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 0);
    CHECK_EQ(s.rage_gain, 5);
    CHECK_EQ(g.hero.rage, 15);

    /* Гордыня: идеальная Дуэль 30 + 5 XP. */
    fresh(&g);
    g.hero.xp = 500u;
    g.hero.perfectByGame[CGI_GAME_DUEL] = 5u;
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_PRIDE), 0);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_OK);
    duel_plan(&s, &g, "HHHHHHHHHH");
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.perfect, 1);
    CHECK_EQ(s.xp_gained, 35);
    CHECK_EQ(g.hero.xp, 535);
    CHECK_EQ(g.hero.glory, 1);

    /* Неделимый: +1 Воли за первую победу дня, второй победе — только базовые. */
    fresh(&g);
    g.hero.xp = 500u;
    {
        size_t i;
        for (i = 0; i < CGI_GAME_COUNT; i++) {
            g.hero.winsByGame[i] = 1u;
        }
    }
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_UNDIVIDED), 0);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_OK);
    duel_plan(&s, &g, "HHHHHHMMMM");
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.will_gain, 1);
    CHECK_EQ(g.hero.will, 71);
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_CONTROL), CGO_START_OK);
    control_hold(&s, &g, CGO_BTN_B);
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.will_gain, 5);          /* только win_will (5) */
    CHECK_EQ(g.hero.will, 76);

    /* Дневной кап: 118 из 120 → идеальная Дуэль приносит только 2 XP. */
    fresh(&g);
    g.hero.todayXp = 118u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_OK);
    duel_plan(&s, &g, "HHHHHHHHHH");
    CHECK_EQ(s.won, 1);
    CHECK_EQ(s.xp_gained, 2);
    CHECK_EQ(g.hero.xp, 2);
    CHECK_EQ(g.hero.todayXp, 120);
    CHECK_EQ(g.hero.wins, 1);          /* добыча/счётчики сохраняются */
    CHECK(s.loot_item >= 0);

    /* Поражение на Дуэли с уроном, убивающим героя: XP не начисляется. */
    fresh(&g);
    g.hero.hp = 5u;
    g.hero.shield = 0u;
    CHECK_EQ(cgo_session_start(&s, &g, CGI_GAME_DUEL), CGO_START_OK);
    duel_plan(&s, &g, "MMMMMMMMMM");
    CHECK_EQ(s.won, 0);
    CHECK_EQ(s.died, 1);
    CHECK_EQ(s.xp_gained, 0);
    CHECK_EQ(g.hero.xp, 0);
    CHECK_EQ(g.hero.dead, 1);
    CHECK_EQ(g.hero.deadCause, CGO_CAUSE_DAMAGE);
}

int main(void)
{
    test_start_rules();
    test_duel();
    test_invasion();
    test_ritual();
    test_forge();
    test_arena();
    test_control();
    test_path_rewards();

    printf("%d checks, %d fails\n", g_checks, g_fails);
    if (g_fails == 0) {
        printf("games tests PASS\n");
    }
    return g_fails ? 1 : 0;
}
