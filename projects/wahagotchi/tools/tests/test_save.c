#include <stdio.h>
#include <string.h>

#include "core.h"
#include "game.h"
#include "model.h"
#include "save.h"

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                        \
        }                                                                    \
    } while (0)

static void fill_game(wah_game *g)
{
    int i;

    game_init(g, 0x123456789ABCDEF0ULL, 1000u);
    /* T-0132: «УСКОРЕНИЕ ×5» — timeScale 5 (legacy 60 мигрирует в 5, см. ниже) */
    g->progress.timeScale = 5u;
    g->progress.requisitionPoints = 321u;
    g->progress.dailyQuestType = 5u;
    g->progress.dailyQuestProgress = 3u;
    g->progress.dailyQuestClaimed = 1u;
    g->progress.deadMarinesCount = 4u;
    g->progress.ritualArtCount = 12u;
    g->progress.dayOrdersDone = 2u;
    (void)wah_relic_unlock(&g->progress, 0u);
    (void)wah_relic_unlock(&g->progress, 12u);
    (void)wah_relic_unlock(&g->progress, 32u);
    (void)wah_relic_unlock(&g->progress, 39u);
    (void)wah_achievement_unlock(&g->progress, 0u);
    (void)wah_achievement_unlock(&g->progress, 11u);

    g->marine.rank = WAH_RANK_TACTICAL;
    g->marine.level = 10u;
    g->marine.xp = 3456u;
    g->marine.hp = 77u;
    g->marine.armor = 55u;
    g->marine.thirst = 61u;
    g->marine.rage = 23u;
    g->marine.hadBlackRage = 1u;
    g->marine.killsTotal = 45u;
    g->marine.sortiesDone = 7u;
    g->marine.dcDaysSurvived = 2u;
    g->marine.dcSortiesSurvived = 5u;
    g->marine.dcSeconds = 190000u;
    g->marine.dcXpRemainder = 7u;
    g->marine.lastUpdateEpoch = 2222u;
    g->marine.actionEndEpoch = 3333u;
    g->marine.activeActionType = WAH_ACTION_RESULT;
    g->marine.actionParam = 2u;
    g->marine.prayerHours = 12u; /* T-0119 */
    g->marine.thirstFrac = 55u;
    g->marine.rageFrac = 66u;
    strncpy(g->marine.name, "Брат Кассиан", WAH_NAME_MAX - 1u);
    g->newRecruit = 1u;
    g->pendingDeath = 0u;
    g->deathCause = WAH_DEATH_SORTIE;
    g->selectedSector = 4u;
    g->selectedDurationIdx = 2u;
    g->listCursor = 3u;

    g->report.valid = 1u;
    g->report.kind = WAH_REPORT_PATROL;
    g->report.sector = 3u;
    g->report.evac = 0u;
    g->report.died = 0u;
    g->report.duration_h = 2u;
    g->report.kills = 9u;
    g->report.missed = 2u;
    g->report.ar_dmg = 11u;
    g->report.hp_dmg = 3u;
    g->report.xp = 400u;
    g->report.req = 25u;
    g->report.relic = 4;

    g->radar.status = WAH_RADAR_ACTIVE;
    g->radar.duration_min = 5u;
    g->radar.rings = 4u;
    g->radar.sector = 2u;
    g->radar.scale = 60u;
    g->radar.elapsed_ms = 12345u;
    g->radar.duration_ms = 300000u;
    g->radar.beam_period_ms = 2500u;
    g->radar.fade_ms = 1000u;
    g->radar.heat = 37u;
    g->radar.kills = 4u;
    g->radar.missed = 1u;
    g->radar.ar_dmg = 12u;
    g->radar.hp_dmg = 3u;
    g->radar.xp_frag = 140u;
    g->radar.req_frag = 4u;
    g->radar.crit_hits = 6u;
    g->radar.crit_streak = 2u;
    g->radar.parry_target = -1;
    g->radar.blip_count = 1u;
    g->radar.blips[2].active = 1u;
    g->radar.blips[2].kind = WAH_BLIP_PATRIARCH;
    g->radar.blips[2].ring = 1u;
    g->radar.blips[2].phase = 2u;
    g->radar.blips[2].hp = 60u;
    g->radar.blips[2].max_hp = 100u;
    g->radar.blips[2].next_move_ms = 15000u;
    g->radar.blips[2].lit = 1u;
    g->radar.blips[2].lit_age_ms = 200u;

    for (i = 0; i < 30; i++) {
        game_chronicle_add(g, (uint8_t)(1 + (i % 11)), (int16_t)i, (int16_t)(-i));
    }
    g->memorialCount = (uint8_t)WAH_MEMORIAL_MAX;
    for (i = 0; i < (int)WAH_MEMORIAL_MAX; i++) {
        memset(&g->memorial[i], 0, sizeof(g->memorial[i]));
        snprintf(g->memorial[i].name, sizeof(g->memorial[i].name), "Брат Память %d", i);
        g->memorial[i].kills = (uint32_t)(i * 7);
        g->memorial[i].rank = (uint8_t)(i % 7);
        g->memorial[i].cause = (uint8_t)(i % 6);
    }
}

int main(void)
{
    wah_game g;
    wah_game g2;
    uint8_t buf[WAH_SAVE_BLOB_MAX];
    uint8_t buf2[WAH_SAVE_BLOB_MAX];
    size_t len;
    size_t len2;
    int i;
    uint32_t crc;

    /* Roundtrip v3 */
    fill_game(&g);
    len = save_serialize(&g, buf, sizeof(buf));
    CHECK(len > 12u);
    CHECK(len <= WAH_SAVE_BLOB_MAX);
    CHECK(buf[0] == 'W' && buf[1] == 'A' && buf[2] == 'H' && buf[3] == 'G');
    CHECK(buf[4] == (uint8_t)WAH_SAVE_VERSION); /* T-0146: save version 10 */
    CHECK(buf[5] == 0u);
    {
        uint16_t plen = (uint16_t)((uint16_t)buf[6] | ((uint16_t)buf[7] << 8));
        CHECK((size_t)plen + 12u == len);
        crc = save_crc32(buf, len - 4u);
        CHECK(buf[len - 4u] == (uint8_t)(crc & 0xFFu));
        CHECK(buf[len - 3u] == (uint8_t)((crc >> 8) & 0xFFu));
        CHECK(buf[len - 2u] == (uint8_t)((crc >> 16) & 0xFFu));
        CHECK(buf[len - 1u] == (uint8_t)((crc >> 24) & 0xFFu));
    }

    game_init(&g2, 1u, 0u);
    CHECK(save_deserialize(&g2, buf, len) == 0);
    CHECK(g2.state == ST_TITLE);
    CHECK(g2.progress.saveVersion == WAH_SAVE_VERSION); /* T-0146: v10 */
    CHECK(g2.progress.timeScale == 5u); /* T-0132: «УСКОРЕНИЕ ×5» */
    CHECK(g2.progress.requisitionPoints == 321u);
    CHECK(g2.progress.dailyQuestType == 5u);
    CHECK(g2.progress.dailyQuestProgress == 3u);
    CHECK(g2.progress.dailyQuestClaimed == 1u);
    CHECK(g2.progress.deadMarinesCount == 4u);
    CHECK(g2.progress.ritualArtCount == 12u);
    CHECK(g2.progress.dayOrdersDone == 2u);
    CHECK(wah_relic_has(&g2.progress, 0u));
    CHECK(wah_relic_has(&g2.progress, 12u));
    CHECK(wah_relic_has(&g2.progress, 32u));
    CHECK(wah_relic_has(&g2.progress, 39u));
    CHECK(!wah_relic_has(&g2.progress, 1u));
    CHECK(wah_achievement_has(&g2.progress, 0u));
    CHECK(wah_achievement_has(&g2.progress, 11u));
    CHECK(g2.marine.rank == WAH_RANK_TACTICAL);
    CHECK(g2.marine.level == 10u);
    CHECK(g2.marine.xp == 3456u);
    CHECK(g2.marine.hp == 77u);
    CHECK(g2.marine.armor == 55u);
    CHECK(g2.marine.thirst == 61u);
    CHECK(g2.marine.rage == 23u);
    CHECK(g2.marine.hadBlackRage == 1u);
    CHECK(g2.marine.killsTotal == 45u);
    CHECK(g2.marine.sortiesDone == 7u);
    CHECK(g2.marine.lastUpdateEpoch == 2222u);
    CHECK(g2.marine.actionEndEpoch == 3333u);
    CHECK(g2.marine.activeActionType == WAH_ACTION_RESULT);
    CHECK(g2.marine.actionParam == 2u);
    CHECK(g2.marine.prayerHours == 12u); /* T-0119 */
    CHECK(g2.marine.thirstFrac == 55u);
    CHECK(g2.marine.rageFrac == 66u);
    CHECK(strcmp(g2.marine.name, "Брат Кассиан") == 0);
    CHECK(g2.newRecruit == 1u);
    CHECK(g2.deathCause == WAH_DEATH_SORTIE);
    CHECK(g2.selectedSector == 4u);
    CHECK(g2.selectedDurationIdx == 2u);
    CHECK(g2.listCursor == 3u);
    CHECK(g2.report.valid == 1u);
    CHECK(g2.report.kind == WAH_REPORT_PATROL);
    CHECK(g2.report.sector == 3u);
    CHECK(g2.report.duration_h == 2u);
    CHECK(g2.report.kills == 9u);
    CHECK(g2.report.missed == 2u);
    CHECK(g2.report.ar_dmg == 11u);
    CHECK(g2.report.hp_dmg == 3u);
    CHECK(g2.report.xp == 400u);
    CHECK(g2.report.req == 25u);
    CHECK(g2.report.relic == 4);
    CHECK(g2.radar.status == WAH_RADAR_ACTIVE);
    CHECK(g2.radar.duration_min == 5u);
    CHECK(g2.radar.rings == 4u);
    CHECK(g2.radar.elapsed_ms == 12345u);
    CHECK(g2.radar.duration_ms == 300000u);
    CHECK(g2.radar.heat == 37u);
    CHECK(g2.radar.kills == 4u);
    CHECK(g2.radar.missed == 1u);
    CHECK(g2.radar.xp_frag == 140u);
    CHECK(g2.radar.req_frag == 4u);
    CHECK(g2.radar.crit_hits == 6u);
    CHECK(g2.radar.crit_streak == 2u);
    CHECK(g2.radar.blip_count == 1u);
    CHECK(g2.radar.blips[2].active == 1u);
    CHECK(g2.radar.blips[2].kind == WAH_BLIP_PATRIARCH);
    CHECK(g2.radar.blips[2].ring == 1u);
    CHECK(g2.radar.blips[2].phase == 2u);
    CHECK(g2.radar.blips[2].hp == 60u);
    CHECK(g2.radar.blips[2].max_hp == 100u);
    CHECK(g2.radar.blips[2].next_move_ms == 15000u);
    CHECK(g2.radar.blips[2].lit_age_ms == 200u);
    CHECK(g2.chronicleCount == 24u);
    CHECK(g2.chronicleHead == g.chronicleHead);
    for (i = 0; i < (int)WAH_CHRONICLE_MAX; i++) {
        CHECK(g2.chronicle[i].epoch == g.chronicle[i].epoch);
        CHECK(g2.chronicle[i].kind == g.chronicle[i].kind);
        CHECK(g2.chronicle[i].a == g.chronicle[i].a);
        CHECK(g2.chronicle[i].b == g.chronicle[i].b);
    }
    CHECK(g2.memorialCount == WAH_MEMORIAL_MAX);
    for (i = 0; i < (int)WAH_MEMORIAL_MAX; i++) {
        CHECK(strcmp(g2.memorial[i].name, g.memorial[i].name) == 0);
        CHECK(g2.memorial[i].kills == g.memorial[i].kills);
        CHECK(g2.memorial[i].rank == g.memorial[i].rank);
        CHECK(g2.memorial[i].cause == g.memorial[i].cause);
    }
    for (i = 0; i < 4; i++) {
        CHECK(g2.rng.s[i] == g.rng.s[i]);
    }

    /* Побайтовая устойчивость сериализации */
    len2 = save_serialize(&g2, buf2, sizeof(buf2));
    CHECK(len2 == len);
    CHECK(memcmp(buf, buf2, len) == 0);

    /* T-0132: старый сейв с 60 (60x) при чтении мигрирует в 5 («УСКОРЕНИЕ ×5») */
    {
        static uint8_t legacy[WAH_SAVE_BLOB_MAX];
        size_t llen;

        game_init(&g2, 7u, 0u);
        g2.progress.timeScale = 60u;
        llen = save_serialize(&g2, legacy, sizeof(legacy));
        CHECK(llen > 0u);
        game_init(&g2, 8u, 0u);
        CHECK(save_deserialize(&g2, legacy, llen) == 0);
        CHECK(g2.progress.timeScale == 5u);
    }

    /* v2: несовпадение версии → чистый сброс (новый Скаут) */
    buf[4] = 2u;
    CHECK(save_deserialize(&g2, buf, len) == -4);
    CHECK(g2.marine.rank == WAH_RANK_SCOUT);
    CHECK(g2.marine.level == 1u);
    CHECK(g2.marine.xp == 0u);
    CHECK(g2.marine.hp == 100u);
    CHECK(g2.marine.armor == 40u);
    CHECK(g2.marine.thirst == 15u);
    CHECK(g2.marine.rage == 0u);
    CHECK(strncmp(g2.marine.name, "Брат ", 5) == 0);
    CHECK(g2.progress.saveVersion == WAH_SAVE_VERSION); /* T-0146: v10 */
    CHECK(g2.progress.timeScale == 1u);
    CHECK(g2.progress.requisitionPoints == 0u);
    CHECK(g2.progress.deadMarinesCount == 0u);
    CHECK(wah_relic_count(&g2.progress) == 0u);
    CHECK(g2.progress.achievementsUnlocked == 0u);
    CHECK(g2.memorialCount == 0u);
    CHECK(g2.chronicleCount == 0u);
    CHECK(g2.report.valid == 0u);
    CHECK(g2.newRecruit == 0u);
    CHECK(g2.state == ST_TITLE);

    /* Чистый v2-блоб (как старый сейв: WAHG, версия 2) тоже сбрасывает */
    {
        uint8_t v2[32];
        memset(v2, 0, sizeof(v2));
        v2[0] = 'W';
        v2[1] = 'A';
        v2[2] = 'H';
        v2[3] = 'G';
        v2[4] = 2u;
        v2[6] = (uint8_t)(sizeof(v2) - 12u);
        g2.progress.requisitionPoints = 999u;
        CHECK(save_deserialize(&g2, v2, sizeof(v2)) == -4);
        CHECK(g2.progress.requisitionPoints == 0u);
        CHECK(g2.marine.level == 1u);
    }

    /* Повреждения: магия, длина, CRC → сброс */
    fill_game(&g);
    len = save_serialize(&g, buf, sizeof(buf));

    game_init(&g2, 2u, 0u);
    g2.progress.requisitionPoints = 500u;
    buf[0] = 'X';
    CHECK(save_deserialize(&g2, buf, len) == -3);
    CHECK(g2.progress.requisitionPoints == 0u);
    buf[0] = 'W';

    game_init(&g2, 2u, 0u);
    buf[len - 1u] ^= 0xFFu;
    CHECK(save_deserialize(&g2, buf, len) == -6);
    CHECK(g2.marine.level == 1u);
    buf[len - 1u] ^= 0xFFu;

    game_init(&g2, 2u, 0u);
    CHECK(save_deserialize(&g2, buf, 5u) == -2);
    CHECK(g2.marine.xp == 0u);

    return 0;
}
