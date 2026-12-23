/* Сгенерировано tools/content/pack.py из JSON-файлов tools/content/ — руками не править. */
#ifndef CGI_CONTENT_H
#define CGI_CONTENT_H

#include <stddef.h>
#include <stdint.h>

#define CGI_CONTENT_SCHEMA_VERSION 1u
#define CGI_CONTENT_HASH 0xFC0F0F67u

#define CGI_RANK_COUNT 9
#define CGI_VISIBLE_RANK_COUNT 8
#define CGI_GAME_COUNT 6
#define CGI_ITEM_COUNT 6
#define CGI_PATH_COUNT 5
#define CGI_HIDDEN_DELTA_COUNT 8
#define CGI_TEXT_COUNT 57
#define CGI_RULE_KEY_COUNT 60
#define CGI_RANK_XP_NONE 0xFFFFu
#define CGI_RELIC_FLOOR_COUNT 3

/* Ранги: индексы = порядок ranks.json (8 видимых + 1 тайный). */
enum {
    CGI_RANK_RENEGADE = 0,
    CGI_RANK_LEGIONARY = 1,
    CGI_RANK_RAPTOR = 2,
    CGI_RANK_HAVOC = 3,
    CGI_RANK_JUGGERNAUT = 4,
    CGI_RANK_CHOSEN = 5,
    CGI_RANK_CHAMPION = 6,
    CGI_RANK_LORD = 7,
    CGI_RANK_ASCENDED = 8
};

/* Игры: индексы = порядок games.json. */
enum {
    CGI_GAME_DUEL = 0,
    CGI_GAME_INVASION = 1,
    CGI_GAME_RITUAL = 2,
    CGI_GAME_FORGE = 3,
    CGI_GAME_ARENA = 4,
    CGI_GAME_CONTROL = 5
};

/* Ресурсы: индексы = порядок items.json (энергия, душа, эссенция, сердце, кристалл, реликвия). */
enum {
    CGI_ITEM_ENERGY = 0,
    CGI_ITEM_SOUL = 1,
    CGI_ITEM_ESSENCE = 2,
    CGI_ITEM_HEART = 3,
    CGI_ITEM_CRYSTAL = 4,
    CGI_ITEM_RELIC = 5
};

/* Путь героя: 0 = нет пути; значения = id пути (индекс в таблице cgi_paths = путь−1). */
enum {
    CGI_PATH_NONE = 0,
    CGI_PATH_BLOOD = 1,
    CGI_PATH_PLAGUE = 2,
    CGI_PATH_ABYSS = 3,
    CGI_PATH_PRIDE = 4,
    CGI_PATH_UNDIVIDED = 5
};
#define CGI_PATH_TABLE_INDEX(p) ((size_t)((p) - 1u))

/* События скрытых шкал (индекс = порядок в rules.json hidden.deltas). */
enum {
    CGI_HEV_RITUAL_WIN = 0,
    CGI_HEV_BOSS_WIN = 1,
    CGI_HEV_CONTROL_WIN = 2,
    CGI_HEV_EMERGENCY_LOSS = 3,
    CGI_HEV_PERFECT_DUEL = 4,
    CGI_HEV_USE_ESSENCE = 5,
    CGI_HEV_USE_SOUL = 6,
    CGI_HEV_HOUR_CHAOS_GE_90 = 7
};

/* Тексты интерфейса (индекс = порядок texts.json). */
enum {
    CGI_TXT_UI_STATE_DEAD = 0,
    CGI_TXT_UI_STATE_CALM = 1,
    CGI_TXT_UI_STATE_WOUNDED = 2,
    CGI_TXT_UI_STATE_CRITICAL = 3,
    CGI_TXT_UI_STATE_PRAY = 4,
    CGI_TXT_UI_STATE_FIGHT = 5,
    CGI_TXT_UI_STATE_POSSESSED = 6,
    CGI_TXT_UI_STATE_RELOAD = 7,
    CGI_TXT_UI_STATE_OFFERING = 8,
    CGI_TXT_UI_STATE_STARVING = 9,
    CGI_TXT_HUD_HP = 10,
    CGI_TXT_HUD_SHIELD = 11,
    CGI_TXT_HUD_CHAOS = 12,
    CGI_TXT_HUD_RAGE = 13,
    CGI_TXT_HUD_WILL = 14,
    CGI_TXT_HUD_XP = 15,
    CGI_TXT_HUD_DAY = 16,
    CGI_TXT_PAGE_LAIR = 17,
    CGI_TXT_PAGE_GAMES = 18,
    CGI_TXT_PAGE_ITEMS = 19,
    CGI_TXT_PAGE_PATH = 20,
    CGI_TXT_PAGE_CHRONICLE = 21,
    CGI_TXT_PAGE_SETTINGS = 22,
    CGI_TXT_RES_WIN = 23,
    CGI_TXT_RES_LOSE = 24,
    CGI_TXT_RES_PERFECT = 25,
    CGI_TXT_RES_NEW_RANK = 26,
    CGI_TXT_RES_XP_LIMIT = 27,
    CGI_TXT_RES_RAGE_SAVE = 28,
    CGI_TXT_RES_TO_LAIR = 29,
    CGI_TXT_RES_DAMAGE = 30,
    CGI_TXT_RES_LOOT = 31,
    CGI_TXT_RES_SCORE = 32,
    CGI_TXT_RES_RAGE_HINT = 33,
    CGI_TXT_SCR_HALL_OF_GLORY = 34,
    CGI_TXT_SCR_HALL_EMPTY = 35,
    CGI_TXT_SCR_PRAYER = 36,
    CGI_TXT_HINT_HOLD_B = 37,
    CGI_TXT_HINT_BACK = 38,
    CGI_TXT_HINT_CANCEL = 39,
    CGI_TXT_HINT_AVAILABLE_RAPTOR = 40,
    CGI_TXT_PATH_NONE = 41,
    CGI_TXT_HELP_OFFERING = 42,
    CGI_TXT_HELP_REST = 43,
    CGI_TXT_SET_SOUND = 44,
    CGI_TXT_SET_BRIGHTNESS = 45,
    CGI_TXT_SET_TIME = 46,
    CGI_TXT_SET_SLEEP = 47,
    CGI_TXT_SET_RESET = 48,
    CGI_TXT_CAUSE_STARVATION = 49,
    CGI_TXT_CAUSE_DAMAGE = 50,
    CGI_TXT_CAUSE_POSSESSION = 51,
    CGI_TXT_SCENE_ASCEND_1 = 52,
    CGI_TXT_SCENE_ASCEND_2 = 53,
    CGI_TXT_STATUS_LOCKED_RANK = 54,
    CGI_TXT_STATUS_NO_CHAOS = 55,
    CGI_TXT_STATUS_FORGE_CLOSED = 56
};

/* Ключи правил мини-игр (индекс в cgi_game.rules). */
enum {
    CGI_RULE_ACCEL = 0,
    CGI_RULE_ALLOWED_ERRORS = 1,
    CGI_RULE_ANSWER_DEADLINE_MS = 2,
    CGI_RULE_ATTACKS = 3,
    CGI_RULE_ATTEMPTS = 4,
    CGI_RULE_BRAKE = 5,
    CGI_RULE_BREACHES = 6,
    CGI_RULE_CHAIN_LENGTHS_0 = 7,
    CGI_RULE_CHAIN_LENGTHS_1 = 8,
    CGI_RULE_CHAIN_LENGTHS_2 = 9,
    CGI_RULE_COMBO_MAX_MS = 10,
    CGI_RULE_COMBO_MIN_MS = 11,
    CGI_RULE_COMBO_SHIELD = 12,
    CGI_RULE_COUNTER_MS = 13,
    CGI_RULE_EXCHANGE_MS = 14,
    CGI_RULE_EXCHANGES_PER_WAVE = 15,
    CGI_RULE_FIELD_X = 16,
    CGI_RULE_FINISHER_DEADLINE_MS = 17,
    CGI_RULE_GUARD_MS = 18,
    CGI_RULE_IMPULSE = 19,
    CGI_RULE_IMPULSE_INTERVAL_MS = 20,
    CGI_RULE_INACTIVE_MS = 21,
    CGI_RULE_INSIDE_MS = 22,
    CGI_RULE_INTERVAL_MS = 23,
    CGI_RULE_LAND_MS = 24,
    CGI_RULE_LANES = 25,
    CGI_RULE_PARRY_COMBO_SHIELD = 26,
    CGI_RULE_PARRY_FROM_MS = 27,
    CGI_RULE_PARRY_PERMILLE = 28,
    CGI_RULE_PARRY_UNTIL_MS = 29,
    CGI_RULE_PAUSE_MS = 30,
    CGI_RULE_PREP_MS = 31,
    CGI_RULE_RADIUS_PX = 32,
    CGI_RULE_REQUIRED_ANSWERS_0 = 33,
    CGI_RULE_REQUIRED_ANSWERS_1 = 34,
    CGI_RULE_REQUIRED_ANSWERS_2 = 35,
    CGI_RULE_REQUIRED_ANSWERS_3 = 36,
    CGI_RULE_REQUIRED_ANSWERS_4 = 37,
    CGI_RULE_REQUIRED_HITS = 38,
    CGI_RULE_REQUIRED_PARRIES = 39,
    CGI_RULE_RESPONSE_FROM_MS_0 = 40,
    CGI_RULE_RESPONSE_FROM_MS_1 = 41,
    CGI_RULE_RESPONSE_FROM_MS_2 = 42,
    CGI_RULE_RESPONSE_FROM_MS_3 = 43,
    CGI_RULE_RESPONSE_FROM_MS_4 = 44,
    CGI_RULE_RESPONSE_MS = 45,
    CGI_RULE_RESPONSE_TO_MS_0 = 46,
    CGI_RULE_RESPONSE_TO_MS_1 = 47,
    CGI_RULE_RESPONSE_TO_MS_2 = 48,
    CGI_RULE_RESPONSE_TO_MS_3 = 49,
    CGI_RULE_RESPONSE_TO_MS_4 = 50,
    CGI_RULE_ROUND_MS = 51,
    CGI_RULE_SCALE_MAX = 52,
    CGI_RULE_SHIELD_MAX = 53,
    CGI_RULE_SHOW_MS = 54,
    CGI_RULE_SPEED = 55,
    CGI_RULE_TARGETS = 56,
    CGI_RULE_VMAX = 57,
    CGI_RULE_WAVES = 58,
    CGI_RULE_ZONE_WIDTH = 59
};

typedef struct {
    const char *id;
    const char *name;
    uint16_t xp;            /* CGI_RANK_XP_NONE = тайный ранг без порога */
    uint8_t visible;
} cgi_rank;

typedef struct {
    const char *id;
    const char *title;
    const char *objective;
    uint16_t seconds;
    uint8_t chaos_cost;
    uint8_t xp_win;
    uint8_t xp_loss;
    uint8_t loss_damage;
    uint8_t win_rage;
    uint8_t win_will;
    uint8_t win_shield;
    uint8_t min_rank;       /* 1..8 = номер ранга (1 = Отступник) */
    uint8_t drop[CGI_ITEM_COUNT];   /* проценты, сумма 100 */
    int16_t rules[CGI_RULE_KEY_COUNT];
} cgi_game;

typedef struct {
    const char *id;
    const char *name;
    const char *desc;
    uint8_t start;
    int8_t hp;
    int8_t shield;
    int8_t chaos;
    int8_t rage;
    int8_t will;
} cgi_item;

typedef struct {
    const char *id;
    const char *name;
    const char *condition;
    const char *effect;
    int16_t need;           /* условие открытия (порог счётчика) */
    int16_t bonus;          /* величина бонуса пути */
} cgi_path;

typedef struct {
    const char *id;
    int8_t favor;
    int8_t corruption;
    int8_t glory;
    int8_t essence;
} cgi_hidden_delta;

typedef struct {
    const char *id;
    const char *text;
} cgi_text;

typedef struct {
    uint8_t daily_xp_cap;
    uint8_t sleep_from_hour;
    uint8_t sleep_to_hour;
    int8_t hour_chaos;
    int8_t hour_rage;
    uint8_t hour_low_threshold;
    int8_t hour_low_hp;
    uint8_t hour_will_from;
    uint8_t hour_will_to;
    int8_t hour_will_bonus;
    uint8_t offline_max_hours;
    uint8_t offline_hp_floor;
    uint8_t help_cooldown_hours;
    uint8_t help_chaos_under;
    uint8_t help_chaos_to;
    uint8_t help_hp_under;
    uint8_t help_hp_to;
    uint8_t emergency_trigger;
    uint8_t emergency_win_chaos;
    uint8_t emergency_loss_chaos;
    uint8_t emergency_loss_damage;
    uint8_t emergency_win_will;
    uint8_t rage_save_min;
    uint8_t rage_save_cost;
    uint8_t rage_save_max_per_run;
    uint8_t hidden_start[4];        /* favor, corruption, glory, essence */
    uint16_t fate_roll_min;
    uint16_t fate_roll_max;
    uint8_t vision_mod;
    uint16_t path_min_xp;
    uint16_t path_change_hours;
    uint8_t path_change_soul;
    uint16_t asc_min_days;
    uint8_t asc_bosses;
    uint8_t asc_favor;
    uint8_t asc_glory;
    uint8_t asc_chaos_min;
    uint8_t asc_chaos_max;
    uint8_t asc_will;
    uint8_t asc_corruption_max;
    uint8_t asc_essence;
    uint8_t asc_relics;
    uint8_t asc_cooldown_hours;
    uint16_t asc_hold_ms;
    uint16_t asc_show_ms;
    uint16_t asc_input_ms;
    uint8_t asc_signs;
    uint8_t asc_success_roll_max;
    uint8_t asc_consume_relics;
    uint8_t asc_fail_chaos;
    uint8_t asc_roll_max;
} cgi_tuning;

typedef struct {
    uint32_t hash;
    const cgi_rank *ranks;
    size_t rank_count;
    const cgi_game *games;
    size_t game_count;
    const cgi_item *items;
    size_t item_count;
    const cgi_path *paths;
    size_t path_count;
    const cgi_hidden_delta *hidden_deltas;
    size_t hidden_delta_count;
    const cgi_text *texts;
    size_t text_count;
    const cgi_tuning *tuning;
    const uint8_t *relic_floor_boss;    /* номера боссов: 10, 20, 30 */
    const uint8_t *relic_floor_relics;  /* до какого запаса доводить реликвии */
    size_t relic_floor_count;
} cgi_content;

extern const cgi_rank cgi_ranks[CGI_RANK_COUNT];
extern const cgi_game cgi_games[CGI_GAME_COUNT];
extern const cgi_item cgi_items[CGI_ITEM_COUNT];
extern const cgi_path cgi_paths[CGI_PATH_COUNT];
extern const cgi_hidden_delta cgi_hidden_deltas[CGI_HIDDEN_DELTA_COUNT];
extern const cgi_text cgi_texts[CGI_TEXT_COUNT];

const cgi_content *cgi_content_get(void);

#endif /* CGI_CONTENT_H */
