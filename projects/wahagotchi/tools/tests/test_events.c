#include <stdio.h>
#include <string.h>

#include "events.h"
#include "progression.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(void)
{
    wah_game g;
    char res[64];
    uint8_t i;
    int j;

    CHECK(wah_card_event_count() == WAH_CARD_EVENT_COUNT);
    for (i = 0; i < (uint8_t)WAH_CARD_EVENT_COUNT; i++) {
        const wah_card_event *e = wah_card_event_get(i);
        CHECK(e != NULL);
        CHECK(e->title[0] != '\0' && e->text[0] != '\0');
        CHECK(e->nchoices >= 2u && e->nchoices <= 3u);
        for (j = 0; j < (int)e->nchoices; j++) {
            CHECK(e->ch[j].label[0] != '\0' && e->ch[j].result[0] != '\0');
        }
    }
    CHECK(wah_card_event_get(WAH_CARD_EVENT_COUNT) == NULL);

    /* выбор меняет статы и не убивает бойца */
    game_init(&g, 7u, 1000u);
    {
        int armax = (int)wah_max_armor(&g.progress, &g.marine);
        g.marine.hp = 1u;
        g.marine.armor = (uint16_t)(armax - 2);
        g.marine.thirst = 10u;
        g.marine.rage = 5u;
        g.progress.requisitionPoints = 0u;
        CHECK(wah_card_apply(&g, 0u, 0u, res, sizeof(res)) == 0);
        CHECK(g.marine.hp == 1u); /* −2 HP, но не смертельно */
        CHECK((int)g.marine.armor == armax - 5);
        CHECK(g.marine.thirst > 10u);
        CHECK(g.progress.requisitionPoints == 3u);
        CHECK(res[0] != '\0');
    }

    /* «пройти мимо» — без потерь */
    game_init(&g, 9u, 1000u);
    {
        uint16_t hpmax = wah_max_hp(&g.progress, &g.marine);
        uint16_t armax = wah_max_armor(&g.progress, &g.marine);
        g.marine.hp = hpmax;
        g.marine.armor = armax;
        g.marine.thirst = 10u;
        CHECK(wah_card_apply(&g, 0u, 1u, res, sizeof(res)) == 0);
        CHECK(g.marine.hp == hpmax && g.marine.armor == armax);
        CHECK(g.marine.thirst == 12u);
    }

    /* неверный выбор — отказ */
    CHECK(wah_card_apply(&g, 0u, 9u, res, sizeof(res)) == -1);
    CHECK(wah_card_apply(&g, 99u, 0u, res, sizeof(res)) == -1);

    /* T-0079d: дозор-событие привязано к часам поисковой миссии */
    game_init(&g, 11u, 1000u);
    CHECK(wah_card_event_pick_for(&g, 2u) == 0); /* Шёпот улья — сигнал из улья */
    CHECK(wah_card_event_pick_for(&g, 3u) == 2); /* Реликвариум — реликварий */
    CHECK(wah_card_event_pick_for(&g, 2u) == 0);
    {
        int ev1 = wah_card_event_pick_for(&g, 1u); /* Эвакуация — засада или брат */
        int ev2 = wah_card_event_pick_for(&g, 1u);
        CHECK(ev1 == 1 || ev1 == 3);
        CHECK(ev2 == 1 || ev2 == 3);
        CHECK(wah_card_event_get((uint8_t)ev1) != NULL);
    }
    {
        int any = wah_card_event_pick_for(&g, 0u);
        CHECK(any >= 0 && any < WAH_CARD_EVENT_COUNT);
    }

    if (fails) {
        fprintf(stderr, "FAILED %d\n", fails);
        return 1;
    }
    printf("OK test_events\n");
    return 0;
}
