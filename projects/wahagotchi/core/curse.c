#include "curse.h"

#include <string.h>

#include "content.h"
#include "game.h"
#include "progression.h"

static uint8_t clamp_u8(int v, int lo, int hi)
{
    if (v < lo) {
        return (uint8_t)lo;
    }
    if (v > hi) {
        return (uint8_t)hi;
    }
    return (uint8_t)v;
}

uint32_t wah_curse_floor_rage(const wah_game *g)
{
    if (g == NULL) {
        return 0u;
    }
    return wah_min_rage(g->marine.level);
}

static void src_add(int16_t *acc, uint8_t src, int delta)
{
    if (acc == NULL || src >= WAH_CURSE_SRC_COUNT) {
        return;
    }
    acc[src] = (int16_t)(acc[src] + delta);
}

/* T-0080: чистка копилок источников — на старте вылазки/патруля. */
void wah_curse_src_reset(wah_game *g)
{
    if (g == NULL) {
        return;
    }
    memset(g->thSrcCenti, 0, sizeof(g->thSrcCenti));
    memset(g->rgSrc, 0, sizeof(g->rgSrc));
}

int wah_curse_th_src_centi(const wah_game *g, uint8_t src)
{
    if (g == NULL || src >= WAH_CURSE_SRC_COUNT) {
        return 0;
    }
    return (int)g->thSrcCenti[src];
}

int wah_curse_rg_src(const wah_game *g, uint8_t src)
{
    if (g == NULL || src >= WAH_CURSE_SRC_COUNT) {
        return 0;
    }
    return (int)g->rgSrc[src];
}

/* T-0080: только запись в копилку, шкала уже изменена вызывающим. */
void wah_curse_note_th_centi(wah_game *g, int centi, uint8_t src)
{
    if (g == NULL) {
        return;
    }
    src_add(g->thSrcCenti, src, centi);
}

void wah_curse_note_rage(wah_game *g, int delta, uint8_t src)
{
    if (g == NULL) {
        return;
    }
    src_add(g->rgSrc, src, delta);
}

/* T-0117 доп.: множитель прироста Жажды от ранга: ×(1 + 0.05·ранг),
 * Скаут ×1.00 … Гвардия ×1.30. Сброс (отрицательные) не масштабируется. */
int wah_curse_th_rank_pct(const wah_game *g)
{
    uint8_t r;

    if (g == NULL) {
        return 100;
    }
    r = wah_marine_base_rank(&g->marine);
    if (r > WAH_RANK_SANGUINARY_GUARD) {
        r = WAH_RANK_SANGUINARY_GUARD;
    }
    return 100 + 5 * (int)r;
}

/* T-0071: дробный прирост Жажды (сотые доли TH): +0.5 TH за промах. */
void wah_curse_add_thirst_centi_src(wah_game *g, int centi, uint8_t src)
{
    int before;
    int total;

    if (g == NULL) {
        return;
    }
    if (centi > 0) {
        int pct = wah_curse_th_rank_pct(g);
        if (pct != 100) {
            centi = (centi * pct + 50) / 100; /* T-0117 доп.: ×(1+0.05·ранг) */
        }
    }
    if (g->marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
        g->marine.rank == WAH_RANK_DREADNOUGHT_LIB) {
        centi /= 2; /* T-0079: Дредноут копит TH медленнее */
    }
    before = (int)g->marine.thirst * 100 + (int)g->marine.thirstFrac;
    total = before + centi;
    if (total < 0) {
        total = 0;
    }
    if (total > 10000) {
        total = 10000;
    }
    g->marine.thirst = (uint8_t)(total / 100);
    g->marine.thirstFrac = (uint8_t)(total % 100);
    src_add(g->thSrcCenti, src, total - before);
}

void wah_curse_add_thirst_centi(wah_game *g, int centi)
{
    wah_curse_add_thirst_centi_src(g, centi, WAH_CURSE_SRC_OTHER);
}

void wah_curse_add_thirst_src(wah_game *g, int delta, uint8_t src)
{
    wah_curse_add_thirst_centi_src(g, delta * 100, src);
}

void wah_curse_add_thirst(wah_game *g, int delta)
{
    wah_curse_add_thirst_centi(g, delta * 100);
}

void wah_curse_add_rage_src(wah_game *g, int delta, uint8_t src)
{
    int before;
    int v;

    if (g == NULL) {
        return;
    }
    if (g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        /* T-0072: в Роте Смерти шкала Ярости зафиксирована на 100%. */
        g->marine.rage = 100u;
        g->marine.rageFrac = 0u;
        return;
    }
    if (delta < 0) {
        return; /* T-0117: Ярость НИКОГДА не уменьшается (только смерть/новый герой/саркофаг) */
    }
    if (g->marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
        g->marine.rank == WAH_RANK_DREADNOUGHT_LIB) {
        delta /= 2; /* T-0079: Дредноут копит RG медленнее */
    }
    /* T-0127: «Слеза Сангвиния» (#31) — −25% всей Ярости в бою
     * (прорыв к центру, промах, эвакуация). Округление вниз. */
    if (src == WAH_CURSE_SRC_BREACH || src == WAH_CURSE_SRC_MISS ||
        src == WAH_CURSE_SRC_EVAC) {
        int pct = wah_relic_param_sum(&g->progress, WCH_RP_COMBAT_RAGE_ALL_PCT);
        if (pct < -90) {
            pct = -90;
        }
        if (pct != 0) {
            delta = (delta * (100 + pct)) / 100;
        }
    }
    before = (int)g->marine.rage;
    v = before + delta;
    g->marine.rage = clamp_u8(v, 0, 100);
    g->marine.rageFrac = 0u;
    src_add(g->rgSrc, src, (int)g->marine.rage - before);
}

void wah_curse_add_rage(wah_game *g, int delta)
{
    wah_curse_add_rage_src(g, delta, WAH_CURSE_SRC_OTHER);
}

/* T-0119: Молитва снимает часть Ярости (дисциплина 6/12 ч). Единственное
 * исключение из правила T-0117 «Ярость не уменьшается». Не ниже 0; в Роте
 * Смерти не применяется (там шкала зафиксирована на 100). */
int wah_curse_prayer_rage_relief(wah_game *g, int delta)
{
    int before;
    int total;

    if (g == NULL || delta <= 0) {
        return 0;
    }
    if (g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        return 0;
    }
    before = (int)g->marine.rage * 100 + (int)g->marine.rageFrac;
    total = before - delta * 100;
    if (total < 0) {
        total = 0;
    }
    g->marine.rage = (uint8_t)(total / 100);
    g->marine.rageFrac = (uint8_t)(total % 100);
    src_add(g->rgSrc, WAH_CURSE_SRC_RITUAL, (total - before) / 100);
    return (before - total) / 100;
}

void wah_curse_enter_dc(wah_game *g)
{
    if (g == NULL || g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        return;
    }
    g->marine.rank = WAH_RANK_DEATH_COMPANY;
    /* T-0072: без лимита 3 вылазки; счётчики пережитого и экран перехода. */
    g->marine.dcDaysSurvived = 0u;
    g->marine.dcSortiesSurvived = 0u;
    g->marine.dcSeconds = 0u;
    g->marine.dcXpRemainder = 0u;
    g->marine.rage = 100u;
    g->marine.rageFrac = 0u;
    g->pendingDcScreen = 1u;
    game_chronicle_add(g, WAH_CHRON_DEATH_COMPANY, 0, 0);
}

int wah_curse_roll(wah_game *g)
{
    int chance;
    int resist;
    uint32_t roll;
    uint32_t ts;

    if (g == NULL || g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        return WAH_RAGE_CALM; /* T-0075: Рота Смерти не перебрасывает Ярость */
    }
    if (g->marine.rage < 100u) {
        return WAH_RAGE_CALM;
    }
    /* T-0117: после выдержанной проверки следующая — не раньше чем через 24 ч. */
    ts = g->marine.lastUpdateEpoch;
    if (ts == 0u) {
        ts = 1u;
    }
    if (g->marine.rageCheckEpoch != 0u && ts >= g->marine.rageCheckEpoch &&
        ts < g->marine.rageCheckEpoch + 86400u) {
        return WAH_RAGE_CALM;
    }
    resist = wah_relic_param_sum(&g->progress, WCH_RP_FALL_RESIST_BONUS_PCT);
    chance = 75 - resist;
    if (chance < 0) {
        chance = 0;
    }
    if (chance > 100) {
        chance = 100;
    }
    roll = (chance >= 100) ? 0u : wah_rng_bounded(&g->rng, 100u);
    if ((int)roll < chance) {
        /* Провал сопротивления: Рота Смерти; у Библиария — пси-шок саркофага,
         * у Фуриозо (T-0079a) — сразу Рота Смерти, без пси-шока. */
        if (g->marine.rank == WAH_RANK_DREADNOUGHT_LIB) {
            /* T-0076: пси-шок саркофага: −25 HP и сброс RG; смерть только при HP<=0 */
            if (g->marine.hp <= 25u) {
                g->marine.hp = 0u;
                g->deathScreenRank = g->marine.rank;
                g->deathScreenBand = 2u;
                wah_progression_kill_marine(g, WAH_DEATH_BLACK_RAGE);
                return WAH_RAGE_DEATH;
            }
            g->marine.hp = (uint16_t)(g->marine.hp - 25u);
            g->marine.rage = 50u; /* T-0117: саркофаг — исключение из «не уменьшается» */
            g->marine.rageFrac = 0u;
            g->marine.rageCheckEpoch = ts;
            return WAH_RAGE_SHOCK;
        }
        wah_curse_enter_dc(g);
        return WAH_RAGE_FELL;
    }
    /* T-0117: успех НЕ сбрасывает Ярость — RG остаётся 100, hadBlackRage=1,
     * следующая проверка через 24 ч (живёшь — повторяешь, 75% каждый раз). */
    g->marine.rage = 100u;
    g->marine.rageFrac = 0u;
    g->marine.hadBlackRage = 1u;
    g->marine.rageCheckEpoch = ts;
    return WAH_RAGE_RESISTED;
}

/* T-0112: срыв в Роту Смерти — только на барже (Мостик/Логово, отчёт).
 * Пока идёт вылазка, миссия на карте или патруль, Ярость 100 — флаг «на грани»:
 * шкала стоит на 100, превращения нет. */
static int curse_on_barge(const wah_game *g)
{
    if (g == NULL) {
        return 0;
    }
    if (g->mapMission) {
        return 0;
    }
    if (g->radar.status == WAH_RADAR_ACTIVE) {
        return 0;
    }
    if (g->marine.activeActionType == WAH_ACTION_SORTIE ||
        g->marine.activeActionType == WAH_ACTION_PATROL) {
        return 0;
    }
    switch (g->state) {
    case ST_MAIN:
    case ST_LIST:
    case ST_ORDER:
    case ST_RESULT:
        return 1;
    default:
        return 0;
    }
}

int wah_curse_on_edge(const wah_game *g)
{
    if (g == NULL || g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        return 0;
    }
    return (g->marine.rage >= 100u) ? 1 : 0;
}

int wah_curse_on_rage(wah_game *g)
{
    if (g == NULL || g->marine.rank == WAH_RANK_DEATH_COMPANY ||
        g->marine.rage < 100u) {
        return WAH_RAGE_CALM;
    }
    /* T-0112: проверка Ярости — только на барже */
    if (!curse_on_barge(g)) {
        return WAH_RAGE_CALM;
    }
    return wah_curse_roll(g);
}

/* T-0071: закрытие лазейки RG=100 без броска. Вызывается в онлайн-событиях
 * (пассивный тик, завершение патруля, итоги активного боя). Рота Смерти уже
 * сорвалась — её не перебрасываем; оффлайн-кап 99 обеспечивается вызывающим. */
int wah_curse_check_rage_online(wah_game *g)
{
    if (g == NULL || g->marine.rage < 100u) {
        return WAH_RAGE_CALM;
    }
    if (g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        return WAH_RAGE_CALM;
    }
    /* T-0112: онлайн-проверка — тоже только на барже. В вылазке/миссии/патруле
     * Ярость 100 остаётся флагом «на грани» до возвращения. */
    if (!curse_on_barge(g)) {
        return WAH_RAGE_CALM;
    }
    return wah_curse_roll(g);
}
