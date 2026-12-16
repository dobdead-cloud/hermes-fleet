#include <stdio.h>

#include "core.h"
#include "game.h"
#include "progression.h"
#include "save.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                        \
        }                                                                    \
    } while (0)

int main(void)
{
    wah_game g;
    wah_game a;
    wah_game b;
    uint8_t buf[WAH_SAVE_BLOB_MAX];
    size_t sz;
    uint32_t i;
    static const uint8_t DURATIONS[3] = { 5, 15, 45 };

    /* Расписание блипов: 4–10 мин после первого; первый не позже 2-й минуты. */
    for (i = 0; i < 200u; i++) {
        uint64_t seed = 1000u + (uint64_t)i;
        uint32_t first = radar_interval_ms(seed, 0u, 100u);
        uint32_t next = radar_interval_ms(seed, 1u, 100u);
        CHECK(first >= 60000u && first <= 120000u);
        CHECK(next >= 240000u && next <= 600000u);
        CHECK(radar_interval_ms(seed, 0u, 100u) == first);
        CHECK(radar_interval_ms(seed, 5u, 100u) == radar_interval_ms(seed, 5u, 100u));
        CHECK(radar_interval_ms(seed, 1u, 200u) < next);
    }

    /* Окно реакции: 5 с; в улье 4 с; молот+щит короче. */
    CHECK(radar_window_ms(0u, 0u) == 5000u);
    CHECK(radar_window_ms(1u, 0u) == 4000u);
    CHECK(radar_window_ms(0u, 2u) == 4000u);
    CHECK(radar_window_ms(1u, 2u) == 3000u);

    for (i = 0; i < 30u; i++) {
        uint8_t k = radar_sector_blip_kind((uint8_t)(i % 6u), i, 99u);
        CHECK(k < WAH_BLIP_KIND_COUNT);
        CHECK(radar_blip_kind_name(k)[0] != '\0');
    }

    /* Сценарий: старт -> блип -> дозор -> пустой дозор -> пропуск -> засада. */
    game_init(&g, 4242u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    events_choose_day_order(&g, 0u); /* без модификаторов блипов: проверим ниже */
    game_init(&g, 4242u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    g.day_order_id = WAH_DAY_ORDER_NONE;
    radar_start(&g, 0u, 0u, 15u);
    CHECK(g.mission.status == WAH_MISSION_ACTIVE);
    CHECK(g.state == ST_RADAR);
    CHECK(g.mission.duration_ms == 900000u);
    CHECK(g.mission.next_blip_at_ms >= 60000u && g.mission.next_blip_at_ms <= 120000u);
    CHECK(g.mission.blip_window_ms == 5000u);

    {
        uint32_t first_at = g.mission.next_blip_at_ms;
        uint32_t xp0;
        int32_t req0;

        radar_advance(&g, first_at);
        CHECK(g.mission.elapsed_ms == first_at);
        CHECK(g.mission.blips_spawned == 1u);
        CHECK(g.mission.blip_active == 1u);
        CHECK(g.mission.blips_missed == 0u);

        xp0 = g.fighter.xp;
        req0 = g.fighter.requisition;
        CHECK(radar_press_dozor(&g) == 1);
        CHECK(g.mission.blips_dodged == 1u);
        CHECK(g.mission.blip_active == 0u);
        CHECK(g.fighter.xp >= xp0 + 3u);
        CHECK(g.fighter.requisition >= req0 + 2);
        CHECK(radar_press_dozor(&g) == 0); /* пустой дозор — без штрафа */
        CHECK(g.mission.empty_dozors == 1u);

        {
            uint32_t until_next = g.mission.next_blip_at_ms - g.mission.elapsed_ms;
            radar_advance(&g, until_next);
            CHECK(g.mission.blips_spawned == 2u);
            CHECK(g.mission.blip_active == 1u);
            radar_advance(&g, g.mission.blip_window_ms);
            CHECK(g.mission.blip_active == 0u);
            CHECK(g.mission.blips_missed == 1u);
            CHECK(g.mission.ambushes == 1u);
            CHECK(g.mission.ambush_pending >= 1u);
        }
        radar_advance(&g, g.mission.duration_ms - g.mission.elapsed_ms);
        CHECK(g.mission.status == WAH_MISSION_DONE);
        CHECK(g.mission.result_applied == 1u);
        CHECK(g.mission.elapsed_ms == g.mission.duration_ms);
        CHECK(g.mission.blips_spawned >= 2u);
    }
    /* Автореакция: один блип пойман, зачистка 5 мин. */
    game_init(&g, 500u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    g.day_order_id = WAH_DAY_ORDER_NONE;
    radar_start(&g, 0u, 0u, 5u);
    radar_advance(&g, g.mission.next_blip_at_ms);
    CHECK(radar_press_dozor(&g) == 1);
    radar_advance(&g, g.mission.duration_ms - g.mission.elapsed_ms);
    CHECK(g.mission.status == WAH_MISSION_DONE);
    CHECK(g.mission.blips_spawned == 1u);
    CHECK(g.mission.blips_dodged == 1u);
    CHECK(g.mission.blips_missed == 0u);
    CHECK(g.state == ST_RESULT);

    /* Ускоренная прокрутка зачисток 5/15/45 минут: блипы по расписанию. */
    for (i = 0; i < 3u; i++) {
        uint8_t dur = DURATIONS[i];
        game_init(&g, 9000u + (uint32_t)i, WAH_SKIN_BLOOD_ANGELS);
        g.state = ST_MAIN;
        g.day_order_id = WAH_DAY_ORDER_NONE;
        radar_start(&g, 0u, 0u, dur);
        radar_advance(&g, g.mission.duration_ms);
        CHECK(g.mission.status == WAH_MISSION_DONE);
        CHECK(g.mission.result_applied == 1u);
        CHECK(g.mission.elapsed_ms == g.mission.duration_ms);
        CHECK(g.mission.blips_missed == g.mission.ambushes);
        if (dur == 5u) {
            CHECK(g.mission.blips_spawned == 1u);
        } else if (dur == 15u) {
            CHECK(g.mission.blips_spawned >= 2u && g.mission.blips_spawned <= 4u);
        } else {
            CHECK(g.mission.blips_spawned >= 5u && g.mission.blips_spawned <= 11u);
        }
    }

    /* Сохранение/загрузка посреди зачистки: расписание продолжается детерминированно. */
    game_init(&a, 777u, WAH_SKIN_BLOOD_ANGELS);
    a.state = ST_MAIN;
    a.day_order_id = WAH_DAY_ORDER_NONE;
    radar_start(&a, 0u, 0u, 15u);
    radar_advance(&a, a.mission.next_blip_at_ms);
    CHECK(a.mission.blip_active == 1u);
    sz = save_serialize(&a, buf, sizeof(buf));
    CHECK(sz > 12u && sz <= WAH_SAVE_BLOB_MAX);
    CHECK(save_deserialize(&b, buf, sz) == 0);
    CHECK(b.mission.seed == a.mission.seed);
    CHECK(b.mission.elapsed_ms == a.mission.elapsed_ms);
    CHECK(b.mission.next_blip_index == a.mission.next_blip_index);
    CHECK(b.mission.blip_active == a.mission.blip_active);
    radar_advance(&a, 200000u);
    radar_advance(&b, 200000u);
    CHECK(a.mission.status == b.mission.status);
    CHECK(a.mission.elapsed_ms == b.mission.elapsed_ms);
    CHECK(a.mission.blips_spawned == b.mission.blips_spawned);
    CHECK(a.mission.next_blip_index == b.mission.next_blip_index);
    CHECK(a.mission.next_blip_at_ms == b.mission.next_blip_at_ms);
    CHECK(a.mission.blip_active == b.mission.blip_active);
    CHECK(a.mission.blip_kind == b.mission.blip_kind);
    CHECK(a.mission.blips_dodged == b.mission.blips_dodged);
    CHECK(a.mission.blips_missed == b.mission.blips_missed);
    CHECK(a.mission.ambushes == b.mission.ambushes);

    /* Отступление: штраф реквизицией, возможна травма, миссия завершена. */
    game_init(&g, 321u, WAH_SKIN_BLOOD_ANGELS);
    g.state = ST_MAIN;
    g.day_order_id = WAH_DAY_ORDER_NONE;
    radar_start(&g, 3u, 1u, 45u);
    g.fighter.requisition = 100;
    CHECK(g.mission.fuel_shots == 3u);
    radar_retreat(&g);
    CHECK(g.mission.status == WAH_MISSION_RETREAT);
    CHECK(g.mission.result_applied == 1u);
    CHECK(g.fighter.missions == 1u);
    CHECK(g.fighter.requisition == 80);
    CHECK(g.state == ST_RESULT);

    return 0;
}
