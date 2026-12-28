#ifndef WAH_EMU_H
#define WAH_EMU_H

#include <stdint.h>

#include "fsm.h"
#include "game.h"
#include "mapwalk.h"
#include "mapmission.h"
#include "mapbattle.h"
#include "loadout.h"
#include "model.h"
#include "nav.h"
#include "progression.h"
#include "radar.h"

#define EMU_W 240
#define EMU_H 240
#define EMU_SCALE 3
#define EMU_FPS 30

#define EMU_TEXT_MAX 96
#define EMU_LIST_OPTS_MAX 6

#define EMU_RGB565(r, g, b) \
    ((uint16_t)((((unsigned)(r) & 0xF8u) << 8) | (((unsigned)(g) & 0xFCu) << 3) | \
                ((unsigned)(b) >> 3)))
#define EMU_COL_BG EMU_RGB565(0, 0, 0)
#define EMU_COL_FG EMU_RGB565(0, 255, 65)
#define EMU_COL_FG_DIM EMU_RGB565(0, 122, 44)
#define EMU_COL_RED EMU_RGB565(210, 36, 44)
#define EMU_COL_RED_BRIGHT EMU_RGB565(255, 42, 42)
#define EMU_COL_GOLD EMU_RGB565(200, 154, 52)
#define EMU_COL_GOLD_BRIGHT EMU_RGB565(255, 224, 122)
#define EMU_COL_BLUE EMU_RGB565(46, 94, 154)
#define EMU_COL_WHITE EMU_RGB565(232, 238, 240)
#define EMU_COL_STEEL EMU_RGB565(152, 164, 178)
#define EMU_COL_DARK EMU_RGB565(6, 18, 9)
#define EMU_COL_PANEL EMU_RGB565(13, 38, 18)
#define EMU_COL_PURPLE EMU_RGB565(155, 48, 255)      /* #9B30FF */
#define EMU_COL_PURPLE_DARK EMU_RGB565(26, 5, 46)    /* #1A052E */

/* T-0064: живые пиксель-анимации 6 состояний космодесантника (1/7, 3/7). */
#define EMU_ANIM_IDLE_MS 700          /* покой: 2 кадра */
#define EMU_ANIM_REPAIR_MS 250        /* ремонт в кузне: 3 кадра */
#define EMU_ANIM_PRAY_MS 900          /* молитва/искусство: 2 кадра */
#define EMU_ANIM_THIRST_MS 180        /* приступ жажды: 3 кадра */
#define EMU_ANIM_RAGE_MS 150          /* чёрная ярость / Рота Смерти: 3 кадра */
#define EMU_ANIM_WOUND_MS 800         /* критическое ранение: 2 кадра */
#define EMU_COL_VISOR_GREEN EMU_RGB565(85, 255, 85)    /* #55FF55 */
#define EMU_COL_VISOR_YELLOW EMU_RGB565(255, 255, 85)  /* #FFFF55 */
#define EMU_COL_IRON_DARK EMU_RGB565(20, 20, 20)       /* #141414 */
#define EMU_COL_IRON_MID EMU_RGB565(38, 38, 38)        /* #262626 */
#define EMU_COL_IRON_LIGHT EMU_RGB565(61, 61, 61)      /* #3D3D3D */
#define EMU_COL_WELD_WHITE EMU_RGB565(255, 255, 255)   /* #FFFFFF */
#define EMU_COL_SPARK_GOLD EMU_RGB565(255, 215, 0)     /* #FFD700 */
#define EMU_COL_SPARK_ORANGE EMU_RGB565(255, 102, 0)   /* #FF6600 */
#define EMU_COL_EMBER_RED EMU_RGB565(204, 51, 0)       /* #CC3300 */
#define EMU_COL_SMOKE_GREY EMU_RGB565(160, 160, 160)   /* #A0A0A0 */
#define EMU_COL_BEAM_GOLD EMU_RGB565(255, 215, 0)      /* #FFD700 */
#define EMU_COL_EYE_RED EMU_RGB565(255, 0, 0)          /* #FF0000 */
#define EMU_COL_BLIK_RED EMU_RGB565(255, 80, 80)       /* блик визора жажды */
#define EMU_COL_AURA_RED EMU_RGB565(211, 25, 25)       /* #D31919 */
#define EMU_COL_AURA_BRIGHT EMU_RGB565(255, 42, 42)    /* #FF2A2A */
#define EMU_COL_CROSS_RED EMU_RGB565(255, 26, 26)      /* #FF1A1A */
#define EMU_COL_CHALICE_RED EMU_RGB565(255, 26, 26)    /* #FF1A1A */
#define EMU_COL_ARC_BLUE EMU_RGB565(0, 191, 255)       /* #00BFFF */
#define EMU_COL_BLOOD_RED EMU_RGB565(204, 0, 0)        /* #CC0000 */

/* v3.3: тексты и геометрия, общие для рендера и самотеста. */
#define EMU_RITUAL_QUICK_SEC 3
/* T-0102: красная вспышка экрана при уроне (~200 мс) и «УКУС» над бойцом. */
#define EMU_DMG_FLASH_MS 200.0
#define EMU_BITE_SHOW_MS 500.0
/* T-0079d: ритуал-испытание (Чаша/Молитва) — 3 импульса по 800 мс = 2.4 с. */
#define EMU_TRIAL_IMPULSES 3
#define EMU_TRIAL_IMPULSE_MS 800.0
#define EMU_TRIAL_DUR_MS (EMU_TRIAL_IMPULSES * EMU_TRIAL_IMPULSE_MS)
#define EMU_TRIAL_ZONE_HALF 0.12     /* половина ширины зоны на полосе 0..1 */
#define EMU_TRIAL_BAR_X 30
#define EMU_TRIAL_BAR_Y 118
#define EMU_TRIAL_BAR_W 180
#define EMU_TRIAL_BAR_H 14
/* T-0130: подсказки навигации. Верхний уровень раздела — «A/C — РАЗДЕЛЫ»,
 * подэкран — «A/C — ВЫБОР · B — ОК · ДОЛГОЕ B — НАЗАД» (WAH_NAV_*). */
#define EMU_HINT_TOP WAH_NAV_HINT_TOP
#define EMU_HINT_SUB WAH_NAV_HINT_SUB
#define EMU_NAV_ANIM_MS 180.0 /* шторка входа/выхода подэкрана, реальные мс */
/* T-0135/T-0138: плашка счётчика разделов «[A] ◄ N/6 ► [C]» на верхнем уровне —
 * жёлтым в рамке (стрелки вернули, [A]/[C] рядом с ними); в подэкранах скрыта. */
#define EMU_COUNTER_Y 221
#define EMU_COUNTER_H 11
#define EMU_COUNTER_PAD 6
#define EMU_HINT_BRIDGE "[B] — ПРИКАЗ ДНЯ"
#define EMU_HINT_BRIDGE_DOSSIER "[B] — ДОСЬЕ"
#define EMU_HINT_BRIDGE_PATROL "[B] ДОСЬЕ · ДОЛГО [C] ОТОЗВАТЬ"
#define EMU_SORTIE_TITLE_FULL "ВЫСАДКА НА СКИТАЛЬЦА"
#define EMU_SORTIE_TITLE_SHORT "ВЫСАДКА"
#define EMU_SCALE_HP "ЗДОР"
#define EMU_SCALE_AR "БРОНЯ"
#define EMU_SCALE_TH "ЖАЖДА"
#define EMU_SCALE_RG "ЯРОСТЬ"
#define EMU_RADAR_CX 120
#define EMU_RADAR_CY 122
#define EMU_RADAR_R 88
#define EMU_RADAR_TOP_H 34
#define EMU_RADAR_BOTTOM_Y 211

/* T-0058: заставка «ВЫСАДКА» (дроп-под) перед стартом миссии. */
#define EMU_SPLASH_MS 2300.0          /* полная длительность, реальные мс (timeScale не влияет) */
#define EMU_SPLASH_PHASE2_MS 500.0    /* 0..0.5 с — вход сверху; 0.5..1.7 с — центр/искры */
#define EMU_SPLASH_PHASE3_MS 1700.0   /* 1.7..2.3 с — вспышка и затухание в чёрный */
#define EMU_SPLASH_POD_W 140
#define EMU_SPLASH_POD_H 193
#define EMU_SPLASH_POD_X 50           /* (240 - 140) / 2 */
#define EMU_SPLASH_POD_Y 23           /* (240 - 193) / 2; 216 — низ пода, ниже подсказки */
#define EMU_SPLASH_TITLE "ВЫСАДКА"
#define EMU_SPLASH_SUB "IX ЛЕГИОН // ШТУРМОВОЙ МОДУЛЬ"
#define EMU_SPLASH_HINT "[B] ПРОПУСТИТЬ"
#define EMU_SPLASH_HINT_END "[B] ДАЛЕЕ"

typedef enum {
    EMU_BTN_A = 0, /* VOL- / Left / Up */
    EMU_BTN_B = 1, /* BOOT / Space / Enter */
    EMU_BTN_C = 2, /* VOL+ / Right / Down */
    EMU_BTN_COUNT = 3
} EmuButton;

/* T-0087: плашки взаимодействия на карте (TZ_V6 §T-0087) — событие ставит
 * карту на паузу, в центре плашка с фразой, внизу [B] ПРОДОЛЖИТЬ. */
typedef enum {
    EMU_PLAQUE_NONE = 0,
    EMU_PLAQUE_DOOR_OPENED, /* «ГЕРМОДВЕРЬ ОТКРЫТА» */
    EMU_PLAQUE_DOOR_CLOSED, /* «ГЕРМОДВЕРЬ ЗАКРЫТА» (закрыта за собой) */
    EMU_PLAQUE_DOOR_LOCKED, /* попытка шага в закрытую дверь: [B] ОТКРЫТЬ */
    EMU_PLAQUE_RELIC,       /* «ВЫ НАШЛИ РЕЛИКВИЮ» */
    EMU_PLAQUE_BROTHER,     /* «ПРОПАВШИЙ БРАТ НАЙДЕН» */
    EMU_PLAQUE_MARKERS,     /* «СЛЕДЫ ЭКСПЕДИЦИИ НАЙДЕНЫ» */
    EMU_PLAQUE_HIVE,        /* «УЛЕЙ ЗАПЕЧАТАН» */
    EMU_PLAQUE_EXIT_LOCKED, /* эвакуационная дверь, цель не выполнена */
    EMU_PLAQUE_MISSION_DONE, /* «МИССИЯ ВЫПОЛНЕНА» */
    EMU_PLAQUE_AMBUSH,      /* T-0100: «ЗАСАДА» — скрытая ловушка */
    EMU_PLAQUE_TIME_UP,     /* T-0100: «ВРЕМЯ ВЫШЛО — УЛЕЙ ПРОСНУЛСЯ» */
    EMU_PLAQUE_GOAL_POINT,  /* T-0105: «ОСМОТРЕНО 1/2» / «ТЕРМИНАЛ ВКЛЮЧЁН» */
    EMU_PLAQUE_EXIT_OPEN,   /* T-0105: «ВЫХОД ОТКРЫТ» (все цели выполнены) */
    EMU_PLAQUE_WAVE         /* T-0107: «КСЕНОСЫ АТАКУЮТ» / «ВОЛНА N — ОХОТА» */
} EmuPlaqueKind;

/* T-0102: системные плашки миссии/боя снимаются ТОЛЬКО [C]; в бою [B] — рычаг 2. */
#define EMU_PLAQUE_HINT_CONTINUE "[C] ПРОДОЛЖИТЬ"
#define EMU_PLAQUE_HINT_OPEN "[C] ОТКРЫТЬ"
#define EMU_PLAQUE_T_DOOR_OPEN "ГЕРМОДВЕРЬ ОТКРЫТА"
#define EMU_PLAQUE_T_DOOR_CLOSED "ГЕРМОДВЕРЬ ЗАКРЫТА"
#define EMU_PLAQUE_T_RELIC "ВЫ НАШЛИ РЕЛИКВИЮ"
#define EMU_PLAQUE_T_BROTHER "ПРОПАВШИЙ БРАТ НАЙДЕН"
#define EMU_PLAQUE_T_MARKERS "СЛЕДЫ ЭКСПЕДИЦИИ НАЙДЕНЫ"
#define EMU_PLAQUE_T_HIVE "УЛЕЙ ЗАПЕЧАТАН"
#define EMU_PLAQUE_T_EXIT "ЭВАКУАЦИОННАЯ ДВЕРЬ"
#define EMU_PLAQUE_T_EXIT_CLOSED "ВЫХОД ЗАКРЫТ: ЦЕЛЬ НЕ ВЫПОЛНЕНА"
#define EMU_PLAQUE_T_DONE "МИССИЯ ВЫПОЛНЕНА"
#define EMU_PLAQUE_T_AMBUSH "ЗАСАДА"
#define EMU_PLAQUE_T_TIME_UP "ВРЕМЯ ВЫШЛО"
#define EMU_PLAQUE_T_TIME_UP_SUB "УЛЕЙ ПРОСНУЛСЯ"
/* T-0109: строка сводки при провале по таймеру (тяжёлое ранение, эвакуация). */
#define EMU_RESULT_WOUND_LINE "ТЯЖЁЛОЕ РАНЕНИЕ — ЭВАКУИРОВАН"
/* T-0107: плашка старта волны — первая волна и последующие. */
#define EMU_PLAQUE_T_WAVE_FIRST "КСЕНОСЫ АТАКУЮТ"
#define EMU_PLAQUE_T_WAVE_FMT "ВОЛНА %u — ОХОТА"
/* subtype объекта-сигнала «пропавший брат» (map json objects[].subtype). */
#define EMU_PLAQUE_SUBTYPE_BROTHER 0x0600u

/* T-0125: карусель из 7 страниц — КАМПАНИЯ убрана, список миссий живёт
 * внутри ВЫСАДКИ (первый пункт «МИССИИ»).
 * T-0130: вкладка ДОСЬЕ убрана из меню — 6 разделов; досье открывается
 * с Мостика [B] как подэкран (EMU_PAGE_BRIDGE + dossier_open). */
typedef enum {
    EMU_PAGE_BRIDGE = 0,
    EMU_PAGE_SORTIE,
    EMU_PAGE_RITUAL,
    EMU_PAGE_RELIQUARY,
    EMU_PAGE_CHRONICLE,
    EMU_PAGE_COGITATOR,
    EMU_PAGE_COUNT
} EmuPage;

enum {
    EMU_BRIGHT_100 = 0,
    EMU_BRIGHT_75,
    EMU_BRIGHT_50,
    EMU_BRIGHT_25,
    EMU_BRIGHT_COUNT
};

/* T-0059: свечи-алтарь на 3/7 РИТУАЛ (подраздел/активный ритуал «МОЛИТВА»).
 * Обе внутри рамки x=14..225, y=22..151; низ на y=147; спрайт бойца x=72..168. */
#define EMU_CANDLE_CLUSTER_W 38
#define EMU_CANDLE_CLUSTER_H 48
#define EMU_CANDLE_CLUSTER_X 178
#define EMU_CANDLE_CLUSTER_Y 100       /* 100+48-1 = 147 */
#define EMU_CANDLE_SINGLE_W 24
#define EMU_CANDLE_SINGLE_H 58
#define EMU_CANDLE_SINGLE_X 26
#define EMU_CANDLE_SINGLE_Y 90         /* 90+58-1 = 147 */

typedef struct {
    int is_patrol; /* 0 — активная вылазка (val=мин), 1 — патруль (val=ч) */
    int val;
    int available;
    char label[48];
} EmuSortieOpt;

/* T-0086: звук карты — трекер событий (звуковой слой sound.c, сэмплы 3DO).
 * Хранит счётчики прошлого кадра, таймер писка радара (интервал по дистанции
 * до ближайшего генокрада) и лог событий для самотеста. */
#define EMU_SND_EV_SLOTS 24
#define EMU_SND_LOG 64
typedef struct {
    uint32_t prev_shots;
    uint32_t prev_hits;
    uint32_t prev_kills;
    uint32_t prev_overheats;
    uint32_t prev_doors;   /* число закрытых дверей */
    uint32_t prev_waves;   /* waves_started */
    uint32_t prev_mob_hits;/* T-0092: удары генокрадов в ближнем бою (battle.mob_hits) */
    uint8_t prev_stepping;
    uint8_t growl_phase;   /* T-0092: чередование рыков growl_a/growl_b (волна) */
    uint8_t step_phase;    /* T-0092: чередование шагов step_l/step_r (нога) */
    uint8_t prev_splash;   /* T-0092: заставка «ВЫСАДКА» была активна */
    uint8_t splash_landed; /* T-0092: landing по фазе 2 заставки уже сыграл */
    uint32_t pending;      /* отложенные события кадра — битовая маска WAH_SND_* */
    uint32_t pings;        /* сколько раз пискнул радар */
    double ping_ms;        /* накопитель до следующего писка */
    double ping_interval_ms; /* текущий интервал писка (0 — цели нет) */
    int ping_dist;         /* дистанция до ближайшего генокрада, -1 — нет */
    uint32_t events[EMU_SND_EV_SLOTS]; /* счётчики по WAH_SND_* */
    uint8_t log[EMU_SND_LOG];          /* кольцо последних событий */
    int log_n;
    int log_pos;
} EmuSndState;

typedef struct Emu {
    uint16_t fb[EMU_W * EMU_H];
    wah_game g;

    /* T-0082: ходьба по карте кампании (TZ_V6 §T-0082) — слой поверх fsm. */
    int map_active;
    int map_idx;       /* индекс карты в emu_map_get() */
    wah_walk walk;
    wah_mission mission; /* T-0083: волны и цели миссии */
    wah_battle battle;   /* T-0084: бой на карте (автоогонь, heat, ближний бой) */

    /* T-0087: плашка взаимодействия на карте и пауза по событию. */
    int map_pause;             /* 1 — карта на паузе, идёт плашка */
    int map_pause_kind;        /* EmuPlaqueKind */
    const char *map_pause_title;
    const char *map_pause_sub;  /* вторая строка (напр. «ВЫХОД ЗАКРЫТ: …»), NULL — нет */
    const char *map_pause_hint; /* нижняя кнопка: [B] ПРОДОЛЖИТЬ / [B] ОТКРЫТЬ */
    int map_in_exit;           /* 1 — боец в exit-зоне (фронт для плашки входа) */
    uint32_t map_plaques;      /* счётчик показанных плашек (самотест) */
    /* T-0102: волна — счётчик волны/фрагов в HUD. T-0107: плашка старта
     * волны «КСЕНОСЫ АТАКУЮТ» / «ВОЛНА N — ОХОТА» вместо баннера. */
    uint16_t wave_seen;            /* сколько волн уже показано плашкой */
    double wave_banner_until_ms;   /* (старый баннер T-0102, оставлен полем) */
    uint32_t wave_banners;         /* счётчик плашек старта волны (самотест) */
    char wave_title_buf[32];       /* текст текущей плашки волны */
    /* T-0102: вспышка урона (~200 мс), «УКУС» после окна, подсказка блока. */
    double dmg_flash_until_ms;     /* до какого now_ms горит красная вспышка */
    uint32_t dmg_flashes;          /* счётчик вспышек (самотест) */
    uint32_t prev_battle_mob_hits; /* battle.mob_hits прошлого кадра */
    double bite_until_ms;          /* «УКУС» над бойцом до now_ms */

    /* T-0101: анти-спам [B] на плашках — плашку снимает только НОВОЕ нажатие
     * (после отпускания) и не раньше 300 мс после её появления. */
    double map_plaque_ms;      /* now_ms появления текущей плашки */
    int map_plaque_armed;      /* 1 — [B] нажата заново после появления плашки */

    /* T-0101: экран итогов миссии (после плашки done / ВРЕМЯ ВЫШЛО). */
    int map_results;           /* 1 — открыт экран итогов миссии */
    int map_res_ok;            /* 1 — ВЫПОЛНЕНА, 0 — ПРОВАЛ */
    int map_res_mission;       /* номер миссии 1..6 */
    char map_res_map[12];      /* id карты (tut3/cm1/...) */
    double map_res_time_s;     /* время миссии, с */
    uint16_t map_res_waves;    /* волн начато */
    uint16_t map_res_cleared;  /* волн зачищено */
    uint16_t map_res_kills;    /* фраги за миссию */
    uint32_t map_res_dmg;      /* получено урона за миссию */
    uint16_t map_res_hp;       /* HP на конец миссии */
    uint16_t map_res_ar;       /* AR на конец миссии */
    int map_res_req;           /* реквизиция (0 при провале) */
    int map_res_xp;            /* XP (0 при провале) */
    int map_res_relic;         /* индекс реликвии или -1 */

    /* T-0085: экран СБОР перед миссией (оружие/реликвия/баффы/прогноз). */
    int loadout_active;        /* 1 — открыт экран СБОР */
    const wah_map_def *loadout_def; /* карта, в которую пойдём после [B] В БОЙ */
    wah_loadout loadout;       /* текущий выбор слотов и реликвии */
    int loadout_row;           /* T-0089: 0 набор 1, 1 набор 2, 2 реликвия, 3 «[B] В БОЙ» */
    int loadout_ready;         /* 1 — применить сбор при emu_map_start */
    int map_has_loadout;       /* 1 — карта запущена со СБОРа */
    uint16_t map_buff_hp;      /* миссионная надбавка HP от реликвии */
    uint16_t map_buff_ar;      /* миссионная надбавка AR от реликвии */

    /* T-0088: экран выбора миссии кампании из Мостика (список 1..6, замки). */
    int mission_menu_active;   /* 1 — открыт экран выбора миссии */
    int mission_cursor;        /* 0..5 — выбранная миссия 1..6 */
    int mission_brief_active;  /* T-0105: 1 — экран брифинга миссии (до старта) */
    int mission_brief_back;    /* T-0105: 0 — назад в меню миссий, 1 — в список КАМПАНИИ */

    char save_path[512];
    int no_save;
    int had_save;
    int dirty;
    double last_save_ms;
    uint64_t seed;
    /* T-0139: seed миссии. 0 — от часов (новый при каждом старте миссии);
     * --selftest задаёт фиксированный (детерминизм тестов). */
    uint32_t mission_seed;
    uint32_t mission_prev_seed;

    uint32_t epoch;
    double epoch_acc_ms;
    double time_mult; /* ускорение игрового времени (отладка/самотест) */

    double now_ms;
    double boot_ms;
    unsigned long frames;

    int page; /* текущая страница карусели 0..5 (T-0130: 6 разделов) */
    /* T-0130: навигация — Досье как подэкран Мостика и шторка перехода. */
    int dossier_open;      /* 1 — открыт подэкран ДОСЬЕ (МОСТИК › ДОСЬЕ) */
    int nav_prev_depth;    /* глубина прошлого кадра (0 верх / 1 подэкран) */
    int nav_anim_dir;      /* 0 нет, +1 вход в подэкран, -1 выход */
    double nav_anim_start_ms;
    unsigned nav_anims;    /* счётчик переходов (самотест) */
    int sortie_cursor;
    /* T-0125: 0 — список ВЫСАДКИ (МИССИИ / ЗАЧИСТКА СКИТАЛЬЦА / ПОИСКОВАЯ МИССИЯ),
     * 1 — миссии режима (радар/патрули), 2 — список миссий кампании (6). */
    int sortie_screen;
    int sortie_list_cursor; /* T-0125: выбранный пункт списка ВЫСАДКИ 0..2 */
    int sortie_mode;        /* T-0079b: 0 — ЗАЧИСТКА СКИТАЛЬЦА, 1 — ПОИСКОВАЯ МИССИЯ */
    int ritual_cursor;
    int ritual_card;        /* 1 — открыта карточка-подменю ритуала в ST_LIST */
    int ritual_apoth_hp;    /* T-0102: выбранный объём HP Апотекариона (шаг 10) */
    int ritual_repair_ar;   /* T-0103: выбранный объём AR Ремонта (шаг 10) */
    int ritual_prayer_hours; /* T-0119: выбранная длительность Молитвы — 6 или 12 ч */
    int ritual_was_art;     /* T-0119: в прошлом кадре шла Молитва (для тоста завершения) */
    int ritual_quick_kind;  /* 0 нет; 1 ремонт, 2 апотекарион, 3 чаша (таймер) */
    double ritual_quick_until_ms;
    /* T-0079d: ритуал-испытание на 3 импульса (kind 3 — Чаша, 4 — Молитва). */
    int trial_active;
    int trial_kind;
    int trial_hits;
    int trial_resolved[EMU_TRIAL_IMPULSES];
    double trial_start_ms;
    double trial_zone_c[EMU_TRIAL_IMPULSES];
    int relic_tab;
    int relic_cursor;
    int chron_tab;
    int chron_scroll;
    int dossier_scroll; /* T-0118: скролл сводки реликвий на экране Досье */
    int cog_cursor;
    int cog_confirm;
    int patrol_cancel_confirm; /* T-0131: модалка «ОТОЗВАТЬ? [B] ДА / [C] НЕТ» */
    int brightness_idx;
    int sound_on;
    EmuSndState snd; /* T-0086: звуковые события карты (сэмплы 3DO) */
    int memorial_cursor;
    int death_phrase_idx;       /* T-0071: выбранная фраза экрана смерти */
    unsigned death_phrase_seq[3];
    int dc_phrase_idx;          /* T-0072: фраза экрана Роты Смерти */
    unsigned dc_phrase_seq;

    double flash_until_ms;
    uint16_t flash_color;
    char flash_text[48];
    /* T-0096: центр-сообщение радара (клин/перегрев) — крупно поверх круга.
     * kind: 0 — нет, 1 — перегрев/клин, 2 — клин прочищен. */
    double radar_msg_until_ms;
    int radar_msg_kind;
    uint8_t radar_prev_jammed;
    double toast_until_ms;
    char toast[64];

    /* T-0058: заставка «ВЫСАДКА» — слой эмулятора перед fsm_start_sortie/patrol. */
    int splash_active;
    int splash_done;          /* защита: fsm_start_* вызывается ровно один раз */
    int splash_is_patrol;     /* 0 — РАДАР (вылазка), 1 — ПАТРУЛЬ */
    int splash_val;           /* минуты (2/3/5) или часы (1/2/3) */
    double splash_start_ms;   /* e->now_ms старта; реальные мс, не timeScale */
    unsigned splash_start_count; /* сколько раз реально вызван fsm_start_* */

    /* T-0079b: снимок уровня/ранга на старте миссии и окно «НОВЫЙ РАНГ». */
    int mission_tracked;
    int mission_level0;
    int mission_rank0;
    int mission_th0;
    int mission_rg0;
    int rankup_active;
    int rankup_rank;
    int rankup_phrase;

    /* T-0079d: карточка дозор-события перед итогами поисковой миссии. */
    int card_active;
    int card_event;
    int card_choice;
    int card_done;
    char card_res[64];
    int last_state;

    /* T-0079a: крестики убитых на радаре (2.5 с, не больше 8). */
    uint32_t mark_until_ms[8];
    int mark_x[8];
    int mark_y[8];
    int mark_next;
    uint16_t mark_prev_kills;
    uint8_t mark_prev_active[WAH_MAX_BLIPS];
    uint8_t mark_prev_ring[WAH_MAX_BLIPS];
    uint8_t mark_prev_micro[WAH_MAX_BLIPS];
    uint16_t mark_prev_angle[WAH_MAX_BLIPS];

    int btn_down[EMU_BTN_COUNT];
    double btn_down_ms[EMU_BTN_COUNT];
    double btn_next_repeat_ms[EMU_BTN_COUNT];
    int btn_long_fired[EMU_BTN_COUNT];
    int btn_suppress[EMU_BTN_COUNT];
    int btn_radar_c_hold[EMU_BTN_COUNT];
} Emu;

void emu_init(Emu *e, uint64_t seed, const char *save_path, int fresh);
/* T-0139: фиксированный seed миссии для --selftest (0 — от часов). */
void emu_mission_seed_override(uint32_t seed);
void emu_finish_boot(Emu *e);
void emu_update(Emu *e, double dt_ms);
void emu_button_down(Emu *e, int button);
void emu_button_up(Emu *e, int button);
int emu_save(Emu *e);
void emu_reset_progress(Emu *e);
void emu_render(Emu *e);
void emu_toast(Emu *e, const char *msg);
void emu_flash(Emu *e, const char *text, uint16_t color, double ms);
void emu_advance_offline(Emu *e, uint32_t secs);
/* T-0082: войти в режим ходьбы по карте / выйти; 1 — вошли. */
int emu_map_start(Emu *e, const wah_map_def *def);
void emu_map_stop(Emu *e);
/* T-0085: экран СБОР перед миссией. 1 — открыт. */
int emu_loadout_open(Emu *e, const wah_map_def *def);
void emu_loadout_close(Emu *e);
/* T-0125: число пунктов списка ВЫСАДКИ (МИССИИ / ЗАЧИСТКА / ПОИСК). */
#define EMU_SORTIE_LIST_COUNT 3
/* T-0088: кампания — 6 карт, выбор миссии из Мостика и замки по missionsDone. */
int emu_mission_count(void);
const wah_map_def *emu_mission_map(int mission_no); /* 1..6 или NULL */
/* T-0125: имя миссии для экрана (id карты не показывается). */
const char *emu_mission_name(int mission_no);
int emu_mission_unlocked(const Emu *e, int mission_no);
int emu_mission_menu_open(Emu *e);
void emu_mission_menu_close(Emu *e);

int emu_sortie_option_count(const Emu *e);
/* T-0080: строка сводки TH/RG с честной атрибуцией (для selftest). */
int emu_curse_summary_line(const Emu *e, int is_rage, char *out, size_t cap);
int emu_sortie_option_get(const Emu *e, int idx, EmuSortieOpt *out);
int emu_sortie_choice_count(void);
int emu_sortie_choice_get(const Emu *e, int idx, EmuSortieOpt *out);
int emu_sortie_next_available(const Emu *e, int cur, int delta);
int emu_sortie_mode_available(const Emu *e, int mode);
int emu_sortie_next_in_mode(const Emu *e, int mode, int cur, int delta);
int emu_ritual_active_kind(const Emu *e);
double emu_ritual_remaining_ms(const Emu *e);
/* T-0103 (доп. 23.12): «ЗАНЯТ: АПОТЕКАРИОН (01:25)» пока идёт процедура. */
int emu_busy_line(const Emu *e, char *out, size_t cap);
/* T-0102: подсказка блока в ближнем бою: 0 нет, 1 ЖДИ ОКНО, 2 ЖМИ [B]!, 3 УКУС. */
int emu_melee_hint_state(const Emu *e);
/* T-0079d: испытание ритуала на 3 импульса (Чаша/Молитва). */
int emu_ritual_trial_active(const Emu *e);
int emu_ritual_trial_kind(const Emu *e);
int emu_ritual_trial_impulse(const Emu *e);
int emu_ritual_trial_hits(const Emu *e);
double emu_ritual_trial_pos(const Emu *e);
double emu_ritual_trial_zone_c(const Emu *e, int i);
/* v3.3: спрайт T-0053 для анимаций (rank * 6 + state; состояния calm/repair/pray/thirst/rage/wounded). */
int emu_bridge_sprite_state(const Emu *e);
int emu_bridge_sprite_index(const Emu *e);
/* T-0064: номер кадра живой анимации состояния (0..N-1) на момент now_ms. */
int emu_marine_anim_frame(int state, double now_ms);
/* T-0058: заставка «ВЫСАДКА» (0 — не идёт; 1..3 — фазы; elapsed в реальных мс). */
int emu_splash_active(const Emu *e);
int emu_splash_phase(const Emu *e);
double emu_splash_elapsed_ms(const Emu *e);

/* T-0130: модель навигации эмулятора (emu_core.c). */
int emu_nav_depth(const Emu *e); /* 0 — верхний раздел, 1 — подэкран */
int emu_nav_sub(const Emu *e);   /* wah_nav_sub текущего экрана */
int emu_nav_crumb(const Emu *e, char *out, size_t cap); /* 1 и крошки «A › Б» */
int emu_nav_anim_active(const Emu *e); /* 1 — идёт шторка входа/выхода */

/* Отрисовка/утилиты (emu_render.c). */
int emu_utf8_chars(const char *s);
uint16_t emu_color_shade(uint16_t c, int pct); /* T-0135: доступ к color_shade для selftest */
void emu_wrap_text(const char *src, int width_chars, char out[][EMU_TEXT_MAX],
                   int max_lines, int *out_lines);
void emu_save_bmp(const Emu *e, const char *path);

#endif /* WAH_EMU_H */
