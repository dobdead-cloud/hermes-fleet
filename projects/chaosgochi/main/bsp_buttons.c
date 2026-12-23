/* Кнопки платы: BOOT=GPIO0, VOL+=GPIO40, VOL-=GPIO39 (active low, pull-up).
 * Порядок кнопок Chaosgochi: A=VOL- (0), B=BOOT (1), C=VOL+ (2).
 * Опрос раз в кадр с антидребезгом 20 мс; короткое/долгое/автоповтор считает
 * общий emu_update (как в эмуляторе). */
#include "bsp_cgo.h"

#include <string.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"

#define CGO_PIN_BTN_BOOT 0
#define CGO_PIN_BTN_VOLP 40
#define CGO_PIN_BTN_VOLM 39
#define CGO_BTN_COUNT 3
#define CGO_DEBOUNCE_MS 20

static const char *TAG = "bsp_buttons";

typedef struct {
    int pin;
    int emu_btn; /* EmuButton: 0=A(VOL-), 1=B(BOOT), 2=C(VOL+) */
    int stable;  /* 1 = нажата */
    int last_raw;
    int64_t raw_since_ms;
} CgoBtn;

static CgoBtn s_btn[CGO_BTN_COUNT];
static bsp_button_cb_t s_cb;
static void *s_ctx;

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

void bsp_buttons_init(void)
{
    int i;
    const int pins[CGO_BTN_COUNT] = { CGO_PIN_BTN_VOLM, CGO_PIN_BTN_BOOT, CGO_PIN_BTN_VOLP };
    const int emu_btns[CGO_BTN_COUNT] = { 0, 1, 2 };

    for (i = 0; i < CGO_BTN_COUNT; i++) {
        gpio_config_t cfg;
        memset(&cfg, 0, sizeof(cfg));
        cfg.pin_bit_mask = 1ULL << pins[i];
        cfg.mode = GPIO_MODE_INPUT;
        cfg.pull_up_en = GPIO_PULLUP_ENABLE;
        cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
        cfg.intr_type = GPIO_INTR_DISABLE;
        ESP_ERROR_CHECK(gpio_config(&cfg));
        s_btn[i].pin = pins[i];
        s_btn[i].emu_btn = emu_btns[i];
        s_btn[i].stable = 0;
        s_btn[i].last_raw = 0;
        s_btn[i].raw_since_ms = now_ms();
    }
    ESP_LOGI(TAG, "кнопки: A=VOL-(GPIO%d) B=BOOT(GPIO%d) C=VOL+(GPIO%d)",
             CGO_PIN_BTN_VOLM, CGO_PIN_BTN_BOOT, CGO_PIN_BTN_VOLP);
}

void bsp_buttons_set_cb(bsp_button_cb_t cb, void *ctx)
{
    s_cb = cb;
    s_ctx = ctx;
}

void bsp_buttons_poll(void)
{
    int i;
    int64_t t = now_ms();

    for (i = 0; i < CGO_BTN_COUNT; i++) {
        int raw = (gpio_get_level(s_btn[i].pin) == 0) ? 1 : 0;
        if (raw != s_btn[i].last_raw) {
            s_btn[i].last_raw = raw;
            s_btn[i].raw_since_ms = t;
            continue;
        }
        if (raw != s_btn[i].stable && (t - s_btn[i].raw_since_ms) >= CGO_DEBOUNCE_MS) {
            s_btn[i].stable = raw;
            if (s_cb != NULL) {
                s_cb(s_ctx, s_btn[i].emu_btn, raw);
            }
        }
    }
}
