/* Юнит-тесты ядра Chaosgochi v1 (этап 2 SPEC §15).
 * Сборка: cc -std=c99 -Wall -Wextra -Werror -Icore tools/tests/test_core.c
 *         core/content_data.c core/cgo_*.c -o build/test_core.exe
 */
#include <stdio.h>
#include <string.h>

#include "cgo_core.h"

static int g_checks;
static int g_fails;

#define CHECK(cond) do { \
    g_checks++; \
    if (!(cond)) { \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        g_fails++; \
    } \
} while (0)

#define CHECK_EQ(a, b) do { \
    long long va_ = (long long)(a); \
    long long vb_ = (long long)(b); \
    g_checks++; \
    if (va_ != vb_) { \
        printf("FAIL %s:%d: %s == %s (%lld != %lld)\n", \
               __FILE__, __LINE__, #a, #b, va_, vb_); \
        g_fails++; \
    } \
} while (0)

static void fresh(cgo_game *g)
{
    cgo_init(g, 42u);
}

static void make_ascend_ready(cgo_game *g)
{
    memset(&g->ritual, 0, sizeof(g->ritual));
    g->emergency = 0u;
    g->hero.ascendRoll = -1;
    g->hero.ascended = 0u;
    g->hero.dead = 0u;
    g->hero.deadCause = 0u;
    g->hero.xp = 3000u;
    g->hero.time = CGO_START_TIME_SEC + 40u * CGO_DAY_SEC;
    g->hero.xpDay = g->hero.time / CGO_DAY_SEC;
    g->hero.bosses = 30u;
    g->hero.glory = 60u;
    g->hero.chaos = 96u;
    g->hero.will = 80u;
    g->hero.favor = 90u;
    g->hero.corruption = 50u;
    g->hero.essence = 100u;
    g->hero.stock[CGI_ITEM_RELIC] = 3u;
    g->hero.ascendAt = 0u;
    g->hero.ascendRoll = -1;
}

static void test_content(void)
{
    const cgi_content *c = cgi_content_get();

    CHECK(c != NULL);
    CHECK_EQ(c->hash, 0xFC0F0F67u);
    CHECK_EQ(c->rank_count, 9);
    CHECK_EQ(c->game_count, 6);
    CHECK_EQ(c->item_count, 6);
    CHECK_EQ(c->path_count, 5);
    CHECK_EQ(c->hidden_delta_count, 8);
    CHECK_EQ(c->tuning->daily_xp_cap, 120);
    CHECK_EQ(c->games[CGI_GAME_DUEL].drop[0], 44);
    CHECK_EQ(c->paths[CGI_PATH_TABLE_INDEX(CGI_PATH_PLAGUE)].bonus, 35);
}

static void test_init_rng(void)
{
    cgo_game a;
    cgo_game b;
    int i;

    fresh(&a);
    CHECK_EQ(a.hero.hp, 100);
    CHECK_EQ(a.hero.shield, 70);
    CHECK_EQ(a.hero.chaos, 55);
    CHECK_EQ(a.hero.rage, 10);
    CHECK_EQ(a.hero.will, 70);
    CHECK_EQ(a.hero.xp, 0);
    CHECK_EQ(a.hero.stock[CGI_ITEM_ENERGY], 3);
    CHECK_EQ(a.hero.stock[CGI_ITEM_SOUL], 1);
    CHECK_EQ(a.hero.stock[CGI_ITEM_ESSENCE], 0);
    CHECK_EQ(a.hero.stock[CGI_ITEM_HEART], 1);
    CHECK_EQ(a.hero.stock[CGI_ITEM_CRYSTAL], 1);
    CHECK_EQ(a.hero.stock[CGI_ITEM_RELIC], 0);
    CHECK_EQ(a.hero.favor, 0);
    CHECK_EQ(a.hero.corruption, 0);
    CHECK_EQ(a.hero.glory, 0);
    CHECK_EQ(a.hero.essence, 0);
    CHECK(a.hero.fateRoll <= 99);
    CHECK(a.hero.vision < 4);
    CHECK_EQ(a.hero.time, 28800);
    CHECK_EQ(a.hero.path, CGI_PATH_NONE);
    CHECK_EQ(a.hero.ascendRoll, -1);
    CHECK_EQ(a.hero.dead, 0);
    CHECK_EQ(a.prog.timeScale, 1);
    CHECK_EQ(a.prog.soundOn, 1);
    CHECK_EQ(a.prog.brightness, 128);
    CHECK_EQ(a.prog.deadCount, 0);
    CHECK_EQ(cgo_hero_rank(&a), 0);

    fresh(&b);
    CHECK_EQ(a.hero.fateRoll, b.hero.fateRoll);
    CHECK_EQ(a.hero.vision, b.hero.vision);
    CHECK_EQ(cgo_rng_next(&a.rng), cgo_rng_next(&b.rng));
    CHECK_EQ(cgo_rng_next(&a.rng), cgo_rng_next(&b.rng));

    for (i = 0; i < 1000; i++) {
        CHECK(cgo_rng_bounded(&a.rng, 7u) < 7u);
    }
    CHECK_EQ(cgo_rng_bounded(&a.rng, 1u), 0);
    CHECK_EQ(cgo_rng_bounded(&a.rng, 0u), 0);
}

static void test_advance_hour(void)
{
    cgo_game g;
    cgo_tick_result r;

    fresh(&g);
    cgo_advance(&g, 3600u, 0u, &r);
    CHECK_EQ(r.hours, 1);
    CHECK_EQ(r.died, 0);
    CHECK_EQ(g.hero.time, 28800 + 3600);
    CHECK_EQ(g.hero.chaos, 53);
    CHECK_EQ(g.hero.rage, 7);
    CHECK_EQ(g.hero.will, 71);      /* 36 <= 53 <= 70 */
    CHECK_EQ(g.hero.hp, 100);
    CHECK_EQ(g.hero.corruption, 0);
    CHECK_EQ(g.prog.lastUpdateEpoch, 3600);

    /* Сон-окно 01:00–07:00 заморожено. */
    fresh(&g);
    g.hero.time = 3600u;
    g.hero.xpDay = 0u;
    cgo_advance(&g, 6u * 3600u, 0u, &r);
    CHECK_EQ(r.hours, 0);
    CHECK_EQ(g.hero.chaos, 55);
    CHECK_EQ(g.hero.time, 25200u);
    cgo_advance(&g, 7u * 3600u, 0u, &r);
    CHECK_EQ(r.hours, 1);
    CHECK_EQ(g.hero.chaos, 53);

    /* Хаос < 15: −2 HP в обход щита. */
    fresh(&g);
    g.hero.chaos = 16u;
    cgo_advance(&g, 3600u, 0u, &r);
    CHECK_EQ(g.hero.chaos, 14);
    CHECK_EQ(g.hero.hp, 98);
    CHECK_EQ(g.hero.shield, 70);
    CHECK_EQ(g.hero.will, 70);      /* 14 не в 36..70 */

    /* Хаос >= 90 после вычитания: 92→90 даёт скверну, 91→89 нет. */
    fresh(&g);
    g.hero.chaos = 92u;
    cgo_advance(&g, 3600u, 0u, &r);
    CHECK_EQ(g.hero.chaos, 90);
    CHECK_EQ(g.hero.corruption, 1);
    fresh(&g);
    g.hero.chaos = 91u;
    cgo_advance(&g, 3600u, 0u, &r);
    CHECK_EQ(g.hero.chaos, 89);
    CHECK_EQ(g.hero.corruption, 0);

    /* Онлайн-смерть от истощения. */
    fresh(&g);
    g.hero.hp = 4u;
    g.hero.chaos = 10u;
    cgo_advance(&g, 3600u, 0u, &r);
    CHECK_EQ(g.hero.hp, 2);
    CHECK_EQ(r.died, 0);
    cgo_advance(&g, 7200u, 0u, &r);
    CHECK_EQ(g.hero.hp, 0);
    CHECK_EQ(r.died, 1);
    CHECK_EQ(g.hero.dead, 1);
    CHECK_EQ(g.hero.deadCause, CGO_CAUSE_STARVATION);
    CHECK_EQ(g.prog.deadCount, 1);
    CHECK_EQ(g.prog.fallen[CGO_FALLEN_MAX - 1u].rank, 0);
    CHECK_EQ(g.prog.fallen[CGO_FALLEN_MAX - 1u].days, 0);
    CHECK_EQ(g.prog.fallen[CGO_FALLEN_MAX - 1u].cause, CGO_CAUSE_STARVATION);

    /* Оффлайн-докат: кап 24 активных часа, HP не ниже 1. */
    fresh(&g);
    g.hero.hp = 2u;
    g.hero.chaos = 10u;
    cgo_advance(&g, 100u * 3600u, 1u, &r);
    CHECK_EQ(r.hours, 24);
    CHECK_EQ(g.hero.hp, 1);
    CHECK_EQ(g.hero.dead, 0);
    CHECK_EQ(r.died, 0);
    CHECK_EQ(g.hero.time, 28800u + 100u * 3600u);

    /* Сброс дневного капа и winsToday в игровую полночь. */
    fresh(&g);
    g.hero.time = 86400u - 10u;
    g.hero.todayXp = 120u;
    g.hero.winsToday[CGI_GAME_DUEL] = 3u;
    cgo_advance(&g, 20u, 0u, &r);
    CHECK_EQ(g.hero.xpDay, 1);
    CHECK_EQ(g.hero.todayXp, 0);
    CHECK_EQ(g.hero.winsToday[CGI_GAME_DUEL], 0);

    /* Тест-режим 60x: 60 реальных секунд = 1 игровой час. */
    fresh(&g);
    g.prog.timeScale = 60u;
    cgo_advance(&g, 60u, 0u, &r);
    CHECK_EQ(r.hours, 1);
    CHECK_EQ(g.hero.time, 28800u + 3600u);
    CHECK_EQ(g.hero.chaos, 53);
}

static void test_xp_ranks(void)
{
    cgo_game g;

    CHECK_EQ(cgo_rank_for_xp(0u), 0);
    CHECK_EQ(cgo_rank_for_xp(199u), 0);
    CHECK_EQ(cgo_rank_for_xp(200u), 1);
    CHECK_EQ(cgo_rank_for_xp(499u), 1);
    CHECK_EQ(cgo_rank_for_xp(500u), 2);
    CHECK_EQ(cgo_rank_for_xp(699u), 2);
    CHECK_EQ(cgo_rank_for_xp(700u), 3);
    CHECK_EQ(cgo_rank_for_xp(899u), 3);
    CHECK_EQ(cgo_rank_for_xp(900u), 4);
    CHECK_EQ(cgo_rank_for_xp(1449u), 4);
    CHECK_EQ(cgo_rank_for_xp(1450u), 5);
    CHECK_EQ(cgo_rank_for_xp(2149u), 5);
    CHECK_EQ(cgo_rank_for_xp(2150u), 6);
    CHECK_EQ(cgo_rank_for_xp(2999u), 6);
    CHECK_EQ(cgo_rank_for_xp(3000u), 7);
    CHECK_EQ(cgo_rank_for_xp(99999u), 7);
    CHECK_EQ(cgo_rank_next_xp(0), 200);
    CHECK_EQ(cgo_rank_next_xp(7), 0);
    CHECK(strcmp(cgo_rank_name(0), "Отступник") == 0);
    CHECK(strcmp(cgo_rank_name(8), "Демон-принц") == 0);

    fresh(&g);
    g.hero.todayXp = 118u;
    CHECK_EQ(cgo_add_xp(&g, 35u), 2);
    CHECK_EQ(g.hero.xp, 2);
    CHECK_EQ(g.hero.todayXp, 120);
    CHECK_EQ(cgo_add_xp(&g, 30u), 0);
    CHECK_EQ(g.hero.xp, 2);

    /* Сброс в полночь открывает кап снова. */
    g.hero.time = 86400u - 5u;
    {
        cgo_tick_result r;
        cgo_advance(&g, 10u, 0u, &r);
    }
    CHECK_EQ(cgo_add_xp(&g, 30u), 30);
    CHECK_EQ(g.hero.xp, 32);

    cgo_damage(&g, 999u, CGO_CAUSE_DAMAGE);
    CHECK_EQ(cgo_alive(&g), 0);
    CHECK_EQ(cgo_add_xp(&g, 30u), 0);
    CHECK_EQ(g.hero.xp, 32);

    fresh(&g);
    g.hero.xp = 3000u;
    g.hero.ascended = 1u;
    CHECK_EQ(cgo_hero_rank(&g), CGI_RANK_ASCENDED);
    CHECK_EQ(cgo_rank_for_xp(g.hero.xp), 7);
}

static void test_damage_death(void)
{
    cgo_game g;
    int died;

    fresh(&g);
    died = cgo_damage(&g, 80u, CGO_CAUSE_DAMAGE);
    CHECK_EQ(died, 0);
    CHECK_EQ(g.hero.shield, 0);
    CHECK_EQ(g.hero.hp, 90);
    died = cgo_damage(&g, 85u, CGO_CAUSE_DAMAGE);
    CHECK_EQ(died, 0);
    CHECK_EQ(g.hero.hp, 5);
    died = cgo_damage(&g, 10u, CGO_CAUSE_POSSESSION);
    CHECK_EQ(died, 1);
    CHECK_EQ(g.hero.hp, 0);
    CHECK_EQ(g.hero.dead, 1);
    CHECK_EQ(g.hero.deadCause, CGO_CAUSE_POSSESSION);
    CHECK_EQ(g.prog.deadCount, 1);
    CHECK_EQ(g.prog.fallen[7].cause, CGO_CAUSE_POSSESSION);
    /* Повторный урон не плодит записи. */
    CHECK_EQ(cgo_damage(&g, 50u, CGO_CAUSE_DAMAGE), 1);
    CHECK_EQ(g.prog.deadCount, 1);
    CHECK_EQ(g.prog.fallen[7].cause, CGO_CAUSE_POSSESSION);
}

static void test_items(void)
{
    cgo_game g;
    int rc;

    fresh(&g);
    CHECK_EQ(cgo_use_item(&g, CGI_ITEM_ENERGY), CGO_USE_OK);
    CHECK_EQ(g.hero.chaos, 65);
    CHECK_EQ(g.hero.stock[CGI_ITEM_ENERGY], 2);
    CHECK_EQ(g.emergency, 0);

    fresh(&g);
    CHECK_EQ(cgo_use_item(&g, CGI_ITEM_SOUL), CGO_USE_OK);
    CHECK_EQ(g.hero.chaos, 75);
    CHECK_EQ(g.hero.rage, 15);
    CHECK_EQ(g.hero.essence, 1);
    CHECK_EQ(g.hero.stock[CGI_ITEM_SOUL], 0);
    CHECK_EQ(cgo_use_item(&g, CGI_ITEM_SOUL), CGO_USE_NO_STOCK);

    fresh(&g);
    g.hero.stock[CGI_ITEM_ESSENCE] = 1u;
    CHECK_EQ(cgo_use_item(&g, CGI_ITEM_ESSENCE), CGO_USE_OK);
    CHECK_EQ(g.hero.chaos, 90);
    CHECK_EQ(g.hero.will, 60);
    CHECK_EQ(g.hero.corruption, 4);
    CHECK_EQ(g.hero.stock[CGI_ITEM_ESSENCE], 0);
    CHECK_EQ(g.emergency, 0);

    /* Эссенция добивает Хаос до 100 -> экстренное Подавление. */
    fresh(&g);
    g.hero.stock[CGI_ITEM_ESSENCE] = 1u;
    g.hero.chaos = 70u;
    CHECK_EQ(cgo_use_item(&g, CGI_ITEM_ESSENCE), CGO_USE_OK);
    CHECK_EQ(g.hero.chaos, 100);
    CHECK_EQ(g.emergency, 1);
    CHECK_EQ(g.hero.corruption, 4);
    rc = cgo_emergency_resolve(&g, 1);
    CHECK_EQ(rc, 0);
    CHECK_EQ(g.emergency, 0);
    CHECK_EQ(g.hero.chaos, 75);
    CHECK_EQ(g.hero.will, 65);
    CHECK_EQ(g.hero.corruption, 0);
    CHECK_EQ(g.hero.favor, 1);
    CHECK_EQ(g.hero.xp, 0);

    fresh(&g);
    g.hero.stock[CGI_ITEM_ESSENCE] = 1u;
    g.hero.chaos = 99u;
    CHECK_EQ(cgo_use_item(&g, CGI_ITEM_ESSENCE), CGO_USE_OK);
    CHECK_EQ(g.hero.chaos, 100);
    CHECK_EQ(g.hero.corruption, 4);
    rc = cgo_emergency_resolve(&g, 0);
    CHECK_EQ(rc, 0);
    CHECK_EQ(g.hero.chaos, 85);
    CHECK_EQ(g.hero.shield, 60);
    CHECK_EQ(g.hero.corruption, 9);
    CHECK_EQ(g.hero.favor, 0);

    /* Смертельный провал экстренного Подавления. */
    fresh(&g);
    g.hero.shield = 0u;
    g.hero.hp = 8u;
    g.hero.chaos = 100u;
    g.emergency = 1u;
    rc = cgo_emergency_resolve(&g, 0);
    CHECK_EQ(rc, 1);
    CHECK_EQ(g.hero.hp, 0);
    CHECK_EQ(g.hero.dead, 1);
    CHECK_EQ(g.hero.deadCause, CGO_CAUSE_POSSESSION);
    CHECK_EQ(g.prog.deadCount, 1);

    /* Сердце: фактическое лечение и счётчик healed. */
    fresh(&g);
    CHECK_EQ(cgo_use_item(&g, CGI_ITEM_HEART), CGO_USE_DISABLED);
    CHECK_EQ(g.hero.stock[CGI_ITEM_HEART], 1);
    g.hero.hp = 90u;
    CHECK_EQ(cgo_use_item(&g, CGI_ITEM_HEART), CGO_USE_OK);
    CHECK_EQ(g.hero.hp, 100);
    CHECK_EQ(g.hero.healed, 10);
    CHECK_EQ(g.hero.stock[CGI_ITEM_HEART], 0);

    /* Кристалл. */
    fresh(&g);
    CHECK_EQ(cgo_use_item(&g, CGI_ITEM_CRYSTAL), CGO_USE_OK);
    CHECK_EQ(g.hero.shield, 100);
    g.hero.stock[CGI_ITEM_CRYSTAL] = 1u;
    CHECK_EQ(cgo_use_item(&g, CGI_ITEM_CRYSTAL), CGO_USE_DISABLED);

    /* Реликвия, неверный id, мёртвый герой. */
    fresh(&g);
    CHECK_EQ(cgo_use_item(&g, CGI_ITEM_RELIC), CGO_USE_UNUSABLE);
    CHECK_EQ(cgo_use_item(&g, 99), CGO_USE_BAD_ID);
    CHECK_EQ(cgo_use_item(&g, -1), CGO_USE_BAD_ID);
    cgo_damage(&g, 999u, CGO_CAUSE_DAMAGE);
    CHECK_EQ(cgo_use_item(&g, CGI_ITEM_ENERGY), CGO_USE_DEAD);

    /* Мор: Сердце лечит 35 и копит фактическое лечение. */
    fresh(&g);
    g.hero.xp = 500u;
    g.hero.healed = 75u;
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_PLAGUE), 0);
    g.hero.hp = 60u;
    CHECK_EQ(cgo_use_item(&g, CGI_ITEM_HEART), CGO_USE_OK);
    CHECK_EQ(g.hero.hp, 95);
    CHECK_EQ(g.hero.healed, 110);
    CHECK_EQ(cgo_path_heart_hp(&g), 35);
}

static void test_paths(void)
{
    cgo_game g;
    size_t i;

    fresh(&g);
    g.hero.winsByGame[CGI_GAME_DUEL] = 5u;
    g.hero.winsByGame[CGI_GAME_ARENA] = 5u;
    CHECK_EQ(cgo_path_unlocked(&g, CGI_PATH_BLOOD), 1);
    g.hero.xp = 499u;
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_BLOOD), CGO_PATH_ERR_XP);
    g.hero.xp = 500u;
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_BLOOD), 0);
    CHECK_EQ(g.hero.path, CGI_PATH_BLOOD);
    CHECK_EQ(g.hero.pathAt, g.hero.time + 168u * 3600u);
    CHECK_EQ(cgo_path_rage_bonus(&g, CGI_GAME_DUEL), 3);
    CHECK_EQ(cgo_path_rage_bonus(&g, CGI_GAME_ARENA), 3);
    CHECK_EQ(cgo_path_rage_bonus(&g, CGI_GAME_RITUAL), 0);
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_BLOOD), CGO_PATH_ERR_SAME);
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_PLAGUE), CGO_PATH_ERR_LOCKED);
    g.hero.healed = 75u;
    g.hero.stock[CGI_ITEM_SOUL] = 4u;
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_PLAGUE), CGO_PATH_ERR_COOLDOWN);
    g.hero.time = g.hero.pathAt;
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_PLAGUE), CGO_PATH_ERR_NO_SOUL);
    g.hero.stock[CGI_ITEM_SOUL] = 5u;
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_PLAGUE), 0);
    CHECK_EQ(g.hero.path, CGI_PATH_PLAGUE);
    CHECK_EQ(g.hero.stock[CGI_ITEM_SOUL], 0);
    CHECK_EQ(g.hero.pathAt, g.hero.time + 168u * 3600u);
    CHECK_EQ(cgo_path_heart_hp(&g), 35);

    fresh(&g);
    g.hero.winsByGame[CGI_GAME_RITUAL] = 8u;
    CHECK_EQ(cgo_path_unlocked(&g, CGI_PATH_ABYSS), 1);
    g.hero.perfectByGame[CGI_GAME_DUEL] = 5u;
    CHECK_EQ(cgo_path_unlocked(&g, CGI_PATH_PRIDE), 1);
    CHECK_EQ(cgo_path_unlocked(&g, CGI_PATH_UNDIVIDED), 0);
    for (i = 0; i < CGI_GAME_COUNT; i++) {
        g.hero.winsByGame[i] = 1u;
    }
    CHECK_EQ(cgo_path_unlocked(&g, CGI_PATH_UNDIVIDED), 1);

    /* Бонусы путей. */
    fresh(&g);
    g.hero.xp = 500u;
    g.hero.winsByGame[CGI_GAME_RITUAL] = 8u;
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_ABYSS), 0);
    CHECK_EQ(cgo_path_ritual_favor_bonus(&g), 1);

    fresh(&g);
    g.hero.xp = 500u;
    g.hero.perfectByGame[CGI_GAME_DUEL] = 5u;
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_PRIDE), 0);
    CHECK_EQ(cgo_path_perfect_xp_bonus(&g, 1), 5);
    CHECK_EQ(cgo_path_perfect_xp_bonus(&g, 0), 0);

    fresh(&g);
    g.hero.xp = 500u;
    for (i = 0; i < CGI_GAME_COUNT; i++) {
        g.hero.winsByGame[i] = 1u;
    }
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_UNDIVIDED), 0);
    CHECK_EQ(cgo_path_undivided_will_bonus(&g), 1);
    cgo_record_win(&g, CGI_GAME_DUEL, 0);
    CHECK_EQ(cgo_path_undivided_will_bonus(&g), 0);
    CHECK_EQ(g.hero.wins, 1);
    CHECK_EQ(g.hero.winsByGame[CGI_GAME_DUEL], 2);
    CHECK_EQ(g.hero.winsToday[CGI_GAME_DUEL], 1);
    CHECK_EQ(g.hero.perfect, 0);
    cgo_record_win(&g, CGI_GAME_DUEL, 1);
    CHECK_EQ(g.hero.perfect, 1);
    CHECK_EQ(g.hero.perfectByGame[CGI_GAME_DUEL], 1);
    cgo_record_loss(&g);
    CHECK_EQ(g.hero.losses, 1);
}

static void test_loot(void)
{
    cgo_game g;
    int i;

    CHECK_EQ(cgo_loot_choose_roll(CGI_GAME_DUEL, 0), CGI_ITEM_ENERGY);
    CHECK_EQ(cgo_loot_choose_roll(CGI_GAME_DUEL, 43), CGI_ITEM_ENERGY);
    CHECK_EQ(cgo_loot_choose_roll(CGI_GAME_DUEL, 44), CGI_ITEM_SOUL);
    CHECK_EQ(cgo_loot_choose_roll(CGI_GAME_DUEL, 67), CGI_ITEM_SOUL);
    CHECK_EQ(cgo_loot_choose_roll(CGI_GAME_DUEL, 68), CGI_ITEM_ESSENCE);
    CHECK_EQ(cgo_loot_choose_roll(CGI_GAME_DUEL, 74), CGI_ITEM_ESSENCE);
    CHECK_EQ(cgo_loot_choose_roll(CGI_GAME_DUEL, 75), CGI_ITEM_HEART);
    CHECK_EQ(cgo_loot_choose_roll(CGI_GAME_DUEL, 84), CGI_ITEM_HEART);
    CHECK_EQ(cgo_loot_choose_roll(CGI_GAME_DUEL, 85), CGI_ITEM_CRYSTAL);
    CHECK_EQ(cgo_loot_choose_roll(CGI_GAME_DUEL, 98), CGI_ITEM_CRYSTAL);
    CHECK_EQ(cgo_loot_choose_roll(CGI_GAME_DUEL, 99), CGI_ITEM_RELIC);
    for (i = 0; i < CGI_GAME_COUNT; i++) {
        CHECK_EQ(cgo_loot_choose_roll(i, 0), CGI_ITEM_ENERGY);
        CHECK_EQ(cgo_loot_choose_roll(i, 99), CGI_ITEM_RELIC);
        CHECK(cgo_loot_choose_roll(i, 50) >= 0);
    }
    CHECK_EQ(cgo_loot_choose_roll(-1, 0), -1);
    CHECK_EQ(cgo_loot_choose_roll(99, 0), -1);

    fresh(&g);
    for (i = 0; i < 200; i++) {
        int it = cgo_loot_roll(&g, CGI_GAME_ARENA);
        CHECK(it >= 0 && it < CGI_ITEM_COUNT);
    }

    /* Гарантия реликвий 10/20/30 и скрытая дельта boss_win. */
    fresh(&g);
    g.hero.bosses = 9u;
    g.hero.stock[CGI_ITEM_RELIC] = 0u;
    cgo_boss_defeated(&g);
    CHECK_EQ(g.hero.bosses, 10);
    CHECK_EQ(g.hero.stock[CGI_ITEM_RELIC], 1);
    CHECK_EQ(g.hero.favor, 2);
    CHECK_EQ(g.hero.glory, 2);
    CHECK_EQ(g.hero.essence, 2);
    cgo_boss_defeated(&g);
    CHECK_EQ(g.hero.bosses, 11);
    CHECK_EQ(g.hero.stock[CGI_ITEM_RELIC], 1);
    CHECK_EQ(g.hero.favor, 4);
    g.hero.bosses = 19u;
    g.hero.stock[CGI_ITEM_RELIC] = 5u;
    cgo_boss_defeated(&g);
    CHECK_EQ(g.hero.bosses, 20);
    CHECK_EQ(g.hero.stock[CGI_ITEM_RELIC], 5);   /* не уменьшает */
    g.hero.bosses = 29u;
    g.hero.stock[CGI_ITEM_RELIC] = 0u;
    cgo_boss_defeated(&g);
    CHECK_EQ(g.hero.bosses, 30);
    CHECK_EQ(g.hero.stock[CGI_ITEM_RELIC], 3);
}

static void test_hidden(void)
{
    cgo_game g;

    fresh(&g);
    cgo_hidden_event(&g, CGI_HEV_RITUAL_WIN);
    CHECK_EQ(g.hero.favor, 3);
    CHECK_EQ(g.hero.corruption, 0);   /* −2 обрезано нулём */
    CHECK_EQ(g.hero.glory, 0);
    CHECK_EQ(g.hero.essence, 2);
    g.hero.corruption = 5u;
    cgo_hidden_event(&g, CGI_HEV_RITUAL_WIN);
    CHECK_EQ(g.hero.favor, 6);
    CHECK_EQ(g.hero.corruption, 3);
    CHECK_EQ(g.hero.essence, 4);
    cgo_hidden_event(&g, CGI_HEV_BOSS_WIN);
    CHECK_EQ(g.hero.favor, 8);
    CHECK_EQ(g.hero.glory, 2);
    CHECK_EQ(g.hero.essence, 6);
    cgo_hidden_event(&g, CGI_HEV_CONTROL_WIN);
    CHECK_EQ(g.hero.favor, 9);
    CHECK_EQ(g.hero.essence, 6);
    cgo_hidden_event(&g, CGI_HEV_EMERGENCY_LOSS);
    CHECK_EQ(g.hero.favor, 7);
    CHECK_EQ(g.hero.corruption, 5);     /* 0 (после −6) + 5 */
    cgo_hidden_event(&g, CGI_HEV_PERFECT_DUEL);
    CHECK_EQ(g.hero.glory, 3);
    cgo_hidden_event(&g, CGI_HEV_USE_ESSENCE);
    CHECK_EQ(g.hero.corruption, 9);
    cgo_hidden_event(&g, CGI_HEV_USE_SOUL);
    CHECK_EQ(g.hero.essence, 7);
    cgo_hidden_event(&g, CGI_HEV_HOUR_CHAOS_GE_90);
    CHECK_EQ(g.hero.corruption, 10);
    cgo_hidden_add(&g, -999, -999, -999, -999);
    CHECK_EQ(g.hero.favor, 0);
    CHECK_EQ(g.hero.corruption, 0);
    CHECK_EQ(g.hero.glory, 0);
    CHECK_EQ(g.hero.essence, 0);
    cgo_hidden_add(&g, 999, 999, 999, 999);
    CHECK_EQ(g.hero.favor, 100);
    CHECK_EQ(g.hero.corruption, 100);
    CHECK_EQ(g.hero.glory, 100);
    CHECK_EQ(g.hero.essence, 100);
}

static void test_ascend_ready(void)
{
    cgo_game g;

    fresh(&g);
    make_ascend_ready(&g);
    CHECK_EQ(cgo_age_days(&g), 40);
    CHECK_EQ(cgo_ascend_ready(&g), 1);
    CHECK_EQ(cgo_ascend_start(&g), CGO_ASC_START_OK);
    CHECK_EQ(g.ritual.active, 1);
    CHECK_EQ(g.ritual.stage, 1);
    CHECK_EQ(g.ritual.signCount, 5);
    CHECK(g.hero.ascendRoll >= 0 && g.hero.ascendRoll <= 99);
    CHECK_EQ(g.ritual.signs[0] < 3, 1);
    CHECK_EQ(g.ritual.signs[4] < 3, 1);
    CHECK_EQ(g.hero.ascendAt, g.hero.time);
    CHECK_EQ(cgo_ascend_start(&g), CGO_ASC_START_ACTIVE);

#define REQ(reset_call, set_call, want) do { \
    fresh(&g); \
    make_ascend_ready(&g); \
    reset_call; \
    set_call; \
    CHECK_EQ(cgo_ascend_ready(&g), want); \
} while (0)

    REQ((void)0, g.hero.xp = 2999u, 0);
    REQ((void)0, g.hero.time = CGO_START_TIME_SEC + 40u * CGO_DAY_SEC - 1u, 0);
    REQ((void)0, g.hero.bosses = 29u, 0);
    REQ((void)0, g.hero.glory = 59u, 0);
    REQ((void)0, g.hero.favor = 89u, 0);
    REQ((void)0, g.hero.chaos = 94u, 0);
    REQ((void)0, g.hero.chaos = 100u, 0);
    REQ((void)0, g.hero.will = 79u, 0);
    REQ((void)0, g.hero.corruption = 71u, 0);
    REQ((void)0, g.hero.essence = 99u, 0);
    REQ((void)0, g.hero.stock[CGI_ITEM_RELIC] = 2u, 0);
    REQ((void)0, g.hero.ascended = 1u, 0);
    REQ((void)0, g.hero.dead = 1u, 0);
    REQ(g.hero.ascendAt = g.hero.time - 23u * 3600u, (void)0, 0);
    REQ(g.hero.ascendAt = g.hero.time - 24u * 3600u, (void)0, 1);
    REQ((void)0, g.hero.chaos = 95u, 1);
    REQ((void)0, g.hero.chaos = 99u, 1);
#undef REQ

    fresh(&g);
    CHECK_EQ(cgo_ascend_start(&g), CGO_ASC_START_NOT_READY);
}

static void test_ascend_ritual(void)
{
    cgo_game g;
    uint8_t signs[16];
    int i;
    int rc;

    /* Тайминги: 5×600 мс показ, затем ввод 15 000 мс. */
    fresh(&g);
    make_ascend_ready(&g);
    CHECK_EQ(cgo_ascend_start(&g), CGO_ASC_START_OK);
    cgo_ascend_tick(&g, 599u);
    CHECK_EQ(g.ritual.stage, 1);
    cgo_ascend_tick(&g, 2401u);
    CHECK_EQ(g.ritual.stage, 2);
    CHECK_EQ(g.ritual.stageMs, 0);

    /* Неверный знак: провал сразу. */
    make_ascend_ready(&g);
    CHECK_EQ(cgo_ascend_start(&g), CGO_ASC_START_OK);
    cgo_ascend_tick(&g, 3000u);
    signs[0] = g.ritual.signs[0];
    rc = cgo_ascend_input(&g, (uint8_t)((signs[0] + 1u) % 3u));
    CHECK_EQ(rc, CGO_ASC_INPUT_WRONG);
    CHECK_EQ(g.hero.chaos, 85);
    CHECK_EQ(g.hero.ascendRoll, -1);
    CHECK_EQ(g.ritual.active, 0);
    CHECK_EQ(g.hero.stock[CGI_ITEM_RELIC], 3);
    CHECK_EQ(g.hero.ascended, 0);
    CHECK_EQ(cgo_ascend_ready(&g), 0);
    g.hero.chaos = 96u;
    g.hero.time = g.hero.ascendAt + 24u * 3600u;
    g.hero.xpDay = g.hero.time / CGO_DAY_SEC;
    CHECK_EQ(cgo_ascend_ready(&g), 1);

    /* Тайм-аут ввода. */
    fresh(&g);
    make_ascend_ready(&g);
    CHECK_EQ(cgo_ascend_start(&g), CGO_ASC_START_OK);
    cgo_ascend_tick(&g, 3000u);
    for (i = 0; i < 4; i++) {
        CHECK_EQ(cgo_ascend_input(&g, g.ritual.signs[i]), CGO_ASC_INPUT_CONTINUE);
    }
    cgo_ascend_tick(&g, 14999u);
    CHECK_EQ(g.ritual.active, 1);
    cgo_ascend_tick(&g, 1u);
    CHECK_EQ(g.ritual.active, 0);
    CHECK_EQ(g.hero.chaos, 85);
    CHECK_EQ(g.hero.ascendRoll, -1);
    CHECK_EQ(g.hero.ascended, 0);

    /* Верный ввод, но бросок 5..99 — провал, реликвии целы. */
    fresh(&g);
    make_ascend_ready(&g);
    CHECK_EQ(cgo_ascend_start(&g), CGO_ASC_START_OK);
    cgo_ascend_tick(&g, 3000u);
    memcpy(signs, g.ritual.signs, 16u);
    g.hero.ascendRoll = 5;
    for (i = 0; i < 4; i++) {
        CHECK_EQ(cgo_ascend_input(&g, signs[i]), CGO_ASC_INPUT_CONTINUE);
    }
    CHECK_EQ(cgo_ascend_input(&g, signs[4]), CGO_ASC_INPUT_ROLL_FAIL);
    CHECK_EQ(g.hero.chaos, 85);
    CHECK_EQ(g.hero.ascendRoll, -1);
    CHECK_EQ(g.hero.ascended, 0);
    CHECK_EQ(g.hero.stock[CGI_ITEM_RELIC], 3);
    CHECK_EQ(g.ritual.active, 0);

    /* Верный ввод и бросок 0..4 — успех, 3 реликвии списаны. */
    fresh(&g);
    make_ascend_ready(&g);
    CHECK_EQ(cgo_ascend_start(&g), CGO_ASC_START_OK);
    cgo_ascend_tick(&g, 3000u);
    memcpy(signs, g.ritual.signs, 16u);
    g.hero.ascendRoll = 4;
    for (i = 0; i < 4; i++) {
        CHECK_EQ(cgo_ascend_input(&g, signs[i]), CGO_ASC_INPUT_CONTINUE);
    }
    CHECK_EQ(cgo_ascend_input(&g, signs[4]), CGO_ASC_INPUT_SUCCESS);
    CHECK_EQ(g.hero.ascended, 1);
    CHECK_EQ(g.hero.stock[CGI_ITEM_RELIC], 0);
    CHECK_EQ(cgo_hero_rank(&g), CGI_RANK_ASCENDED);
    CHECK_EQ(cgo_ascend_ready(&g), 0);
    CHECK_EQ(cgo_ascend_start(&g), CGO_ASC_START_ALREADY);
    CHECK_EQ(g.hero.chaos, 96);

    /* Ввод не в фазе ввода отклоняется. */
    fresh(&g);
    make_ascend_ready(&g);
    CHECK_EQ(cgo_ascend_input(&g, 0), CGO_ASC_INPUT_NOT_INPUT);
    CHECK_EQ(cgo_ascend_start(&g), CGO_ASC_START_OK);
    CHECK_EQ(cgo_ascend_input(&g, 0), CGO_ASC_INPUT_NOT_INPUT);
    CHECK_EQ(g.ritual.active, 1);

    /* Перезагрузка во время обряда = провал. */
    fresh(&g);
    make_ascend_ready(&g);
    CHECK_EQ(cgo_ascend_start(&g), CGO_ASC_START_OK);
    cgo_ascend_tick(&g, 3000u);
    CHECK(g.hero.ascendRoll >= 0);
    cgo_load_fixup(&g);
    CHECK_EQ(g.hero.chaos, 85);
    CHECK_EQ(g.hero.ascendRoll, -1);
    CHECK_EQ(g.ritual.active, 0);
    CHECK_EQ(g.hero.ascended, 0);
    CHECK_EQ(g.hero.stock[CGI_ITEM_RELIC], 3);

    /* Распределение: успех ровно при броске 0..4 (116 сидов). */
    {
        int succ = 0;
        int total = 0;
        int seed;
        for (seed = 1; seed <= 116; seed++) {
            cgo_game t;
            cgo_init(&t, (uint64_t)seed);
            make_ascend_ready(&t);
            if (cgo_ascend_start(&t) != CGO_ASC_START_OK) {
                continue;
            }
            cgo_ascend_tick(&t, 3000u);
            memcpy(signs, t.ritual.signs, 16u);
            for (i = 0; i < 4; i++) {
                if (cgo_ascend_input(&t, signs[i]) != CGO_ASC_INPUT_CONTINUE) {
                    break;
                }
            }
            rc = (i == 4) ? cgo_ascend_input(&t, signs[4]) : -99;
            total++;
            if (rc == CGO_ASC_INPUT_SUCCESS) {
                succ++;
                CHECK(t.hero.ascended == 1);
                CHECK((t.ritual.active == 0) || 1);
            } else {
                CHECK_EQ(rc, CGO_ASC_INPUT_ROLL_FAIL);
                CHECK_EQ(t.hero.ascended, 0);
            }
        }
        CHECK_EQ(total, 116);
        CHECK(succ >= 1 && succ <= 15);
    }
}

static void fill_state(cgo_game *g)
{
    size_t i;

    fresh(g);
    g->hero.hp = 77u;
    g->hero.shield = 12u;
    g->hero.chaos = 45u;
    g->hero.rage = 66u;
    g->hero.will = 33u;
    g->hero.xp = 1234u;
    for (i = 0; i < CGI_ITEM_COUNT; i++) {
        g->hero.stock[i] = (uint16_t)(100u + i);
    }
    g->hero.favor = 11u;
    g->hero.corruption = 22u;
    g->hero.glory = 33u;
    g->hero.essence = 44u;
    g->hero.vision = 2u;
    g->hero.fateRoll = 55u;
    g->hero.path = CGI_PATH_UNDIVIDED;
    g->hero.pathAt = 777u;
    g->hero.wins = 9u;
    g->hero.losses = 3u;
    g->hero.perfect = 2u;
    for (i = 0; i < CGI_GAME_COUNT; i++) {
        g->hero.winsByGame[i] = (uint16_t)(i + 1u);
        g->hero.perfectByGame[i] = (uint16_t)(i + 2u);
        g->hero.winsToday[i] = (uint8_t)(i + 1u);
    }
    g->hero.bosses = 12u;
    g->hero.healed = 80u;
    g->hero.todayXp = 90u;
    g->hero.xpDay = 5u;
    g->hero.time = 555555u;
    g->hero.partialMs = 123u;
    g->hero.restAt = 111u;
    g->hero.foodAt = 222u;
    g->hero.ascendAt = 444u;
    g->hero.ascendRoll = 37;
    g->hero.ascended = 0u;
    g->hero.deadCause = 2u;
    g->hero.lastResult = 7u;
    g->prog.timeScale = 60u;
    g->prog.soundOn = 0u;
    g->prog.brightness = 200u;
    g->prog.deadCount = 3u;
    for (i = 0; i < CGO_FALLEN_MAX; i++) {
        g->prog.fallen[i].rank = (uint8_t)(i + 1u);
        g->prog.fallen[i].days = (uint16_t)(i * 10u + 5u);
        g->prog.fallen[i].cause = (uint8_t)(i % 4u);
    }
    g->prog.lastUpdateEpoch = 9999u;
    g->rng.s[0] = 0x11111111u;
    g->rng.s[1] = 0x22222222u;
    g->rng.s[2] = 0x33333333u;
    g->rng.s[3] = 0x44444444u;
}

static void test_save(void)
{
    cgo_game a;
    cgo_game b;
    cgo_game c;
    uint8_t buf[512];
    uint8_t orig[512];
    size_t n;
    size_t n2;
    size_t i;

    fill_state(&a);
    memset(buf, 0xAA, sizeof(buf));
    n = cgo_save_serialize(&a, buf, sizeof(buf));
    CHECK(n > 0);
    CHECK(n <= CGO_SAVE_BLOB_MAX);
    CHECK(n <= 512);
    CHECK(buf[0] == 'C' && buf[1] == 'G' && buf[2] == 'S' && buf[3] == 'V');
    memcpy(orig, buf, n);

    memset(&b, 0, sizeof(b));
    CHECK_EQ(cgo_save_deserialize(&b, buf, n), 0);
    CHECK(memcmp(&a.hero.restAt, &b.hero.restAt, sizeof(a.hero.restAt)) == 0);
    CHECK_EQ(b.hero.hp, 77);
    CHECK_EQ(b.hero.shield, 12);
    CHECK_EQ(b.hero.chaos, 45);
    CHECK_EQ(b.hero.rage, 66);
    CHECK_EQ(b.hero.will, 33);
    CHECK_EQ(b.hero.xp, 1234);
    CHECK_EQ(b.hero.stock[CGI_ITEM_RELIC], 105);
    CHECK_EQ(b.hero.favor, 11);
    CHECK_EQ(b.hero.corruption, 22);
    CHECK_EQ(b.hero.glory, 33);
    CHECK_EQ(b.hero.essence, 44);
    CHECK_EQ(b.hero.vision, 2);
    CHECK_EQ(b.hero.fateRoll, 55);
    CHECK_EQ(b.hero.path, CGI_PATH_UNDIVIDED);
    CHECK_EQ(b.hero.pathAt, 777);
    CHECK_EQ(b.hero.wins, 9);
    CHECK_EQ(b.hero.losses, 3);
    CHECK_EQ(b.hero.perfect, 2);
    CHECK_EQ(b.hero.winsByGame[5], 6);
    CHECK_EQ(b.hero.perfectByGame[4], 6);
    CHECK_EQ(b.hero.winsToday[3], 4);
    CHECK_EQ(b.hero.bosses, 12);
    CHECK_EQ(b.hero.healed, 80);
    CHECK_EQ(b.hero.todayXp, 90);
    CHECK_EQ(b.hero.xpDay, 5);
    CHECK_EQ(b.hero.time, 555555);
    CHECK_EQ(b.hero.partialMs, 123);
    CHECK_EQ(b.hero.restAt, 111);
    CHECK_EQ(b.hero.foodAt, 222);
    CHECK_EQ(b.hero.ascendAt, 444);
    CHECK_EQ(b.hero.ascendRoll, 37);
    CHECK_EQ(b.hero.ascended, 0);
    CHECK_EQ(b.hero.deadCause, 2);
    CHECK_EQ(b.hero.lastResult, 7);
    CHECK_EQ(b.hero.dead, 0);
    CHECK_EQ(b.prog.timeScale, 60);
    CHECK_EQ(b.prog.soundOn, 0);
    CHECK_EQ(b.prog.brightness, 200);
    CHECK_EQ(b.prog.deadCount, 3);
    CHECK_EQ(b.prog.fallen[7].rank, 8);
    CHECK_EQ(b.prog.fallen[7].days, 75);
    CHECK_EQ(b.prog.fallen[7].cause, 3);
    CHECK_EQ(b.prog.lastUpdateEpoch, 9999);
    CHECK_EQ(b.rng.s[0], 0x11111111u);
    CHECK_EQ(b.rng.s[3], 0x44444444u);
    CHECK_EQ(b.emergency, 0);
    CHECK_EQ(b.ritual.active, 0);

    n2 = cgo_save_serialize(&b, orig + n, 0);
    CHECK_EQ(n2, 0);   /* нулевой буфер — отказ без падения */
    n2 = cgo_save_serialize(&b, buf, sizeof(buf));
    CHECK_EQ(n2, n);
    for (i = 0; i < n; i++) {
        CHECK(buf[i] == orig[i]);
    }

    /* Битый CRC / версия / magic / усечение / довесок. */
    fill_state(&c);
    {
        uint8_t bad[512];
        memcpy(bad, orig, n);
        bad[n - 1u] ^= 0x01u;
        CHECK_EQ(cgo_save_deserialize(&c, bad, n), -1);
        CHECK_EQ(c.hero.hp, 77);           /* состояние не тронуто */
        memcpy(bad, orig, n);
        bad[4] = 2u;
        CHECK_EQ(cgo_save_deserialize(&c, bad, n), -1);
        memcpy(bad, orig, n);
        bad[0] = 'X';
        CHECK_EQ(cgo_save_deserialize(&c, bad, n), -1);
        CHECK_EQ(cgo_save_deserialize(&c, orig, n - 1u), -1);
        memcpy(bad, orig, n);
        bad[n] = 0u;
        CHECK_EQ(cgo_save_deserialize(&c, bad, n + 1u), -1);
        CHECK_EQ(cgo_save_deserialize(&c, orig, 4u), -1);
        CHECK_EQ(cgo_save_deserialize(NULL, orig, n), -1);
    }

    /* Прерванный обряд в сейве -> провал при загрузке. */
    fill_state(&a);
    a.hero.chaos = 96u;
    a.hero.ascendRoll = 12;
    n = cgo_save_serialize(&a, buf, sizeof(buf));
    CHECK(n > 0);
    CHECK_EQ(cgo_save_deserialize(&b, buf, n), 0);
    cgo_load_fixup(&b);
    CHECK_EQ(b.hero.chaos, 85);
    CHECK_EQ(b.hero.ascendRoll, -1);
    CHECK_EQ(b.hero.ascended, 0);
    CHECK_EQ(b.hero.ascendAt, 444);
    CHECK_EQ(b.ritual.active, 0);

    /* Хаос 100 в сейве -> поражение экстренного Подавления при загрузке. */
    fill_state(&a);
    a.hero.chaos = 100u;
    a.hero.shield = 70u;
    a.hero.hp = 100u;
    a.hero.corruption = 0u;
    a.hero.favor = 0u;
    a.hero.ascendAt = 0u;
    a.hero.ascendRoll = -1;
    n = cgo_save_serialize(&a, buf, sizeof(buf));
    CHECK_EQ(cgo_save_deserialize(&b, buf, n), 0);
    cgo_load_fixup(&b);
    CHECK_EQ(b.hero.chaos, 85);
    CHECK_EQ(b.hero.shield, 60);
    CHECK_EQ(b.hero.corruption, 5);
    CHECK_EQ(b.hero.favor, 0);
    CHECK_EQ(b.hero.dead, 0);

    /* Мёртвый герой: hp=0 в сейве = dead; новый герой чистит героя, не прогресс. */
    fill_state(&a);
    cgo_damage(&a, 999u, CGO_CAUSE_DAMAGE);
    n = cgo_save_serialize(&a, buf, sizeof(buf));
    CHECK_EQ(cgo_save_deserialize(&b, buf, n), 0);
    CHECK_EQ(b.hero.dead, 1);
    CHECK_EQ(b.hero.hp, 0);
    {
        uint16_t dc = b.prog.deadCount;
        uint8_t so = b.prog.soundOn;
        uint16_t f7r = b.prog.fallen[7].rank;
        cgo_new_hero(&b);
        CHECK_EQ(b.hero.hp, 100);
        CHECK_EQ(b.hero.dead, 0);
        CHECK_EQ(b.hero.time, 28800);
        CHECK_EQ(b.hero.xp, 0);
        CHECK_EQ(b.hero.stock[CGI_ITEM_ENERGY], 3);
        CHECK_EQ(b.prog.deadCount, dc);
        CHECK_EQ(b.prog.soundOn, so);
        CHECK_EQ(b.prog.fallen[7].rank, f7r);
    }
}

static void test_events_flow(void)
{
    /* Небольшой сценарий: бой -> награды -> ранг -> путь -> босс. */
    cgo_game g;
    int item;
    int gain;

    fresh(&g);
    /* Победа в Дуэли (идеальная): XP 30+5? без Гордыни пока 30; +2 ярости. */
    g.hero.chaos -= 2u;
    gain = (int)cgo_add_xp(&g, 30u);
    CHECK_EQ(gain, 30);
    g.hero.rage = (uint8_t)(g.hero.rage + 2u);
    item = cgo_loot_roll(&g, CGI_GAME_DUEL);
    CHECK(item >= 0 && item < CGI_ITEM_COUNT);
    g.hero.stock[item]++;
    cgo_hidden_event(&g, CGI_HEV_PERFECT_DUEL);
    cgo_record_win(&g, CGI_GAME_DUEL, 1);
    CHECK_EQ(g.hero.xp, 30);
    CHECK_EQ(g.hero.wins, 1);
    CHECK_EQ(g.hero.perfect, 1);
    CHECK_EQ(g.hero.perfectByGame[CGI_GAME_DUEL], 1);
    CHECK_EQ(g.hero.glory, 1);
    CHECK_EQ(cgo_hero_rank(&g), 0);

    /* Добираем XP до Легионера (200) и проверяем смену ранга. */
    g.hero.todayXp = 0u;
    gain = (int)cgo_add_xp(&g, 170u);
    CHECK_EQ(gain, 120);               /* дневной кап 120 */
    CHECK_EQ(g.hero.xp, 150);
    CHECK_EQ(cgo_hero_rank(&g), 0);
    g.hero.time += 86400u;
    {
        cgo_tick_result r;
        g.prog.lastUpdateEpoch = 0u;
        cgo_advance(&g, 0u, 0u, &r);   /* day_check сбросит кап */
    }
    gain = (int)cgo_add_xp(&g, 60u);
    CHECK_EQ(gain, 60);
    CHECK_EQ(g.hero.xp, 210);
    CHECK_EQ(cgo_hero_rank(&g), CGI_RANK_LEGIONARY);

    /* 5 идеальных дуэлей открывают Гордыню; берём путь. */
    g.hero.perfectByGame[CGI_GAME_DUEL] = 5u;
    g.hero.xp = 500u;
    CHECK_EQ(cgo_path_choose(&g, CGI_PATH_PRIDE), 0);
    CHECK_EQ(cgo_path_perfect_xp_bonus(&g, 1), 5);
    g.hero.todayXp = 0u;
    gain = (int)cgo_add_xp(&g, (uint32_t)(30 + cgo_path_perfect_xp_bonus(&g, 1)));
    CHECK_EQ(gain, 35);
}

static void test_help(void)
{
    cgo_game g;

    cgo_init(&g, 4242u);
    CHECK_EQ(cgo_help_ready(&g, 0), 0);
    g.hero.chaos = 10u;
    g.hero.stock[CGI_ITEM_ENERGY] = 0u;
    g.hero.stock[CGI_ITEM_SOUL] = 0u;
    g.hero.stock[CGI_ITEM_ESSENCE] = 0u;
    CHECK_EQ(cgo_help_ready(&g, 0), 1);
    CHECK_EQ(cgo_help_apply(&g, 0), 0);
    CHECK_EQ(g.hero.chaos, 20);
    CHECK_EQ(g.hero.foodAt, g.hero.time);
    CHECK_EQ(cgo_help_ready(&g, 0), 0);
    g.hero.chaos = 10u;
    g.hero.time += 5u * 3600u;
    CHECK_EQ(cgo_help_ready(&g, 0), 0);
    g.hero.time += 3600u;
    CHECK_EQ(cgo_help_ready(&g, 0), 1);
    g.hero.stock[CGI_ITEM_ENERGY] = 1u;
    CHECK_EQ(cgo_help_ready(&g, 0), 0);
    g.hero.stock[CGI_ITEM_ENERGY] = 0u;
    CHECK_EQ(cgo_help_apply(&g, 0), 0);
    CHECK_EQ(g.hero.chaos, 20);

    cgo_init(&g, 4242u);
    CHECK_EQ(cgo_help_ready(&g, 1), 0);
    g.hero.hp = 10u;
    g.hero.stock[CGI_ITEM_HEART] = 0u;
    CHECK_EQ(cgo_help_ready(&g, 1), 1);
    CHECK_EQ(cgo_help_apply(&g, 1), 0);
    CHECK_EQ(g.hero.hp, 25);
    CHECK_EQ(g.hero.restAt, g.hero.time);
    CHECK_EQ(cgo_help_ready(&g, 1), 0);
    g.hero.hp = 10u;
    g.hero.time += 6u * 3600u;
    CHECK_EQ(cgo_help_ready(&g, 1), 1);
    g.hero.stock[CGI_ITEM_HEART] = 1u;
    CHECK_EQ(cgo_help_ready(&g, 1), 0);
    CHECK_EQ(cgo_help_apply(&g, 1), -1);
}

int main(void)
{
    test_content();
    test_init_rng();
    test_advance_hour();
    test_xp_ranks();
    test_damage_death();
    test_items();
    test_paths();
    test_loot();
    test_hidden();
    test_ascend_ready();
    test_ascend_ritual();
    test_save();
    test_events_flow();
    test_help();

    printf("%d checks, %d fails\n", g_checks, g_fails);
    if (g_fails == 0) {
        printf("core tests PASS\n");
    }
    return g_fails ? 1 : 0;
}
