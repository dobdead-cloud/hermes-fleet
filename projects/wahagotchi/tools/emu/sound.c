#include "sound.h"
#include "sound_samples.h"
#include "scores_generated.h"

#include <string.h>

/* v3 (T-0049): ядро v3 больше не имеет mission/AMBUCH/ST_RADAR; события берутся
 * из радара v3. Поля трекера переиспользованы: blips_spawned = blip_count,
 * blips_dodged = kills, ambushes = boss_spawned, black_rage = hadBlackRage,
 * dc_seen = rank Роты Смерти (7). Карта приближённая — на подтверждение. */
static int tracker_state(const Emu *e)
{
    return (int)e->g.radar.blip_count;
}

static int tracker_kills(const Emu *e)
{
    return (int)e->g.radar.kills;
}

static int tracker_boss(const Emu *e)
{
    return e->g.radar.boss_spawned ? 1 : 0;
}

static int tracker_rage(const Emu *e)
{
    return (e->g.marine.hadBlackRage || e->g.marine.rank == 7u) ? 1 : 0;
}

void wah_snd_init(WahSndTracker *st, const Emu *e)
{
    if (st == NULL) {
        return;
    }
    memset(st, 0, sizeof(*st));
    if (e != NULL) {
        st->last_state = e->g.state;
        st->blips_spawned = tracker_state(e);
        st->blips_dodged = tracker_kills(e);
        st->ambushes = tracker_boss(e);
        st->black_rage = tracker_rage(e);
        st->dc_seen = (e->g.marine.rank == 7u) ? 1 : 0;
    }
}

int wah_snd_poll(WahSndTracker *st, const Emu *e)
{
    int ev = WAH_SND_NONE;
    uint8_t state;
    int spawned, kills, boss, rage;

    if (st == NULL || e == NULL) {
        return WAH_SND_NONE;
    }
    state = e->g.state;
    spawned = tracker_state(e);
    kills = tracker_kills(e);
    boss = tracker_boss(e);
    rage = tracker_rage(e);

    if (rage && !st->black_rage) {
        ev = WAH_SND_RAGE;
    } else if (boss && !st->ambushes) {
        ev = WAH_SND_AMBUSH;
    } else if (state == ST_SORTIE && spawned > st->blips_spawned) {
        ev = WAH_SND_PING;
    } else if (kills > st->blips_dodged) {
        ev = WAH_SND_DOZOR;
    } else if (state != st->last_state) {
        if (state == ST_DEATH) {
            ev = WAH_SND_DEATH;
        } else if (state == ST_RESULT) {
            ev = WAH_SND_RESULT;
        } else if (state == ST_MEMORIAL || state == ST_NEW_RECRUIT) {
            ev = WAH_SND_LOW;
        } else {
            ev = WAH_SND_CLICK;
        }
    }

    st->last_state = state;
    st->blips_spawned = spawned;
    st->blips_dodged = kills;
    st->ambushes = boss;
    st->black_rage = rage;
    st->dc_seen = (e->g.marine.rank == 7u) ? 1 : 0;
    if (ev > WAH_SND_NONE && ev < WAH_SND_COUNT) {
        st->events[ev]++;
    }
    return ev;
}

const char *wah_snd_name(int ev)
{
    switch (ev) {
    case WAH_SND_PING:
        return "ping";
    case WAH_SND_DOZOR:
        return "dozor";
    case WAH_SND_AMBUSH:
        return "ambush";
    case WAH_SND_CLICK:
        return "click";
    case WAH_SND_RESULT:
        return "result";
    case WAH_SND_DEATH:
        return "death";
    case WAH_SND_RAGE:
        return "rage";
    case WAH_SND_LOW:
        return "low";
    /* T-0086: сэмпловые события 3DO */
    case WAH_SND_SHOT:
        return "shot";
    case WAH_SND_HIT:
        return "hit";
    case WAH_SND_SCREAM:
        return "scream";
    case WAH_SND_WARNING:
        return "warning";
    case WAH_SND_STEP_L:
        return "step_l";
    case WAH_SND_DOOR_OPEN:
        return "door_open";
    case WAH_SND_OVERHEAT:
        return "overheat";
    case WAH_SND_MUSIC:
        return "music";
    case WAH_SND_STEP_R:
        return "step_r";
    case WAH_SND_DOOR_CLOSE:
        return "door_close";
    case WAH_SND_GROWL_A:
        return "growl_a";
    case WAH_SND_GROWL_B:
        return "growl_b";
    case WAH_SND_MELEE:
        return "melee";
    case WAH_SND_SPACE:
        return "space";
    case WAH_SND_LANDING:
        return "landing";
    default:
        return "none";
    }
}

/* Один тон: квадратная волна с линейной атакой/затуханием 4 мс. */
static int render_tone(int16_t *out, int pos, int max_samples, int sample_rate,
                       double f0_hz, double f1_hz, int ms, double amp)
{
    int n = sample_rate * ms / 1000;
    int i;
    int env = sample_rate * 4 / 1000;
    double phase = 0.0;

    if (n <= 0) {
        return pos;
    }
    if (env < 1) {
        env = 1;
    }
    for (i = 0; i < n && pos < max_samples; i++, pos++) {
        double f = f0_hz + (f1_hz - f0_hz) * ((double)i / (double)n);
        double a = amp;
        double v;
        if (i < env) {
            a *= (double)i / (double)env;
        } else if (n - i < env) {
            a *= (double)(n - i) / (double)env;
        }
        phase += f / (double)sample_rate;
        if (phase >= 1.0) {
            phase -= 1.0;
        }
        v = (phase < 0.5) ? a : -a;
        out[pos] = (int16_t)v;
    }
    return pos;
}

static int render_silence(int16_t *out, int pos, int max_samples, int sample_rate, int ms)
{
    int n = sample_rate * ms / 1000;
    int i;
    for (i = 0; i < n && pos < max_samples; i++, pos++) {
        out[pos] = 0;
    }
    return pos;
}

static int wah_snd_render_score(int score, int16_t *out, int max_samples, int sample_rate);

/* T-0086: сэмпл события (по имени из WAH_SND_SAMPLES) или NULL. */
static const WahSndSample *snd_sample_find(int ev)
{
    const char *nm;
    int i;

    if (ev <= WAH_SND_NONE || ev >= WAH_SND_COUNT) {
        return NULL;
    }
    nm = wah_snd_name(ev);
    for (i = 0; i < WAH_SND_SAMPLE_COUNT; i++) {
        if (strcmp(WAH_SND_SAMPLES[i].name, nm) == 0) {
            return &WAH_SND_SAMPLES[i];
        }
    }
    return NULL;
}

static int snd_sample_at(const WahSndSample *s, uint32_t i)
{
    if (s->bits == 16) {
        return (int)((const int16_t *)s->data)[i];
    }
    return ((int)((const uint8_t *)s->data)[i] - 128) << 8;
}

/* Рендер сэмпла: длина масштабируется под sample_rate, линейная интерполяция.
 * T-0092: исходная частота — s->rate (24 000 или родная 11 025). */
static int snd_render_sample(const WahSndSample *s, int16_t *out, int max_samples,
                             int sample_rate)
{
    int n;
    int i;
    int src_rate;

    if (s == NULL || out == NULL || max_samples <= 0 || sample_rate <= 0 ||
        s->len == 0u || s->rate == 0u) {
        return 0;
    }
    src_rate = (int)s->rate;
    n = (int)((unsigned long long)s->len * (unsigned long long)sample_rate /
              (unsigned long long)src_rate);
    if (n > max_samples) {
        n = max_samples;
    }
    if (sample_rate == src_rate) {
        for (i = 0; i < n; i++) {
            out[i] = (int16_t)snd_sample_at(s, (uint32_t)i);
        }
        return n;
    }
    for (i = 0; i < n; i++) {
        double pos = (double)i * (double)src_rate / (double)sample_rate;
        uint32_t j = (uint32_t)pos;
        double f = pos - (double)j;
        int a;
        int b;
        if (j >= s->len) {
            j = s->len - 1u;
        }
        a = snd_sample_at(s, j);
        b = (j + 1u < s->len) ? snd_sample_at(s, j + 1u) : a;
        out[i] = (int16_t)((double)a + ((double)b - (double)a) * f);
    }
    return n;
}

uint32_t wah_snd_sample_bytes(void)
{
    return (uint32_t)WAH_SND_SAMPLE_BYTES;
}

int wah_snd_sample_count(void)
{
    return (int)WAH_SND_SAMPLE_COUNT;
}

int wah_snd_sample_len(int ev, int sample_rate)
{
    const WahSndSample *s = snd_sample_find(ev);

    if (s == NULL || sample_rate <= 0 || s->rate == 0u) {
        return 0;
    }
    return (int)((unsigned long long)s->len * (unsigned long long)sample_rate /
                 (unsigned long long)s->rate);
}

double wah_snd_ping_interval_ms(int dist_tiles)
{
    double d;

    if (dist_tiles < 0) {
        return 0.0;
    }
    d = (double)dist_tiles;
    if (d <= (double)WAH_SND_PING_DIST_NEAR) {
        return WAH_SND_PING_MS_NEAR;
    }
    if (d >= (double)WAH_SND_PING_DIST_FAR) {
        return WAH_SND_PING_MS_FAR;
    }
    return WAH_SND_PING_MS_NEAR +
           (d - (double)WAH_SND_PING_DIST_NEAR) *
               (WAH_SND_PING_MS_FAR - WAH_SND_PING_MS_NEAR) /
               (double)(WAH_SND_PING_DIST_FAR - WAH_SND_PING_DIST_NEAR);
}

static const WahSndSample *snd_music_find(int track)
{
    static const char *const NAMES[WAH_SND_MUSIC_TRACKS] = { "music", "music_second" };
    int i;

    if (track < 0 || track >= WAH_SND_MUSIC_TRACKS) {
        return NULL;
    }
    for (i = 0; i < WAH_SND_SAMPLE_COUNT; i++) {
        if (strcmp(WAH_SND_SAMPLES[i].name, NAMES[track]) == 0) {
            return &WAH_SND_SAMPLES[i];
        }
    }
    return NULL;
}

int wah_snd_music_track_for_state(uint8_t state)
{
    switch (state) {
    case ST_TITLE:
        return WAH_SND_MUSIC_TITLE;
    case ST_SORTIE:
    case ST_RESULT:
    case ST_MEMORIAL:
        return WAH_SND_MUSIC_SECOND;
    default:
        return -1;
    }
}

int wah_snd_music_len(int track, int sample_rate)
{
    const WahSndSample *s = snd_music_find(track);

    if (s == NULL || sample_rate <= 0 || s->rate == 0u) {
        return 0;
    }
    return (int)((unsigned long long)s->len * (unsigned long long)sample_rate /
                 (unsigned long long)s->rate);
}

int wah_snd_render_music(int track, int16_t *out, int max_samples, int sample_rate, uint32_t *pos)
{
    const WahSndSample *s = snd_music_find(track);
    int loop_n;
    int n;
    int i;

    if (s == NULL || out == NULL || max_samples <= 0 || sample_rate <= 0 ||
        s->len == 0u || s->rate == 0u) {
        return 0;
    }
    loop_n = (int)((unsigned long long)s->len * (unsigned long long)sample_rate /
                   (unsigned long long)s->rate);
    if (loop_n <= 0) {
        return 0;
    }
    n = (max_samples < loop_n) ? max_samples : loop_n;
    for (i = 0; i < n; i++) {
        uint32_t j = (pos != NULL) ? (uint32_t)(((uint32_t)(*pos + (uint32_t)i)) %
                                                (uint32_t)loop_n)
                                   : (uint32_t)i;
        double src = (double)j * (double)s->rate / (double)sample_rate;
        uint32_t k = (uint32_t)src;
        if (k >= s->len) {
            k = s->len - 1u;
        }
        out[i] = (int16_t)snd_sample_at(s, k);
    }
    if (pos != NULL) {
        *pos = (uint32_t)((*pos + (uint32_t)n) % (uint32_t)loop_n);
    }
    return n;
}

int wah_snd_render(int ev, int16_t *out, int max_samples, int sample_rate)
{
    int score = -1;
    const WahSndSample *s;

    /* T-0086: сэмпловые события (3DO) — раньше синтезных партитур. */
    s = snd_sample_find(ev);
    if (s != NULL) {
        return snd_render_sample(s, out, max_samples, sample_rate);
    }
    if (ev < WAH_SND_PING || ev > WAH_SND_LOW) {
        return 0;
    }
    /* События трекера 1..8 = первые 8 партитур (джинглы) из assets/audio. */
    score = ev - WAH_SND_PING;
    if (score < 0 || score >= WAH_SCORE_JINGLES) {
        return 0;
    }
    return wah_snd_render_score(score, out, max_samples, sample_rate);
}

int wah_snd_render_sfx(int idx, int16_t *out, int max_samples, int sample_rate)
{
    int score = WAH_SCORE_JINGLES + idx;
    if (idx < 0 || idx >= WAH_SCORE_SFX) {
        return 0;
    }
    return wah_snd_render_score(score, out, max_samples, sample_rate);
}

const char *wah_snd_score_name(int score)
{
    if (score < 0 || score >= WAH_SCORE_TOTAL) {
        return "?";
    }
    return WAH_SCORE_NAMES[score];
}

static int wah_snd_render_score(int score, int16_t *out, int max_samples, int sample_rate)
{
    int pos = 0;
    uint8_t i;
    const WahScoreSeg *segs;

    if (out == NULL || max_samples <= 0 || sample_rate <= 0 || score < 0 ||
        score >= WAH_SCORE_TOTAL) {
        return 0;
    }
    segs = WAH_SCORES[score];
    for (i = 0; i < WAH_SCORE_COUNTS[score]; i++) {
        pos = render_tone(out, pos, max_samples, sample_rate, (double)segs[i].f0,
                          (double)segs[i].f1, (int)segs[i].ms, (double)segs[i].amp);
        if (segs[i].gap > 0) {
            pos = render_silence(out, pos, max_samples, sample_rate, (int)segs[i].gap);
        }
    }
    return pos;
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

int wah_snd_wav_open(WahSndWav *w, const char *path, int sample_rate)
{
    if (w == NULL || path == NULL || sample_rate <= 0) {
        return -1;
    }
    memset(w, 0, sizeof(*w));
    w->fp = fopen(path, "wb");
    if (w->fp == NULL) {
        return -1;
    }
    w->sample_rate = sample_rate;
    /* Заголовок WAV допишем в close (размер данных известен в конце). */
    {
        uint8_t hdr[44];
        memset(hdr, 0, sizeof(hdr));
        if (fwrite(hdr, 1, sizeof(hdr), w->fp) != sizeof(hdr)) {
            fclose(w->fp);
            w->fp = NULL;
            return -1;
        }
    }
    return 0;
}

void wah_snd_wav_append(WahSndWav *w, const int16_t *pcm, int n)
{
    if (w == NULL || w->fp == NULL || pcm == NULL || n <= 0) {
        return;
    }
    if (fwrite(pcm, sizeof(int16_t), (size_t)n, w->fp) == (size_t)n) {
        w->samples += (uint32_t)n;
    }
}

void wah_snd_wav_close(WahSndWav *w)
{
    uint8_t hdr[44];
    uint32_t data_bytes;
    uint32_t riff_size;
    uint32_t byte_rate;

    if (w == NULL || w->fp == NULL) {
        return;
    }
    data_bytes = w->samples * 2u;
    riff_size = 36u + data_bytes;
    byte_rate = (uint32_t)w->sample_rate * 2u;
    memset(hdr, 0, sizeof(hdr));
    memcpy(hdr + 0, "RIFF", 4);
    put_u32(hdr + 4, riff_size);
    memcpy(hdr + 8, "WAVE", 4);
    memcpy(hdr + 12, "fmt ", 4);
    put_u32(hdr + 16, 16);
    put_u16(hdr + 20, 1);              /* PCM */
    put_u16(hdr + 22, 1);              /* mono */
    put_u32(hdr + 24, (uint32_t)w->sample_rate);
    put_u32(hdr + 28, byte_rate);
    put_u16(hdr + 32, 2);              /* block align */
    put_u16(hdr + 34, 16);             /* bits per sample */
    memcpy(hdr + 36, "data", 4);
    put_u32(hdr + 40, data_bytes);
    if (fseek(w->fp, 0, SEEK_SET) == 0) {
        (void)fwrite(hdr, 1, sizeof(hdr), w->fp);
    }
    fclose(w->fp);
    w->fp = NULL;
}

/* ===================== T-0086: звук карты (3DO-сэмплы) ===================== */

static int snd_closed_doors(const Emu *e)
{
    int i;
    int n = 0;

    if (e == NULL) {
        return 0;
    }
    for (i = 0; i < (int)e->walk.door_count && i < WAH_MAP_MAX_DOORS; i++) {
        if (e->walk.door_closed[i]) {
            n++;
        }
    }
    return n;
}

int wah_snd_nearest_stealer(const Emu *e)
{
    int i;
    int best = -1;

    if (e == NULL || !e->map_active) {
        return -1;
    }
    for (i = 0; i < (int)e->mission.mob_count && i < WAH_MAP_MAX_ALIENS; i++) {
        int dx;
        int dy;
        int d;
        if (!e->mission.mobs[i].alive) {
            continue;
        }
        dx = (int)e->mission.mobs[i].x - (int)e->walk.x;
        dy = (int)e->mission.mobs[i].y - (int)e->walk.y;
        if (dx < 0) {
            dx = -dx;
        }
        if (dy < 0) {
            dy = -dy;
        }
        d = (dx > dy) ? dx : dy; /* шаги по сетке (Чебышёв) */
        if (best < 0 || d < best) {
            best = d;
        }
    }
    return best;
}

void wah_snd_event_note(EmuSndState *st, int ev)
{
    if (st == NULL || ev <= WAH_SND_NONE || ev >= EMU_SND_EV_SLOTS) {
        return;
    }
    st->events[ev]++;
    st->log[st->log_pos] = (uint8_t)ev;
    st->log_pos = (st->log_pos + 1) % EMU_SND_LOG;
    if (st->log_n < EMU_SND_LOG) {
        st->log_n++;
    }
}

void wah_snd_map_init(EmuSndState *st, const Emu *e)
{
    if (st == NULL) {
        return;
    }
    memset(st, 0, sizeof(*st));
    st->ping_dist = -1;
    if (e != NULL) {
        st->prev_shots = e->battle.shots;
        st->prev_hits = e->battle.shot_hits;
        st->prev_kills = e->battle.kills;
        st->prev_overheats = e->battle.overheats;
        st->prev_doors = (uint32_t)snd_closed_doors(e);
        st->prev_waves = e->mission.waves_started;
        st->prev_mob_hits = e->battle.mob_hits;
        st->prev_stepping = e->walk.stepping;
        st->prev_splash = (uint8_t)(e->splash_active ? 1 : 0);
        st->ping_dist = wah_snd_nearest_stealer(e);
    }
}

int wah_snd_map_poll(EmuSndState *st, const Emu *e, double dt_ms)
{
    int ev = WAH_SND_NONE;
    int dist;
    int doors;
    uint32_t mask;
    int b;

    if (st == NULL || e == NULL) {
        return WAH_SND_NONE;
    }
    /* T-0092: высадка — заставка «ВЫСАДКА» (splash) вне карты: на старте
     * космос (hulkfx_29), с фазы 2 (EMU_SPLASH_PHASE2_MS) — приземление/сопла
     * (hulkfx_39, затухающий). Одно событие за кадр. */
    if (!e->map_active) {
        if (e->splash_active) {
            double el = e->now_ms - e->splash_start_ms;
            if (!st->prev_splash) {
                st->splash_landed = 0;
                ev = WAH_SND_SPACE;
            } else if (!st->splash_landed && el >= EMU_SPLASH_PHASE2_MS) {
                st->splash_landed = 1;
                ev = WAH_SND_LANDING;
            }
            st->prev_splash = 1;
            if (ev != WAH_SND_NONE) {
                wah_snd_event_note(st, ev);
            }
            return ev;
        }
        st->prev_splash = 0;
        return WAH_SND_NONE;
    }
    if (dt_ms < 0.0) {
        dt_ms = 0.0;
    }

    /* Кандидаты этого кадра копятся в маске: выстрел и попадание (или перегрев)
     * могут случиться в одном тике — второй уйдёт следующим кадром. */
    mask = st->pending;
    st->pending = 0u;
    if (e->battle.kills > st->prev_kills) {
        mask |= 1u << WAH_SND_SCREAM;
    }
    if (e->mission.waves_started > st->prev_waves) {
        /* T-0092: волна — плашка/варнинг hulkfx_16 + рык ксеносов (по кругу). */
        mask |= 1u << WAH_SND_WARNING;
        mask |= 1u << (st->growl_phase ? WAH_SND_GROWL_B : WAH_SND_GROWL_A);
        st->growl_phase ^= 1u;
    }
    if (e->battle.mob_hits > st->prev_mob_hits) {
        mask |= 1u << WAH_SND_MELEE;
    }
    if (e->battle.shots > st->prev_shots) {
        mask |= 1u << WAH_SND_SHOT;
    }
    if (e->battle.shot_hits > st->prev_hits) {
        mask |= 1u << WAH_SND_HIT;
    }
    if (e->battle.overheats > st->prev_overheats) {
        mask |= 1u << WAH_SND_OVERHEAT;
    }
    doors = snd_closed_doors(e);
    if ((uint32_t)doors > st->prev_doors) {
        mask |= 1u << WAH_SND_DOOR_CLOSE;
    } else if ((uint32_t)doors < st->prev_doors) {
        mask |= 1u << WAH_SND_DOOR_OPEN;
    }
    if (e->walk.stepping && !st->prev_stepping) {
        mask |= 1u << (st->step_phase ? WAH_SND_STEP_R : WAH_SND_STEP_L);
        st->step_phase ^= 1u;
    }

    /* Писк радара: интервал 1.2 с -> 0.15 с по дистанции до ближайшего
     * генокрада (TZ_V6 §T-0086). Нет генокрадов — таймер стоит. */
    dist = wah_snd_nearest_stealer(e);
    st->ping_dist = dist;
    if (dist >= 0) {
        double iv = wah_snd_ping_interval_ms(dist);
        st->ping_interval_ms = iv;
        st->ping_ms += dt_ms;
        if (st->ping_ms >= iv && mask == 0u) {
            mask |= 1u << WAH_SND_PING;
            st->ping_ms = 0.0;
            st->pings++;
        }
    } else {
        st->ping_interval_ms = 0.0;
        st->ping_ms = 0.0;
    }

    for (b = WAH_SND_PING; b < EMU_SND_EV_SLOTS; b++) {
        if ((mask & (1u << b)) != 0u) {
            ev = b;
            mask &= ~(1u << b);
            break;
        }
    }
    st->pending = mask;
    if (ev != WAH_SND_NONE) {
        wah_snd_event_note(st, ev);
    }
    st->prev_shots = e->battle.shots;
    st->prev_hits = e->battle.shot_hits;
    st->prev_kills = e->battle.kills;
    st->prev_overheats = e->battle.overheats;
    st->prev_doors = (uint32_t)snd_closed_doors(e);
    st->prev_waves = e->mission.waves_started;
    st->prev_mob_hits = e->battle.mob_hits;
    st->prev_stepping = e->walk.stepping;
    return ev;
}
