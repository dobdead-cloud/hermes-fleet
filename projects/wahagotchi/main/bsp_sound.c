/* Звук: I2S simplex TX (DOUT=7, BCLK=15, LRCK=16), 24 кГц, mono S16.
 * Короткие джинглы синтезирует общий sound.c (тот же, что в эмуляторе);
 * проигрывание — в отдельной задаче, главный цикл только кладёт событие в очередь. */
#include "bsp_wah.h"

#include <string.h>

#include "driver/i2s_std.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sound.h"

#define WAH_PIN_SPK_DOUT 7
#define WAH_PIN_SPK_BCLK 15
#define WAH_PIN_SPK_LRCK 16

static const char *TAG = "bsp_sound";
static i2s_chan_handle_t s_tx;
static QueueHandle_t s_q;

static void sound_task(void *arg)
{
    int16_t *pcm;
    int ev;

    (void)arg;
    pcm = (int16_t *)heap_caps_malloc(WAH_SND_MAX_SAMPLES * sizeof(int16_t),
                                      MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (pcm == NULL) {
        ESP_LOGE(TAG, "нет PSRAM под PCM-буфер");
        vTaskDelete(NULL);
        return;
    }
    for (;;) {
        if (xQueueReceive(s_q, &ev, portMAX_DELAY) == pdTRUE) {
            int n = wah_snd_render(ev, pcm, WAH_SND_MAX_SAMPLES, WAH_SND_RATE);
            if (n > 0) {
                size_t written = 0;
                (void)i2s_channel_write(s_tx, pcm, (size_t)n * sizeof(int16_t), &written,
                                        pdMS_TO_TICKS(1000));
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
    std_cfg.clk_cfg = (i2s_std_clk_config_t)I2S_STD_CLK_DEFAULT_CONFIG(WAH_SND_RATE);
    std_cfg.slot_cfg = (i2s_std_slot_config_t)I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(
        I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO);
    std_cfg.gpio_cfg.mclk = I2S_GPIO_UNUSED;
    std_cfg.gpio_cfg.bclk = (gpio_num_t)WAH_PIN_SPK_BCLK;
    std_cfg.gpio_cfg.ws = (gpio_num_t)WAH_PIN_SPK_LRCK;
    std_cfg.gpio_cfg.dout = (gpio_num_t)WAH_PIN_SPK_DOUT;
    std_cfg.gpio_cfg.din = I2S_GPIO_UNUSED;
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(s_tx, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(s_tx));

    s_q = xQueueCreate(8, sizeof(int));
    if (s_q == NULL) {
        ESP_LOGE(TAG, "нет очереди звука");
        return;
    }
    (void)xTaskCreate(sound_task, "wah_sound", 4096, NULL, 5, NULL);
    ESP_LOGI(TAG, "I2S TX 24000 Hz mono: DOUT=%d BCLK=%d LRCK=%d", WAH_PIN_SPK_DOUT,
             WAH_PIN_SPK_BCLK, WAH_PIN_SPK_LRCK);
}

void bsp_sound_play(int event)
{
    if (s_q == NULL || event <= WAH_SND_NONE || event >= WAH_SND_COUNT) {
        return;
    }
    (void)xQueueSend(s_q, &event, 0);
}
