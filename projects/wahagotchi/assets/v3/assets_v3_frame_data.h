#ifndef WAH_ASSETS_V3_FRAME_DATA_H
#define WAH_ASSETS_V3_FRAME_DATA_H

#include <stdint.h>

/* T-0110: рамка-когитатор (вариант A) для экрана миссии, 240x240 RGBA.
 * Сгенерировано tools/art/pack_frame.py из assets/ui/frame_gothic_a_240.png —
 * руками не править.
 *
 * Альфа в исходнике бинарная (0/255): окно 31..209 прозрачное, бордюр непрозрачный.
 * Палитра — 15 цветов RGB565 (медианное квантование), индекс 15 —
 * прозрачный. Пиксели 4bpp (240*240), сжаты RLE: пары (count 1..255, индекс),
 * развёртка построчно слева-направо. Вес в C: 22924 байт RLE + 32 байта палитры. */
#define WAH_FRAME_GOTHIC_A_W 240
#define WAH_FRAME_GOTHIC_A_H 240
#define WAH_FRAME_GOTHIC_A_TRANSPARENT 15
#define WAH_FRAME_GOTHIC_A_RLE_LEN 22924

typedef struct {
    uint16_t w;
    uint16_t h;
    uint8_t transparent;
    uint16_t rle_len;
    const uint16_t *palette; /* 16 цветов RGB565 */
    const uint8_t *rle;      /* пары (count, индекс 4bpp) */
} WahFrameImage;

extern const WahFrameImage wah_frame_gothic_a;
extern const uint16_t wah_frame_gothic_a_palette[16];
extern const uint8_t wah_frame_gothic_a_rle[22924];

#endif /* WAH_ASSETS_V3_FRAME_DATA_H */
