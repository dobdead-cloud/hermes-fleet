#include "sound.h"

#include <string.h>

void wah_snd_init(WahSndTracker *st, const Emu *e)
{
    if (st == NULL) {
        return;
    }
    memset(st, 0, sizeof(*st));
    if (e != NULL) {
        st->last_state = e->g.state;
        st->blips_spawned = (int)e->g.mission.blips_spawned;
        st->blips_dodged = (int)e->g.mission.blips_dodged;
        st->ambushes = (int)e->g.mission.ambushes;
        st->black_rage = e->g.fighter.flag_black_rage ? 1 : 0;
        st->dc_seen = e->dc_seen ? 1 : 0;
    }
}

int wah_snd_poll(WahSndTracker *st, const Emu *e)
{
    int ev = WAH_SND_NONE;
    uint8_t state;
    int spawned, dodged, ambushes, rage;

    if (st == NULL || e == NULL) {
        return WAH_SND_NONE;
    }
    state = e->g.state;
    spawned = (int)e->g.mission.blips_spawned;
    dodged = (int)e->g.mission.blips_dodged;
    ambushes = (int)e->g.mission.ambushes;
    rage = e->g.fighter.flag_black_rage ? 1 : 0;

    if (rage && !st->black_rage) {
        ev = WAH_SND_RAGE;
    } else if ((state == ST_AMBUSH && st->last_state != ST_AMBUSH) ||
               ambushes > st->ambushes) {
        ev = WAH_SND_AMBUSH;
    } else if (state == ST_RADAR && spawned > st->blips_spawned) {
        ev = WAH_SND_PING;
    } else if (dodged > st->blips_dodged) {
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
    st->blips_dodged = dodged;
    st->ambushes = ambushes;
    st->black_rage = rage;
    st->dc_seen = e->dc_seen ? 1 : 0;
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

int wah_snd_render(int ev, int16_t *out, int max_samples, int sample_rate)
{
    int pos = 0;

    if (out == NULL || max_samples <= 0 || sample_rate <= 0) {
        return 0;
    }
    switch (ev) {
    case WAH_SND_PING:
        pos = render_tone(out, pos, max_samples, sample_rate, 1250.0, 1250.0, 70, 5200.0);
        break;
    case WAH_SND_DOZOR:
        pos = render_tone(out, pos, max_samples, sample_rate, 880.0, 880.0, 60, 5200.0);
        pos = render_silence(out, pos, max_samples, sample_rate, 15);
        pos = render_tone(out, pos, max_samples, sample_rate, 1320.0, 1320.0, 90, 5200.0);
        break;
    case WAH_SND_AMBUSH:
        pos = render_tone(out, pos, max_samples, sample_rate, 1800.0, 520.0, 300, 5600.0);
        pos = render_silence(out, pos, max_samples, sample_rate, 40);
        pos = render_tone(out, pos, max_samples, sample_rate, 1800.0, 520.0, 300, 5600.0);
        break;
    case WAH_SND_CLICK:
        pos = render_tone(out, pos, max_samples, sample_rate, 620.0, 620.0, 25, 4200.0);
        break;
    case WAH_SND_RESULT:
        pos = render_tone(out, pos, max_samples, sample_rate, 660.0, 660.0, 80, 5200.0);
        pos = render_tone(out, pos, max_samples, sample_rate, 880.0, 880.0, 120, 5200.0);
        break;
    case WAH_SND_DEATH:
        pos = render_tone(out, pos, max_samples, sample_rate, 330.0, 180.0, 500, 5400.0);
        break;
    case WAH_SND_RAGE:
        pos = render_tone(out, pos, max_samples, sample_rate, 440.0, 440.0, 150, 5400.0);
        pos = render_tone(out, pos, max_samples, sample_rate, 330.0, 330.0, 150, 5400.0);
        pos = render_tone(out, pos, max_samples, sample_rate, 220.0, 220.0, 350, 5400.0);
        break;
    case WAH_SND_LOW:
        pos = render_tone(out, pos, max_samples, sample_rate, 110.0, 110.0, 300, 5000.0);
        break;
    default:
        break;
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
