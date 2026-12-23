/* Звук: I2S simplex TX (DOUT=7, BCLK=15, LRCK=16), 24 кГц, mono S16.
 * PCM лежит в assets.bin (14 клипов, уже 24 кГц), он в mmap-области флеша.
 * Отдельная задача копирует клип кусками во внутренний буфер и отправляет в
 * I2S (флеш-mmap не DMA-память), главный цикл только кладёт индекс в очередь. */
#include "bsp_cgo.h"

#include <string.h>

#include "driver/i2s_std.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "emu.h"

#define CGO_PIN_SPK_DOUT 7
#define CGO_PIN_SPK_BCLK 15
#define CGO_PIN_SPK_LRCK 16
#define CGO_SND_RATE 24000
#define CGO_SND_CHUNK 1024 /* сэмплов int16 за раз */

static const char *TAG = "bsp_sound";
static i2s_chan_handle_t s_tx;
static QueueHandle_t s_q;
static const EmuAssets *s_assets;

static void sound_task(void *arg)
{
    int16_t *buf;
    int idx;

    (void)arg;
    buf = (int16_t *)heap_caps_malloc(CGO_SND_CHUNK * sizeof(int16_t),
                                      MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (buf == NULL) {
        ESP_LOGE(TAG, "нет внутренней памяти под PCM-буфер");
        vTaskDelete(NULL);
        return;
    }
    for (;;) {
        if (xQueueReceive(s_q, &idx, portMAX_DELAY) == pdTRUE) {
            uint32_t off, len, pos;
            if (s_assets == NULL || idx < 0 || idx >= 14) {
                continue;
            }
            off = s_assets->audio_off[idx];
            len = s_assets->audio_sizes[idx];
            if (off + len > s_assets->len || len < 2) {
                continue;
            }
            for (pos = 0; pos + 2 <= len; pos += CGO_SND_CHUNK * 2u) {
                uint32_t bytes = len - pos;
                size_t written = 0;
                if (bytes > CGO_SND_CHUNK * 2u) {
                    bytes = CGO_SND_CHUNK * 2u;
                }
                memcpy(buf, s_assets->blob + off + pos, bytes);
                (void)i2s_channel_write(s_tx, buf, bytes, &written, pdMS_TO_TICKS(1000));
            }
        }
    }
}

void bsp_sound_init(void)
{
    i2s_chan_config_t chan_cfg;
    i2s_std_config_t std_cfg;

    memset(&chan_cfg, 0, sizeof(chan_cfg));
    chan_cfg.id = I2S_NUM_0;
    chan_cfg.role = I2S_ROLE_MASTER;
    chan_cfg.dma_desc_num = 6;
    chan_cfg.dma_frame_num = 480;
    chan_cfg.auto_clear = true;
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &s_tx, NULL));

    memset(&std_cfg, 0, sizeof(std_cfg));
    std_cfg.clk_cfg = (i2s_std_clk_config_t)I2S_STD_CLK_DEFAULT_CONFIG(CGO_SND_RATE);
    std_cfg.slot_cfg = (i2s_std_slot_config_t)I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(
        I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO);
    std_cfg.gpio_cfg.mclk = I2S_GPIO_UNUSED;
    std_cfg.gpio_cfg.bclk = (gpio_num_t)CGO_PIN_SPK_BCLK;
    std_cfg.gpio_cfg.ws = (gpio_num_t)CGO_PIN_SPK_LRCK;
    std_cfg.gpio_cfg.dout = (gpio_num_t)CGO_PIN_SPK_DOUT;
    std_cfg.gpio_cfg.din = I2S_GPIO_UNUSED;
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(s_tx, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(s_tx));

    s_q = xQueueCreate(8, sizeof(int));
    if (s_q == NULL) {
        ESP_LOGE(TAG, "нет очереди звука");
        return;
    }
    (void)xTaskCreate(sound_task, "cgo_sound", 4096, NULL, 5, NULL);
    ESP_LOGI(TAG, "I2S TX %d Hz mono: DOUT=%d BCLK=%d LRCK=%d", CGO_SND_RATE,
             CGO_PIN_SPK_DOUT, CGO_PIN_SPK_BCLK, CGO_PIN_SPK_LRCK);
}

void bsp_sound_set_assets(const void *assets)
{
    s_assets = (const EmuAssets *)assets;
}

void bsp_sound_play(int asset_idx)
{
    if (s_q == NULL || asset_idx < 0 || asset_idx >= 14) {
        return;
    }
    (void)xQueueSend(s_q, &asset_idx, 0);
}
