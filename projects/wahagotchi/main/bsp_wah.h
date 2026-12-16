#ifndef WAH_BSP_H
#define WAH_BSP_H

#include <stdint.h>
#include <stddef.h>

/* BSP платы xingzhi-cube-1.54tft-wifi (SPEC.md §2, этап 4).
 * Пины — по config.h апстрима xiaozhi-esp32 (сверено на VM):
 *   ST7789: MOSI=10, SCLK=9, DC=8, CS=14, RST=18, BL=13 (PWM)
 *   кнопки: BOOT=0, VOL+=40, VOL-=39 (active low, pull-up)
 *   I2S динамик: DOUT=7, BCLK=15, LRCK=16 (24 кГц, mono)
 *   батарея: статус зарядки GPIO38, уровень — ADC2 channel 6
 */

void bsp_nvs_init(void);                 /* NVS + VFS /wah/save (два слота, CRC) */
void bsp_vfs_register(void);

void bsp_display_init(void);
void bsp_display_flush(const uint16_t *fb);  /* кадр 240x240 RGB565 */
void bsp_backlight_set(int percent);          /* 0..100, 0 = выключен */

void bsp_buttons_init(void);
typedef void (*bsp_button_cb_t)(void *ctx, int button, int down);
void bsp_buttons_set_cb(bsp_button_cb_t cb, void *ctx);
void bsp_buttons_poll(void);

void bsp_sound_init(void);
void bsp_sound_play(int event);          /* событие WAH_SND_* (sound.h) */

void bsp_power_init(void);
int bsp_battery_percent(void);
/* Глубокий сон: пробуждение любой из трёх кнопок (active low). */
void bsp_enter_deep_sleep(void);
int bsp_is_charging(void);

#endif /* WAH_BSP_H */
