/* Батарея: статус зарядки GPIO38 (вход), уровень — ADC2 channel 6.
 * Без коробки калибровка делителя не снята: проценты ориентировочные
 * (линейная шкала 3.3..4.2 В, см. CGO_BATT_EMPTY_MV / CGO_BATT_FULL_MV). */
#include "bsp_cgo.h"

#include <string.h>

#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "esp_sleep.h"

#define CGO_PIN_CHARGE 38
#define CGO_ADC_UNIT ADC_UNIT_2
#define CGO_ADC_CHANNEL ADC_CHANNEL_6
#define CGO_BATT_EMPTY_MV 3300
#define CGO_BATT_FULL_MV 4200

static const char *TAG = "bsp_power";
static adc_oneshot_unit_handle_t s_adc;

void bsp_power_init(void)
{
    gpio_config_t cfg;
    adc_oneshot_unit_init_cfg_t ucfg;
    adc_oneshot_chan_cfg_t ccfg;

    memset(&cfg, 0, sizeof(cfg));
    cfg.pin_bit_mask = 1ULL << CGO_PIN_CHARGE;
    cfg.mode = GPIO_MODE_INPUT;
    cfg.pull_up_en = GPIO_PULLUP_DISABLE;
    cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    cfg.intr_type = GPIO_INTR_DISABLE;
    ESP_ERROR_CHECK(gpio_config(&cfg));

    memset(&ucfg, 0, sizeof(ucfg));
    ucfg.unit_id = CGO_ADC_UNIT;
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&ucfg, &s_adc));
    memset(&ccfg, 0, sizeof(ccfg));
    ccfg.atten = ADC_ATTEN_DB_12;
    ccfg.bitwidth = ADC_BITWIDTH_DEFAULT;
    ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc, CGO_ADC_CHANNEL, &ccfg));
    ESP_LOGI(TAG, "батарея: зарядка GPIO%d, уровень ADC2 ch6 (калибровка делителя не снята)",
             CGO_PIN_CHARGE);
}

int bsp_is_charging(void)
{
    return gpio_get_level(CGO_PIN_CHARGE) == 1 ? 1 : 0;
}

int bsp_battery_percent(void)
{
    int raw = 0;
    int pct;

    if (s_adc == NULL || adc_oneshot_read(s_adc, CGO_ADC_CHANNEL, &raw) != 0) {
        return 100;
    }
    /* 12 дБ аттенюация: ~0..3100 мВ на пине; считаем 0..2500 мВ = 0..100 %.
     * Точная кривая делителя — после замера на плате (этап 8). */
    pct = raw * 100 / 3100;
    if (pct < 0) {
        pct = 0;
    }
    if (pct > 100) {
        pct = 100;
    }
    return pct;
}

void bsp_enter_deep_sleep(void)
{
    /* Кнопки BOOT=GPIO0, VOL-=GPIO39, VOL+=GPIO40 — active low с pull-up;
     * в глубоком сне будит нажатие любой (уровень LOW). RTC нет — время
     * стоит, при пробуждении обычный старт и загрузка сейва из NVS. */
    const uint64_t mask = (1ULL << 0) | (1ULL << 39) | (1ULL << 40);
    (void)esp_sleep_enable_gpio_wakeup_on_hp_periph_powerdown(mask,
                                                              ESP_GPIO_WAKEUP_GPIO_LOW);
    ESP_LOGI(TAG, "глубокий сон: пробуждение кнопками GPIO0/39/40 (LOW)");
    esp_deep_sleep_start();
}
