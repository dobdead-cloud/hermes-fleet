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
    /* T-0086: сэмпловые события игрового слоя из Space Hulk 3DO
     * (HULKFX.FRM / MUSIC.FF, 24 кГц, ресемпл из 11 025 / 44 100). PING и CLICK
     * тоже переведены на сэмплы; DOZOR..LOW остаются синтезными джинглами. */
    WAH_SND_SHOT = 9,     /* выстрел (болтер) */
    WAH_SND_HIT = 10,     /* попадание */
    WAH_SND_SCREAM = 11,  /* вопль/смерть генокрада */
    WAH_SND_SIREN = 12,   /* сирена волны */
    WAH_SND_STEP = 13,    /* шаг по металлу */
    WAH_SND_DOOR = 14,    /* гермодверь */
    WAH_SND_OVERHEAT = 15,/* перегрев ствола */
    WAH_SND_MUSIC = 16,   /* фоновая дорожка (хор/орган), петлёй */
    WAH_SND_COUNT = 17
};

#define WAH_SND_RATE 24000
#define WAH_SND_MAX_SAMPLES (WAH_SND_RATE * 3 / 2) /* максимум 1.5 с на событие */

/* T-0086: писк радара в карте — интервал по дистанции до ближайшего
 * генокрада (тайлы): 1.2 с далеко -> 0.15 с вплотную. */
#define WAH_SND_PING_MS_NEAR 150.0
#define WAH_SND_PING_MS_FAR 1200.0
#define WAH_SND_PING_DIST_NEAR 1
#define WAH_SND_PING_DIST_FAR 12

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

/* T-0086: сэмплы 3DO. Длина сэмпла события в сэмплах при sample_rate (0 — нет
 * сэмпла, событие синтезное); интервал писка радара по дистанции (тайлы,
 * 1 -> 150 мс, 12+ -> 1200 мс, -1 -> 0); фоновая дорожка петлёй (pos — курсор). */
int wah_snd_sample_len(int ev, int sample_rate);
uint32_t wah_snd_sample_bytes(void); /* суммарный размер встроенных сэмплов, Б */
int wah_snd_sample_count(void);       /* число встроенных сэмплов */
double wah_snd_ping_interval_ms(int dist_tiles);
/* T-0091: две фоновые дорожки — 0: TRACK03 (титул), 1: TRACK16 (вторая тема:
 * высадка/итоги). wah_snd_music_track_for_state выбирает дорожку по состоянию
 * игры (-1 — без музыки). */
#define WAH_SND_MUSIC_TRACKS 2
#define WAH_SND_MUSIC_TITLE 0
#define WAH_SND_MUSIC_SECOND 1
int wah_snd_music_track_for_state(uint8_t state);
int wah_snd_music_len(int track, int sample_rate);
int wah_snd_render_music(int track, int16_t *out, int max_samples, int sample_rate, uint32_t *pos);

/* T-0086: трекер звуковых событий карты (WahSndMapPoll ниже). st живёт в Emu
 * (EmuSndState, emu.h). poll возвращает одно событие за кадр (или NONE) и
 * копит счётчики/лог в st; dt_ms — реальные мс кадра. */
void wah_snd_map_init(EmuSndState *st, const Emu *e);
int wah_snd_map_poll(EmuSndState *st, const Emu *e, double dt_ms);
/* Записать событие в счётчики/лог трекера (напр. CLICK по нажатию кнопки). */
void wah_snd_event_note(EmuSndState *st, int ev);
/* Дистанция (Чебышёв, тайлы) до ближайшего живого генокрада, -1 — нет. */
int wah_snd_nearest_stealer(const Emu *e);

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
