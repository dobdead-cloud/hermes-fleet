#include "cgo_save.h"

#include <string.h>

#include "cgo_ascend.h"
#include "cgo_items.h"

static uint32_t crc32_calc(const uint8_t *d, size_t n)
{
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    int b;

    for (i = 0u; i < n; i++) {
        crc ^= (uint32_t)d[i];
        for (b = 0; b < 8; b++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(crc & 1u)));
        }
    }
    return ~crc;
}

typedef struct {
    uint8_t *p;
    size_t cap;
    size_t n;
    int err;
} wbuf;

typedef struct {
    const uint8_t *p;
    size_t n;
    size_t pos;
    int err;
} rbuf;

static void w8(wbuf *w, uint8_t v)
{
    if (w->n + 1u > w->cap) {
        w->err = 1;
        return;
    }
    w->p[w->n++] = v;
}

static void w16(wbuf *w, uint16_t v)
{
    if (w->n + 2u > w->cap) {
        w->err = 1;
        return;
    }
    w->p[w->n++] = (uint8_t)(v & 0xFFu);
    w->p[w->n++] = (uint8_t)((v >> 8) & 0xFFu);
}

static void w32(wbuf *w, uint32_t v)
{
    if (w->n + 4u > w->cap) {
        w->err = 1;
        return;
    }
    w->p[w->n++] = (uint8_t)(v & 0xFFu);
    w->p[w->n++] = (uint8_t)((v >> 8) & 0xFFu);
    w->p[w->n++] = (uint8_t)((v >> 16) & 0xFFu);
    w->p[w->n++] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint8_t r8(rbuf *r)
{
    if (r->pos + 1u > r->n) {
        r->err = 1;
        return 0u;
    }
    return r->p[r->pos++];
}

static uint16_t r16(rbuf *r)
{
    uint16_t a;
    uint16_t b;

    if (r->pos + 2u > r->n) {
        r->err = 1;
        return 0u;
    }
    a = r->p[r->pos++];
    b = r->p[r->pos++];
    return (uint16_t)(a | (uint16_t)(b << 8));
}

static uint32_t r32(rbuf *r)
{
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t d;

    if (r->pos + 4u > r->n) {
        r->err = 1;
        return 0u;
    }
    a = r->p[r->pos++];
    b = r->p[r->pos++];
    c = r->p[r->pos++];
    d = r->p[r->pos++];
    return a | (b << 8) | (c << 16) | (d << 24);
}

size_t cgo_save_serialize(const cgo_game *g, uint8_t *buf, size_t cap)
{
    wbuf w;
    size_t i;
    uint32_t crc;
    const cgo_hero *h = &g->hero;
    const cgo_progress *p = &g->prog;

    if (buf == NULL || cap < CGO_SAVE_HEADER_BYTES + CGO_SAVE_CRC_BYTES) {
        return 0u;
    }
    w.p = buf + CGO_SAVE_HEADER_BYTES;
    w.cap = cap - CGO_SAVE_HEADER_BYTES - CGO_SAVE_CRC_BYTES;
    w.n = 0u;
    w.err = 0;

    w8(&w, h->hp);
    w8(&w, h->shield);
    w8(&w, h->chaos);
    w8(&w, h->rage);
    w8(&w, h->will);
    w32(&w, h->xp);
    for (i = 0u; i < CGI_ITEM_COUNT; i++) {
        w16(&w, h->stock[i]);
    }
    w8(&w, h->favor);
    w8(&w, h->corruption);
    w8(&w, h->glory);
    w8(&w, h->essence);
    w8(&w, h->vision);
    w8(&w, h->fateRoll);
    w8(&w, h->path);
    w32(&w, h->pathAt);
    w16(&w, h->wins);
    w16(&w, h->losses);
    w16(&w, h->perfect);
    for (i = 0u; i < CGI_GAME_COUNT; i++) {
        w16(&w, h->winsByGame[i]);
    }
    for (i = 0u; i < CGI_GAME_COUNT; i++) {
        w16(&w, h->perfectByGame[i]);
    }
    for (i = 0u; i < CGI_GAME_COUNT; i++) {
        w8(&w, h->winsToday[i]);
    }
    w16(&w, h->bosses);
    w32(&w, h->healed);
    w16(&w, h->todayXp);
    w32(&w, h->xpDay);
    w32(&w, h->time);
    w16(&w, h->partialMs);
    w32(&w, h->restAt);
    w32(&w, h->foodAt);
    w32(&w, h->ascendAt);
    w8(&w, (uint8_t)h->ascendRoll);
    w8(&w, h->ascended);
    w8(&w, h->deadCause);
    w8(&w, h->lastResult);

    w8(&w, p->timeScale);
    w8(&w, p->soundOn);
    w8(&w, p->brightness);
    w16(&w, p->deadCount);
    for (i = 0u; i < CGO_FALLEN_MAX; i++) {
        w8(&w, p->fallen[i].rank);
        w16(&w, p->fallen[i].days);
        w8(&w, p->fallen[i].cause);
    }
    w32(&w, p->lastUpdateEpoch);
    for (i = 0u; i < 4u; i++) {
        w32(&w, g->rng.s[i]);
    }
    if (w.err) {
        return 0u;
    }
    buf[0] = 'C';
    buf[1] = 'G';
    buf[2] = 'S';
    buf[3] = 'V';
    buf[4] = (uint8_t)(CGO_SAVE_VERSION & 0xFFu);
    buf[5] = (uint8_t)((CGO_SAVE_VERSION >> 8) & 0xFFu);
    buf[6] = (uint8_t)(w.n & 0xFFu);
    buf[7] = (uint8_t)((w.n >> 8) & 0xFFu);
    crc = crc32_calc(buf, CGO_SAVE_HEADER_BYTES + w.n);
    buf[CGO_SAVE_HEADER_BYTES + w.n] = (uint8_t)(crc & 0xFFu);
    buf[CGO_SAVE_HEADER_BYTES + w.n + 1u] = (uint8_t)((crc >> 8) & 0xFFu);
    buf[CGO_SAVE_HEADER_BYTES + w.n + 2u] = (uint8_t)((crc >> 16) & 0xFFu);
    buf[CGO_SAVE_HEADER_BYTES + w.n + 3u] = (uint8_t)((crc >> 24) & 0xFFu);
    return CGO_SAVE_HEADER_BYTES + w.n + CGO_SAVE_CRC_BYTES;
}

int cgo_save_deserialize(cgo_game *g, const uint8_t *buf, size_t len)
{
    rbuf r;
    uint16_t ver;
    uint16_t plen;
    uint32_t crc_in;
    uint32_t crc_calc;
    cgo_game tmp;
    size_t i;

    if (g == NULL || buf == NULL || len < CGO_SAVE_HEADER_BYTES + CGO_SAVE_CRC_BYTES) {
        return -1;
    }
    if (buf[0] != 'C' || buf[1] != 'G' || buf[2] != 'S' || buf[3] != 'V') {
        return -1;
    }
    ver = (uint16_t)(buf[4] | (uint16_t)(buf[5] << 8));
    if (ver != CGO_SAVE_VERSION) {
        return -1;
    }
    plen = (uint16_t)(buf[6] | (uint16_t)(buf[7] << 8));
    if ((size_t)plen + CGO_SAVE_HEADER_BYTES + CGO_SAVE_CRC_BYTES != len) {
        return -1;
    }
    if (len > CGO_SAVE_BLOB_MAX) {
        return -1;
    }
    crc_in = (uint32_t)buf[CGO_SAVE_HEADER_BYTES + plen] |
             ((uint32_t)buf[CGO_SAVE_HEADER_BYTES + plen + 1u] << 8) |
             ((uint32_t)buf[CGO_SAVE_HEADER_BYTES + plen + 2u] << 16) |
             ((uint32_t)buf[CGO_SAVE_HEADER_BYTES + plen + 3u] << 24);
    crc_calc = crc32_calc(buf, CGO_SAVE_HEADER_BYTES + plen);
    if (crc_in != crc_calc) {
        return -1;
    }

    memset(&tmp, 0, sizeof(tmp));
    r.p = buf + CGO_SAVE_HEADER_BYTES;
    r.n = plen;
    r.pos = 0u;
    r.err = 0;

    tmp.hero.hp = r8(&r);
    tmp.hero.shield = r8(&r);
    tmp.hero.chaos = r8(&r);
    tmp.hero.rage = r8(&r);
    tmp.hero.will = r8(&r);
    tmp.hero.xp = r32(&r);
    for (i = 0u; i < CGI_ITEM_COUNT; i++) {
        tmp.hero.stock[i] = r16(&r);
    }
    tmp.hero.favor = r8(&r);
    tmp.hero.corruption = r8(&r);
    tmp.hero.glory = r8(&r);
    tmp.hero.essence = r8(&r);
    tmp.hero.vision = r8(&r);
    tmp.hero.fateRoll = r8(&r);
    tmp.hero.path = r8(&r);
    tmp.hero.pathAt = r32(&r);
    tmp.hero.wins = r16(&r);
    tmp.hero.losses = r16(&r);
    tmp.hero.perfect = r16(&r);
    for (i = 0u; i < CGI_GAME_COUNT; i++) {
        tmp.hero.winsByGame[i] = r16(&r);
    }
    for (i = 0u; i < CGI_GAME_COUNT; i++) {
        tmp.hero.perfectByGame[i] = r16(&r);
    }
    for (i = 0u; i < CGI_GAME_COUNT; i++) {
        tmp.hero.winsToday[i] = r8(&r);
    }
    tmp.hero.bosses = r16(&r);
    tmp.hero.healed = r32(&r);
    tmp.hero.todayXp = r16(&r);
    tmp.hero.xpDay = r32(&r);
    tmp.hero.time = r32(&r);
    tmp.hero.partialMs = r16(&r);
    tmp.hero.restAt = r32(&r);
    tmp.hero.foodAt = r32(&r);
    tmp.hero.ascendAt = r32(&r);
    tmp.hero.ascendRoll = (int8_t)r8(&r);
    tmp.hero.ascended = r8(&r);
    tmp.hero.deadCause = r8(&r);
    tmp.hero.lastResult = r8(&r);

    tmp.prog.timeScale = r8(&r);
    tmp.prog.soundOn = r8(&r);
    tmp.prog.brightness = r8(&r);
    tmp.prog.deadCount = r16(&r);
    for (i = 0u; i < CGO_FALLEN_MAX; i++) {
        tmp.prog.fallen[i].rank = r8(&r);
        tmp.prog.fallen[i].days = r16(&r);
        tmp.prog.fallen[i].cause = r8(&r);
    }
    tmp.prog.lastUpdateEpoch = r32(&r);
    for (i = 0u; i < 4u; i++) {
        tmp.rng.s[i] = r32(&r);
    }
    if (r.err || r.pos != r.n) {
        return -1;
    }
    /* Лёгкая проверка корректности диапазонов. */
    if (tmp.hero.hp > 100u || tmp.hero.shield > 100u || tmp.hero.chaos > 100u ||
        tmp.hero.rage > 100u || tmp.hero.will > 100u ||
        tmp.hero.favor > 100u || tmp.hero.corruption > 100u ||
        tmp.hero.glory > 100u || tmp.hero.essence > 100u) {
        return -1;
    }
    if (tmp.hero.path > (uint8_t)CGI_PATH_UNDIVIDED) {
        return -1;
    }
    if (tmp.prog.timeScale != 1u && tmp.prog.timeScale != 60u) {
        return -1;
    }
    if (tmp.hero.ascendRoll < -1 || tmp.hero.ascendRoll > 99) {
        return -1;
    }
    if ((tmp.rng.s[0] | tmp.rng.s[1] | tmp.rng.s[2] | tmp.rng.s[3]) == 0u) {
        return -1;
    }
    tmp.hero.dead = (tmp.hero.hp == 0u) ? 1u : 0u;
    tmp.hero.ascended = tmp.hero.ascended ? 1u : 0u;
    tmp.emergency = 0u;
    memset(&tmp.ritual, 0, sizeof(tmp.ritual));
    *g = tmp;
    return 0;
}

void cgo_load_fixup(cgo_game *g)
{
    if (g->hero.ascendRoll >= 0 && !g->hero.ascended) {
        /* Перезагрузка во время обряда = провал (§10). */
        cgo_ascend_fail(g);
    }
    if (!g->hero.dead && g->hero.chaos >= 100u) {
        /* Выключение в экстренном Подавлении = поражение (§9.7). */
        (void)cgo_emergency_resolve(g, 0);
    }
}
