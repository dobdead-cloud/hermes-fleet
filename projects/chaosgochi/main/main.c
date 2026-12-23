/* Chaosgochi — точка входа прошивки ESP32-S3 (плата xingzhi-cube-1.54tft-wifi).
 * Этап 5 SPEC §15: BSP (ST7789 240×240, 3 кнопки, I2S 24 кГц, NVS), ассеты
 * из раздела flash "assets" через mmap, ядро C99 и общий emu_main без SDL.
 * Время: epoch в сейве NVS + оффлайн-докат при загрузке; RTC нет. */
#include "bsp_cgo.h"
#include "emu.h"

#include <string.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define CGO_FB_W 240
#define CGO_FB_H 240
#define CGO_ASSET_SIZE_OFF 76

static const char *TAG = "chaosgochi";
static Emu *s_emu;
static EmuAssets s_assets;
static uint16_t *s_fb;

static uint32_t rd32le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static void on_button(void *ctx, int button, int down)
{
    Emu *e = (Emu *)ctx;
    if (down) {
        emu_press(e, button);
    } else {
        emu_release(e, button);
    }
}

static void on_sfx(void *ctx, int idx)
{
    (void)ctx;
    bsp_sound_play(idx);
}

static int map_assets(void)
{
    const esp_partition_t *part;
    const void *map = NULL;
    esp_partition_mmap_handle_t handle;
    uint32_t total;

    part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                    (esp_partition_subtype_t)0x40, "assets");
    if (part == NULL) {
        ESP_LOGE(TAG, "раздел assets не найден (partitions.csv?)");
        return -1;
    }
    if (esp_partition_mmap(part, 0, part->size, ESP_PARTITION_MMAP_DATA, &map, &handle) != ESP_OK) {
        ESP_LOGE(TAG, "mmap assets не удался");
        return -1;
    }
    if (map == NULL || part->size < 128) {
        ESP_LOGE(TAG, "пустой раздел assets");
        return -1;
    }
    if (memcmp(map, "CGAS", 4) != 0 || ((const uint8_t *)map)[4] != 2) {
        ESP_LOGE(TAG, "assets не CGAS v2");
        return -1;
    }
    total = rd32le((const uint8_t *)map + CGO_ASSET_SIZE_OFF);
    if (total > part->size) {
        ESP_LOGE(TAG, "assets.bin %u Б больше раздела %u Б", (unsigned)total,
                 (unsigned)part->size);
        return -1;
    }
    if (emu_assets_load_mem(&s_assets, (const uint8_t *)map, total) != 0) {
        ESP_LOGE(TAG, "emu_assets_load_mem не удался");
        return -1;
    }
    ESP_LOGI(TAG, "assets: %u Б (раздел %u Б), %d групп CGFA", (unsigned)total,
             (unsigned)part->size, s_assets.gcount);
    return 0;
}

static int backlight_from_game(const Emu *e)
{
    int b = e->g.prog.brightness;
    int pct;

    if (b <= 0) {
        b = 128;
    }
    pct = b * 100 / 200;
    if (pct < 20) {
        pct = 20;
    }
    if (pct > 100) {
        pct = 100;
    }
    return pct;
}

void app_main(void)
{
    int64_t prev_us;
    int64_t sleep_since_us = 0;
    int64_t batt_log_us = 0;
    int sleeping = 0;
    uint32_t seed;

    bsp_nvs_init();
    bsp_display_init();
    bsp_buttons_init();
    bsp_sound_init();
    bsp_power_init();

    if (map_assets() != 0) {
        ESP_LOGE(TAG, "без ассетов экран не нарисовать — стоп");
        return;
    }

    s_fb = (uint16_t *)heap_caps_malloc((size_t)CGO_FB_W * CGO_FB_H * sizeof(uint16_t),
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    s_emu = (Emu *)heap_caps_calloc(1, sizeof(Emu), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (s_fb == NULL || s_emu == NULL) {
        ESP_LOGE(TAG, "нет PSRAM под кадр/состояние");
        return;
    }

    seed = esp_random();
    if (seed == 0) {
        seed = 0x4242u;
    }
    emu_init(s_emu, seed, "/cgo/save", 0, 0, NULL, 1.0f);
    s_emu->assets = s_assets;
    s_emu->sfx_hook = on_sfx;
    s_emu->sfx_ctx = NULL;
    s_emu->sound_on = 1;
    s_emu->muted = 0;
    bsp_sound_set_assets(&s_emu->assets);
    bsp_buttons_set_cb(on_button, s_emu);

    ESP_LOGI(TAG, "Chaosgochi fw stage5: ранг %d, XP %u, Хаос %u/100, HP %u/100",
             cgo_hero_rank(&s_emu->g), (unsigned)s_emu->g.hero.xp,
             (unsigned)s_emu->g.hero.chaos, (unsigned)s_emu->g.hero.hp);

    prev_us = esp_timer_get_time();
    batt_log_us = prev_us;
    for (;;) {
        int64_t now_us, spent_us;
        uint32_t dt_ms;
        int bl;

        bsp_buttons_poll();
        now_us = esp_timer_get_time();
        dt_ms = (uint32_t)((now_us - prev_us) / 1000);
        prev_us = now_us;
        if (dt_ms < 1u) {
            dt_ms = 1u;
        }
        if (dt_ms > 100u) {
            dt_ms = 100u;
        }

        emu_update(s_emu, dt_ms);
        emu_render(s_emu, s_fb);
        bsp_display_flush(s_fb);

        /* Подсветка: яркость из Когитатора (64/128/200), сон = 0. */
        if (s_emu->screen == EMU_SCR_SLEEP) {
            bl = 0;
            if (!sleeping) {
                sleeping = 1;
                sleep_since_us = now_us;
            }
        } else {
            bl = backlight_from_game(s_emu);
            sleeping = 0;
            sleep_since_us = 0;
        }
        bsp_backlight_set(bl);

        /* В сне: сейв и глубокий сон через 3 с; будит нажатие любой кнопки. */
        if (sleeping && (now_us - sleep_since_us) >= 3000000) {
            (void)emu_save(s_emu);
            ESP_LOGI(TAG, "сон: сейв сохранён, уходим в глубокий сон");
            bsp_enter_deep_sleep();
        }

        if (now_us - batt_log_us >= 30000000) {
            batt_log_us = now_us;
            ESP_LOGI(TAG, "батарея %d%%, зарядка %d, экран %d",
                     bsp_battery_percent(), bsp_is_charging(), (int)s_emu->screen);
        }

        /* 30 FPS: держим кадр ~33 мс. */
        spent_us = esp_timer_get_time() - now_us;
        if (spent_us < 33000) {
            uint32_t wait_ms = (uint32_t)((33000 - spent_us + 999) / 1000);
            vTaskDelay(pdMS_TO_TICKS(wait_ms));
        }
    }
}
