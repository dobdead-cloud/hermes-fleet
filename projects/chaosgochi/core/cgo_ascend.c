#include "cgo_ascend.h"

static void ritual_clear(cgo_game *g)
{
    g->ritual.active = 0u;
    g->ritual.stage = 0u;
    g->ritual.inputPos = 0u;
    g->ritual.stageMs = 0u;
}

void cgo_ascend_fail(cgo_game *g)
{
    const cgi_tuning *t = cgo_tuning();

    g->hero.chaos = t->asc_fail_chaos;
    g->hero.ascendRoll = -1;
    ritual_clear(g);
}

int cgo_ascend_ready(const cgo_game *g)
{
    const cgi_content *c = cgi_content_get();
    const cgi_tuning *t = c->tuning;

    if (g->hero.ascended || g->hero.dead) {
        return 0;
    }
    if (g->hero.xp < c->ranks[CGI_RANK_LORD].xp) {
        return 0;
    }
    if (cgo_age_days(g) < (uint32_t)t->asc_min_days) {
        return 0;
    }
    if (g->hero.bosses < t->asc_bosses) {
        return 0;
    }
    if (g->hero.favor < t->asc_favor || g->hero.glory < t->asc_glory) {
        return 0;
    }
    if (g->hero.chaos < t->asc_chaos_min || g->hero.chaos > t->asc_chaos_max) {
        return 0;
    }
    if (g->hero.will < t->asc_will) {
        return 0;
    }
    if (g->hero.corruption > t->asc_corruption_max) {
        return 0;
    }
    if (g->hero.essence < t->asc_essence) {
        return 0;
    }
    if (g->hero.stock[CGI_ITEM_RELIC] < t->asc_relics) {
        return 0;
    }
    if (g->hero.ascendAt != 0u) {
        uint64_t ready_at = (uint64_t)g->hero.ascendAt +
                            (uint64_t)t->asc_cooldown_hours * 3600ull;
        if ((uint64_t)g->hero.time < ready_at) {
            return 0;
        }
    }
    return 1;
}

int cgo_ascend_start(cgo_game *g)
{
    const cgi_tuning *t = cgo_tuning();
    uint32_t show_ms = t->asc_show_ms;
    uint8_t i;

    (void)show_ms;
    if (g->ritual.active) {
        return CGO_ASC_START_ACTIVE;
    }
    if (g->hero.ascended) {
        return CGO_ASC_START_ALREADY;
    }
    if (!cgo_ascend_ready(g)) {
        return CGO_ASC_START_NOT_READY;
    }
    /* Сначала бросок 0..99 (до показа знаков), затем 5 знаков 0..2. */
    g->hero.ascendAt = g->hero.time;
    g->hero.ascendRoll = (int8_t)cgo_rng_bounded(&g->rng, (uint32_t)t->asc_roll_max + 1u);
    g->ritual.signCount = t->asc_signs;
    if (g->ritual.signCount > sizeof(g->ritual.signs)) {
        g->ritual.signCount = (uint8_t)sizeof(g->ritual.signs);
    }
    for (i = 0u; i < g->ritual.signCount; i++) {
        g->ritual.signs[i] = (uint8_t)cgo_rng_bounded(&g->rng, 3u);
    }
    g->ritual.inputPos = 0u;
    g->ritual.stageMs = 0u;
    g->ritual.stage = 1u;
    g->ritual.active = 1u;
    return CGO_ASC_START_OK;
}

static uint32_t add_capped(uint32_t a, uint32_t b)
{
    uint32_t s = a + b;

    if (s < a) {
        return 0xFFFFFFFFu;
    }
    return s;
}

void cgo_ascend_tick(cgo_game *g, uint32_t dt_ms)
{
    const cgi_tuning *t = cgo_tuning();

    if (!g->ritual.active) {
        return;
    }
    g->ritual.stageMs = add_capped(g->ritual.stageMs, dt_ms);
    if (g->ritual.stage == 1u) {
        uint32_t total = (uint32_t)g->ritual.signCount * (uint32_t)t->asc_show_ms;
        if (g->ritual.stageMs >= total) {
            g->ritual.stage = 2u;
            g->ritual.stageMs = 0u;
            g->ritual.inputPos = 0u;
        }
    } else if (g->ritual.stage == 2u) {
        if (g->ritual.stageMs >= t->asc_input_ms) {
            cgo_ascend_fail(g);
        }
    } else {
        ritual_clear(g);
    }
}

int cgo_ascend_input(cgo_game *g, uint8_t button)
{
    const cgi_tuning *t = cgo_tuning();

    if (!g->ritual.active || g->ritual.stage != 2u) {
        return CGO_ASC_INPUT_NOT_INPUT;
    }
    if (g->ritual.inputPos >= g->ritual.signCount) {
        return CGO_ASC_INPUT_NOT_INPUT;
    }
    if (button != g->ritual.signs[g->ritual.inputPos]) {
        cgo_ascend_fail(g);
        return CGO_ASC_INPUT_WRONG;
    }
    g->ritual.inputPos++;
    if (g->ritual.inputPos < g->ritual.signCount) {
        return CGO_ASC_INPUT_CONTINUE;
    }
    /* Цепочка введена верно: бросок 0..success_roll_max = успех. */
    if (g->hero.ascendRoll >= 0 && g->hero.ascendRoll <= t->asc_success_roll_max) {
        if (g->hero.stock[CGI_ITEM_RELIC] >= t->asc_consume_relics) {
            g->hero.stock[CGI_ITEM_RELIC] =
                (uint16_t)(g->hero.stock[CGI_ITEM_RELIC] - t->asc_consume_relics);
        } else {
            g->hero.stock[CGI_ITEM_RELIC] = 0u;
        }
        g->hero.ascended = 1u;
        g->hero.ascendRoll = -1;
        ritual_clear(g);
        return CGO_ASC_INPUT_SUCCESS;
    }
    cgo_ascend_fail(g);
    return CGO_ASC_INPUT_ROLL_FAIL;
}
