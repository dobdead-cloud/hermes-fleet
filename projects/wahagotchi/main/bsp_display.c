/* ST7789 240x240 на SPI3 (80 МГц, RGB565, инверсия) + PWM-подсветка LEDC.
 * Вывод кадра 240x240 из PSRAM полосами по 16 строк через DMA-буфер. */
#include "bsp_wah.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define WAH_PIN_LCD_MOSI 10
#define WAH_PIN_LCD_SCLK 9
#define WAH_PIN_LCD_DC 8
#define WAH_PIN_LCD_CS 14
#define WAH_PIN_LCD_RST 18
#define WAH_PIN_LCD_BL 13

#define WAH_W 240
#define WAH_H 240
#define WAH_BAND_LINES 16

static const char *TAG = "bsp_display";
static esp_lcd_panel_io_handle_t s_io;
static esp_lcd_panel_handle_t s_panel;
static SemaphoreHandle_t s_trans_done;
static uint16_t *s_band;
static bool s_color_busy;

static bool IRAM_ATTR on_color_done(esp_lcd_panel_io_handle_t io,
                                    esp_lcd_panel_io_event_data_t *edata, void *user_ctx)
{
    BaseType_t hp = pdFALSE;
    (void)io;
    (void)edata;
    (void)user_ctx;
    xSemaphoreGiveFromISR(s_trans_done, &hp);
    return hp == pdTRUE;
}

void bsp_display_init(void)
{
    spi_bus_config_t buscfg;
    esp_lcd_panel_io_spi_config_t io_cfg;
    esp_lcd_panel_io_callbacks_t cbs;
    esp_lcd_panel_dev_config_t panel_cfg;

    memset(&buscfg, 0, sizeof(buscfg));
    buscfg.mosi_io_num = WAH_PIN_LCD_MOSI;
    buscfg.miso_io_num = -1;
    buscfg.sclk_io_num = WAH_PIN_LCD_SCLK;
    buscfg.quadwp_io_num = -1;
    buscfg.quadhd_io_num = -1;
    buscfg.max_transfer_sz = WAH_W * WAH_BAND_LINES * 2;
    ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &buscfg, SPI_DMA_CH_AUTO));

    memset(&io_cfg, 0, sizeof(io_cfg));
    io_cfg.cs_gpio_num = WAH_PIN_LCD_CS;
    io_cfg.dc_gpio_num = WAH_PIN_LCD_DC;
    io_cfg.spi_mode = 3;
    io_cfg.pclk_hz = 80 * 1000 * 1000;
    io_cfg.trans_queue_depth = 4;
    io_cfg.lcd_cmd_bits = 8;
    io_cfg.lcd_param_bits = 8;
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI3_HOST, &io_cfg, &s_io));

    s_trans_done = xSemaphoreCreateBinary();
    s_band = (uint16_t *)heap_caps_malloc(WAH_W * WAH_BAND_LINES * 2,
                                          MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (s_trans_done == NULL || s_band == NULL) {
        ESP_LOGE(TAG, "нет памяти под DMA-буфер экрана");
        return;
    }
    cbs.on_color_trans_done = on_color_done;
    ESP_ERROR_CHECK(esp_lcd_panel_io_register_event_callbacks(s_io, &cbs, NULL));

    memset(&panel_cfg, 0, sizeof(panel_cfg));
    panel_cfg.reset_gpio_num = WAH_PIN_LCD_RST;
    panel_cfg.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
    panel_cfg.bits_per_pixel = 16;
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(s_io, &panel_cfg, &s_panel));

    ESP_ERROR_CHECK(esp_lcd_panel_reset(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(s_panel));
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(s_panel, false));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(s_panel, false, false));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(s_panel, true));
    ESP_ERROR_CHECK(esp_lcd_panel_set_gap(s_panel, 0, 0));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(s_panel, true));

    /* PWM-подсветка: LEDC 1 кГц, 10 бит. */
    {
        ledc_timer_config_t tcfg;
        ledc_channel_config_t ccfg;
        memset(&tcfg, 0, sizeof(tcfg));
        tcfg.speed_mode = LEDC_LOW_SPEED_MODE;
        tcfg.duty_resolution = LEDC_TIMER_10_BIT;
        tcfg.timer_num = LEDC_TIMER_0;
        tcfg.freq_hz = 1000;
        tcfg.clk_cfg = LEDC_AUTO_CLK;
        ESP_ERROR_CHECK(ledc_timer_config(&tcfg));
        memset(&ccfg, 0, sizeof(ccfg));
        ccfg.gpio_num = WAH_PIN_LCD_BL;
        ccfg.speed_mode = LEDC_LOW_SPEED_MODE;
        ccfg.channel = LEDC_CHANNEL_0;
        ccfg.intr_type = LEDC_INTR_DISABLE;
        ccfg.timer_sel = LEDC_TIMER_0;
        ccfg.duty = 0;
        ccfg.hpoint = 0;
        ESP_ERROR_CHECK(ledc_channel_config(&ccfg));
    }
    bsp_backlight_set(100);
    ESP_LOGI(TAG, "ST7789 240x240 SPI3 80MHz ok (MOSI=%d SCLK=%d DC=%d CS=%d RST=%d BL=%d)",
             WAH_PIN_LCD_MOSI, WAH_PIN_LCD_SCLK, WAH_PIN_LCD_DC, WAH_PIN_LCD_CS,
             WAH_PIN_LCD_RST, WAH_PIN_LCD_BL);
}

void bsp_backlight_set(int percent)
{
    uint32_t duty;
    if (percent < 0) {
        percent = 0;
    }
    if (percent > 100) {
        percent = 100;
    }
    duty = (uint32_t)(1023 * percent / 100);
    (void)ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    (void)ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void bsp_display_flush(const uint16_t *fb)
{
    int y;

    if (s_panel == NULL || s_band == NULL || s_trans_done == NULL) {
        return;
    }
    for (y = 0; y < WAH_H; y += WAH_BAND_LINES) {
        int lines = WAH_BAND_LINES;
        if (y + lines > WAH_H) {
            lines = WAH_H - y;
        }
        memcpy(s_band, fb + (size_t)y * WAH_W, (size_t)lines * WAH_W * sizeof(uint16_t));
        s_color_busy = true;
        ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(s_panel, 0, y, WAH_W, y + lines, s_band));
        if (xSemaphoreTake(s_trans_done, pdMS_TO_TICKS(100)) != pdTRUE) {
            ESP_LOGW(TAG, "таймаут DMA полосы y=%d", y);
            break;
        }
        s_color_busy = false;
    }
}
