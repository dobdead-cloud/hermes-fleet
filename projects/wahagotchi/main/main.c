/* main/ — слой ESP-IDF «Вахагочи» (этап 4): BSP платы xingzhi-cube-1.54tft-wifi
 * + общий код этапа 3 (core/ и tools/emu/emu_core, emu_render, font6x8, sound).
 * Главный цикл 30 FPS: кнопки → emu_update → звук → emu_render → ST7789,
 * раз в секунду батарея/зарядка, раз в 5 с автосейв в NVS (/wah/save). */
#include <stdio.h>
#include <string.h>

#include "bsp_wah.h"
#include "emu.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sound.h"

static const char *TAG = "wahagotchi";
static volatile int64_t s_last_input_us;

static void wah_button_cb(void *ctx, int button, int down)
{
    Emu *e = (Emu *)ctx;
    if (e == NULL) {
        return;
    }
    s_last_input_us = esp_timer_get_time();
    if (down) {
        emu_button_down(e, button);
    } else {
        emu_button_up(e, button);
    }
}

void app_main(void)
{
    Emu *e;
    WahSndTracker snd;
    int64_t last_us;
    int64_t last_save_us;
    int64_t last_batt_us;
    int64_t last_fps_us;
    int64_t next_due_us;
    int64_t t0_us;
    int64_t sleep_since_us = 0;
    uint32_t fps_frames = 0;
    int batt_pct = 0;

    ESP_LOGI(TAG, "Wahagotchi ESP32-S3: старт BSP (плата xingzhi-cube-1.54tft-wifi)");
    ESP_LOGI(TAG, "RAM internal free=%u total=%u, PSRAM free=%u",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_total_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));

    bsp_nvs_init();
    bsp_display_init();
    bsp_buttons_init();
    bsp_sound_init();
    bsp_power_init();

    /* Кадр 240x240x2 = 115 КБ — в PSRAM, внутренняя RAM остаётся под BSP/стек. */
    e = (Emu *)heap_caps_calloc(1, sizeof(Emu), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (e == NULL) {
        ESP_LOGE(TAG, "нет PSRAM под Emu (%u байт)", (unsigned)sizeof(Emu));
        return;
    }
    emu_init(e, 20261216u, "/wah/save", 0);
    e->g.progress.timeScale = 1; /* 1x: 1 игровая минута = 1 реальная (SPEC §10.7) */
    batt_pct = bsp_battery_percent();
    bsp_buttons_set_cb(wah_button_cb, e);
    wah_snd_init(&snd, e);

    t0_us = esp_timer_get_time();
    s_last_input_us = t0_us;
    last_us = t0_us;
    last_save_us = t0_us;
    last_batt_us = t0_us;
    last_fps_us = t0_us;
    next_due_us = t0_us + 33333;
    ESP_LOGI(TAG, "Emu в PSRAM: %u байт, состояние=%u, сейв=%s", (unsigned)sizeof(Emu),
             (unsigned)e->g.state, e->had_save ? "есть" : "нет");
    if (e->g.marine.name[0] != '\0') {
        ESP_LOGI(TAG, "боец: %s, ступень=%u, уровень=%u, эпоха=%u",
                 e->g.marine.name, (unsigned)e->g.marine.rank,
                 (unsigned)e->g.marine.level, (unsigned)e->epoch);
    }

    for (;;) {
        int64_t now_us = esp_timer_get_time();
        double dt = (double)(now_us - last_us) / 1000.0;
        int ev;
        int64_t rem;

        last_us = now_us;
        if (dt < 0.0) {
            dt = 0.0;
        }
        if (dt > 100.0) {
            dt = 100.0;
        }

        bsp_buttons_poll();
        emu_update(e, dt);
        ev = wah_snd_poll(&snd, e);
        /* T-0086/T-0092: карта кампании — свои события (выстрел/попадание/вопль/
         * варнинг/дверь open-close/шаг L-R/перегрев/писк радара 3DO-сэмплами);
         * вне карты poll отдаёт только высадку (космос/приземление); радар T-0079 —
         * прежний poll. */
        {
            int mev = wah_snd_map_poll(&e->snd, e, dt);
            if (mev != WAH_SND_NONE) {
                ev = mev;
            }
        }
        if (ev != WAH_SND_NONE) {
            bsp_sound_play(ev);
        }
        emu_render(e);
        bsp_display_flush(e->fb);

        now_us = esp_timer_get_time();
        if (now_us - last_batt_us >= 1000000) {
            last_batt_us = now_us;
            batt_pct = bsp_battery_percent();
        }
        if (now_us - last_save_us >= 5000000) {
            last_save_us = now_us;
            (void)emu_save(e);
        }
        /* ST_SLEEP — экран и подсветка выключены, тик стоит; будит любая кнопка.
         * Сон экрана (SPEC §4.3): через 30 с без нажатий подсветка 10 %,
         * тик и радар не останавливаются; нажатие возвращает 100 %. */
        if (e->g.state == ST_SLEEP) {
            bsp_backlight_set(0);
            if (sleep_since_us == 0) {
                sleep_since_us = now_us;
            }
            if (now_us - sleep_since_us >= 3000000) {
                (void)emu_save(e);
                ESP_LOGI(TAG, "ST_SLEEP -> глубокий сон (пауза, сейв в NVS)");
                bsp_enter_deep_sleep();
            }
        } else {
            sleep_since_us = 0;
            if (e->g.state != ST_BOOT &&
                now_us - s_last_input_us >= 30000000) {
                bsp_backlight_set(10);
            } else {
                bsp_backlight_set(100);
            }
        }

        fps_frames++;
        if (now_us - last_fps_us >= 5000000) {
            ESP_LOGI(TAG, "fps=%.2f (%u кадров/5 с) state=%u internal_free=%u psram_free=%u batt=%d%%",
                     (double)fps_frames * 1000000.0 / (double)(now_us - last_fps_us),
                     (unsigned)fps_frames, (unsigned)e->g.state,
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                     (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM), batt_pct);
            fps_frames = 0;
            last_fps_us = now_us;
        }

        /* Пейсер 30 FPS: абсолютные дедлайны, как в эмуляторе. */
        rem = next_due_us - esp_timer_get_time();
        if (rem > 2000) {
            vTaskDelay(pdMS_TO_TICKS((rem - 1000) / 1000));
        } else if (rem > 0) {
            while (esp_timer_get_time() < next_due_us) {
                /* короткий дожим */
            }
        }
        next_due_us += 33333;
        if (next_due_us < esp_timer_get_time() - 66666) {
            next_due_us = esp_timer_get_time() + 33333;
        }
    }
}
