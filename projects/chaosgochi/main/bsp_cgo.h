#ifndef CGO_BSP_H
#define CGO_BSP_H

#include <stdint.h>
#include <stddef.h>

/* BSP платы xingzhi-cube-1.54tft-wifi (SPEC.md §2, этап 5).
 * Пины — те же, что в wahagotchi (сверены на VM):
 *   ST7789: MOSI=10, SCLK=9, DC=8, CS=14, RST=18, BL=13 (PWM)
 *   кнопки: BOOT=0, VOL+=40, VOL-=39 (active low, pull-up)
 *   I2S динамик: DOUT=7, BCLK=15, LRCK=16 (24 кГц, mono)
 *   батарея: статус зарядки GPIO38, уровень — ADC2 channel 6
 *   BT выключен (CONFIG_BT_ENABLED=n)
 */

void bsp_nvs_init(void);                 /* NVS + VFS /cgo/save (два слота) */
void bsp_vfs_register(void);

void bsp_display_init(void);
void bsp_display_flush(const uint16_t *fb);  /* кадр 240x240 RGB565 */
void bsp_backlight_set(int percent);          /* 0..100, 0 = выключен */

void bsp_buttons_init(void);
typedef void (*bsp_button_cb_t)(void *ctx, int button, int down);
void bsp_buttons_set_cb(bsp_button_cb_t cb, void *ctx);
void bsp_buttons_poll(void);

void bsp_sound_init(void);
void bsp_sound_set_assets(const void *assets); /* EmuAssets * (mmap в флеше) */
void bsp_sound_play(int asset_idx);            /* индекс звука 0..13 */

void bsp_power_init(void);
int bsp_battery_percent(void);
void bsp_enter_deep_sleep(void);
int bsp_is_charging(void);

#endif /* CGO_BSP_H */
