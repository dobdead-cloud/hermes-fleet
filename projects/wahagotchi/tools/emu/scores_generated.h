/* Сгенерировано tools/art/gen_scores.py из assets/audio/jingles.json и sfx.json — не править. */
#ifndef WAH_SCORES_GENERATED_H
#define WAH_SCORES_GENERATED_H

typedef struct {
    int16_t f0;
    int16_t f1;
    uint16_t ms;
    uint16_t amp;
    uint16_t gap;
} WahScoreSeg;

static const WahScoreSeg WAH_SCORE_0[] = {
    { 1250, 1250, 70, 5200, 0 }
};
static const WahScoreSeg WAH_SCORE_1[] = {
    { 880, 880, 60, 5200, 15 },
    { 1320, 1320, 90, 5200, 0 }
};
static const WahScoreSeg WAH_SCORE_2[] = {
    { 1800, 520, 300, 5600, 40 },
    { 1800, 520, 300, 5600, 0 }
};
static const WahScoreSeg WAH_SCORE_3[] = {
    { 620, 620, 25, 4200, 0 }
};
static const WahScoreSeg WAH_SCORE_4[] = {
    { 660, 660, 80, 5200, 0 },
    { 880, 880, 120, 5200, 0 }
};
static const WahScoreSeg WAH_SCORE_5[] = {
    { 330, 180, 500, 5400, 0 }
};
static const WahScoreSeg WAH_SCORE_6[] = {
    { 440, 440, 150, 5400, 0 },
    { 330, 330, 150, 5400, 0 },
    { 220, 220, 350, 5400, 0 }
};
static const WahScoreSeg WAH_SCORE_7[] = {
    { 110, 110, 300, 5000, 0 }
};
static const WahScoreSeg WAH_SCORE_8[] = {
    { 700, 700, 20, 3600, 0 }
};
static const WahScoreSeg WAH_SCORE_9[] = {
    { 880, 880, 35, 4200, 10 },
    { 1175, 1175, 45, 4200, 0 }
};
static const WahScoreSeg WAH_SCORE_10[] = {
    { 520, 520, 35, 4200, 10 },
    { 390, 390, 45, 4200, 0 }
};
static const WahScoreSeg WAH_SCORE_11[] = {
    { 660, 660, 18, 3200, 0 }
};
static const WahScoreSeg WAH_SCORE_12[] = {
    { 440, 440, 18, 3200, 0 }
};
static const WahScoreSeg WAH_SCORE_13[] = {
    { 990, 990, 25, 3600, 10 },
    { 1480, 1480, 35, 3600, 0 }
};
static const WahScoreSeg WAH_SCORE_14[] = {
    { 440, 220, 180, 4000, 0 }
};
static const WahScoreSeg WAH_SCORE_15[] = {
    { 180, 180, 60, 4400, 15 },
    { 180, 180, 60, 4400, 0 }
};

#define WAH_SCORE_JINGLES 8
#define WAH_SCORE_SFX 8
#define WAH_SCORE_TOTAL 16
static const WahScoreSeg *const WAH_SCORES[WAH_SCORE_TOTAL] = {
    WAH_SCORE_0, WAH_SCORE_1, WAH_SCORE_2, WAH_SCORE_3, WAH_SCORE_4, WAH_SCORE_5, WAH_SCORE_6, WAH_SCORE_7, WAH_SCORE_8, WAH_SCORE_9, WAH_SCORE_10, WAH_SCORE_11, WAH_SCORE_12, WAH_SCORE_13, WAH_SCORE_14, WAH_SCORE_15
};
static const uint8_t WAH_SCORE_COUNTS[WAH_SCORE_TOTAL] = { 1, 2, 2, 1, 2, 1, 3, 1, 1, 2, 2, 1, 1, 2, 1, 2 };
static const char *const WAH_SCORE_NAMES[WAH_SCORE_TOTAL] = {
    "ping", "dozor", "ambush", "click", "result", "death", "rage", "low", "sfx_ui_click", "sfx_confirm", "sfx_cancel", "sfx_vol_up", "sfx_vol_down", "sfx_save", "sfx_sleep", "sfx_error"
};

#endif
