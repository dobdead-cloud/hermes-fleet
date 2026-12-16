#include <stdio.h>
#include <string.h>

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
    wah_game loaded;
    uint8_t buf[WAH_SAVE_BLOB_MAX];
    uint8_t buf2[WAH_SAVE_BLOB_MAX];
    uint8_t garbage[WAH_SAVE_BLOB_MAX + 32];
    size_t sz;
    size_t sz2;
    uint32_t i;
    int k;
    wah_rng rng;

    /* CRC32: стандартный контрольный вектор. */
    CHECK(save_crc32((const uint8_t *)"123456789", 9) == 0xCBF43926u);

    /* Наполняем состояние по всем разделам. */
    game_init(&g, 31337u, WAH_SKIN_LAMENTERS);
    g.state = ST_RADAR;
    events_choose_day_order(&g, 2u);
    g.tick = 54321u;
    g.day = 38u;
    g.selected_sector = 2u;
    g.selected_equipment = 1u;
    g.selected_duration_idx = 2u;
    g.menu_cursor = 4u;
    g.sub_cursor = 3u;
    CHECK(fsm_push_modal(&g, ST_CARD) == 0);
    CHECK(fsm_push_modal(&g, ST_ORDER) == 0);
    events_urgent_start(&g, 3u, 45u);
    g.urgent_result = 0u;
    g.flags = 0xA5A55A5Au;
    g.pending_death = 0u;
    g.death_cause = WAH_DEATH_CAUSE_NONE;
    for (i = 0; i < 90u; i++) {
        game_chronicle_add(&g, (uint8_t)(1u + (i % 15u)), (int16_t)(i * 3u), (int16_t)(-i));
    }
    g.memorial_count = 2u;
    snprintf(g.memorial[0].name, WAH_NAME_MAX, "%s", "Павший Первый");
    g.memorial[0].missions = 12u;
    g.memorial[0].skin = WAH_SKIN_FLESH_TEARERS;
    g.memorial[0].cause = WAH_DEATH_CAUSE_BLACK_RAGE;
    snprintf(g.memorial[1].name, WAH_NAME_MAX, "%s", "Павший Второй");
    g.memorial[1].missions = 3u;
    g.memorial[1].skin = WAH_SKIN_BLOOD_ANGELS;
    g.memorial[1].cause = WAH_DEATH_CAUSE_BOSS;
    progression_add_xp(&g, 950u); /* стадия 2, ветка ждёт */
    CHECK(progression_choose_branch(&g, WAH_BRANCH_TERMINATOR) == 0);
    g.fighter.relic_count = 2u;
    g.fighter.relic_ids[0] = 123u;
    g.fighter.relic_ids[1] = 65535u;
    g.fighter.gene_seed = 9u;
    g.fighter.kills = 77u;
    g.fighter.missions = 5u;
    g.fighter.requisition = 345;
    g.fighter.chalice_ready_tick = 12345u;
    (void)progression_add_injury(&g, WAH_INJURY_LOST_EYE, WAH_SEVERITY_LIGHT);
    (void)progression_add_injury(&g, WAH_INJURY_CRACKED_RIBS, WAH_SEVERITY_LIGHT);
    radar_start(&g, 2u, 1u, 15u);
    radar_advance(&g, g.mission.next_blip_at_ms);
    CHECK(g.mission.blip_active == 1u);
    g.state = ST_RADAR;

    sz = save_serialize(&g, buf, sizeof(buf));
    CHECK(sz > 12u && sz <= WAH_SAVE_BLOB_MAX);
    memset(&loaded, 0xAA, sizeof(loaded));
    CHECK(save_deserialize(&loaded, buf, sz) == 0);
    sz2 = save_serialize(&loaded, buf2, sizeof(buf2));
    CHECK(sz2 == sz);
    CHECK(memcmp(buf, buf2, sz) == 0); /* save→load побайтно */

    CHECK(loaded.tick == g.tick);
    CHECK(loaded.day == g.day);
    CHECK(loaded.state == g.state);
    CHECK(loaded.fighter.skin == g.fighter.skin);
    CHECK(loaded.fighter.career_stage == g.fighter.career_stage);
    CHECK(loaded.fighter.branch == g.fighter.branch);
    CHECK(loaded.fighter.xp == g.fighter.xp);
    CHECK(loaded.fighter.requisition == g.fighter.requisition);
    CHECK(loaded.fighter.relic_count == g.fighter.relic_count);
    CHECK(loaded.fighter.relic_ids[1] == 65535u);
    CHECK(loaded.fighter.injury_count == g.fighter.injury_count);
    CHECK(loaded.fighter.care.satiety == g.fighter.care.satiety);
    CHECK(loaded.fighter.curse.thirst == g.fighter.curse.thirst);

    /* Миграция v1 → v2: блоб без поля chalice_ready_tick читается,
     * поле получает 0, остальные данные совпадают. */
    {
        uint8_t v1[WAH_SAVE_BLOB_MAX];
        uint8_t buf3[WAH_SAVE_BLOB_MAX];
        uint8_t buf4[WAH_SAVE_BLOB_MAX];
        size_t off_ch = 0;
        size_t i2;
        size_t v1_len;
        uint32_t crc;
        wah_game probe = g;
        wah_game v1loaded;

        probe.fighter.chalice_ready_tick = 0xA5B6C7D8u;
        (void)save_serialize(&probe, buf3, sizeof(buf3));
        for (i2 = 8u; i2 + 4u < sz; i2++) {
            if (buf3[i2] == 0xD8u && buf3[i2 + 1] == 0xC7u && buf3[i2 + 2] == 0xB6u &&
                buf3[i2 + 3] == 0xA5u) {
                off_ch = i2;
                break;
            }
        }
        CHECK(off_ch != 0u);
        memcpy(v1, buf, 8u);
        memcpy(v1 + 8u, buf + 8u, off_ch - 8u);
        memcpy(v1 + off_ch, buf + off_ch + 4u, sz - off_ch - 4u - 4u);
        v1_len = sz - 4u;
        v1[4] = 1u;
        v1[6] = (uint8_t)((v1_len - 12u) & 0xFFu);
        v1[7] = (uint8_t)(((v1_len - 12u) >> 8) & 0xFFu);
        crc = save_crc32(v1, v1_len - 4u);
        v1[v1_len - 4u] = (uint8_t)(crc & 0xFFu);
        v1[v1_len - 3u] = (uint8_t)((crc >> 8) & 0xFFu);
        v1[v1_len - 2u] = (uint8_t)((crc >> 16) & 0xFFu);
        v1[v1_len - 1u] = (uint8_t)((crc >> 24) & 0xFFu);
        memset(&v1loaded, 0xAA, sizeof(v1loaded));
        CHECK(save_deserialize(&v1loaded, v1, v1_len) == 0);
        CHECK(v1loaded.fighter.chalice_ready_tick == 0u);
        CHECK(v1loaded.fighter.xp == g.fighter.xp);
        CHECK(v1loaded.fighter.requisition == g.fighter.requisition);
        CHECK(v1loaded.tick == g.tick);
        CHECK(v1loaded.fighter.name[0] == g.fighter.name[0]);
        /* Повторная запись уже идёт как v2. */
        CHECK(save_serialize(&v1loaded, buf4, sizeof(buf4)) > 12u);
        CHECK(buf4[4] == (uint8_t)WAH_SAVE_VERSION);
    }
    CHECK(loaded.fighter.chalice_ready_tick == 12345u);
    CHECK(loaded.chronicle_count == g.chronicle_count);
    CHECK(loaded.chronicle_head == g.chronicle_head);
    CHECK(loaded.memorial_count == 2u);
    CHECK(strcmp(loaded.memorial[0].name, "Павший Первый") == 0);
    CHECK(loaded.memorial[0].cause == WAH_DEATH_CAUSE_BLACK_RAGE);
    CHECK(loaded.modal_count == 2u);
    CHECK(loaded.modal_queue[0] == ST_CARD);
    CHECK(loaded.modal_queue[1] == ST_ORDER);
    CHECK(loaded.urgent_active == 1u && loaded.urgent_kind == 3u);
    CHECK(loaded.mission.seed == g.mission.seed);
    CHECK(loaded.mission.elapsed_ms == g.mission.elapsed_ms);
    CHECK(loaded.mission.blip_active == 1u);
    CHECK(g.mission.blip_active == 1u);
    CHECK(loaded.mission.blips_spawned == g.mission.blips_spawned);

    /* RNG продолжает ту же последовательность. */
    CHECK(wah_rng_next(&loaded.rng) == wah_rng_next(&g.rng));

    /* Максимально заполненное состояние всё ещё <= 2 КБ. */
    {
        wah_game big;
        memset(&big, 0, sizeof(big));
        game_init(&big, 1u, WAH_SKIN_BLOOD_ANGELS);
        for (i = 0; i < 300u; i++) {
            game_chronicle_add(&big, 1u, (int16_t)i, (int16_t)i);
        }
        big.memorial_count = WAH_MEMORIAL_MAX;
        for (i = 0; i < WAH_MEMORIAL_MAX; i++) {
            snprintf(big.memorial[i].name, WAH_NAME_MAX, "Павший %u", (unsigned)i);
            big.memorial[i].missions = i;
            big.memorial[i].skin = (uint8_t)(i % WAH_SKIN_COUNT);
            big.memorial[i].cause = WAH_DEATH_CAUSE_BOSS;
        }
        big.fighter.injury_count = WAH_MAX_INJURIES;
        for (i = 0; i < WAH_MAX_INJURIES; i++) {
            big.fighter.injuries[i].kind = (uint8_t)(i % WAH_INJURY_KIND_COUNT);
            big.fighter.injuries[i].severity = WAH_SEVERITY_HEAVY;
        }
        big.fighter.relic_count = WAH_MAX_RELICS;
        for (i = 0; i < WAH_MAX_RELICS; i++) {
            big.fighter.relic_ids[i] = (uint16_t)(100u + i);
        }
        CHECK(save_serialize(&big, buf, sizeof(buf)) <= WAH_SAVE_BLOB_MAX);
    }

    /* Мусор: случайные буферы, обрезки, порча байтов, валидный CRC с мусором. */
    wah_rng_seed(&rng, 2024u);
    for (k = 0; k < 400; k++) {
        uint32_t len = wah_rng_bounded(&rng, (uint32_t)(sizeof(garbage) + 1u));
        uint32_t j;
        for (j = 0; j < len; j++) {
            garbage[j] = (uint8_t)wah_rng_bounded(&rng, 256u);
        }
        CHECK(save_deserialize(&loaded, garbage, len) != 0);
    }
    CHECK(save_deserialize(&loaded, buf, 0u) != 0);
    CHECK(save_deserialize(&loaded, buf, 5u) != 0);
    CHECK(save_deserialize(&loaded, buf, 11u) != 0);
    CHECK(save_deserialize(&loaded, buf, sz - 1u) != 0);
    {
        uint8_t huge[WAH_SAVE_BLOB_MAX + 1];
        memset(huge, 0, sizeof(huge));
        CHECK(save_deserialize(&loaded, huge, sizeof(huge)) != 0);
    }
    for (k = 0; k < (int)sz; k += 97) {
        memcpy(garbage, buf, sz);
        garbage[k] ^= 0x01u;
        CHECK(save_deserialize(&loaded, garbage, sz) != 0);
    }
    for (k = 0; k < 4; k++) {
        memcpy(garbage, buf, sz);
        garbage[k] = (uint8_t)'X';
        CHECK(save_deserialize(&loaded, garbage, sz) != 0);
    }
    /* Корректный CRC, но мусорный payload — парсер обязан отказаться, не упав. */
    for (k = 10; k < 30; k++) {
        size_t plen = 40u;
        uint32_t crc;
        uint32_t j;
        memset(garbage, 0, 12 + plen);
        garbage[0] = 87;
        garbage[1] = 65;
        garbage[2] = 72;
        garbage[3] = 71;
        garbage[4] = (uint8_t)WAH_SAVE_VERSION;
        garbage[6] = (uint8_t)(plen & 0xFFu);
        garbage[7] = (uint8_t)((plen >> 8) & 0xFFu);
        for (j = 0; j < plen; j++) {
            garbage[8 + j] = (uint8_t)wah_rng_bounded(&rng, 256u);
        }
        crc = save_crc32(garbage, 8 + plen);
        garbage[8 + plen] = (uint8_t)(crc & 0xFFu);
        garbage[9 + plen] = (uint8_t)((crc >> 8) & 0xFFu);
        garbage[10 + plen] = (uint8_t)((crc >> 16) & 0xFFu);
        garbage[11 + plen] = (uint8_t)((crc >> 24) & 0xFFu);
        CHECK(save_deserialize(&loaded, garbage, 12 + plen) != 0);
    }

    /* Загрузка поверх рабочего состояния не портит его при ошибке. */
    sz2 = save_serialize(&loaded, buf2, sizeof(buf2));
    CHECK(save_deserialize(&loaded, buf, 3u) != 0);
    sz = save_serialize(&loaded, buf, sizeof(buf));
    CHECK(sz == sz2);
    CHECK(memcmp(buf, buf2, sz) == 0);

    return 0;
}
