#include "save.h"

#include <string.h>

#include "core.h"
#include "game.h"
#include "model.h"

typedef struct {
    uint8_t *buf;
    size_t cap;
    size_t off;
    int err;
} wr_t;

typedef struct {
    const uint8_t *buf;
    size_t len;
    size_t off;
    int err;
} rd_t;

static void w_chk(wr_t *w, size_t n)
{
    if (w->err) {
        return;
    }
    if (w->off + n > w->cap) {
        w->err = 1;
    }
}

static void w_u8(wr_t *w, uint8_t v)
{
    w_chk(w, 1);
    if (!w->err) {
        w->buf[w->off++] = v;
    }
}

static void w_u16(wr_t *w, uint16_t v)
{
    w_chk(w, 2);
    if (!w->err) {
        w->buf[w->off++] = (uint8_t)(v & 0xFFu);
        w->buf[w->off++] = (uint8_t)((v >> 8) & 0xFFu);
    }
}

static void w_u32(wr_t *w, uint32_t v)
{
    w_chk(w, 4);
    if (!w->err) {
        w->buf[w->off++] = (uint8_t)(v & 0xFFu);
        w->buf[w->off++] = (uint8_t)((v >> 8) & 0xFFu);
        w->buf[w->off++] = (uint8_t)((v >> 16) & 0xFFu);
        w->buf[w->off++] = (uint8_t)((v >> 24) & 0xFFu);
    }
}

static void w_i16(wr_t *w, int16_t v)
{
    w_u16(w, (uint16_t)v);
}

static void w_u64(wr_t *w, uint64_t v)
{
    int i;

    w_chk(w, 8);
    if (!w->err) {
        for (i = 0; i < 8; i++) {
            w->buf[w->off++] = (uint8_t)((v >> (8 * i)) & 0xFFu);
        }
    }
}

static void w_bytes(wr_t *w, const uint8_t *p, size_t n)
{
    w_chk(w, n);
    if (!w->err) {
        memcpy(w->buf + w->off, p, n);
        w->off += n;
    }
}

static uint8_t r_u8(rd_t *r)
{
    if (r->err || r->off + 1u > r->len) {
        r->err = 1;
        return 0u;
    }
    return r->buf[r->off++];
}

static uint16_t r_u16(rd_t *r)
{
    uint16_t a;
    uint16_t b;

    if (r->err || r->off + 2u > r->len) {
        r->err = 1;
        return 0u;
    }
    a = r->buf[r->off++];
    b = r->buf[r->off++];
    return (uint16_t)(a | (uint16_t)(b << 8));
}

static uint32_t r_u32(rd_t *r)
{
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t d;

    if (r->err || r->off + 4u > r->len) {
        r->err = 1;
        return 0u;
    }
    a = r->buf[r->off++];
    b = r->buf[r->off++];
    c = r->buf[r->off++];
    d = r->buf[r->off++];
    return a | (b << 8) | (c << 16) | (d << 24);
}

static int16_t r_i16(rd_t *r)
{
    return (int16_t)r_u16(r);
}

static uint64_t r_u64(rd_t *r)
{
    uint64_t v = 0;
    int i;

    if (r->err || r->off + 8u > r->len) {
        r->err = 1;
        return 0u;
    }
    for (i = 0; i < 8; i++) {
        v |= ((uint64_t)r->buf[r->off++]) << (8 * i);
    }
    return v;
}

static void r_bytes(rd_t *r, uint8_t *p, size_t n)
{
    if (r->err || r->off + n > r->len) {
        r->err = 1;
        return;
    }
    memcpy(p, r->buf + r->off, n);
    r->off += n;
}

uint32_t save_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    int b;

    for (i = 0; i < len; i++) {
        crc ^= data[i];
        for (b = 0; b < 8; b++) {
            if (crc & 1u) {
                crc = (crc >> 1) ^ 0xEDB88320u;
            } else {
                crc >>= 1;
            }
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

static void write_marine(wr_t *w, const wah_marine *m)
{
    w_bytes(w, (const uint8_t *)m->name, WAH_NAME_MAX);
    w_u8(w, m->rank);
    w_u8(w, m->level);
    w_u32(w, m->xp);
    w_u16(w, m->hp);
    w_u16(w, m->armor);
    w_u8(w, m->thirst);
    w_u8(w, m->rage);
    w_u8(w, m->hadBlackRage);
    w_u32(w, m->killsTotal);
    w_u32(w, m->sortiesDone);
    w_u16(w, m->dcDaysSurvived);
    w_u16(w, m->dcSortiesSurvived);
    w_u32(w, m->dcSeconds);
    w_u8(w, m->dcXpRemainder);
    w_u32(w, m->lastUpdateEpoch);
    w_u32(w, m->actionEndEpoch);
    w_u8(w, m->activeActionType);
    w_u8(w, m->actionParam);
    w_u8(w, m->prayerHours); /* T-0119 */
    w_u8(w, m->thirstFrac);
    w_u8(w, m->rageFrac);
    {
        int i;
        for (i = 0; i < 4; i++) {
            w_u32(w, m->ritualReadyEpoch[i]);
        }
    }
    w_u32(w, m->rageCheckEpoch); /* T-0117 */
}

static void read_marine(rd_t *r, wah_marine *m)
{
    r_bytes(r, (uint8_t *)m->name, WAH_NAME_MAX);
    m->name[WAH_NAME_MAX - 1] = '\0';
    m->rank = r_u8(r);
    m->level = r_u8(r);
    m->xp = r_u32(r);
    m->hp = r_u16(r);
    m->armor = r_u16(r);
    m->thirst = r_u8(r);
    m->rage = r_u8(r);
    m->hadBlackRage = r_u8(r);
    m->killsTotal = r_u32(r);
    m->sortiesDone = r_u32(r);
    m->dcDaysSurvived = r_u16(r);
    m->dcSortiesSurvived = r_u16(r);
    m->dcSeconds = r_u32(r);
    m->dcXpRemainder = r_u8(r);
    m->lastUpdateEpoch = r_u32(r);
    m->actionEndEpoch = r_u32(r);
    m->activeActionType = r_u8(r);
    m->actionParam = r_u8(r);
    m->prayerHours = r_u8(r); /* T-0119 */
    m->thirstFrac = r_u8(r);
    m->rageFrac = r_u8(r);
    {
        int i;
        for (i = 0; i < 4; i++) {
            m->ritualReadyEpoch[i] = r_u32(r);
        }
    }
    m->rageCheckEpoch = r_u32(r); /* T-0117 */
}

static void write_progress(wr_t *w, const wah_progress *p)
{
    uint8_t i;

    w_u8(w, p->saveVersion);
    w_u8(w, p->lastNameIndex);
    w_u8(w, p->timeScale);
    for (i = 0u; i < (uint8_t)WAH_RELIC_BYTES; i++) {
        w_u8(w, p->relicsUnlocked[i]);
    }
    w_u16(w, p->achievementsUnlocked);
    w_u32(w, p->requisitionPoints);
    w_u8(w, p->dailyQuestType);
    w_u16(w, p->dailyQuestProgress);
    w_u8(w, p->dailyQuestClaimed);
    w_u32(w, p->deadMarinesCount);
    w_u16(w, p->ritualArtCount);
    w_u16(w, p->dayOrdersDone);
    w_u32(w, p->missionsDone); /* T-0141: 20 бит */
    for (i = 0u; i < 20u; i++) {
        w_u8(w, p->missionRelicTries[i]); /* T-0146: pity 20 миссий */
    }
}

static void read_progress(rd_t *r, wah_progress *p, uint8_t save_ver)
{
    uint8_t i;

    p->saveVersion = r_u8(r);
    p->lastNameIndex = r_u8(r);
    p->timeScale = r_u8(r);
    for (i = 0u; i < (uint8_t)WAH_RELIC_BYTES; i++) {
        p->relicsUnlocked[i] = r_u8(r);
    }
    p->achievementsUnlocked = r_u16(r);
    p->requisitionPoints = r_u32(r);
    p->dailyQuestType = r_u8(r);
    p->dailyQuestProgress = r_u16(r);
    p->dailyQuestClaimed = r_u8(r);
    p->deadMarinesCount = r_u32(r);
    p->ritualArtCount = r_u16(r);
    p->dayOrdersDone = r_u16(r);
    /* T-0141: save v8 (до 20 миссий) писал маску одним байтом, v9 — uint32. */
    if (save_ver >= 9u) {
        p->missionsDone = r_u32(r);
    } else {
        p->missionsDone = (uint32_t)r_u8(r);
    }
    /* T-0146: счётчик pity попыток реликвий миссий — только с v10. */
    if (save_ver >= 10u) {
        for (i = 0u; i < 20u; i++) {
            p->missionRelicTries[i] = r_u8(r);
        }
    }
}

static void write_report(wr_t *w, const wah_report *rep)
{
    w_u8(w, rep->valid);
    w_u8(w, rep->kind);
    w_u8(w, rep->sector);
    w_u8(w, rep->evac);
    w_u8(w, rep->died);
    w_u8(w, rep->duration_h);
    w_u16(w, rep->kills);
    w_u16(w, rep->missed);
    w_u16(w, rep->ar_dmg);
    w_u16(w, rep->hp_dmg);
    w_u32(w, rep->xp);
    w_u32(w, rep->req);
    w_i16(w, rep->relic);
}

static void read_report(rd_t *r, wah_report *rep)
{
    rep->valid = r_u8(r);
    rep->kind = r_u8(r);
    rep->sector = r_u8(r);
    rep->evac = r_u8(r);
    rep->died = r_u8(r);
    rep->duration_h = r_u8(r);
    rep->kills = r_u16(r);
    rep->missed = r_u16(r);
    rep->ar_dmg = r_u16(r);
    rep->hp_dmg = r_u16(r);
    rep->xp = r_u32(r);
    rep->req = r_u32(r);
    rep->relic = r_i16(r);
}

static void write_radar(wr_t *w, const wah_radar *rd)
{
    uint8_t i;

    w_u8(w, rd->status);
    w_u8(w, rd->duration_min);
    w_u8(w, rd->rings);
    w_u8(w, rd->sector);
    w_u8(w, rd->scale);
    w_u8(w, rd->blip_count);
    w_u8(w, rd->boss_spawned);
    w_u8(w, rd->patriarch_killed);
    w_u8(w, rd->jammed);
    w_u8(w, rd->jam_clicks);
    w_u8(w, rd->jammed_any);
    w_u8(w, rd->parry_active);
    w_u8(w, (uint8_t)rd->parry_target);
    w_u8(w, rd->c_down);
    w_u8(w, rd->crit_streak);
    w_u16(w, rd->beam_angle);
    w_u16(w, rd->heat);
    w_u16(w, rd->kills);
    w_u16(w, rd->missed);
    w_u16(w, rd->ar_dmg);
    w_u16(w, rd->hp_dmg);
    w_u32(w, rd->elapsed_ms);
    w_u32(w, rd->duration_ms);
    w_u32(w, rd->beam_period_ms);
    w_u32(w, rd->fade_ms);
    w_u32(w, rd->next_spawn_ms);
    w_u32(w, rd->next_cool_ms);
    w_u32(w, rd->shoot_block_until_ms);
    w_u32(w, rd->auspex_ms);
    w_u32(w, rd->auspex_ready_ms);
    w_u32(w, rd->c_hold_ms);
    w_u32(w, rd->parry_deadline_ms);
    w_u32(w, rd->no_damage_ms);
    w_u32(w, rd->boss_at_ms);
    w_u32(w, rd->xp_frag);
    w_u32(w, rd->req_frag);
    w_u32(w, rd->crit_hits);
    for (i = 0u; i < (uint8_t)WAH_MAX_BLIPS; i++) {
        const wah_blip *b = &rd->blips[i];
        w_u8(w, b->active);
        w_u8(w, b->kind);
        w_u8(w, b->ring);
        w_u8(w, b->phase);
        w_u8(w, b->vent_used);
        w_u8(w, b->venting);
        w_u8(w, b->turns);
        w_u16(w, b->angle);
        w_u16(w, b->hp);
        w_u16(w, b->max_hp);
        w_u32(w, b->next_move_ms);
        w_u32(w, b->lit_age_ms);
        w_u8(w, b->lit);
    }
}

static void read_radar(rd_t *r, wah_radar *rd)
{
    uint8_t i;

    rd->status = r_u8(r);
    rd->duration_min = r_u8(r);
    rd->rings = r_u8(r);
    rd->sector = r_u8(r);
    rd->scale = r_u8(r);
    rd->blip_count = r_u8(r);
    rd->boss_spawned = r_u8(r);
    rd->patriarch_killed = r_u8(r);
    rd->jammed = r_u8(r);
    rd->jam_clicks = r_u8(r);
    rd->jammed_any = r_u8(r);
    rd->parry_active = r_u8(r);
    rd->parry_target = (int8_t)r_u8(r);
    rd->c_down = r_u8(r);
    rd->crit_streak = r_u8(r);
    rd->beam_angle = r_u16(r);
    rd->heat = r_u16(r);
    rd->kills = r_u16(r);
    rd->missed = r_u16(r);
    rd->ar_dmg = r_u16(r);
    rd->hp_dmg = r_u16(r);
    rd->elapsed_ms = r_u32(r);
    rd->duration_ms = r_u32(r);
    rd->beam_period_ms = r_u32(r);
    rd->fade_ms = r_u32(r);
    rd->next_spawn_ms = r_u32(r);
    rd->next_cool_ms = r_u32(r);
    rd->shoot_block_until_ms = r_u32(r);
    rd->auspex_ms = r_u32(r);
    rd->auspex_ready_ms = r_u32(r);
    rd->c_hold_ms = r_u32(r);
    rd->parry_deadline_ms = r_u32(r);
    rd->no_damage_ms = r_u32(r);
    rd->boss_at_ms = r_u32(r);
    rd->xp_frag = r_u32(r);
    rd->req_frag = r_u32(r);
    rd->crit_hits = r_u32(r);
    for (i = 0u; i < (uint8_t)WAH_MAX_BLIPS; i++) {
        wah_blip *b = &rd->blips[i];
        b->active = r_u8(r);
        b->kind = r_u8(r);
        b->ring = r_u8(r);
        b->phase = r_u8(r);
        b->vent_used = r_u8(r);
        b->venting = r_u8(r);
        b->turns = r_u8(r);
        b->angle = r_u16(r);
        b->hp = r_u16(r);
        b->max_hp = r_u16(r);
        b->next_move_ms = r_u32(r);
        b->lit_age_ms = r_u32(r);
        b->lit = r_u8(r);
    }
    /* T-0104: магазин/перезарядка в сейв не входят (версия та же) — вылазка
     * всегда стартует с полным магазином, см. wah_radar_start. */
    rd->ammo = 0u;
    rd->ammo_max = 0u;
    rd->reload_ms = 0u;
    rd->reload_until_ms = 0u;
    rd->weapon_id = -2;
    rd->melee_only = 0u;
    /* T-0134: урон мили-удара [B] в сейв не входит (как магазин) — дефолт ранга. */
    rd->melee_damage = 0u;
}

static void write_chronicle(wr_t *w, const wah_chronicle_entry *e)
{
    w_u32(w, e->epoch);
    w_u8(w, e->kind);
    w_i16(w, e->a);
    w_i16(w, e->b);
}

static void read_chronicle(rd_t *r, wah_chronicle_entry *e)
{
    e->epoch = r_u32(r);
    e->kind = r_u8(r);
    e->a = r_i16(r);
    e->b = r_i16(r);
}

static void write_memorial(wr_t *w, const wah_memorial_entry *m)
{
    w_bytes(w, (const uint8_t *)m->name, WAH_NAME_MAX);
    w_u32(w, m->kills);
    w_u8(w, m->rank);
    w_u8(w, m->cause);
    w_u16(w, m->dcDaysSurvived);
    w_u16(w, m->dcSortiesSurvived);
}

static void read_memorial(rd_t *r, wah_memorial_entry *m)
{
    r_bytes(r, (uint8_t *)m->name, WAH_NAME_MAX);
    m->name[WAH_NAME_MAX - 1] = '\0';
    m->kills = r_u32(r);
    m->rank = r_u8(r);
    m->cause = r_u8(r);
    m->dcDaysSurvived = r_u16(r);
    m->dcSortiesSurvived = r_u16(r);
}

size_t save_serialize(const wah_game *g, uint8_t *buf, size_t cap)
{
    wr_t w;
    uint16_t payload_len;
    uint32_t crc;
    uint8_t i;

    if (g == NULL || buf == NULL || cap < 12u) {
        return 0u;
    }
    w.buf = buf;
    w.cap = cap;
    w.off = 8u;
    w.err = 0;

    w_u8(&w, g->newRecruit);
    w_u8(&w, g->pendingDeath);
    w_u8(&w, g->deathCause);
    w_u8(&w, g->pendingBurial);
    w_u8(&w, g->pendingDcScreen);
    w_u8(&w, g->deathScreenRank);
    w_u8(&w, g->deathScreenBand);
    w_u8(&w, g->selectedSector);
    w_u8(&w, g->selectedDurationIdx);
    w_u8(&w, g->listCursor);
    write_marine(&w, &g->marine);
    write_progress(&w, &g->progress);
    for (i = 0u; i < 4u; i++) {
        w_u64(&w, g->rng.s[i]);
    }
    write_report(&w, &g->report);
    write_radar(&w, &g->radar);
    w_u16(&w, g->chronicleHead);
    w_u16(&w, g->chronicleCount);
    for (i = 0u; i < (uint8_t)WAH_CHRONICLE_MAX; i++) {
        write_chronicle(&w, &g->chronicle[i]);
    }
    w_u8(&w, g->memorialCount);
    for (i = 0u; i < (uint8_t)WAH_MEMORIAL_MAX; i++) {
        write_memorial(&w, &g->memorial[i]);
    }
    if (w.err) {
        return 0u;
    }
    if (w.off - 8u > 0xFFFFu || w.off + 4u > cap) {
        return 0u;
    }
    payload_len = (uint16_t)(w.off - 8u);
    buf[0] = (uint8_t)'W';
    buf[1] = (uint8_t)'A';
    buf[2] = (uint8_t)'H';
    buf[3] = (uint8_t)'G';
    buf[4] = (uint8_t)WAH_SAVE_VERSION;
    buf[5] = 0u;
    buf[6] = (uint8_t)(payload_len & 0xFFu);
    buf[7] = (uint8_t)((payload_len >> 8) & 0xFFu);
    crc = save_crc32(buf, w.off);
    buf[w.off++] = (uint8_t)(crc & 0xFFu);
    buf[w.off++] = (uint8_t)((crc >> 8) & 0xFFu);
    buf[w.off++] = (uint8_t)((crc >> 16) & 0xFFu);
    buf[w.off++] = (uint8_t)((crc >> 24) & 0xFFu);
    if (w.off > WAH_SAVE_BLOB_MAX) {
        return 0u;
    }
    return w.off;
}

static void save_reset_game(wah_game *g)
{
    uint64_t seed;

    seed = g->rng.s[0] ^ (g->rng.s[1] * 0x9E3779B97F4A7C15ULL);
    if (seed == 0u) {
        seed = 0xC0FFEEULL;
    }
    game_init(g, seed, 0u);
    fsm_boot(g, 0);
}

int save_deserialize(wah_game *g, const uint8_t *buf, size_t len)
{
    uint16_t payload_len;
    uint32_t stored_crc;
    uint32_t calc_crc;
    rd_t r;
    wah_game tmp;
    uint8_t i;
    uint8_t save_ver; /* T-0141: версия blob для миграции progress */

    if (g == NULL || buf == NULL) {
        return -1;
    }
    if (len < 12u || len > (size_t)WAH_SAVE_BLOB_MAX) {
        save_reset_game(g);
        return -2;
    }
    if (buf[0] != (uint8_t)'W' || buf[1] != (uint8_t)'A' || buf[2] != (uint8_t)'H' ||
        buf[3] != (uint8_t)'G') {
        save_reset_game(g);
        return -3;
    }
    save_ver = buf[4];
    if (save_ver != (uint8_t)WAH_SAVE_VERSION && save_ver != 8u && save_ver != 9u) {
        /* T-0141: принимаем v9 и v8 (миграция missionsDone uint8 -> uint32);
         * T-0146: v10 — то же плюс missionRelicTries[20] (нули для старых);
         * прочие версии — чистый сброс, новый Скаут */
        save_reset_game(g);
        return -4;
    }
    payload_len = (uint16_t)((uint16_t)buf[6] | ((uint16_t)buf[7] << 8));
    if ((size_t)payload_len + 12u != len) {
        save_reset_game(g);
        return -5;
    }
    stored_crc = (uint32_t)buf[len - 4u] | ((uint32_t)buf[len - 3u] << 8) |
                 ((uint32_t)buf[len - 2u] << 16) | ((uint32_t)buf[len - 1u] << 24);
    calc_crc = save_crc32(buf, len - 4u);
    if (stored_crc != calc_crc) {
        save_reset_game(g);
        return -6;
    }
    memset(&tmp, 0, sizeof(tmp));
    r.buf = buf + 8u;
    r.len = payload_len;
    r.off = 0u;
    r.err = 0;

    tmp.newRecruit = r_u8(&r);
    tmp.pendingDeath = r_u8(&r);
    tmp.deathCause = r_u8(&r);
    tmp.pendingBurial = r_u8(&r);
    tmp.pendingDcScreen = r_u8(&r);
    tmp.deathScreenRank = r_u8(&r);
    tmp.deathScreenBand = r_u8(&r);
    tmp.selectedSector = r_u8(&r);
    tmp.selectedDurationIdx = r_u8(&r);
    tmp.listCursor = r_u8(&r);
    read_marine(&r, &tmp.marine);
    read_progress(&r, &tmp.progress, save_ver);
    for (i = 0u; i < 4u; i++) {
        tmp.rng.s[i] = r_u64(&r);
    }
    read_report(&r, &tmp.report);
    read_radar(&r, &tmp.radar);
    tmp.chronicleHead = r_u16(&r);
    tmp.chronicleCount = r_u16(&r);
    for (i = 0u; i < (uint8_t)WAH_CHRONICLE_MAX; i++) {
        read_chronicle(&r, &tmp.chronicle[i]);
    }
    tmp.memorialCount = r_u8(&r);
    for (i = 0u; i < (uint8_t)WAH_MEMORIAL_MAX; i++) {
        read_memorial(&r, &tmp.memorial[i]);
    }
    if (r.err || r.off != r.len) {
        save_reset_game(g);
        return -7;
    }
    tmp.progress.saveVersion = (uint8_t)WAH_SAVE_VERSION;
    /* T-0132: старый сейв с 60 (60x) переводим в 5 — «УСКОРЕНИЕ ×5» остаётся
     * включённым; любые другие значения — выключен (1). */
    if (tmp.progress.timeScale == 60u) {
        tmp.progress.timeScale = 5u;
    } else if (tmp.progress.timeScale != 5u) {
        tmp.progress.timeScale = 1u;
    }
    if (tmp.radar.parry_target < (int8_t)-1) {
        tmp.radar.parry_target = -1;
    }
    if (tmp.memorialCount > (uint8_t)WAH_MEMORIAL_MAX) {
        tmp.memorialCount = (uint8_t)WAH_MEMORIAL_MAX;
    }
    if (tmp.chronicleCount > (uint16_t)WAH_CHRONICLE_MAX) {
        tmp.chronicleCount = (uint16_t)WAH_CHRONICLE_MAX;
    }
    if (tmp.chronicleHead >= (uint16_t)WAH_CHRONICLE_MAX) {
        tmp.chronicleHead = 0u;
    }
    if (tmp.state >= (uint8_t)ST_COUNT) {
        tmp.state = ST_TITLE;
    }
    tmp.marine.name[WAH_NAME_MAX - 1] = '\0';
    tmp.memorial[0].name[WAH_NAME_MAX - 1] = '\0';
    tmp.state = ST_TITLE;
    wah_marine_clamp(&tmp.marine, &tmp.progress);
    if (tmp.marine.name[0] == '\0') {
        wah_marine_new_name(tmp.marine.name, &tmp.progress, &tmp.rng);
    }
    *g = tmp;
    return 0;
}
