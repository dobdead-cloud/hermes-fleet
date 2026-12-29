#include "game.h"

#include <stdio.h>
#include <string.h>

#include "content.h"
#include "curse.h"
#include "progression.h"
#include "tick.h"

void game_chronicle_add(wah_game *g, uint8_t kind, int16_t a, int16_t b)
{
    wah_chronicle_entry *e;
    uint16_t idx;

    if (g == NULL) {
        return;
    }
    if (g->chronicleCount < (uint16_t)WAH_CHRONICLE_MAX) {
        idx = (uint16_t)((g->chronicleHead + g->chronicleCount) % (uint16_t)WAH_CHRONICLE_MAX);
        g->chronicleCount++;
    } else {
        idx = g->chronicleHead;
        g->chronicleHead = (uint16_t)((g->chronicleHead + 1u) % (uint16_t)WAH_CHRONICLE_MAX);
    }
    e = &g->chronicle[idx];
    e->epoch = g->marine.lastUpdateEpoch;
    e->kind = kind;
    e->a = a;
    e->b = b;
}

void game_init(wah_game *g, uint64_t seed, uint32_t nowEpoch)
{
    if (g == NULL) {
        return;
    }
    memset(g, 0, sizeof(*g));
    wah_progress_init(&g->progress);
    wah_rng_seed(&g->rng, seed);
    wah_marine_init_scout(&g->marine, &g->progress, &g->rng);
    g->marine.lastUpdateEpoch = nowEpoch;
    g->marine.actionEndEpoch = nowEpoch;
    g->report.relic = -1;
    g->report.valid = 0u;
    g->state = ST_TITLE;
    wah_radar_reset_state(&g->radar);
    g->newRecruit = 0u;
    g->pendingDeath = 0u;
    g->sleepStartEpoch = nowEpoch;
}

uint8_t game_time_scale(const wah_game *g)
{
    if (g == NULL) {
        return 1u;
    }
    /* T-0132: режим «УСКОРЕНИЕ ×5» — множитель 5 (было 60). */
    return (g->progress.timeScale == 5u) ? 5u : 1u;
}

void game_set_time_scale(wah_game *g, uint8_t ts, uint32_t nowEpoch)
{
    if (g == NULL) {
        return;
    }
    if (ts != 1u && ts != 5u) {
        return;
    }
    g->progress.timeScale = ts;
    /* защита оффлайн-расчёта: не докручивать время в новом масштабе */
    g->marine.lastUpdateEpoch = nowEpoch;
}

uint32_t game_scaled_seconds(const wah_game *g, uint32_t baseSec)
{
    uint32_t ts = game_time_scale(g);

    if (baseSec == 0u) {
        return 0u;
    }
    return baseSec / (uint32_t)ts;
}

uint32_t game_xp_mult(const wah_game *g)
{
    /* T-0132: XP ×5 при включённом режиме «УСКОРЕНИЕ ×5». */
    return (game_time_scale(g) == 5u) ? 5u : 1u;
}

int game_is_death_company(const wah_game *g)
{
    if (g == NULL) {
        return 0;
    }
    return g->marine.rank == WAH_RANK_DEATH_COMPANY;
}

static uint8_t rank_mask_index(const wah_game *g)
{
    uint8_t r;

    if (g->marine.rank <= WAH_RANK_SANGUINARY_GUARD) {
        return g->marine.rank;
    }
    r = wah_marine_base_rank(&g->marine);
    if (r > WAH_RANK_SANGUINARY_GUARD) {
        r = WAH_RANK_TERMINATOR;
    }
    return r;
}

uint8_t game_active_mask(const wah_game *g)
{
    if (g == NULL) {
        return 0u;
    }
    return (uint8_t)(wch_ranks[rank_mask_index(g)].active_mask & 7u);
}

uint8_t game_patrol_mask(const wah_game *g)
{
    if (g == NULL) {
        return 0u;
    }
    return (uint8_t)(wch_ranks[rank_mask_index(g)].patrol_mask & 7u);
}

uint32_t game_sortie_duration_ms(const wah_game *g, uint8_t duration_min)
{
    uint32_t base = (uint32_t)duration_min * 60000u;

    (void)g;
    /* T-0132: вылазка/радар режимом «УСКОРЕНИЕ ×5» не ускоряется (×1). */
    return base;
}

uint32_t game_patrol_duration_sec(const wah_game *g, uint8_t hours)
{
    uint32_t base;
    int pct;
    uint32_t ts = game_time_scale(g);

    if (hours == 0u) {
        return 0u;
    }
    base = (uint32_t)hours * 3600u;
    pct = wah_relic_param_sum(&g->progress, WCH_RP_PATROL_DURATION_PCT);
    if (pct != 0) {
        int v = (int)base * (100 + pct) / 100;
        if (v < 1) {
            v = 1;
        }
        base = (uint32_t)v;
    }
    base = base / ts; /* T-0132: в режиме «УСКОРЕНИЕ ×5» патруль в 5 раз быстрее */
    if (base < 1u) {
        base = 1u;
    }
    return base;
}

uint8_t game_pick_sector(wah_game *g)
{
    if (g == NULL) {
        return 0u;
    }
    return (uint8_t)wah_rng_bounded(&g->rng, (uint32_t)WCH_PLACES_COUNT);
}

static int ritual_check(wah_game *g)
{
    if (g == NULL) {
        return -1;
    }
    /* T-0072: в Роте Смерти запрещены только Чаша и Молитва/Искусство;
     * ремонт и Апотекарион остаются доступны. */
    if (g->marine.activeActionType == WAH_ACTION_SORTIE ||
        g->marine.activeActionType == WAH_ACTION_PATROL ||
        g->marine.activeActionType == WAH_ACTION_RITUAL_ART) {
        return -4;
    }
    return 0;
}

uint32_t game_ritual_cooldown_sec(int kind)
{
    switch (kind) {
    case 0:
        return WAH_RITUAL_COOLDOWN_REPAIR_SEC;
    case 1:
        return WAH_RITUAL_COOLDOWN_APOTHECARY_SEC;
    case 2:
        return WAH_RITUAL_COOLDOWN_CHALICE_SEC;
    case 3:
        return WAH_RITUAL_COOLDOWN_PRAYER_SEC;
    default:
        return 0u;
    }
}

uint32_t game_ritual_cooldown_left(const wah_game *g, int kind, uint32_t nowEpoch)
{
    uint32_t ready;

    if (g == NULL || kind < 0 || kind > 3) {
        return 0u;
    }
    ready = g->marine.ritualReadyEpoch[kind];
    if (ready <= nowEpoch) {
        return 0u;
    }
    return ready - nowEpoch;
}

static int ritual_cooldown_check(wah_game *g, int kind, uint32_t nowEpoch)
{
    if (game_ritual_cooldown_left(g, kind, nowEpoch) > 0u) {
        return -6; /* T-0097: идёт откат */
    }
    return 0;
}

static void ritual_cooldown_set(wah_game *g, int kind, uint32_t nowEpoch)
{
    if (g == NULL || kind < 0 || kind > 3) {
        return;
    }
    g->marine.ritualReadyEpoch[kind] = nowEpoch + game_ritual_cooldown_sec(kind);
}

int game_ritual_repair(wah_game *g, uint32_t nowEpoch)
{
    return game_ritual_repair_choice(g, nowEpoch, 10);
}

/* T-0103: сколько AR отремонтирует выбор (бонус Ритуала и обрезка по maxar). */
int game_ritual_repair_heal(const wah_game *g, int choice)
{
    int amount;
    uint16_t maxar;
    int avail;

    if (g == NULL || choice <= 0) {
        return 0;
    }
    maxar = wah_max_armor(&g->progress, &g->marine);
    avail = (int)maxar - (int)g->marine.armor;
    if (avail < 1) {
        return 0;
    }
    if (choice > avail) {
        choice = avail;
    }
    /* T-0121: бонусов «эффективность ритуалов» больше нет — объём = выбор. */
    amount = choice;
    if (amount < 1) {
        amount = 1;
    }
    if (amount > avail) {
        amount = avail;
    }
    return amount;
}

int game_ritual_repair_cost(const wah_game *g, int choice)
{
    int cost;

    if (g == NULL || choice <= 0) {
        return 0;
    }
    /* T-0116: цена — 10 рекв. + 1 рекв. за каждые 10 единиц объёма (округление
     * вверх), а не 1 рекв./AR. Цена за выбранный объём.
     * T-0121: скидок на цену ремонта у реликвий нет (Инфопланшет — время). */
    cost = 10 + (choice + 9) / 10;
    if (cost < 1) {
        cost = 1;
    }
    return cost;
}

int game_ritual_repair_max_choice(const wah_game *g)
{
    uint16_t maxar;
    int avail;

    if (g == NULL) {
        return 0;
    }
    maxar = wah_max_armor(&g->progress, &g->marine);
    avail = (int)maxar - (int)g->marine.armor;
    if (avail < 1) {
        return 0;
    }
    /* T-0116: потолок выбора — недостающее AR, шаг 10, округление вверх.
     * Цена выбор не режет (нехватку реквизиции ловит запуск, код -2). */
    return ((avail + 9) / 10) * 10;
}

/* T-0121: таймер процедуры с бонусом реликвий (TIMER_*_PCT, отрицательный —
 * быстрее); множитель применяется к базе после потолка, минимум 1 с. */
static uint32_t ritual_timer_apply(const wah_game *g, uint8_t key, uint32_t sec)
{
    int pct;
    int v;

    if (g == NULL || sec == 0u) {
        return sec;
    }
    pct = (int)wah_relic_param_sum(&g->progress, key);
    if (pct < -95) {
        pct = -95;
    }
    if (pct > 1000) {
        pct = 1000;
    }
    if (pct == 0) {
        return sec;
    }
    v = (int)((int64_t)sec * (100 + pct) / 100);
    if (v < 1) {
        v = 1;
    }
    return (uint32_t)v;
}

uint32_t game_ritual_repair_sec(const wah_game *g, int choice)
{
    uint32_t sec;

    /* T-0141 (TZ_V10 §1E): в «УСКОРЕНИЕ ×5» ремонт мгновенный. */
    if (g != NULL && g->progress.timeScale == 5u) {
        return 0u;
    }
    if (choice < 10) {
        choice = 10;
    }
    sec = (uint32_t)(60 * (choice / 10));
    if (sec > WAH_RITUAL_MAX_SEC) {
        sec = WAH_RITUAL_MAX_SEC; /* T-0103: потолок 1 час */
    }
    return ritual_timer_apply(g, (uint8_t)WCH_RP_TIMER_REPAIR_PCT, sec);
}

int game_ritual_repair_choice(wah_game *g, uint32_t nowEpoch, int choice)
{
    int rc;
    int amount;
    int cost;
    int avail;
    uint16_t maxar;

    rc = ritual_check(g);
    if (rc != 0) {
        return rc;
    }
    /* T-0108: Дредноуту ремонт брони (AR) доступен: плоть мертва, а доспех — нет. */
    maxar = wah_max_armor(&g->progress, &g->marine);
    if (g->marine.armor >= maxar) {
        return -3;
    }
    if (choice < 1) {
        choice = 1;
    }
    avail = (int)maxar - (int)g->marine.armor;
    if (choice > avail) {
        choice = avail;
    }
    amount = game_ritual_repair_heal(g, choice);
    cost = game_ritual_repair_cost(g, choice);
    if ((int)g->progress.requisitionPoints < cost) {
        return -2;
    }
    g->progress.requisitionPoints -= (uint32_t)cost;
    g->marine.armor = (uint16_t)(g->marine.armor + (uint16_t)amount);
    if (g->marine.armor > maxar) {
        g->marine.armor = maxar;
    }
    game_chronicle_add(g, WAH_CHRON_RITUAL, 1, (int16_t)amount);
    /* T-0103: кулдаун после ремонта отменён (время процедуры — в эмуляторе). */
    (void)nowEpoch;
    return 0;
}

int game_ritual_apothecary(wah_game *g, uint32_t nowEpoch)
{
    return game_ritual_apothecary_choice(g, nowEpoch, 10);
}

/* T-0102: сколько HP вылечит выбор (с бонусами реликвий и обрезкой по maxhp). */
int game_ritual_apothecary_heal(const wah_game *g, int choice)
{
    int amount;
    uint16_t maxhp;
    int avail;

    if (g == NULL || choice <= 0) {
        return 0;
    }
    maxhp = wah_max_hp(&g->progress, &g->marine);
    avail = (int)maxhp - (int)g->marine.hp;
    if (avail < 1) {
        return 0;
    }
    if (choice > avail) {
        choice = avail;
    }
    /* T-0121: реликвии больше не увеличивают объём лечения — только время. */
    amount = choice;
    if (amount < 1) {
        amount = 1;
    }
    if (amount > avail) {
        amount = avail;
    }
    return amount;
}

int game_ritual_apothecary_cost(const wah_game *g, int choice)
{
    int cost;

    if (g == NULL || choice <= 0) {
        return 0;
    }
    /* T-0116: цена — 10 рекв. + 1 рекв. за каждые 10 HP (90 HP = 19 рекв.),
     * за выбранный объём, а не 2 рекв./HP. */
    cost = 10 + (choice + 9) / 10;
    if (g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        cost = cost + cost / 2; /* T-0072: лечение берсерка +50% реквизиции */
    }
    return cost;
}

int game_ritual_apothecary_max_choice(const wah_game *g)
{
    uint16_t maxhp;
    int avail;

    if (g == NULL) {
        return 0;
    }
    if (g->marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
        g->marine.rank == WAH_RANK_DREADNOUGHT_LIB) {
        return 0; /* T-0108: Апотекарион Дредноуту недоступен */
    }
    maxhp = wah_max_hp(&g->progress, &g->marine);
    avail = (int)maxhp - (int)g->marine.hp;
    if (avail < 1) {
        return 0;
    }
    /* T-0116: потолок выбора — недостающее HP, шаг 10, округление вверх
     * (22/110 → 90). Цена выбор не режет (нехватку реквизиции ловит запуск). */
    return ((avail + 9) / 10) * 10;
}

uint32_t game_ritual_apothecary_sec(const wah_game *g, int choice)
{
    uint32_t sec;

    /* T-0141 (TZ_V10 §1E): в «УСКОРЕНИЕ ×5» лечение мгновенное. */
    if (g != NULL && g->progress.timeScale == 5u) {
        return 0u;
    }
    if (choice < 10) {
        choice = 10;
    }
    sec = (uint32_t)(60 * (choice / 10));
    if (sec > WAH_RITUAL_MAX_SEC) {
        sec = WAH_RITUAL_MAX_SEC; /* T-0103: потолок 1 час */
    }
    return ritual_timer_apply(g, (uint8_t)WCH_RP_TIMER_HEAL_PCT, sec);
}

int game_ritual_apothecary_choice(wah_game *g, uint32_t nowEpoch, int choice)
{
    int rc;
    int amount;
    int cost;
    int avail;
    uint16_t maxhp;

    rc = ritual_check(g);
    if (rc != 0) {
        return rc;
    }
    if (g->marine.rank == WAH_RANK_DREADNOUGHT_FURIOSO ||
        g->marine.rank == WAH_RANK_DREADNOUGHT_LIB) {
        return -5; /* T-0108: плоть Дредноута не лечится — только ремонт брони */
    }
    maxhp = wah_max_hp(&g->progress, &g->marine);
    if (g->marine.hp >= maxhp) {
        return -3;
    }
    if (choice < 1) {
        choice = 1;
    }
    avail = (int)maxhp - (int)g->marine.hp;
    if (choice > avail) {
        choice = avail;
    }
    amount = game_ritual_apothecary_heal(g, choice);
    cost = game_ritual_apothecary_cost(g, choice);
    if ((int)g->progress.requisitionPoints < cost) {
        return -2;
    }
    g->progress.requisitionPoints -= (uint32_t)cost;
    g->marine.hp = (uint16_t)(g->marine.hp + (uint16_t)amount);
    if (g->marine.hp > maxhp) {
        g->marine.hp = maxhp;
    }
    game_chronicle_add(g, WAH_CHRON_RITUAL, 2, (int16_t)amount);
    /* T-0103: кулдаун после лечения отменён (время процедуры — в эмуляторе). */
    (void)nowEpoch;
    return 0;
}

/* T-0079d: ритуал-испытание Красной чаши — hits из 3 импульсов.
 * 3/3 — полный эффект T-0078 (−40 TH, −2 RG); промах слабее сбрасывает Жажду
 * (× (3+hits)/6) и добавляет +1 Ярости за каждый промах. Не смертельно. */
int game_ritual_chalice_trial(wah_game *g, uint32_t nowEpoch, int hits)
{
    int rc;
    int drop;
    const uint32_t cost = 20u;

    rc = ritual_check(g);
    if (rc != 0) {
        return rc;
    }
    if (g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        return -1; /* T-0072: рассудок потерян — Красная чаша недоступна */
    }
    if (g->progress.requisitionPoints < cost) {
        return -2;
    }
    rc = ritual_cooldown_check(g, 2, nowEpoch);
    if (rc != 0) {
        return rc;
    }
    if (hits < 0) {
        hits = 0;
    }
    if (hits > 3) {
        hits = 3;
    }
    wah_curse_src_reset(g); /* T-0080: копилки источников — с чистого листа */
    g->progress.requisitionPoints -= cost;
    /* T-0121: бонусов «эффективность ритуалов» нет — Чаша даёт ровно −40 TH. */
    drop = 40; /* T-0078: −40 TH */
    drop = drop * (3 + hits) / 6;        /* T-0079d: 3/3 — полный, 0/3 — половина */
    if (drop < 1) {
        drop = 1;
    }
    wah_curse_add_thirst_src(g, -drop, WAH_CURSE_SRC_RITUAL);
    /* T-0117: Чаша НЕ снижает RG (Ярость не уменьшается); остаётся штраф
     * за промахи испытания: +1 RG за каждый промах (0/3 -> +3, 3/3 -> 0). */
    wah_curse_add_rage_src(g, 3 - hits, WAH_CURSE_SRC_RITUAL);
    game_chronicle_add(g, WAH_CHRON_RITUAL, 3, (int16_t)drop);
    ritual_cooldown_set(g, 2, nowEpoch);
    /* T-0112: чаша на барже может докатить Ярость до 100 — проверка сразу. */
    (void)wah_curse_check_rage_online(g);
    return 0;
}

int game_ritual_chalice(wah_game *g, uint32_t nowEpoch)
{
    return game_ritual_chalice_trial(g, nowEpoch, 3);
}

int game_ritual_art_start_trial(wah_game *g, uint32_t nowEpoch, int hits)
{
    return game_ritual_art_start_choice(g, nowEpoch, WAH_PRAYER_HOURS_6, hits);
}

uint32_t game_ritual_art_duration_sec(const wah_game *g, uint8_t hours)
{
    uint32_t sec;

    /* T-0119: 6 или 12 игровых часов (всё остальное трактуется как 6).
     * T-0121: время Молитвы режется реликвией (Резцовый нож −10%). */
    sec = (hours == WAH_PRAYER_HOURS_12) ? (12u * 3600u) : (6u * 3600u);
    return ritual_timer_apply(g, (uint8_t)WCH_RP_TIMER_PRAYER_PCT, sec);
}

/* T-0121: шанс мгновенного завершения лечения/ремонта/Молитвы. */
int game_ritual_instant_roll(wah_game *g)
{
    int chance;

    if (g == NULL) {
        return 0;
    }
    chance = wah_relic_chance_sum(&g->progress, WCH_RP_INSTANT_FINISH_PCT);
    if (chance <= 0) {
        return 0;
    }
    return (wah_rng_bounded(&g->rng, 100u) < (uint32_t)chance) ? 1 : 0;
}

/* T-0119: сколько Ярости снимет Молитва выбранной длительности —
 * база 5 (6 ч) / 12 (12 ч) × бонус реликвий «эффективность Искусства/Молитвы»
 * и «Ритуал»; минимум 1. */
int game_prayer_rg_relief(const wah_game *g, uint8_t hours)
{
    int relief;
    int extra;

    relief = (hours == WAH_PRAYER_HOURS_12) ? WAH_PRAYER_RG_RELIEF_12
                                            : WAH_PRAYER_RG_RELIEF_6;
    if (g == NULL) {
        return relief;
    }
    /* T-0121: «Чаша Сангвинарного жреца» — доп. −2 Ярости (6 ч) / −5 (12 ч):
     * в ключе PRAYER_RAGE_EXTRA лежит добавка за 6 ч, за 12 ч — ×2.5. */
    extra = (int)wah_relic_param_sum(&g->progress, WCH_RP_PRAYER_RAGE_EXTRA);
    if (extra > 0) {
        if (hours == WAH_PRAYER_HOURS_12) {
            relief += (extra * 5 + 1) / 2;
        } else {
            relief += extra;
        }
    }
    if (relief < 1) {
        relief = 1;
    }
    return relief;
}

int game_ritual_art_start_choice(wah_game *g, uint32_t nowEpoch, uint8_t hours, int hits)
{
    int rc;
    uint32_t dur;
    uint32_t ts;

    rc = ritual_check(g);
    if (rc != 0) {
        return rc;
    }
    if (g->marine.rank == WAH_RANK_DEATH_COMPANY) {
        return -1; /* T-0072: Молитва/Искусство недоступны в Роте Смерти */
    }
    if (hours != WAH_PRAYER_HOURS_6 && hours != WAH_PRAYER_HOURS_12) {
        return -7; /* T-0119: длительность только 6 или 12 ч */
    }
    rc = ritual_cooldown_check(g, 3, nowEpoch);
    if (rc != 0) {
        return rc;
    }
    if (hits < 0) {
        hits = 0;
    }
    if (hits > 3) {
        hits = 3;
    }
    ts = game_time_scale(g);
    dur = game_ritual_art_duration_sec(g, hours) / ts; /* T-0132: в «УСКОРЕНИЕ ×5» таймер Логова /5 */
    if (dur < 1u) {
        dur = 1u;
    }
    g->marine.activeActionType = WAH_ACTION_RITUAL_ART;
    wah_curse_src_reset(g); /* T-0080: копилки источников — с чистого листа */
    /* T-0079d: hits + 1 (1..4) — результат испытания на 3 импульса;
     * 0 — испытания не было (старые сейвы) -> полный эффект. */
    g->marine.actionParam = (uint8_t)(hits + 1);
    g->marine.prayerHours = hours; /* T-0119 */
    g->marine.lastUpdateEpoch = nowEpoch;
    g->marine.actionEndEpoch = nowEpoch + dur;
    /* T-0119: в хронике #4 — выбранные часы (6/12), а не секунды (12 ч > i16). */
    game_chronicle_add(g, WAH_CHRON_RITUAL, 4, (int16_t)hours);
    ritual_cooldown_set(g, 3, nowEpoch);
    /* T-0121: «Хроника Девятого легиона» — шанс мгновенного завершения. */
    if (game_ritual_instant_roll(g)) {
        g->marine.actionEndEpoch = nowEpoch;
        game_art_complete(g);
    }
    return 0;
}

int game_ritual_art_start(wah_game *g, uint32_t nowEpoch)
{
    return game_ritual_art_start_choice(g, nowEpoch, WAH_PRAYER_HOURS_6, 3);
}

void game_art_complete(wah_game *g)
{
    int relief;
    int th_centi;
    int misses = 0;

    if (g == NULL) {
        return;
    }
    /* T-0119: Жажда лечится В НОЛЬ (точный сброс, без множителей ранга/Дредноута);
     * Ярость — −5 за 6 ч, −12 за 12 ч (× бонус реликвий «эффективность
     * Искусства/Молитвы» / «Ритуал», см. game_prayer_rg_relief); не ниже 0.
     * T-0079d: результат испытания лежит в actionParam (hits + 1; 0 — испытания
     * не было -> полный эффект); промах по-прежнему +1 Ярости. */
    if (g->marine.actionParam >= 1u && g->marine.actionParam <= 4u) {
        misses = 3 - ((int)g->marine.actionParam - 1);
    }
    relief = game_prayer_rg_relief(g, g->marine.prayerHours);
    th_centi = (int)g->marine.thirst * 100 + (int)g->marine.thirstFrac;
    if (th_centi > 0) {
        g->marine.thirst = 0u;
        g->marine.thirstFrac = 0u;
        wah_curse_note_th_centi(g, -th_centi, WAH_CURSE_SRC_RITUAL);
    }
    (void)wah_curse_prayer_rage_relief(g, relief);
    wah_curse_add_rage_src(g, misses, WAH_CURSE_SRC_RITUAL);
    g->marine.rageFrac = 0u;
    g->progress.ritualArtCount++;
    g->marine.activeActionType = WAH_ACTION_NONE;
    g->marine.actionParam = 0u;
    game_chronicle_add(g, WAH_CHRON_RITUAL, 5, (int16_t)(th_centi / 100));
    wah_progression_achievements_sync(g);
    /* T-0112: Молитва завершается на барже — проверка Ярости сразу. */
    (void)wah_curse_check_rage_online(g);
}

void game_tick_ex(wah_game *g, uint32_t nowEpoch, uint8_t offline)
{
    wah_tick_advance_ex(g, nowEpoch, offline, NULL);
}

void game_tick(wah_game *g, uint32_t nowEpoch)
{
    wah_tick_advance_ex(g, nowEpoch, 1u, NULL);
}

int game_daily_assign(wah_game *g, uint8_t type)
{
    if (g == NULL) {
        return -1;
    }
    if (type >= (uint8_t)WCH_DAY_ORDERS_COUNT) {
        type = (uint8_t)wah_rng_bounded(&g->rng, (uint32_t)WCH_DAY_ORDERS_COUNT);
    }
    g->progress.dailyQuestType = type;
    g->progress.dailyQuestProgress = 0u;
    g->progress.dailyQuestClaimed = 0u;
    return 0;
}

void game_daily_progress(wah_game *g, uint16_t delta)
{
    uint32_t v;

    if (g == NULL || g->progress.dailyQuestClaimed) {
        return;
    }
    v = (uint32_t)g->progress.dailyQuestProgress + (uint32_t)delta;
    if (v > 100u) {
        v = 100u;
    }
    g->progress.dailyQuestProgress = (uint16_t)v;
}

int game_daily_claim(wah_game *g)
{
    int pct;
    uint32_t base_xp;
    uint32_t req;

    if (g == NULL) {
        return -1;
    }
    if (g->progress.dailyQuestClaimed) {
        return -1;
    }
    if (g->progress.dailyQuestProgress == 0u) {
        return -2;
    }
    g->progress.dailyQuestClaimed = 1u;
    g->progress.dayOrdersDone++;
    pct = wah_relic_param_sum(&g->progress, WCH_RP_DAY_ORDER_REWARD_PCT);
    if (pct < 0) {
        pct = 0;
    }
    base_xp = (uint32_t)(40 * (100 + pct) / 100);
    (void)wah_progression_award_xp(g, base_xp);
    req = (uint32_t)(15 * (100 + pct) / 100);
    g->progress.requisitionPoints += req;
    game_chronicle_add(g, WAH_CHRON_ORDER, (int16_t)g->progress.dailyQuestType, 0);
    wah_progression_achievements_sync(g);
    return 0;
}
