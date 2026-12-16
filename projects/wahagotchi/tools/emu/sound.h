#ifndef WAH_EMU_SOUND_H
#define WAH_EMU_SOUND_H

#include <stdint.h>
#include <stdio.h>

#include "emu.h"

/* Звуковой слой «Вахагочи» (этап 4): отслеживание событий по состоянию
 * эмулятора/ядра и синтез коротких квадратных джинглов. Общий для ПК-эмулятора,
 * Android-обёртки и прошивки ESP32 (через BSP I2S). */

enum {
    WAH_SND_NONE = 0,
    WAH_SND_PING = 1,    /* новый блип на радаре */
    WAH_SND_DOZOR = 2,   /* успешный дозор */
    WAH_SND_AMBUSH = 3,  /* засада (сирена) */
    WAH_SND_CLICK = 4,   /* перещёлк / переход */
    WAH_SND_RESULT = 5,  /* итоги зачистки */
    WAH_SND_DEATH = 6,   /* гибель */
    WAH_SND_RAGE = 7,    /* Чёрная Ярость / Рота Смерти */
    WAH_SND_LOW = 8,     /* мемориал / новый боец */
    WAH_SND_COUNT = 9
};

#define WAH_SND_RATE 24000
#define WAH_SND_MAX_SAMPLES (WAH_SND_RATE * 3 / 2) /* максимум 1.5 с на событие */

typedef struct {
    uint8_t last_state;
    int blips_spawned;
    int blips_dodged;
    int ambushes;
    int black_rage;
    int dc_seen;
    int events[WAH_SND_COUNT];
} WahSndTracker;

/* Сброс трекера по текущему состоянию (без звука на старте). */
void wah_snd_init(WahSndTracker *st, const Emu *e);

/* Один вызов на кадр после emu_update: вернуть событие (WAH_SND_*) или NONE.
 * Счётчики событий в st->events[ev] накапливаются. */
int wah_snd_poll(WahSndTracker *st, const Emu *e);

/* Имя события для логов/отчётов. */
const char *wah_snd_name(int ev);

/* Синтез события в PCM S16 mono: вернуть число сэмплов (<= max_samples).
 * Партитуры (нотные последовательности) — assets/audio/{jingles,sfx}.json,
 * сгенерированы в tools/emu/scores_generated.h. */
int wah_snd_render(int ev, int16_t *out, int max_samples, int sample_rate);
int wah_snd_render_sfx(int idx, int16_t *out, int max_samples, int sample_rate);
const char *wah_snd_score_name(int score);

/* Запись WAV (S16 mono) — для самотеста и проверки «звук играет» без железа. */
typedef struct {
    FILE *fp;
    uint32_t samples;
    int sample_rate;
} WahSndWav;

int wah_snd_wav_open(WahSndWav *w, const char *path, int sample_rate);
void wah_snd_wav_append(WahSndWav *w, const int16_t *pcm, int n);
void wah_snd_wav_close(WahSndWav *w);

#endif /* WAH_EMU_SOUND_H */
