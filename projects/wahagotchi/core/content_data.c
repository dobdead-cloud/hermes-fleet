/*
 * Сгенерировано tools/content/pack.py из JSON-файлов tools/content/ — руками не править.
 * Таблицы контента в C; источник — JSON-файлы в tools/content/ (схема v1).
 */
#include "content.h"


static const uint16_t g_pal_1[16] = { 0x7842, 0xB083, 0xE1C5, 0xF609, 0x18C3, 0x2945, 0x39E7, 0xDE34, 0x88E5, 0x5842, 0xCD04, 0x6B4D, 0xA0C4, 0xF739, 0x4082, 0xEF5D };
static const uint16_t g_pal_2[16] = { 0x5842, 0x88E5, 0x18C3, 0x2945, 0xDE34, 0xB083, 0x39E7, 0xEF5D, 0x4082, 0x6B4D, 0x7842, 0xCD04, 0xF739, 0xA0C4, 0x5268, 0x0861 };
static const char *const g_order_lines_3[] = { "skin_flesh_1", "skin_flesh_2", "skin_flesh_3" };
static const uint16_t g_pal_4[16] = { 0x68E5, 0x8967, 0xF739, 0xDE34, 0xCD04, 0x18C3, 0x2945, 0xA0C4, 0x79C9, 0xEF5D, 0x39E7, 0xB083, 0x5842, 0x4082, 0xF609, 0x6B4D };
static const char *const g_order_lines_5[] = { "skin_verm_1", "skin_verm_2", "skin_verm_3" };
static const uint16_t g_pal_6[16] = { 0xE584, 0xF609, 0x18C3, 0xEF5D, 0xB083, 0xDE34, 0x2945, 0x39E7, 0xCD04, 0x5842, 0x7842, 0xF739, 0x6B4D, 0x4082, 0xA0C4, 0x5268 };
static const char *const g_order_lines_7[] = { "skin_lam_1", "skin_lam_2", "skin_lam_3" };
static const char *const g_sector_enemies_8[] = { "genestealer_pure", "genestealer_claws" };
static const char *const g_sector_enemies_9[] = { "genestealer_pure", "genestealer_stalker", "genestealer_ceiling" };
static const char *const g_sector_enemies_10[] = { "hybrid_acolyte", "hybrid_orator", "genestealer_pure" };
static const char *const g_sector_enemies_11[] = { "genestealer_stalker", "genestealer_ceiling" };
static const char *const g_sector_enemies_12[] = { "hybrid_magus", "hybrid_orator", "hybrid_acolyte" };
static const char *const g_sector_enemies_13[] = { "daemon_warp_spawn", "daemon_warp_echo", "hybrid_acolyte" };
static const char *const g_day_text_14[] = { "Дисциплина важнее скорости.", "Каждый шаг — по уставу." };
static const char *const g_day_text_15[] = { "Больше опыта, больше усталости.", "И больше жажды к вечеру." };
static const char *const g_day_text_16[] = { "Служба приносит реквизицию.", "И редкие контакты чаще." };
static const char *const g_day_text_17[] = { "Ритуал гасит Ярость, но будит Жажду.", "Пей медленно." };
static const char *const g_day_text_18[] = { "Больше находок и реквизиции.", "И больше блипов на радаре." };
static const char *const g_day_text_19[] = { "Отдых и молитва.", "Ярость отступает на шаг." };
static const char *const g_day_text_20[] = { "Уход за бронёй и оружием.", "Снаряжение благодарит." };
static const char *const g_day_text_21[] = { "Слова о Сангвинии.", "Голос твёрдый, как камень." };
static const char *const g_day_text_22[] = { "Риск и добыча выше.", "Блипы сыплются чаще." };
static const char *const g_day_text_23[] = { "Служба павшим.", "Скромная реквизиция, тихая Ярость." };
static const char *const g_ev_text_24[] = { "Счётчик радиации трещит.", "Дозиметр не врёт, а очень хочет." };
static const char *const g_ev_ctext_25[] = { "Тень холоднее.", "И, кажется, чище." };
static const wah_content_effect g_ev_eff_26[] = {
    { 1u, 1u, -5, 0, NULL, 0, 0 },
    { 1u, 2u, -3, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_27 = { "wait", "Переждать в тени", g_ev_ctext_25, 2u, g_ev_eff_26, 2u };
static const char *const g_ev_ctext_28[] = { "Броня тёплая.", "Дышать труднее." };
static const wah_content_effect g_ev_eff_29[] = {
    { 1u, 1u, -12, 0, NULL, 0, 0 },
    { 0u, 1u, 1, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_30 = { "rush", "Рвануть через зал", g_ev_ctext_28, 2u, g_ev_eff_29, 2u };
static const wah_content_choice g_ev_choices_31[] = { g_ev_choice_27, g_ev_choice_30 };
static const char *const g_ev_text_32[] = { "Стены шевелятся.", "Это не тени." };
static const char *const g_ev_ctext_33[] = { "Спина к стене.", "Впереди — коридор." };
static const wah_content_effect g_ev_eff_34[] = {
    { 1u, 4u, 4, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_35 = { "hold", "Занять вдовую позицию", g_ev_ctext_33, 2u, g_ev_eff_34, 1u };
static const char *const g_ev_ctext_36[] = { "Шлюз далеко.", "Но он есть." };
static const wah_content_effect g_ev_eff_37[] = {
    { 1u, 1u, -8, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_38 = { "retreat", "Отступить к шлюзу", g_ev_ctext_36, 2u, g_ev_eff_37, 1u };
static const char *const g_ev_ctext_39[] = { "Узко. Зато не обойти." };
static const wah_content_effect g_ev_eff_40[] = {
    { 1u, 4u, 5, 0, NULL, 0, 0 },
    { 0u, 0u, 1, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_41 = { "fight", "Принять бой в коридоре", g_ev_ctext_39, 1u, g_ev_eff_40, 2u };
static const wah_content_choice g_ev_choices_42[] = { g_ev_choice_35, g_ev_choice_38, g_ev_choice_41 };
static const char *const g_ev_text_43[] = { "Хор поёт без ртов.", "Мелодия застревает в ушах." };
static const char *const g_ev_ctext_44[] = { "Гул не уходит.", "Он просто становится тише." };
static const wah_content_effect g_ev_eff_45[] = {
    { 1u, 5u, 4, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_46 = { "ears", "Зажать уши и идти", g_ev_ctext_44, 2u, g_ev_eff_45, 1u };
static const char *const g_ev_ctext_47[] = { "Тишина.", "Потом — аплодисменты из темноты." };
static const wah_content_effect g_ev_eff_48[] = {
    { 1u, 5u, -3, 0, NULL, 0, 0 },
    { 1u, 3u, 5, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_49 = { "sing", "Спеть в ответ", g_ev_ctext_47, 2u, g_ev_eff_48, 2u };
static const char *const g_ev_ctext_50[] = { "Хор сбивается.", "В этом есть что-то приятное." };
static const wah_content_effect g_ev_eff_51[] = {
    { 1u, 5u, 6, 0, NULL, 0, 0 },
    { 2u, 0u, 15, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_52 = { "altar", "Осквернить алтарь", g_ev_ctext_50, 2u, g_ev_eff_51, 2u };
static const wah_content_choice g_ev_choices_53[] = { g_ev_choice_46, g_ev_choice_49, g_ev_choice_52 };
static const char *const g_ev_text_54[] = { "Что-то плывёт вдоль борта.", "Тихо. Слишком тихо." };
static const char *const g_ev_ctext_55[] = { "Всплеск.", "Вода краснеет. Ненадолго." };
static const wah_content_effect g_ev_eff_56[] = {
    { 1u, 1u, -6, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_57 = { "shoot", "Выстрелить в воду", g_ev_ctext_55, 2u, g_ev_eff_56, 1u };
static const char *const g_ev_ctext_58[] = { "Суше.", "И видно дальше." };
static const wah_content_effect g_ev_eff_59[] = {
    { 1u, 1u, -4, 0, NULL, 0, 0 },
    { 0u, 1u, 1, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_60 = { "ledge", "Встать на выступ", g_ev_ctext_58, 2u, g_ev_eff_59, 2u };
static const char *const g_ev_ctext_61[] = { "Вода не отвечает.", "Пока." };
static const wah_content_effect g_ev_eff_62[] = {
    { 1u, 5u, 4, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_63 = { "go", "Идти дальше", g_ev_ctext_61, 2u, g_ev_eff_62, 1u };
static const wah_content_choice g_ev_choices_64[] = { g_ev_choice_57, g_ev_choice_60, g_ev_choice_63 };
static const char *const g_ev_text_65[] = { "Капитанский трон пуст.", "В кресле что-то дышит." };
static const char *const g_ev_ctext_66[] = { "Планшет под подлокотником.", "Тёплый." };
static const wah_content_effect g_ev_eff_67[] = {
    { 3u, 0u, 0, 0, "plate_bridge_command", 0, 0 }
};
static const wah_content_choice g_ev_choice_68 = { "inspect", "Осмотреть кресло", g_ev_ctext_66, 2u, g_ev_eff_67, 1u };
static const char *const g_ev_ctext_69[] = { "Не будить.", "Не сейчас." };
static const wah_content_effect g_ev_eff_70[] = {
    { 1u, 3u, 3, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_71 = { "leave", "Не трогать", g_ev_ctext_69, 2u, g_ev_eff_70, 1u };
static const char *const g_ev_ctext_72[] = { "Спинка высокая.", "Вид мрачный." };
static const wah_content_effect g_ev_eff_73[] = {
    { 1u, 5u, 5, 0, NULL, 0, 0 },
    { 2u, 0u, 20, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_74 = { "sit", "Занять место капитана", g_ev_ctext_72, 2u, g_ev_eff_73, 2u };
static const wah_content_choice g_ev_choices_75[] = { g_ev_choice_68, g_ev_choice_71, g_ev_choice_74 };
static const char *const g_ev_text_76[] = { "Голос считает до ста.", "На сорока семи сбивается." };
static const char *const g_ev_ctext_77[] = { "На сорока семи — пауза.", "Потом снова." };
static const wah_content_effect g_ev_eff_78[] = {
    { 1u, 5u, 6, 0, NULL, 0, 0 },
    { 0u, 2u, 1, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_79 = { "listen", "Слушать", g_ev_ctext_77, 2u, g_ev_eff_78, 2u };
static const char *const g_ev_ctext_80[] = { "Тишина звенит.", "Это лучше." };
static const wah_content_effect g_ev_eff_81[] = {
    { 1u, 1u, -5, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_82 = { "plug", "Заткнуть уши", g_ev_ctext_80, 2u, g_ev_eff_81, 1u };
static const wah_content_choice g_ev_choices_83[] = { g_ev_choice_79, g_ev_choice_82 };
static const char *const g_ev_text_84[] = { "Тебе снится чаша.", "Она полна до краёв." };
static const char *const g_ev_ctext_85[] = { "Вода ледяная.", "Сон отступает." };
static const wah_content_effect g_ev_eff_86[] = {
    { 1u, 4u, -6, 0, NULL, 0, 0 },
    { 1u, 1u, -3, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_87 = { "wake", "Проснуться и умыться", g_ev_ctext_85, 2u, g_ev_eff_86, 2u };
static const char *const g_ev_ctext_88[] = { "Сон становится явью.", "Ненадолго — легче." };
static const wah_content_effect g_ev_eff_89[] = {
    { 1u, 4u, -12, 0, NULL, 0, 0 },
    { 1u, 5u, 4, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_90 = { "drink", "Выпить до дна", g_ev_ctext_88, 2u, g_ev_eff_89, 2u };
static const wah_content_choice g_ev_choices_91[] = { g_ev_choice_87, g_ev_choice_90 };
static const char *const g_ev_text_92[] = { "Гимн поют на языке ножей.", "Слова ложатся на зубы." };
static const char *const g_ev_ctext_93[] = { "Слова не те.", "Но ритм правильный." };
static const wah_content_effect g_ev_eff_94[] = {
    { 1u, 5u, -5, 0, NULL, 0, 0 },
    { 1u, 3u, 4, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_95 = { "remember", "Вспомнить устав", g_ev_ctext_93, 2u, g_ev_eff_94, 2u };
static const char *const g_ev_ctext_96[] = { "Голос чужой.", "И всё-таки твой." };
static const wah_content_effect g_ev_eff_97[] = {
    { 1u, 5u, 8, 0, NULL, 0, 0 },
    { 0u, 0u, 1, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_98 = { "join", "Подпеть", g_ev_ctext_96, 2u, g_ev_eff_97, 2u };
static const wah_content_choice g_ev_choices_99[] = { g_ev_choice_95, g_ev_choice_98 };
static const char *const g_ev_text_100[] = { "Голод стучит в рёбра.", "Аптекарь не отзывается." };
static const char *const g_ev_ctext_101[] = { "Сухой паёк.", "Вкуснее, чем кажется." };
static const wah_content_effect g_ev_eff_102[] = {
    { 1u, 0u, 10, 0, NULL, 0, 0 },
    { 2u, 0u, -5, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_103 = { "eat", "Съесть что есть", g_ev_ctext_101, 2u, g_ev_eff_102, 2u };
static const char *const g_ev_ctext_104[] = { "Терпеть — тоже навык.", "Пока." };
static const wah_content_effect g_ev_eff_105[] = {
    { 1u, 4u, 5, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_106 = { "endure", "Потерпеть", g_ev_ctext_104, 2u, g_ev_eff_105, 1u };
static const wah_content_choice g_ev_choices_107[] = { g_ev_choice_103, g_ev_choice_106 };
static const char *const g_ev_text_108[] = { "Брат протягивает чашу.", "Красное. Ещё тёплое." };
static const char *const g_ev_ctext_109[] = { "Ярость отступает.", "Жажда — нет." };
static const wah_content_effect g_ev_eff_110[] = {
    { 1u, 5u, -8, 0, NULL, 0, 0 },
    { 1u, 4u, 5, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_111 = { "sip", "Отпить", g_ev_ctext_109, 2u, g_ev_eff_110, 2u };
static const char *const g_ev_ctext_112[] = { "Брат пожимает плечами.", "Он не обиделся." };
static const wah_content_effect g_ev_eff_113[] = {
    { 1u, 3u, 3, 0, NULL, 0, 0 },
    { 1u, 5u, 2, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_114 = { "refuse", "Отказаться", g_ev_ctext_112, 2u, g_ev_eff_113, 2u };
static const wah_content_choice g_ev_choices_115[] = { g_ev_choice_111, g_ev_choice_114 };
static const char *const g_ev_text_116[] = { "В отражении — чужое лицо.", "Оно улыбается первым." };
static const char *const g_ev_ctext_117[] = { "Осколки звенят.", "Один — смотрит." };
static const wah_content_effect g_ev_eff_118[] = {
    { 1u, 5u, -4, 0, NULL, 0, 0 },
    { 1u, 1u, -4, 0, NULL, 0, 0 },
    { 4u, 0u, 0, 0, NULL, 100, 0 }
};
static const wah_content_choice g_ev_choice_119 = { "break", "Разбить отражение", g_ev_ctext_117, 2u, g_ev_eff_118, 3u };
static const char *const g_ev_ctext_120[] = { "Лицо молодое.", "И очень знакомое." };
static const wah_content_effect g_ev_eff_121[] = {
    { 0u, 2u, 1, 0, NULL, 0, 0 },
    { 1u, 4u, 3, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_122 = { "remember", "Запомнить лицо", g_ev_ctext_120, 2u, g_ev_eff_121, 2u };
static const wah_content_choice g_ev_choices_123[] = { g_ev_choice_119, g_ev_choice_122 };
static const char *const g_ev_text_124[] = { "Командир смотрит на тебя.", "Решение остаётся за тобой." };
static const char *const g_ev_ctext_125[] = { "Терпение — тоже доспех." };
static const wah_content_effect g_ev_eff_126[] = {
    { 1u, 3u, 4, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_127 = { "patience", "Выбрать терпение", g_ev_ctext_125, 1u, g_ev_eff_126, 1u };
static const char *const g_ev_ctext_128[] = { "Ярость ближе.", "И честнее." };
static const wah_content_effect g_ev_eff_129[] = {
    { 1u, 5u, 5, 0, NULL, 0, 0 },
    { 0u, 0u, 1, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_130 = { "fury", "Выбрать ярость", g_ev_ctext_128, 2u, g_ev_eff_129, 2u };
static const wah_content_choice g_ev_choices_131[] = { g_ev_choice_127, g_ev_choice_130 };
static const char *const g_ev_text_132[] = { "Слухи об апотекарии.", "Обряд не для всех." };
static const char *const g_ev_ctext_133[] = { "Очередь длинна.", "Но ты в ней." };
static const wah_content_effect g_ev_eff_134[] = {
    { 1u, 3u, 3, 0, NULL, 0, 0 },
    { 1u, 4u, 3, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_135 = { "sign", "Записаться", g_ev_ctext_133, 2u, g_ev_eff_134, 2u };
static const char *const g_ev_ctext_136[] = { "Ещё не время.", "Наверное." };
static const wah_content_effect g_ev_eff_137[] = {
    { 1u, 1u, -4, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_138 = { "wait", "Подождать", g_ev_ctext_136, 2u, g_ev_eff_137, 1u };
static const wah_content_choice g_ev_choices_139[] = { g_ev_choice_135, g_ev_choice_138 };
static const char *const g_ev_text_140[] = { "Ветеран говорит о Рубиконе.", "В его голосе нет страха." };
static const char *const g_ev_ctext_141[] = { "Он говорит долго.", "Ты запоминаешь." };
static const wah_content_effect g_ev_eff_142[] = {
    { 0u, 2u, 1, 0, NULL, 0, 0 },
    { 1u, 3u, 3, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_143 = { "listen", "Слушать", g_ev_ctext_141, 2u, g_ev_eff_142, 2u };
static const char *const g_ev_ctext_144[] = { "Он замолкает.", "И больше не начинает." };
static const wah_content_effect g_ev_eff_145[] = {
    { 1u, 5u, 3, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_146 = { "interrupt", "Перебить", g_ev_ctext_144, 2u, g_ev_eff_145, 1u };
static const wah_content_choice g_ev_choices_147[] = { g_ev_choice_143, g_ev_choice_146 };
static const char *const g_ev_text_148[] = { "На складе не хватает болтов.", "Кто-то уже взял своё." };
static const char *const g_ev_ctext_149[] = { "Интендант хмурится.", "Но выписывает." };
static const wah_content_effect g_ev_eff_150[] = {
    { 2u, 0u, 10, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_151 = { "report", "Доложить", g_ev_ctext_149, 2u, g_ev_eff_150, 1u };
static const char *const g_ev_ctext_152[] = { "Тишина — тоже служба." };
static const wah_content_effect g_ev_eff_153[] = {
    { 2u, 0u, -8, 0, NULL, 0, 0 },
    { 1u, 3u, 2, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_154 = { "silence", "Промолчать", g_ev_ctext_152, 1u, g_ev_eff_153, 2u };
static const wah_content_choice g_ev_choices_155[] = { g_ev_choice_151, g_ev_choice_154 };
static const char *const g_ev_text_156[] = { "Капеллан пришёл без приглашения.", "Он редко приходит просто так." };
static const char *const g_ev_ctext_157[] = { "Он слушает.", "И не осуждает." };
static const wah_content_effect g_ev_eff_158[] = {
    { 1u, 5u, -6, 0, NULL, 0, 0 },
    { 1u, 3u, 4, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_159 = { "confess", "Исповедаться", g_ev_ctext_157, 2u, g_ev_eff_158, 2u };
static const char *const g_ev_ctext_160[] = { "Он уходит.", "Кажется, понял." };
static const wah_content_effect g_ev_eff_161[] = {
    { 1u, 5u, 2, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_162 = { "silent", "Отмолчаться", g_ev_ctext_160, 2u, g_ev_eff_161, 1u };
static const wah_content_choice g_ev_choices_163[] = { g_ev_choice_159, g_ev_choice_162 };
static const char *const g_ev_text_164[] = { "В нише — капсула с геносеменем.", "Тёплая. Живая." };
static const char *const g_ev_ctext_165[] = { "Капсула тяжёлая.", "Хорошая тяжесть." };
static const wah_content_effect g_ev_eff_166[] = {
    { 2u, 1u, 1, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_167 = { "take", "Забрать", g_ev_ctext_165, 2u, g_ev_eff_166, 1u };
static const char *const g_ev_ctext_168[] = { "Не твоё.", "Пока не твоё." };
static const wah_content_effect g_ev_eff_169[] = {
    { 1u, 3u, 3, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_170 = { "leave", "Оставить как есть", g_ev_ctext_168, 2u, g_ev_eff_169, 1u };
static const wah_content_choice g_ev_choices_171[] = { g_ev_choice_167, g_ev_choice_170 };
static const char *const g_ev_text_172[] = { "По вентиляции бегут крысы.", "Крупные. Слишком организованные." };
static const char *const g_ev_ctext_173[] = { "Пара не добежала.", "Остальные исчезли." };
static const wah_content_effect g_ev_eff_174[] = {
    { 1u, 1u, -3, 0, NULL, 0, 0 },
    { 2u, 0u, 5, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_175 = { "shoot", "Пустить очередь", g_ev_ctext_173, 2u, g_ev_eff_174, 2u };
static const char *const g_ev_ctext_176[] = { "Они не оборачиваются.", "Так даже лучше." };
static const wah_content_effect g_ev_eff_177[] = {
    { 1u, 5u, 2, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_178 = { "pass", "Пропустить", g_ev_ctext_176, 2u, g_ev_eff_177, 1u };
static const wah_content_choice g_ev_choices_179[] = { g_ev_choice_175, g_ev_choice_178 };
static const char *const g_ev_text_180[] = { "Письмо семье.", "Ты не помнишь, где твой дом." };
static const char *const g_ev_ctext_181[] = { "Ты пишешь долго.", "Потом кладёшь в ящик." };
static const wah_content_effect g_ev_eff_182[] = {
    { 1u, 3u, 4, 0, NULL, 0, 0 },
    { 1u, 1u, -3, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_183 = { "write", "Написать", g_ev_ctext_181, 2u, g_ev_eff_182, 2u };
static const char *const g_ev_ctext_184[] = { "Бумага горит быстро.", "Пепел — ещё быстрее." };
static const wah_content_effect g_ev_eff_185[] = {
    { 1u, 5u, 3, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_186 = { "burn", "Сжечь", g_ev_ctext_184, 2u, g_ev_eff_185, 1u };
static const wah_content_choice g_ev_choices_187[] = { g_ev_choice_183, g_ev_choice_186 };
static const char *const g_ev_text_188[] = { "Братья ждут у алтаря.", "Ритуал недолгий." };
static const char *const g_ev_ctext_189[] = { "Кровь на ладонях.", "Ярость в них молчит." };
static const wah_content_effect g_ev_eff_190[] = {
    { 1u, 5u, -5, 0, NULL, 0, 0 },
    { 1u, 4u, 4, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_191 = { "attend", "Участвовать", g_ev_ctext_189, 2u, g_ev_eff_190, 2u };
static const char *const g_ev_ctext_192[] = { "Со стороны виднее.", "И скучнее." };
static const wah_content_effect g_ev_eff_193[] = {
    { 1u, 3u, 2, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_194 = { "watch", "Наблюдать", g_ev_ctext_192, 2u, g_ev_eff_193, 1u };
static const wah_content_choice g_ev_choices_195[] = { g_ev_choice_191, g_ev_choice_194 };
static const char *const g_ev_text_196[] = { "Проход завален обломками.", "Медлить нельзя." };
static const char *const g_ev_ctext_197[] = { "Бревна поддаются.", "Проход открыт." };
static const wah_content_effect g_ev_eff_198[] = {
    { 2u, 0u, 15, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_199 = { "act", "Взяться за дело", g_ev_ctext_197, 2u, g_ev_eff_198, 1u };
static const char *const g_ev_ctext_200[] = { "Завал остаётся.", "Пусть висит." };
static const wah_content_effect g_ev_eff_201[] = {
    { 2u, 0u, -25, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_202 = { "skip", "Оставить", g_ev_ctext_200, 2u, g_ev_eff_201, 1u };
static const wah_content_choice g_ev_choices_203[] = { g_ev_choice_199, g_ev_choice_202 };
static const char *const g_ev_text_204[] = { "Связь на грани.", "Нужен сигнал." };
static const char *const g_ev_ctext_205[] = { "Сигнал ушёл.", "Ответ пришёл." };
static const wah_content_effect g_ev_eff_206[] = {
    { 2u, 0u, 15, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_207 = { "act", "Взяться за дело", g_ev_ctext_205, 2u, g_ev_eff_206, 1u };
static const char *const g_ev_ctext_208[] = { "Тишина.", "И дорогое эхо." };
static const wah_content_effect g_ev_eff_209[] = {
    { 4u, 0u, 0, 0, NULL, 1000, 0 }
};
static const wah_content_choice g_ev_choice_210 = { "skip", "Оставить", g_ev_ctext_208, 2u, g_ev_eff_209, 1u };
static const wah_content_choice g_ev_choices_211[] = { g_ev_choice_207, g_ev_choice_210 };
static const char *const g_ev_text_212[] = { "Шлюз щёлкает сам.", "Так быть не должно." };
static const char *const g_ev_ctext_213[] = { "Замок в норме.", "Странно." };
static const wah_content_effect g_ev_eff_214[] = {
    { 2u, 0u, 15, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_215 = { "act", "Взяться за дело", g_ev_ctext_213, 2u, g_ev_eff_214, 1u };
static const char *const g_ev_ctext_216[] = { "Щелчки продолжаются." };
static const wah_content_effect g_ev_eff_217[] = {
    { 2u, 0u, -25, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_218 = { "skip", "Оставить", g_ev_ctext_216, 1u, g_ev_eff_217, 1u };
static const wah_content_choice g_ev_choices_219[] = { g_ev_choice_215, g_ev_choice_218 };
static const char *const g_ev_text_220[] = { "Дозор просит прикрытия.", "Долго ждать они не могут." };
static const char *const g_ev_ctext_221[] = { "Выстрел в темноту.", "Тень отступила." };
static const wah_content_effect g_ev_eff_222[] = {
    { 2u, 0u, 15, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_223 = { "act", "Взяться за дело", g_ev_ctext_221, 2u, g_ev_eff_222, 1u };
static const char *const g_ev_ctext_224[] = { "Дозор справляется сам.", "Не совсем." };
static const wah_content_effect g_ev_eff_225[] = {
    { 4u, 0u, 0, 0, NULL, 1000, 0 }
};
static const wah_content_choice g_ev_choice_226 = { "skip", "Оставить", g_ev_ctext_224, 2u, g_ev_eff_225, 1u };
static const wah_content_choice g_ev_choices_227[] = { g_ev_choice_223, g_ev_choice_226 };
static const char *const g_ev_text_228[] = { "Реликвия в опасной близости.", "Её нужно унести." };
static const char *const g_ev_ctext_229[] = { "Реликвия в нише.", "Надёжно." };
static const wah_content_effect g_ev_eff_230[] = {
    { 2u, 0u, 15, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_231 = { "act", "Взяться за дело", g_ev_ctext_229, 2u, g_ev_eff_230, 1u };
static const char *const g_ev_ctext_232[] = { "Тяжесть остаётся.", "И соблазн." };
static const wah_content_effect g_ev_eff_233[] = {
    { 2u, 0u, -25, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_234 = { "skip", "Оставить", g_ev_ctext_232, 2u, g_ev_eff_233, 1u };
static const wah_content_choice g_ev_choices_235[] = { g_ev_choice_231, g_ev_choice_234 };
static const char *const g_ev_text_236[] = { "Фильтры хрипят.", "Воздух портится." };
static const char *const g_ev_ctext_237[] = { "Фильтр прочищен.", "Дышать легче." };
static const wah_content_effect g_ev_eff_238[] = {
    { 2u, 0u, 15, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_239 = { "act", "Взяться за дело", g_ev_ctext_237, 2u, g_ev_eff_238, 1u };
static const char *const g_ev_ctext_240[] = { "Хрип продолжается." };
static const wah_content_effect g_ev_eff_241[] = {
    { 4u, 0u, 0, 0, NULL, 1000, 0 }
};
static const wah_content_choice g_ev_choice_242 = { "skip", "Оставить", g_ev_ctext_240, 1u, g_ev_eff_241, 1u };
static const wah_content_choice g_ev_choices_243[] = { g_ev_choice_239, g_ev_choice_242 };
static const char *const g_ev_text_244[] = { "Пост атакуют.", "Держатся они ещё?" };
static const char *const g_ev_ctext_245[] = { "Атака отбита.", "Пост стоит." };
static const wah_content_effect g_ev_eff_246[] = {
    { 2u, 0u, 15, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_247 = { "act", "Взяться за дело", g_ev_ctext_245, 2u, g_ev_eff_246, 1u };
static const char *const g_ev_ctext_248[] = { "Пост пал.", "Очень быстро." };
static const wah_content_effect g_ev_eff_249[] = {
    { 2u, 0u, -25, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_250 = { "skip", "Оставить", g_ev_ctext_248, 2u, g_ev_eff_249, 1u };
static const wah_content_choice g_ev_choices_251[] = { g_ev_choice_247, g_ev_choice_250 };
static const char *const g_ev_text_252[] = { "Пробоина в переборке.", "Кислород уходит." };
static const char *const g_ev_ctext_253[] = { "Шов лёг ровно.", "Свист стих." };
static const wah_content_effect g_ev_eff_254[] = {
    { 2u, 0u, 15, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_255 = { "act", "Взяться за дело", g_ev_ctext_253, 2u, g_ev_eff_254, 1u };
static const char *const g_ev_ctext_256[] = { "Свист остаётся.", "Вместе с холодом." };
static const wah_content_effect g_ev_eff_257[] = {
    { 4u, 0u, 0, 0, NULL, 1000, 0 }
};
static const wah_content_choice g_ev_choice_258 = { "skip", "Оставить", g_ev_ctext_256, 2u, g_ev_eff_257, 1u };
static const wah_content_choice g_ev_choices_259[] = { g_ev_choice_255, g_ev_choice_258 };
static const char *const g_line_text_260[] = { "Красная пелена — не приговор.", "Это способ видеть быстрее." };
static const char *const g_line_tags_261[] = { "skin", "flesh_tearers" };
static const char *const g_line_text_262[] = { "Брат, твоя броня слишком чистая.", "Кровь смоет этот позор." };
static const char *const g_line_tags_263[] = { "skin", "flesh_tearers" };
static const char *const g_line_text_264[] = { "Я не жду прощения.", "Я его вырываю." };
static const char *const g_line_tags_265[] = { "skin", "flesh_tearers" };
static const char *const g_line_text_266[] = { "Вино и кровь одного цвета.", "Но на вкус — разные." };
static const char *const g_line_tags_267[] = { "skin", "angels_vermillion" };
static const char *const g_line_text_268[] = { "Наследники Сангвиния не спешат.", "Спешка — удел смертных." };
static const char *const g_line_tags_269[] = { "skin", "angels_vermillion" };
static const char *const g_line_text_270[] = { "Мой клинок помнит старые клятвы.", "И старые долги." };
static const char *const g_line_tags_271[] = { "skin", "angels_vermillion" };
static const char *const g_line_text_272[] = { "Клетка на наплечнике — не узор.", "Это счёт, который мы ведём." };
static const char *const g_line_tags_273[] = { "skin", "lamenters" };
static const char *const g_line_text_274[] = { "Нам не везёт. Это часть плана.", "Чей план — вопрос открытый." };
static const char *const g_line_tags_275[] = { "skin", "lamenters" };
static const char *const g_line_text_276[] = { "Жёлтый — цвет пепла.", "Мы привыкли носить его с честью." };
static const char *const g_line_tags_277[] = { "skin", "lamenters" };
static const char *const g_line_text_278[] = { "Сангвиний направляет мой клинок.", "Дыхание ровное, броня тёплая." };
static const char *const g_line_tags_279[] = { "calm" };
static const char *const g_line_text_280[] = { "Здесь тихо.", "Слышно, как поёт металл." };
static const char *const g_line_tags_281[] = { "calm" };
static const char *const g_line_text_282[] = { "Я не боюсь тени.", "Тень тоже знает моё имя." };
static const char *const g_line_tags_283[] = { "calm" };
static const char *const g_line_text_284[] = { "Помни, зачем мы здесь.", "Остальное — детали." };
static const char *const g_line_tags_285[] = { "calm" };
static const char *const g_line_text_286[] = { "Каждый вдох — молитва.", "Каждый выдох — обещание." };
static const char *const g_line_tags_287[] = { "calm" };
static const char *const g_line_text_288[] = { "Ангел не спешит.", "Ангел не прощает." };
static const char *const g_line_tags_289[] = { "calm" };
static const char *const g_line_text_290[] = { "Пить.", "Просто пить. Почему вы медлите?" };
static const char *const g_line_tags_291[] = { "thirst" };
static const char *const g_line_text_292[] = { "Я слышу, как бьётся кровь", "у тебя в горле, брат." };
static const char *const g_line_tags_293[] = { "thirst" };
static const char *const g_line_text_294[] = { "Чаша. Красная чаша.", "Ну же." };
static const char *const g_line_tags_295[] = { "thirst" };
static const char *const g_line_text_296[] = { "Голод — это не слабость.", "Это зов, и он всё громче." };
static const char *const g_line_tags_297[] = { "thirst" };
static const char *const g_line_text_298[] = { "Мои руки дрожат не от страха.", "От предвкушения." };
static const char *const g_line_tags_299[] = { "thirst" };
static const char *const g_line_text_300[] = { "Ещё один залп.", "Ещё немного. Я держусь." };
static const char *const g_line_tags_301[] = { "thirst" };
static const char *const g_line_text_302[] = { "Трон. Осада. Предатель.", "Я слышу зов земли... чужой земли." };
static const char *const g_line_tags_303[] = { "rage" };
static const char *const g_line_text_304[] = { "Хорус? Ты пришёл сюда, Хорус?", "Нет. Это не он. Не он." };
static const char *const g_line_tags_305[] = { "rage" };
static const char *const g_line_text_306[] = { "Сжечь. Всё сжечь.", "И пепел развеять." };
static const char *const g_line_tags_307[] = { "rage" };
static const char *const g_line_text_308[] = { "Командир, это не наши.", "Ничего. Я всё равно ударю." };
static const char *const g_line_tags_309[] = { "rage" };
static const char *const g_line_text_310[] = { "Стены шепчут.", "Стены врут. Я знаю." };
static const char *const g_line_tags_311[] = { "rage" };
static const char *const g_line_text_312[] = { "Битва длится вечность.", "Я не помню, где началась." };
static const char *const g_line_tags_313[] = { "rage" };
static const char *const g_line_text_314[] = { "Чёрная броня. Красные кресты.", "Так теперь." };
static const char *const g_line_tags_315[] = { "death_company" };
static const char *const g_line_text_316[] = { "Не отдавайте приказов.", "Я не услышу." };
static const char *const g_line_tags_317[] = { "death_company" };
static const char *const g_line_text_318[] = { "Последний бой — не самый худший.", "Худшее — ждать его." };
static const char *const g_line_tags_319[] = { "death_company" };
static const char *const g_line_text_320[] = { "Сангвиний смотрит.", "И, кажется, молчит." };
static const char *const g_line_tags_321[] = { "death_company" };
static const char *const g_line_text_322[] = { "Я жив. Насколько — вопрос.", "Саркофаг гудит, как сердце." };
static const char *const g_line_tags_323[] = { "dreadnought" };
static const char *const g_line_text_324[] = { "Двести лет я сплю.", "И просыпаюсь, чтобы убивать." };
static const char *const g_line_tags_325[] = { "dreadnought" };
static const char *const g_line_text_326[] = { "Тело — железо.", "Клятва — всё ещё плоть." };
static const char *const g_line_tags_327[] = { "dreadnought" };
static const char *const g_line_text_328[] = { "Реактор дышит в темноте.", "Светится злой пылью." };
static const char *const g_line_tags_329[] = { "sector", "reactor" };
static const char *const g_line_text_330[] = { "Улей не спит.", "Улей ждёт, когда ты устанешь." };
static const char *const g_line_tags_331[] = { "sector", "hive" };
static const char *const g_line_text_332[] = { "Здесь молились.", "Теперь молятся иначе." };
static const char *const g_line_tags_333[] = { "sector", "cathedral" };
static const char *const g_line_text_334[] = { "Вода по колено.", "И что-то кружит рядом." };
static const char *const g_line_tags_335[] = { "sector", "flooded" };
static const char *const g_line_text_336[] = { "Мостик пуст.", "Капитан старается не смотреть на нас." };
static const char *const g_line_tags_337[] = { "sector", "bridge" };
static const char *const g_line_text_338[] = { "Воздух пахнет фиолетовым.", "Не дыши. Или дыши глубже." };
static const char *const g_line_tags_339[] = { "sector", "warp" };
static const char *const g_line_text_340[] = { "Ты видишь четыре глаза.", "Он видит четыре когтя." };
static const char *const g_line_tags_341[] = { "boss", "magus_cult" };
static const char *const g_line_text_342[] = { "Магус поёт о восхождении.", "Я отвечу ему о падении." };
static const char *const g_line_tags_343[] = { "boss", "magus_cult" };
static const char *const g_line_text_344[] = { "Столько ртов. Столько обещаний.", "Ни одно не сдержит." };
static const char *const g_line_tags_345[] = { "boss", "patriarch" };
static const char *const g_line_text_346[] = { "Патриарх пробует мой разум.", "Мой разум пробует его на вкус." };
static const char *const g_line_tags_347[] = { "boss", "patriarch" };
static const char *const g_line_text_348[] = { "Сытость — не роскошь.", "Голодный грызёт вреднее." };
static const char *const g_line_tags_349[] = { "advice" };
static const char *const g_line_text_350[] = { "Красная чаша спасает Ярость.", "И искушает Жажду." };
static const char *const g_line_tags_351[] = { "advice" };
static const char *const g_line_text_352[] = { "Искусство — тоже оружие.", "Тише Молота." };
static const char *const g_line_tags_353[] = { "advice" };
static const char *const g_line_text_354[] = { "Рота Смерти не слушает.", "Не доводи Ярость до ста." };
static const char *const g_line_tags_355[] = { "advice" };
static const char *const g_line_text_356[] = { "Тренировка — это обет.", "Сначала чаша, потом приказ." };
static const char *const g_line_tags_357[] = { "advice" };
static const char *const g_line_text_358[] = { "На главном — полоски.", "Цифры живут в карточке." };
static const char *const g_line_tags_359[] = { "advice" };
static const char *const g_line_text_360[] = { "Неофит? Было.", "Теперь я воюю как брат." };
static const char *const g_line_tags_361[] = { "career" };
static const char *const g_line_text_362[] = { "Третья ступень — выбор.", "Штурмовик ближе, Терминатор тяжелее." };
static const char *const g_line_tags_363[] = { "career" };
static const char *const g_line_text_364[] = { "Золотой доспех — не награда.", "Это долг." };
static const char *const g_line_tags_365[] = { "career" };
static const char *const g_line_text_366[] = { "Только не смотри в глаза.", "В глазах — чужая зима." };
static const char *const g_line_tags_367[] = { "event" };
static const char *const g_line_text_368[] = { "Этот шум слышали ещё до нас.", "Скиталец помнит." };
static const char *const g_line_tags_369[] = { "event" };
static const char *const g_line_text_370[] = { "Запах масла и старой крови.", "Один из них недавно был здесь." };
static const char *const g_line_tags_371[] = { "event" };
static const char *const g_line_text_372[] = { "За переборкой шаги.", "Медленные. Уверенные." };
static const char *const g_line_tags_373[] = { "event" };
static const char *const g_relic_flavor_374[] = { "Страница 47 обгорела.", "Как и её автор." };
static const char *const g_relic_flavor_375[] = { "Имена, имена, имена.", "Все чужие." };
static const char *const g_relic_flavor_376[] = { "Слова знакомые.", "Смысл — нет." };
static const char *const g_relic_flavor_377[] = { "Последняя запись:", "«Не открывать трюм №4»." };
static const char *const g_relic_flavor_378[] = { "Она тёплая.", "Она ждёт." };
static const char *const g_relic_flavor_379[] = { "Их путь окончен.", "Наш — продолжается." };
static const char *const g_relic_flavor_380[] = { "Металл помнит удар.", "И хочет ещё." };
static const char *const g_relic_flavor_381[] = { "Капитан носил его.", "Недолго." };
static const char *const g_relic_flavor_382[] = { "Оно не горит.", "Проверяли." };
static const char *const g_relic_flavor_383[] = { "Края тёплые.", "Всегда." };
static const char *const g_relic_flavor_384[] = { "На лезвии — соль.", "И что-то ещё." };
static const char *const g_relic_flavor_385[] = { "Она смотрит в ответ.", "Вежливо." };
static const char *const g_boss_intro_386[] = { "Он улыбается четырьмя губами.", "Стены улыбаются вместе с ним." };
static const wah_content_boss_attack g_boss_atk_387 = { "Психический разряд", 8u, 2u };
static const wah_content_boss_attack g_boss_atk_388 = { "Коготь-посох", 6u, 1u };
static const wah_content_boss_attack g_boss_attacks_389[] = { g_boss_atk_387, g_boss_atk_388 };
static const char *const g_boss_intro_390[] = { "Он старше скитальца.", "И голоднее его." };
static const wah_content_boss_attack g_boss_atk_391 = { "Разрыв когтями", 11u, 1u };
static const wah_content_boss_attack g_boss_atk_392 = { "Вой улья", 9u, 5u };
static const wah_content_boss_attack g_boss_atk_393 = { "Хватка", 10u, 3u };
static const wah_content_boss_attack g_boss_attacks_394[] = { g_boss_atk_391, g_boss_atk_392, g_boss_atk_393 };
static const char *const g_branch_flavor_395[] = { "Ещё не брат.", "Уже не ребёнок." };
static const char *const g_branch_flavor_396[] = { "Броня села по плечу.", "Теперь — держать линию." };
static const char *const g_branch_flavor_397[] = { "Небо — тоже коридор.", "Только короче." };
static const char *const g_branch_excl_398[] = { "branch_terminator" };
static const char *const g_branch_flavor_399[] = { "Шаг тяжёлый.", "Зато не скрипит." };
static const char *const g_branch_excl_400[] = { "branch_stormtrooper" };
static const char *const g_branch_flavor_401[] = { "Золото не греет.", "Оно светит." };
static const char *const g_branch_flavor_402[] = { "Ярость в железе.", "Навсегда." };
static const char *const g_branch_flavor_403[] = { "Разум в саркофаге.", "Светится в темноте." };

const wah_content_order wch_orders[WCH_ORDERS_COUNT] = {
    { "blood_angels", 0u, "Кровавые Ангелы", g_pal_1, { 0, 0, 0, 0 }, NULL, NULL, 0u, "Основной орден: алая броня, золото и дисциплина. Наследники Сангвиния." },
    { "flesh_tearers", 1u, "Расчленители", g_pal_2, { 5, 0, -5, 0 }, "blood_angels", g_order_lines_3, 3u, "Бордовая броня и кость. Сильнее в ближнем бою, но Воля трещит быстрее." },
    { "angels_vermillion", 1u, "Ангелы Вермиллион", g_pal_4, { 0, 0, 5, -5 }, "blood_angels", g_order_lines_5, 3u, "Винно-красный и кремовый. Крепкая Воля, но тело менее выносливо." },
    { "lamenters", 1u, "Плакальщики", g_pal_6, { 0, -5, 0, 5 }, "blood_angels", g_order_lines_7, 3u, "Жёлтая броня с клеткой и красной каплей. Выносливы, но медленнее." }
};

const wah_content_sector wch_sectors[WCH_SECTORS_COUNT] = {
    { "reactor", "Реакторный", 1u, 0u, "Радиация точит Энергию и Снаряжение; водятся генокрады и споры.", 1000u, g_sector_enemies_8, NULL, 2u, 0x04u, 0x05u, "bg_reactor" },
    { "hive", "Ксено-улей", 2u, 1u, "Постоянное подкрепление: блипы чаще, окно реакции короче. Логово Патриарха.", 1100u, g_sector_enemies_9, "patriarch", 3u, 0x02u, 0x09u, "bg_hive" },
    { "cathedral", "Древний собор-храм", 3u, 2u, "Психоз: Ярость поднимается быстрее. Культ гибридов и старые инфопланшеты.", 1000u, g_sector_enemies_10, NULL, 3u, 0x09u, 0x11u, "bg_cathedral" },
    { "flooded", "Затопленный трюм", 4u, 3u, "Вода и ржавчина: скрытни бьют из-под воды, древние реликвии ждут.", 1000u, g_sector_enemies_11, NULL, 2u, 0x08u, 0x06u, "bg_flooded" },
    { "bridge", "Капитанский мостик", 5u, 4u, "Тяжёлые бои и Магус культа; командные инфопланшеты.", 1350u, g_sector_enemies_12, "magus_cult", 3u, 0x18u, 0x18u, "bg_bridge" },
    { "warp", "Варп-разлом", 6u, 5u, "Искажение: случайные эффекты на Жажду и Ярость; реликвии и демоны.", 1150u, g_sector_enemies_13, NULL, 3u, 0x08u, 0x22u, "bg_warp" }
};

const wah_content_enemy wch_enemies[WCH_ENEMIES_COUNT] = {
    { "genestealer_pure", "Чистый генокрад", 0u, 4u, 0u, 5u, 0u, 2u, 35u, 15u, 8u, "Эталонный убийца: быстрый, молчаливый, без страха.", NULL },
    { "genestealer_claws", "Когтистый генокрад", 0u, 5u, 0u, 5u, 0u, 3u, 45u, 20u, 10u, "Когти-косы и рефлексы, обгоняющие разум.", NULL },
    { "genestealer_stalker", "Генокрад-скрытень", 0u, 6u, 1u, 4u, 0u, 2u, 50u, 25u, 12u, "Скрывается в затопленных трюмах и бьёт первым.", NULL },
    { "genestealer_ceiling", "Генокрад с потолка", 0u, 5u, 2u, 4u, 0u, 2u, 45u, 22u, 10u, "Падает сверху, когда смотришь под ноги.", NULL },
    { "genestealer_patriarch", "Патриарх", 0u, 10u, 0u, 4u, 0u, 6u, 90u, 100u, 100u, "Владыка улья: древний, огромный, терпеливый.", NULL },
    { "hybrid_magus", "Магус культа", 1u, 9u, 4u, 5u, 2u, 4u, 80u, 100u, 100u, "Голос культа: психосила и коготь-посох.", NULL },
    { "hybrid_acolyte", "Аколют культа", 1u, 4u, 4u, 5u, 2u, 2u, 35u, 18u, 9u, "Послушник с обрезом и чужой верой.", NULL },
    { "hybrid_orator", "Проповедник культа", 1u, 5u, 4u, 5u, 1u, 2u, 40u, 20u, 10u, "Стреляет редко, но проповедует громко.", NULL },
    { "daemon_warp_spawn", "Варп-порождение", 2u, 7u, 5u, 4u, 2u, 4u, 60u, 35u, 15u, "Плоть, которой не должно быть в реальности.", NULL },
    { "daemon_warp_echo", "Отголосок варпа", 2u, 6u, 5u, 4u, 1u, 3u, 50u, 30u, 14u, "Шёпот, который иногда стреляет.", NULL }
};

const wah_content_equipment wch_equipment[WCH_EQUIPMENT_COUNT] = {
    { "stormbolter_fist", "Штурмболтер и силовой кулак", 0u, "Базовый урон, средний перегрев, средний ближний бой.", { 55, 50, 45, 55, 60, 0, 0, 0 }, 0x10u, NULL },
    { "heavy_flamer", "Тяжёлый огнемёт", 1u, "Выжигает ульи и скопления; три залпа, слабый ближний бой.", { 80, 25, 40, 45, 40, 3, 0, 0 }, 0x03u, NULL },
    { "thunder_hammer", "Громовой молот и буря щита", 2u, "Максимальная выживаемость в ближнем, но медленный: окно блипа короче.", { 20, 85, 80, 25, 50, 0, 70, -1 }, 0x0Cu, NULL }
};

const wah_content_day_order wch_day_orders[WCH_DAY_ORDERS_COUNT] = {
    { "order_strict_review", "Строгий смотр", g_day_text_14, 2u, { 1150, 900, 0, 0, 0, 1000, 1000 } },
    { "order_drills", "Учения в коридорах", g_day_text_15, 2u, { 1200, 1000, 0, 1, 0, 1150, 1000 } },
    { "order_watch", "Пост и бдение", g_day_text_16, 2u, { 1000, 1200, 0, 0, 0, 1000, 1100 } },
    { "order_chalice_dawn", "Красная чаша на рассвете", g_day_text_17, 2u, { 1000, 1000, 0, 1, -2, 1000, 1000 } },
    { "order_supply_sweep", "Зачистка складов", g_day_text_18, 2u, { 1000, 1250, 100, 0, 0, 1000, 1150 } },
    { "order_quiet_hour", "Тихий час", g_day_text_19, 2u, { 900, 1000, 0, 0, -1, 1000, 1000 } },
    { "order_forge", "Кузнечный день", g_day_text_20, 2u, { 950, 1000, 50, 0, 0, 850, 1000 } },
    { "order_sermon", "Проповедь капеллана", g_day_text_21, 2u, { 1000, 1000, 0, 0, -2, 1000, 1000 } },
    { "order_recon", "Разведка боем", g_day_text_22, 2u, { 1250, 1000, 150, 0, 0, 1250, 1200 } },
    { "order_memory_day", "День памяти", g_day_text_23, 2u, { 1000, 950, 0, 0, -2, 1000, 1000 } }
};

const wah_content_event wch_events[WCH_EVENTS_COUNT] = {
    { "e_sector_reactor_glow", "Излучение реактора", 0u, g_ev_text_24, 2u, g_ev_choices_31, 2u, { 64u, 0, 0, 0, 0, 0, 0, "reactor", NULL }, 10 },
    { "e_sector_hive_stir", "Улей просыпается", 0u, g_ev_text_32, 2u, g_ev_choices_42, 3u, { 64u, 0, 0, 0, 0, 0, 0, "hive", NULL }, 10 },
    { "e_sector_cathedral_choir", "Хор без ртов", 0u, g_ev_text_43, 2u, g_ev_choices_53, 3u, { 64u, 0, 0, 0, 0, 0, 0, "cathedral", NULL }, 10 },
    { "e_sector_flooded_shape", "Тень под водой", 0u, g_ev_text_54, 2u, g_ev_choices_64, 3u, { 64u, 0, 0, 0, 0, 0, 0, "flooded", NULL }, 10 },
    { "e_sector_bridge_captain", "Пустой трон", 0u, g_ev_text_65, 2u, g_ev_choices_75, 3u, { 64u, 0, 0, 0, 0, 0, 0, "bridge", NULL }, 10 },
    { "e_sector_warp_whisper", "Счёт до ста", 0u, g_ev_text_76, 2u, g_ev_choices_83, 2u, { 64u, 0, 0, 0, 0, 0, 0, "warp", NULL }, 10 },
    { "e_curse_red_dream", "Красный сон", 1u, g_ev_text_84, 2u, g_ev_choices_91, 2u, { 4u, 0, 0, 50, 0, 0, 0, NULL, NULL }, 10 },
    { "e_curse_black_hymn", "Гимн на языке ножей", 1u, g_ev_text_92, 2u, g_ev_choices_99, 2u, { 1u, 40, 0, 0, 0, 0, 0, NULL, NULL }, 10 },
    { "e_curse_hunger_pang", "Голод стучит", 1u, g_ev_text_100, 2u, g_ev_choices_107, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 10 },
    { "e_curse_chalice_offer", "Чаша от брата", 1u, g_ev_text_108, 2u, g_ev_choices_115, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 10 },
    { "e_curse_mirror", "Чужое отражение", 1u, g_ev_text_116, 2u, g_ev_choices_123, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 10 },
    { "e_career_promotion_offer", "Выбор пути", 2u, g_ev_text_124, 2u, g_ev_choices_131, 2u, { 16u, 0, 0, 0, 0, 2, 0, NULL, NULL }, 10 },
    { "e_career_rubicon_rumor", "Слух о Рубиконе", 2u, g_ev_text_132, 2u, g_ev_choices_139, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 10 },
    { "e_career_veteran_tale", "Рассказ ветерана", 2u, g_ev_text_140, 2u, g_ev_choices_147, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 10 },
    { "e_base_armory_missing", "Не хватает болтов", 3u, g_ev_text_148, 2u, g_ev_choices_155, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 10 },
    { "e_base_chaplain_visit", "Капеллан без приглашения", 3u, g_ev_text_156, 2u, g_ev_choices_163, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 10 },
    { "e_base_gene_seed_found", "Капсула в нише", 3u, g_ev_text_164, 2u, g_ev_choices_171, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 10 },
    { "e_base_rats", "Крысы скитальца", 3u, g_ev_text_172, 2u, g_ev_choices_179, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 10 },
    { "e_base_letter_home", "Письмо домой", 3u, g_ev_text_180, 2u, g_ev_choices_187, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 10 },
    { "e_base_blood_ritual", "Ритуал у алтаря", 3u, g_ev_text_188, 2u, g_ev_choices_195, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 10 },
    { "e_urgent_debris", "Зачистить завал", 4u, g_ev_text_196, 2u, g_ev_choices_203, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 5 },
    { "e_urgent_signal", "Подать сигнал", 4u, g_ev_text_204, 2u, g_ev_choices_211, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 5 },
    { "e_urgent_airlock", "Осмотреть шлюз", 4u, g_ev_text_212, 2u, g_ev_choices_219, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 5 },
    { "e_urgent_cover_patrol", "Прикрыть дозор", 4u, g_ev_text_220, 2u, g_ev_choices_227, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 5 },
    { "e_urgent_move_relic", "Перенести реликвию", 4u, g_ev_text_228, 2u, g_ev_choices_235, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 5 },
    { "e_urgent_filters", "Проверить фильтры", 4u, g_ev_text_236, 2u, g_ev_choices_243, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 5 },
    { "e_urgent_defend_post", "Отбить пост", 4u, g_ev_text_244, 2u, g_ev_choices_251, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 5 },
    { "e_urgent_patch_hull", "Заварить пробоину", 4u, g_ev_text_252, 2u, g_ev_choices_259, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 5 }
};

const wah_content_line wch_lines[WCH_LINES_COUNT] = {
    { "skin_flesh_1", 8u, g_line_text_260, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_261 },
    { "skin_flesh_2", 8u, g_line_text_262, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_263 },
    { "skin_flesh_3", 8u, g_line_text_264, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_265 },
    { "skin_verm_1", 8u, g_line_text_266, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_267 },
    { "skin_verm_2", 8u, g_line_text_268, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_269 },
    { "skin_verm_3", 8u, g_line_text_270, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_271 },
    { "skin_lam_1", 8u, g_line_text_272, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_273 },
    { "skin_lam_2", 8u, g_line_text_274, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_275 },
    { "skin_lam_3", 8u, g_line_text_276, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_277 },
    { "calm_1", 0u, g_line_text_278, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_279 },
    { "calm_2", 0u, g_line_text_280, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_281 },
    { "calm_3", 0u, g_line_text_282, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_283 },
    { "calm_4", 0u, g_line_text_284, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_285 },
    { "calm_5", 0u, g_line_text_286, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_287 },
    { "calm_6", 0u, g_line_text_288, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_289 },
    { "thirst_1", 1u, g_line_text_290, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_291 },
    { "thirst_2", 1u, g_line_text_292, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_293 },
    { "thirst_3", 1u, g_line_text_294, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_295 },
    { "thirst_4", 1u, g_line_text_296, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_297 },
    { "thirst_5", 1u, g_line_text_298, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_299 },
    { "thirst_6", 1u, g_line_text_300, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_301 },
    { "rage_1", 2u, g_line_text_302, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_303 },
    { "rage_2", 2u, g_line_text_304, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_305 },
    { "rage_3", 2u, g_line_text_306, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_307 },
    { "rage_4", 2u, g_line_text_308, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_309 },
    { "rage_5", 2u, g_line_text_310, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_311 },
    { "rage_6", 2u, g_line_text_312, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_313 },
    { "dc_1", 3u, g_line_text_314, 2u, NULL, { 32u, 0, 0, 0, 0, 0, 1, NULL, NULL }, 1u, g_line_tags_315 },
    { "dc_2", 3u, g_line_text_316, 2u, NULL, { 32u, 0, 0, 0, 0, 0, 1, NULL, NULL }, 1u, g_line_tags_317 },
    { "dc_3", 3u, g_line_text_318, 2u, NULL, { 32u, 0, 0, 0, 0, 0, 1, NULL, NULL }, 1u, g_line_tags_319 },
    { "dc_4", 3u, g_line_text_320, 2u, NULL, { 32u, 0, 0, 0, 0, 0, 1, NULL, NULL }, 1u, g_line_tags_321 },
    { "dread_1", 4u, g_line_text_322, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_323 },
    { "dread_2", 4u, g_line_text_324, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_325 },
    { "dread_3", 4u, g_line_text_326, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_327 },
    { "sector_reactor_1", 5u, g_line_text_328, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "reactor", NULL }, 2u, g_line_tags_329 },
    { "sector_hive_1", 5u, g_line_text_330, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "hive", NULL }, 2u, g_line_tags_331 },
    { "sector_cathedral_1", 5u, g_line_text_332, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "cathedral", NULL }, 2u, g_line_tags_333 },
    { "sector_flooded_1", 5u, g_line_text_334, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "flooded", NULL }, 2u, g_line_tags_335 },
    { "sector_bridge_1", 5u, g_line_text_336, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "bridge", NULL }, 2u, g_line_tags_337 },
    { "sector_warp_1", 5u, g_line_text_338, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "warp", NULL }, 2u, g_line_tags_339 },
    { "boss_magus_1", 6u, g_line_text_340, 2u, NULL, { 128u, 0, 0, 0, 0, 0, 0, NULL, "magus_cult" }, 2u, g_line_tags_341 },
    { "boss_magus_2", 6u, g_line_text_342, 2u, NULL, { 128u, 0, 0, 0, 0, 0, 0, NULL, "magus_cult" }, 2u, g_line_tags_343 },
    { "boss_patriarch_1", 6u, g_line_text_344, 2u, NULL, { 128u, 0, 0, 0, 0, 0, 0, NULL, "patriarch" }, 2u, g_line_tags_345 },
    { "boss_patriarch_2", 6u, g_line_text_346, 2u, NULL, { 128u, 0, 0, 0, 0, 0, 0, NULL, "patriarch" }, 2u, g_line_tags_347 },
    { "advice_1", 7u, g_line_text_348, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_349 },
    { "advice_2", 7u, g_line_text_350, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_351 },
    { "advice_3", 7u, g_line_text_352, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_353 },
    { "advice_4", 7u, g_line_text_354, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_355 },
    { "advice_5", 7u, g_line_text_356, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_357 },
    { "advice_6", 7u, g_line_text_358, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_359 },
    { "career_1", 8u, g_line_text_360, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_361 },
    { "career_2", 8u, g_line_text_362, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_363 },
    { "career_3", 8u, g_line_text_364, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_365 },
    { "event_1", 9u, g_line_text_366, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_367 },
    { "event_2", 9u, g_line_text_368, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_369 },
    { "event_3", 9u, g_line_text_370, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_371 },
    { "event_4", 9u, g_line_text_372, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_373 }
};

const wah_content_relic wch_relics[WCH_RELICS_COUNT] = {
    { "plate_reactor_log", "Журнал реакторной", 0u, 0u, "reactor", "Обрывки замеров радиации и чей-то почерк на полях.", { 0, 0, 0, 0, 0, 50, 0, 0 }, g_relic_flavor_374, 2u, NULL },
    { "plate_hive_roster", "Список улья", 0u, 0u, "hive", "Перечень гнёзд и короткие пометки о выводке.", { 0, 0, 0, 0, 0, 0, 50, 0 }, g_relic_flavor_375, 2u, NULL },
    { "plate_cathedral_psalm", "Псалом собора", 0u, 1u, "cathedral", "Молитва, переписанная чужими руками.", { 0, 0, 0, 0, 5, 0, 0, 0 }, g_relic_flavor_376, 2u, NULL },
    { "plate_bridge_command", "Командный планшет", 4u, 2u, "bridge", "Приказы капитана скитальца последних суток.", { 0, 0, 0, 0, 0, 100, 100, 0 }, g_relic_flavor_377, 2u, NULL },
    { "seed_patriarch", "Геносемя Патриарха", 1u, 2u, "hive", "Тяжёлая капсула с чужой жизнью внутри.", { 0, 0, 0, 5, 0, 0, 0, 0 }, g_relic_flavor_378, 2u, NULL },
    { "seed_fallen", "Геносемя павших", 1u, 1u, "hive", "Капсулы братьев, не дошедших до выхода.", { 0, 0, 0, 0, 0, 50, 0, 0 }, g_relic_flavor_379, 2u, NULL },
    { "fragment_reactor_plate", "Фрагмент брони реактора", 2u, 0u, "reactor", "Оплавившийся наплечник с оплавленным крестом.", { 0, 0, 5, 0, 0, 0, 0, 0 }, g_relic_flavor_380, 2u, NULL },
    { "fragment_bridge_gorget", "Горжет с мостика", 2u, 1u, "bridge", "Целая пластина старого доспеха.", { 0, 0, 8, 0, 0, 0, 0, 0 }, g_relic_flavor_381, 2u, NULL },
    { "relic_sanguinius_feather", "Перо Сангвиния", 3u, 2u, "cathedral", "Реликвия, которую нельзя доказать и нельзя потерять.", { 10, 0, 0, 0, 0, 0, 0, 0 }, g_relic_flavor_382, 2u, NULL },
    { "relic_blood_chalice", "Красная чаша", 3u, 2u, "warp", "Чаша, полная независимо от того, сколько из неё пили.", { 0, 0, 0, 0, 8, 0, 0, 0 }, g_relic_flavor_383, 2u, NULL },
    { "relic_ancient_blade", "Древний клинок", 3u, 1u, "flooded", "Меч, переживший трюм и его хозяев.", { 8, 0, 0, 0, 0, 0, 0, 0 }, g_relic_flavor_384, 2u, NULL },
    { "relic_warp_gear", "Шестерня варпа", 3u, 1u, "warp", "Шестерёнка, которая иногда крутится сама.", { 0, 8, 0, 0, 0, 0, 0, 1 }, g_relic_flavor_385, 2u, NULL }
};

const wah_content_achievement wch_achievements[WCH_ACHIEVEMENTS_COUNT] = {
    { "ach_first_sweep", "Первый радар", "Провести первую зачистку.", 1u, 1u, NULL, 0u, NULL },
    { "ach_sweep_5", "Пять вылазок", "Провести пять зачисток.", 1u, 5u, NULL, 0u, NULL },
    { "ach_sweep_20", "Двадцатка", "Провести двадцать зачисток.", 1u, 20u, NULL, 0u, NULL },
    { "ach_career_tactical", "Полный доспех", "Достичь ступени Тактического десантника.", 0u, 2u, NULL, 0u, NULL },
    { "ach_career_branch", "Выбор ветки", "Достичь третьей ступени карьеры.", 0u, 3u, NULL, 0u, NULL },
    { "ach_sanguinary_guard", "Золотой доспех", "Достичь Сангвинарной гвардии.", 0u, 4u, NULL, 0u, NULL },
    { "ach_sector_reactor", "Реакторный", "Зачистить Реакторный отсек.", 2u, 1u, "reactor", 0u, NULL },
    { "ach_sector_hive", "Ксено-улей", "Зачистить Ксено-улей.", 2u, 1u, "hive", 0u, NULL },
    { "ach_sector_cathedral", "Собор-храм", "Зачистить Древний собор-храм.", 2u, 1u, "cathedral", 0u, NULL },
    { "ach_sector_flooded", "Затопленный трюм", "Зачистить Затопленный трюм.", 2u, 1u, "flooded", 0u, NULL },
    { "ach_sector_bridge", "Капитанский мостик", "Зачистить Капитанский мостик.", 2u, 1u, "bridge", 0u, NULL },
    { "ach_sector_warp", "Варп-разлом", "Зачистить Варп-разлом.", 2u, 1u, "warp", 0u, NULL },
    { "ach_boss_magus", "Магус пал", "Победить Магуса культа.", 3u, 1u, "magus_cult", 0u, NULL },
    { "ach_boss_patriarch", "Патриарх пал", "Победить Патриарха.", 3u, 1u, "patriarch", 0u, NULL },
    { "ach_thirst_50", "Половина чаши", "Довести Жажду до 50.", 5u, 50u, NULL, 1u, NULL },
    { "ach_rage_100", "Чёрная броня", "Вступить в Роту Смерти.", 6u, 1u, NULL, 1u, NULL },
    { "ach_dreadnought", "Саркофаг", "Стать дредноутом.", 7u, 1u, NULL, 1u, NULL },
    { "ach_injuries_5", "Шрамы и заплаты", "Получить пять травм.", 8u, 5u, NULL, 0u, NULL },
    { "ach_relics_10", "Реликварий", "Собрать десять реликвий.", 4u, 10u, NULL, 0u, NULL },
    { "ach_last_stand", "Последний бой", "Погибнуть в последнем бою Роты Смерти.", 9u, 1u, NULL, 1u, NULL }
};

const wah_content_boss wch_bosses[WCH_BOSSES_COUNT] = {
    { "magus_cult", "Магус культа", 0u, "bridge", "hybrid_magus", 60u, 8u, g_boss_attacks_389, 2u, 2u, g_boss_intro_386, 2u, "plate_bridge_command", 80u, 100u },
    { "patriarch", "Патриарх", 1u, "hive", "genestealer_patriarch", 100u, 10u, g_boss_attacks_394, 3u, 0u, g_boss_intro_390, 2u, "seed_patriarch", 180u, 220u }
};

const wah_content_branch wch_branches[WCH_BRANCHES_COUNT] = {
    { "career_neophyte", "Неофит", 0u, -1, 0, 0u, NULL, 0u, { 0, { 0, 0, 0, 0 }, 0, 0, 0 }, 0, { { 0, 0, 0, 0 }, 1000, 1000, 0, 0 }, "Начало пути: скаут без полного доспеха.", g_branch_flavor_395, 2u, NULL },
    { "career_tactical", "Тактический десантник", 0u, 0, 1, 0u, NULL, 0u, { 1, { 30, 0, 0, 0 }, 0, 0, 0 }, 0, { { 0, 0, 0, 0 }, 1000, 1000, 0, 0 }, "100 XP: полный доспех и место в строю.", g_branch_flavor_396, 2u, NULL },
    { "branch_stormtrooper", "Штурмовик", 1u, 1, 2, 1u, g_branch_excl_398, 1u, { 1, { 0, 32, 0, 0 }, 0, 0, 0 }, 1, { { 0, 0, 0, 0 }, 1000, 1100, 0, 0 }, "300 XP: прыжковый ранец и скорость.", g_branch_flavor_397, 2u, NULL },
    { "branch_terminator", "Терминатор 1-й роты", 1u, 1, 3, 1u, g_branch_excl_400, 1u, { 1, { 0, 0, 0, 32 }, 0, 0, 0 }, 1, { { 0, 0, 0, 0 }, 1000, 1000, 10, 1 }, "300 XP: тактический доспех и тяжёлый шаг.", g_branch_flavor_399, 2u, NULL },
    { "career_sanguinary_guard", "Сангвинарная гвардия", 0u, -1, 4, 0u, NULL, 0u, { 1, { 0, 0, 35, 0 }, 0, 0, 0 }, 1, { { 0, 0, 0, 0 }, 1150, 1000, 5, 0 }, "700 XP и любая ветка 3-й ступени: золотой доспех и крылья.", g_branch_flavor_401, 2u, NULL },
    { "rubicon_furioso", "Дредноут Фуриозо", 2u, -1, 5, 0u, NULL, 0u, { 1, { 0, 0, 0, 0 }, 2, 0, 0 }, 1, { { 0, 0, 0, 0 }, 1300, 1000, 0, 0 }, "Рубикон при Воле ниже 60: саркофаг Фуриозо.", g_branch_flavor_402, 2u, NULL },
    { "rubicon_librarian", "Библиарий-дредноут", 2u, -1, 6, 0u, NULL, 0u, { 1, { 0, 0, 0, 0 }, 2, 0, 1 }, 1, { { 0, 0, 0, 0 }, 1200, 1000, 0, 0 }, "Рубикон при Воле 60 и выше: саркофаг Библиария.", g_branch_flavor_403, 2u, NULL }
};

static const wah_content_index g_wch_index = {
    WAH_CONTENT_SCHEMA_VERSION,
    WCH_ORDERS_COUNT,
    WCH_SECTORS_COUNT,
    WCH_ENEMIES_COUNT,
    WCH_EQUIPMENT_COUNT,
    WCH_EVENTS_COUNT,
    WCH_DAY_ORDERS_COUNT,
    WCH_LINES_COUNT,
    WCH_RELICS_COUNT,
    WCH_ACHIEVEMENTS_COUNT,
    WCH_BOSSES_COUNT,
    WCH_BRANCHES_COUNT,
};

const wah_content_index *wah_content_get(void)
{
    return &g_wch_index;
}
