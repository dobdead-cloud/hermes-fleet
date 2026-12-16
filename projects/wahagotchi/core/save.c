#include "save.h"

#include <string.h>

#include "core.h"
#include "game.h"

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
    int ver; /* версия блоба: 1 — без chalice_ready_tick (миграция в v2) */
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

static void w_i32(wr_t *w, int32_t v)
{
    w_u32(w, (uint32_t)v);
}

static void w_u64(wr_t *w, uint64_t v)
{
    w_chk(w, 8);
    if (!w->err) {
        int i;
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
    if (r->err || r->off + 1 > r->len) {
        r->err = 1;
        return 0;
    }
    return r->buf[r->off++];
}

static uint16_t r_u16(rd_t *r)
{
    uint16_t a;
    uint16_t b;
    if (r->err || r->off + 2 > r->len) {
        r->err = 1;
        return 0;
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
    if (r->err || r->off + 4 > r->len) {
        r->err = 1;
        return 0;
    }
    a = r->buf[r->off++];
    b = r->buf[r->off++];
    c = r->buf[r->off++];
    d = r->buf[r->off++];
    return a | (b << 8) | (c << 16) | (d << 24);
}

static int32_t r_i32(rd_t *r)
{
    return (int32_t)r_u32(r);
}

static uint64_t r_u64(rd_t *r)
{
    uint64_t v = 0;
    int i;
    if (r->err || r->off + 8 > r->len) {
        r->err = 1;
        return 0;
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

static void write_fighter(wr_t *w, const wah_fighter *f)
{
    uint8_t i;

    w_bytes(w, (const uint8_t *)f->name, WAH_NAME_MAX);
    w_u8(w, f->skin);
    w_u8(w, f->career_stage);
    w_u8(w, f->branch);
    w_u8(w, f->primaris);
    w_u8(w, f->dreadnought);
    w_u8(w, f->pending_branch);
    w_u8(w, f->flag_black_rage);
    w_u8(w, f->dc_raids_total);
    w_u8(w, f->dc_raids_used);
    w_u8(w, f->injury_count);
    for (i = 0; i < WAH_MAX_INJURIES; i++) {
        w_u8(w, f->injuries[i].kind);
        w_u8(w, f->injuries[i].severity);
        w_u8(w, f->injuries[i].treated);
    }
    w_u8(w, f->relic_count);
    for (i = 0; i < WAH_MAX_RELICS; i++) {
        w_u16(w, f->relic_ids[i]);
    }
    w_u32(w, f->xp);
    w_u32(w, f->missions);
    w_u32(w, f->kills);
    w_i32(w, f->requisition);
    w_u16(w, f->gene_seed);
    w_u8(w, f->pending_rubicon);
    w_u32(w, f->achievement_bits);
    w_u32(w, f->flags);
    w_u32(w, f->chalice_ready_tick);
    w_u8(w, f->stats.strength);
    w_u8(w, f->stats.agility);
    w_u8(w, f->stats.will);
    w_u8(w, f->stats.endurance);
    w_u8(w, f->care.satiety);
    w_u8(w, f->care.energy);
    w_u8(w, f->care.equipment);
    w_u8(w, f->care.tradition);
    w_u8(w, f->curse.thirst);
    w_u8(w, f->curse.rage);
}

static void read_fighter(rd_t *r, wah_fighter *f)
{
    uint8_t i;

    r_bytes(r, (uint8_t *)f->name, WAH_NAME_MAX);
    f->skin = r_u8(r);
    f->career_stage = r_u8(r);
    f->branch = r_u8(r);
    f->primaris = r_u8(r);
    f->dreadnought = r_u8(r);
    f->pending_branch = r_u8(r);
    f->flag_black_rage = r_u8(r);
    f->dc_raids_total = r_u8(r);
    f->dc_raids_used = r_u8(r);
    f->injury_count = r_u8(r);
    for (i = 0; i < WAH_MAX_INJURIES; i++) {
        f->injuries[i].kind = r_u8(r);
        f->injuries[i].severity = r_u8(r);
        f->injuries[i].treated = r_u8(r);
    }
    f->relic_count = r_u8(r);
    for (i = 0; i < WAH_MAX_RELICS; i++) {
        f->relic_ids[i] = r_u16(r);
    }
    f->xp = r_u32(r);
    f->missions = r_u32(r);
    f->kills = r_u32(r);
    f->requisition = r_i32(r);
    f->gene_seed = r_u16(r);
    f->pending_rubicon = r_u8(r);
    f->achievement_bits = r_u32(r);
    f->flags = r_u32(r);
    if (r->ver >= 2) {
        f->chalice_ready_tick = r_u32(r);
    } else {
        f->chalice_ready_tick = 0u; /* миграция v1 → v2: чаша доступна сразу */
    }
    f->stats.strength = r_u8(r);
    f->stats.agility = r_u8(r);
    f->stats.will = r_u8(r);
    f->stats.endurance = r_u8(r);
    f->care.satiety = r_u8(r);
    f->care.energy = r_u8(r);
    f->care.equipment = r_u8(r);
    f->care.tradition = r_u8(r);
    f->curse.thirst = r_u8(r);
    f->curse.rage = r_u8(r);
}

static void write_mission(wr_t *w, const wah_mission *m)
{
    w_u8(w, m->status);
    w_u8(w, m->sector);
    w_u8(w, m->equipment);
    w_u8(w, m->duration_min);
    w_u8(w, m->started_dc);
    w_u8(w, m->result_applied);
    w_u8(w, m->blip_rate_pct);
    w_u8(w, m->fuel_shots);
    w_u64(w, m->seed);
    w_u32(w, m->elapsed_ms);
    w_u32(w, m->duration_ms);
    w_u32(w, m->next_blip_index);
    w_u32(w, m->next_blip_at_ms);
    w_u8(w, m->blip_active);
    w_u8(w, m->blip_kind);
    w_u32(w, m->blip_born_ms);
    w_u32(w, m->blip_window_ms);
    w_u16(w, m->blips_spawned);
    w_u16(w, m->blips_dodged);
    w_u16(w, m->blips_missed);
    w_u16(w, m->empty_dozors);
    w_u16(w, m->ambushes);
    w_u8(w, m->ambush_pending);
    w_u32(w, m->xp_gained);
    w_i32(w, m->req_gained);
    w_u16(w, m->finds_gained);
}

static void read_mission(rd_t *r, wah_mission *m)
{
    m->status = r_u8(r);
    m->sector = r_u8(r);
    m->equipment = r_u8(r);
    m->duration_min = r_u8(r);
    m->started_dc = r_u8(r);
    m->result_applied = r_u8(r);
    m->blip_rate_pct = r_u8(r);
    m->fuel_shots = r_u8(r);
    m->seed = r_u64(r);
    m->elapsed_ms = r_u32(r);
    m->duration_ms = r_u32(r);
    m->next_blip_index = r_u32(r);
    m->next_blip_at_ms = r_u32(r);
    m->blip_active = r_u8(r);
    m->blip_kind = r_u8(r);
    m->blip_born_ms = r_u32(r);
    m->blip_window_ms = r_u32(r);
    m->blips_spawned = r_u16(r);
    m->blips_dodged = r_u16(r);
    m->blips_missed = r_u16(r);
    m->empty_dozors = r_u16(r);
    m->ambushes = r_u16(r);
    m->ambush_pending = r_u8(r);
    m->xp_gained = r_u32(r);
    m->req_gained = r_i32(r);
    m->finds_gained = r_u16(r);
}

static void write_chronicle(wr_t *w, const wah_chronicle_entry *e)
{
    w_u32(w, e->tick);
    w_u8(w, e->kind);
    w_u16(w, (uint16_t)e->a);
    w_u16(w, (uint16_t)e->b);
}

static void read_chronicle(rd_t *r, wah_chronicle_entry *e)
{
    e->tick = r_u32(r);
    e->kind = r_u8(r);
    e->a = (int16_t)r_u16(r);
    e->b = (int16_t)r_u16(r);
}

static void write_memorial(wr_t *w, const wah_memorial_entry *m)
{
    w_bytes(w, (const uint8_t *)m->name, WAH_NAME_MAX);
    w_u32(w, m->missions);
    w_u8(w, m->skin);
    w_u8(w, m->cause);
}

static void read_memorial(rd_t *r, wah_memorial_entry *m)
{
    r_bytes(r, (uint8_t *)m->name, WAH_NAME_MAX);
    m->missions = r_u32(r);
    m->skin = r_u8(r);
    m->cause = r_u8(r);
}

size_t save_serialize(const wah_game *g, uint8_t *buf, size_t cap)
{
    wr_t w;
    uint16_t payload_len;
    size_t total;
    uint32_t crc;
    uint8_t i;

    if (g == NULL || buf == NULL || cap < 12) {
        return 0;
    }
    w.buf = buf;
    w.cap = cap;
    w.off = 8; /* место под заголовок */
    w.err = 0;

    w_u64(&w, g->tick);
    w_u32(&w, g->day);
    w_u8(&w, g->state);
    w_u8(&w, g->order_pending);
    for (i = 0; i < 3; i++) {
        w_u8(&w, g->order_offer[i]);
    }
    w_u8(&w, g->day_order_id);
    w_u32(&w, g->order_day);
    w_u8(&w, g->selected_sector);
    w_u8(&w, g->selected_equipment);
    w_u8(&w, g->selected_duration_idx);
    w_u8(&w, g->menu_cursor);
    w_u8(&w, g->sub_cursor);
    w_u8(&w, g->modal_count);
    for (i = 0; i < WAH_MODAL_QUEUE_MAX; i++) {
        w_u8(&w, g->modal_queue[i]);
    }
    w_u8(&w, g->urgent_active);
    w_u8(&w, g->urgent_kind);
    w_u8(&w, g->urgent_result);
    w_u32(&w, g->urgent_deadline_tick);
    w_u8(&w, g->pending_death);
    w_u8(&w, g->death_cause);
    w_u32(&w, g->flags);
    for (i = 0; i < 4; i++) {
        w_u64(&w, g->rng.s[i]);
    }
    write_fighter(&w, &g->fighter);
    write_mission(&w, &g->mission);
    w_u16(&w, g->chronicle_head);
    w_u16(&w, g->chronicle_count);
    for (i = 0; i < WAH_CHRONICLE_MAX; i++) {
        write_chronicle(&w, &g->chronicle[i]);
    }
    w_u8(&w, g->memorial_count);
    for (i = 0; i < WAH_MEMORIAL_MAX; i++) {
        write_memorial(&w, &g->memorial[i]);
    }
    if (w.err) {
        return 0;
    }
    if (w.off - 8 > 0xFFFFu) {
        return 0;
    }
    payload_len = (uint16_t)(w.off - 8);
    buf[0] = (uint8_t)'W';
    buf[1] = (uint8_t)'A';
    buf[2] = (uint8_t)'H';
    buf[3] = (uint8_t)'G';
    buf[4] = (uint8_t)WAH_SAVE_VERSION;
    buf[5] = 0;
    buf[6] = (uint8_t)(payload_len & 0xFFu);
    buf[7] = (uint8_t)((payload_len >> 8) & 0xFFu);
    crc = save_crc32(buf, w.off);
    if (w.off + 4 > cap) {
        return 0;
    }
    buf[w.off++] = (uint8_t)(crc & 0xFFu);
    buf[w.off++] = (uint8_t)((crc >> 8) & 0xFFu);
    buf[w.off++] = (uint8_t)((crc >> 16) & 0xFFu);
    buf[w.off++] = (uint8_t)((crc >> 24) & 0xFFu);
    total = w.off;
    if (total > WAH_SAVE_BLOB_MAX) {
        return 0;
    }
    return total;
}

int save_deserialize(wah_game *g, const uint8_t *buf, size_t len)
{
    uint16_t payload_len;
    uint32_t stored_crc;
    uint32_t calc_crc;
    rd_t r;
    wah_game tmp;
    uint8_t i;

    if (g == NULL || buf == NULL) {
        return -1;
    }
    if (len < 12 || len > WAH_SAVE_BLOB_MAX) {
        return -2;
    }
    if (buf[0] != (uint8_t)'W' || buf[1] != (uint8_t)'A' || buf[2] != (uint8_t)'H' ||
        buf[3] != (uint8_t)'G') {
        return -3;
    }
    if (buf[4] != (uint8_t)WAH_SAVE_VERSION && buf[4] != 1u) {
        return -4;
    }
    payload_len = (uint16_t)((uint16_t)buf[6] | ((uint16_t)buf[7] << 8));
    if ((size_t)payload_len + 12u != len) {
        return -5;
    }
    stored_crc = (uint32_t)buf[len - 4] | ((uint32_t)buf[len - 3] << 8) |
                 ((uint32_t)buf[len - 2] << 16) | ((uint32_t)buf[len - 1] << 24);
    calc_crc = save_crc32(buf, len - 4);
    if (stored_crc != calc_crc) {
        return -6;
    }
    memset(&tmp, 0, sizeof(tmp));
    r.buf = buf + 8;
    r.len = payload_len;
    r.off = 0;
    r.err = 0;
    r.ver = (int)buf[4];

    tmp.tick = r_u64(&r);
    tmp.day = r_u32(&r);
    tmp.state = r_u8(&r);
    tmp.order_pending = r_u8(&r);
    for (i = 0; i < 3; i++) {
        tmp.order_offer[i] = r_u8(&r);
    }
    tmp.day_order_id = r_u8(&r);
    tmp.order_day = r_u32(&r);
    tmp.selected_sector = r_u8(&r);
    tmp.selected_equipment = r_u8(&r);
    tmp.selected_duration_idx = r_u8(&r);
    tmp.menu_cursor = r_u8(&r);
    tmp.sub_cursor = r_u8(&r);
    tmp.modal_count = r_u8(&r);
    for (i = 0; i < WAH_MODAL_QUEUE_MAX; i++) {
        tmp.modal_queue[i] = r_u8(&r);
    }
    tmp.urgent_active = r_u8(&r);
    tmp.urgent_kind = r_u8(&r);
    tmp.urgent_result = r_u8(&r);
    tmp.urgent_deadline_tick = r_u32(&r);
    tmp.pending_death = r_u8(&r);
    tmp.death_cause = r_u8(&r);
    tmp.flags = r_u32(&r);
    for (i = 0; i < 4; i++) {
        tmp.rng.s[i] = r_u64(&r);
    }
    read_fighter(&r, &tmp.fighter);
    read_mission(&r, &tmp.mission);
    tmp.chronicle_head = r_u16(&r);
    tmp.chronicle_count = r_u16(&r);
    for (i = 0; i < WAH_CHRONICLE_MAX; i++) {
        read_chronicle(&r, &tmp.chronicle[i]);
    }
    tmp.memorial_count = r_u8(&r);
    for (i = 0; i < WAH_MEMORIAL_MAX; i++) {
        read_memorial(&r, &tmp.memorial[i]);
    }
    if (r.err || r.off != r.len) {
        return -7;
    }
    /* Санитизация счётчиков, чтобы битый, но корректный по CRC блоб не ронял ядро. */
    tmp.fighter.name[WAH_NAME_MAX - 1] = '\0';
    if (tmp.fighter.injury_count > WAH_MAX_INJURIES ||
        tmp.fighter.relic_count > WAH_MAX_RELICS ||
        tmp.chronicle_count > WAH_CHRONICLE_MAX ||
        tmp.chronicle_head >= WAH_CHRONICLE_MAX ||
        tmp.memorial_count > WAH_MEMORIAL_MAX ||
        tmp.modal_count > WAH_MODAL_QUEUE_MAX ||
        tmp.state >= ST_COUNT || tmp.selected_sector >= 6u ||
        tmp.selected_equipment >= 3u || tmp.selected_duration_idx >= 3u) {
        return -8;
    }
    for (i = 0; i < WAH_MEMORIAL_MAX; i++) {
        tmp.memorial[i].name[WAH_NAME_MAX - 1] = '\0';
    }
    *g = tmp;
    return 0;
}
