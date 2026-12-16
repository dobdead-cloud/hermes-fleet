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
static const char *const g_ev_text_260[] = { "В казарме наконец тихо.", "Даже вентиляция не спорит." };
static const char *const g_ev_ctext_261[] = { "Сон без снов.", "Почти роскошь." };
static const wah_content_effect g_ev_eff_262[] = {
    { 1u, 1u, 8, 0, NULL, 0, 0 },
    { 1u, 3u, 2, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_263 = { "rest", "Поспать по уставу", g_ev_ctext_261, 2u, g_ev_eff_262, 2u };
static const char *const g_ev_ctext_264[] = { "Тряпка чернеет.", "Броня блестит." };
static const wah_content_effect g_ev_eff_265[] = {
    { 1u, 2u, 6, 0, NULL, 0, 0 },
    { 1u, 1u, -4, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_266 = { "polish", "Почистить доспех", g_ev_ctext_264, 2u, g_ev_eff_265, 2u };
static const wah_content_choice g_ev_choices_267[] = { g_ev_choice_263, g_ev_choice_266 };
static const char *const g_ev_text_268[] = { "Из решётки тянет тёплым.", "Шёпот похож на твой голос." };
static const char *const g_ev_ctext_269[] = { "Слова сладкие.", "И очень голодные." };
static const wah_content_effect g_ev_eff_270[] = {
    { 1u, 4u, 6, 0, NULL, 0, 0 },
    { 1u, 5u, 2, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_271 = { "listen", "Прислушаться", g_ev_ctext_269, 2u, g_ev_eff_270, 2u };
static const char *const g_ev_ctext_272[] = { "Грохот перекрывает шёпот.", "На время." };
static const wah_content_effect g_ev_eff_273[] = {
    { 1u, 4u, -4, 0, NULL, 0, 0 },
    { 1u, 1u, -5, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_274 = { "mute", "Заглушить шумом", g_ev_ctext_272, 2u, g_ev_eff_273, 2u };
static const wah_content_choice g_ev_choices_275[] = { g_ev_choice_271, g_ev_choice_274 };
static const char *const g_ev_text_276[] = { "Наставник молча смотрит.", "Он всё видит без приборов." };
static const char *const g_ev_ctext_277[] = { "Речь короткая и сухая.", "Зато по делу." };
static const wah_content_effect g_ev_eff_278[] = {
    { 1u, 3u, 5, 0, NULL, 0, 0 },
    { 1u, 4u, -3, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_279 = { "listen", "Выслушать наставления", g_ev_ctext_277, 2u, g_ev_eff_278, 2u };
static const char *const g_ev_ctext_280[] = { "Мышцы ноют.", "Клинок слушается." };
static const wah_content_effect g_ev_eff_281[] = {
    { 0u, 0u, 1, 0, NULL, 0, 0 },
    { 1u, 1u, -6, 0, NULL, 0, 0 }
};
static const wah_content_choice g_ev_choice_282 = { "drill", "Отработать стойку", g_ev_ctext_280, 2u, g_ev_eff_281, 2u };
static const wah_content_choice g_ev_choices_283[] = { g_ev_choice_279, g_ev_choice_282 };
static const char *const g_line_text_284[] = { "Красная пелена — не приговор.", "Это способ видеть быстрее." };
static const char *const g_line_tags_285[] = { "skin", "flesh_tearers" };
static const char *const g_line_text_286[] = { "Брат, твоя броня слишком чистая.", "Кровь смоет этот позор." };
static const char *const g_line_tags_287[] = { "skin", "flesh_tearers" };
static const char *const g_line_text_288[] = { "Я не жду прощения.", "Я его вырываю." };
static const char *const g_line_tags_289[] = { "skin", "flesh_tearers" };
static const char *const g_line_text_290[] = { "Вино и кровь одного цвета.", "Но на вкус — разные." };
static const char *const g_line_tags_291[] = { "skin", "angels_vermillion" };
static const char *const g_line_text_292[] = { "Наследники Сангвиния не спешат.", "Спешка — удел смертных." };
static const char *const g_line_tags_293[] = { "skin", "angels_vermillion" };
static const char *const g_line_text_294[] = { "Мой клинок помнит старые клятвы.", "И старые долги." };
static const char *const g_line_tags_295[] = { "skin", "angels_vermillion" };
static const char *const g_line_text_296[] = { "Клетка на наплечнике — не узор.", "Это счёт, который мы ведём." };
static const char *const g_line_tags_297[] = { "skin", "lamenters" };
static const char *const g_line_text_298[] = { "Нам не везёт. Это часть плана.", "Чей план — вопрос открытый." };
static const char *const g_line_tags_299[] = { "skin", "lamenters" };
static const char *const g_line_text_300[] = { "Жёлтый — цвет пепла.", "Мы привыкли носить его с честью." };
static const char *const g_line_tags_301[] = { "skin", "lamenters" };
static const char *const g_line_text_302[] = { "Сангвиний направляет мой клинок.", "Дыхание ровное, броня тёплая." };
static const char *const g_line_tags_303[] = { "calm" };
static const char *const g_line_text_304[] = { "Здесь тихо.", "Слышно, как поёт металл." };
static const char *const g_line_tags_305[] = { "calm" };
static const char *const g_line_text_306[] = { "Я не боюсь тени.", "Тень тоже знает моё имя." };
static const char *const g_line_tags_307[] = { "calm" };
static const char *const g_line_text_308[] = { "Помни, зачем мы здесь.", "Остальное — детали." };
static const char *const g_line_tags_309[] = { "calm" };
static const char *const g_line_text_310[] = { "Каждый вдох — молитва.", "Каждый выдох — обещание." };
static const char *const g_line_tags_311[] = { "calm" };
static const char *const g_line_text_312[] = { "Ангел не спешит.", "Ангел не прощает." };
static const char *const g_line_tags_313[] = { "calm" };
static const char *const g_line_text_314[] = { "Пить.", "Просто пить. Почему вы медлите?" };
static const char *const g_line_tags_315[] = { "thirst" };
static const char *const g_line_text_316[] = { "Я слышу, как бьётся кровь", "у тебя в горле, брат." };
static const char *const g_line_tags_317[] = { "thirst" };
static const char *const g_line_text_318[] = { "Чаша. Красная чаша.", "Ну же." };
static const char *const g_line_tags_319[] = { "thirst" };
static const char *const g_line_text_320[] = { "Голод — это не слабость.", "Это зов, и он всё громче." };
static const char *const g_line_tags_321[] = { "thirst" };
static const char *const g_line_text_322[] = { "Мои руки дрожат не от страха.", "От предвкушения." };
static const char *const g_line_tags_323[] = { "thirst" };
static const char *const g_line_text_324[] = { "Ещё один залп.", "Ещё немного. Я держусь." };
static const char *const g_line_tags_325[] = { "thirst" };
static const char *const g_line_text_326[] = { "Трон. Осада. Предатель.", "Я слышу зов земли... чужой земли." };
static const char *const g_line_tags_327[] = { "rage" };
static const char *const g_line_text_328[] = { "Хорус? Ты пришёл сюда, Хорус?", "Нет. Это не он. Не он." };
static const char *const g_line_tags_329[] = { "rage" };
static const char *const g_line_text_330[] = { "Сжечь. Всё сжечь.", "И пепел развеять." };
static const char *const g_line_tags_331[] = { "rage" };
static const char *const g_line_text_332[] = { "Командир, это не наши.", "Ничего. Я всё равно ударю." };
static const char *const g_line_tags_333[] = { "rage" };
static const char *const g_line_text_334[] = { "Стены шепчут.", "Стены врут. Я знаю." };
static const char *const g_line_tags_335[] = { "rage" };
static const char *const g_line_text_336[] = { "Битва длится вечность.", "Я не помню, где началась." };
static const char *const g_line_tags_337[] = { "rage" };
static const char *const g_line_text_338[] = { "Чёрная броня. Красные кресты.", "Так теперь." };
static const char *const g_line_tags_339[] = { "death_company" };
static const char *const g_line_text_340[] = { "Не отдавайте приказов.", "Я не услышу." };
static const char *const g_line_tags_341[] = { "death_company" };
static const char *const g_line_text_342[] = { "Последний бой — не самый худший.", "Худшее — ждать его." };
static const char *const g_line_tags_343[] = { "death_company" };
static const char *const g_line_text_344[] = { "Сангвиний смотрит.", "И, кажется, молчит." };
static const char *const g_line_tags_345[] = { "death_company" };
static const char *const g_line_text_346[] = { "Я жив. Насколько — вопрос.", "Саркофаг гудит, как сердце." };
static const char *const g_line_tags_347[] = { "dreadnought" };
static const char *const g_line_text_348[] = { "Двести лет я сплю.", "И просыпаюсь, чтобы убивать." };
static const char *const g_line_tags_349[] = { "dreadnought" };
static const char *const g_line_text_350[] = { "Тело — железо.", "Клятва — всё ещё плоть." };
static const char *const g_line_tags_351[] = { "dreadnought" };
static const char *const g_line_text_352[] = { "Реактор дышит в темноте.", "Светится злой пылью." };
static const char *const g_line_tags_353[] = { "sector", "reactor" };
static const char *const g_line_text_354[] = { "Улей не спит.", "Улей ждёт, когда ты устанешь." };
static const char *const g_line_tags_355[] = { "sector", "hive" };
static const char *const g_line_text_356[] = { "Здесь молились.", "Теперь молятся иначе." };
static const char *const g_line_tags_357[] = { "sector", "cathedral" };
static const char *const g_line_text_358[] = { "Вода по колено.", "И что-то кружит рядом." };
static const char *const g_line_tags_359[] = { "sector", "flooded" };
static const char *const g_line_text_360[] = { "Мостик пуст.", "Капитан старается не смотреть на нас." };
static const char *const g_line_tags_361[] = { "sector", "bridge" };
static const char *const g_line_text_362[] = { "Воздух пахнет фиолетовым.", "Не дыши. Или дыши глубже." };
static const char *const g_line_tags_363[] = { "sector", "warp" };
static const char *const g_line_text_364[] = { "Ты видишь четыре глаза.", "Он видит четыре когтя." };
static const char *const g_line_tags_365[] = { "boss", "magus_cult" };
static const char *const g_line_text_366[] = { "Магус поёт о восхождении.", "Я отвечу ему о падении." };
static const char *const g_line_tags_367[] = { "boss", "magus_cult" };
static const char *const g_line_text_368[] = { "Столько ртов. Столько обещаний.", "Ни одно не сдержит." };
static const char *const g_line_tags_369[] = { "boss", "patriarch" };
static const char *const g_line_text_370[] = { "Патриарх пробует мой разум.", "Мой разум пробует его на вкус." };
static const char *const g_line_tags_371[] = { "boss", "patriarch" };
static const char *const g_line_text_372[] = { "Сытость — не роскошь.", "Голодный грызёт вреднее." };
static const char *const g_line_tags_373[] = { "advice" };
static const char *const g_line_text_374[] = { "Красная чаша спасает Ярость.", "И искушает Жажду." };
static const char *const g_line_tags_375[] = { "advice" };
static const char *const g_line_text_376[] = { "Искусство — тоже оружие.", "Тише Молота." };
static const char *const g_line_tags_377[] = { "advice" };
static const char *const g_line_text_378[] = { "Рота Смерти не слушает.", "Не доводи Ярость до ста." };
static const char *const g_line_tags_379[] = { "advice" };
static const char *const g_line_text_380[] = { "Тренировка — это обет.", "Сначала чаша, потом приказ." };
static const char *const g_line_tags_381[] = { "advice" };
static const char *const g_line_text_382[] = { "На главном — полоски.", "Цифры живут в карточке." };
static const char *const g_line_tags_383[] = { "advice" };
static const char *const g_line_text_384[] = { "Неофит? Было.", "Теперь я воюю как брат." };
static const char *const g_line_tags_385[] = { "career" };
static const char *const g_line_text_386[] = { "Третья ступень — выбор.", "Штурмовик ближе, Терминатор тяжелее." };
static const char *const g_line_tags_387[] = { "career" };
static const char *const g_line_text_388[] = { "Золотой доспех — не награда.", "Это долг." };
static const char *const g_line_tags_389[] = { "career" };
static const char *const g_line_text_390[] = { "Только не смотри в глаза.", "В глазах — чужая зима." };
static const char *const g_line_tags_391[] = { "event" };
static const char *const g_line_text_392[] = { "Этот шум слышали ещё до нас.", "Скиталец помнит." };
static const char *const g_line_tags_393[] = { "event" };
static const char *const g_line_text_394[] = { "Запах масла и старой крови.", "Один из них недавно был здесь." };
static const char *const g_line_tags_395[] = { "event" };
static const char *const g_line_text_396[] = { "За переборкой шаги.", "Медленные. Уверенные." };
static const char *const g_line_tags_397[] = { "event" };
static const char *const g_line_text_398[] = { "Броня тёплая.", "Значит, ты ещё жив." };
static const char *const g_line_tags_399[] = { "calm" };
static const char *const g_line_text_400[] = { "Тишина в отсеке.", "Это голос Сангвиния." };
static const char *const g_line_tags_401[] = { "calm" };
static const char *const g_line_text_402[] = { "Крылья сложены.", "Но помнят небо." };
static const char *const g_line_tags_403[] = { "calm" };
static const char *const g_line_text_404[] = { "Кровь в жилах поёт.", "Тихо, на одной ноте." };
static const char *const g_line_tags_405[] = { "calm" };
static const char *const g_line_text_406[] = { "Чаша полна.", "Пей медленно, брат." };
static const char *const g_line_tags_407[] = { "calm" };
static const char *const g_line_text_408[] = { "Долг не тяжелее.", "Он просто всегда с тобой." };
static const char *const g_line_tags_409[] = { "calm" };
static const char *const g_line_text_410[] = { "Слышишь, как капает?", "Это часы или кровь." };
static const char *const g_line_tags_411[] = { "calm" };
static const char *const g_line_text_412[] = { "Доспех чист.", "Душа — тоже, почти." };
static const char *const g_line_tags_413[] = { "calm" };
static const char *const g_line_text_414[] = { "Мой клинок спит.", "Но глаз не закрывает." };
static const char *const g_line_tags_415[] = { "calm" };
static const char *const g_line_text_416[] = { "Сангвиний смотрит.", "Молча. Этого довольно." };
static const char *const g_line_tags_417[] = { "calm" };
static const char *const g_line_text_418[] = { "Реактор гудит.", "Как сердце, что не устало." };
static const char *const g_line_tags_419[] = { "calm" };
static const char *const g_line_text_420[] = { "Между боями — тишина.", "Она длится ровно вдох." };
static const char *const g_line_tags_421[] = { "calm" };
static const char *const g_line_text_422[] = { "Крыло касается стали.", "Сталь отвечает теплом." };
static const char *const g_line_tags_423[] = { "calm" };
static const char *const g_line_text_424[] = { "Не спеши прощать себя.", "Сначала — приказ." };
static const char *const g_line_tags_425[] = { "calm" };
static const char *const g_line_text_426[] = { "Реликвия стара.", "Но всё ещё тёплая на ощупь." };
static const char *const g_line_tags_427[] = { "calm" };
static const char *const g_line_text_428[] = { "Братья рядом.", "Их молчание — молитва." };
static const char *const g_line_tags_429[] = { "calm" };
static const char *const g_line_text_430[] = { "Я считаю вдохи.", "До одного их меньше." };
static const char *const g_line_tags_431[] = { "calm" };
static const char *const g_line_text_432[] = { "Свеча у алтаря.", "Пламя ровное, как пульс." };
static const char *const g_line_tags_433[] = { "calm" };
static const char *const g_line_text_434[] = { "Кровь — не вина.", "Это цена. Уже уплачено." };
static const char *const g_line_tags_435[] = { "calm" };
static const char *const g_line_text_436[] = { "В шлеме тихо.", "Мир подождёт." };
static const char *const g_line_tags_437[] = { "calm" };
static const char *const g_line_text_438[] = { "Сангвиний пал.", "Но не всё, что пало, умерло." };
static const char *const g_line_tags_439[] = { "calm" };
static const char *const g_line_text_440[] = { "Красная печать на броне.", "Молчаливая клятва." };
static const char *const g_line_tags_441[] = { "calm" };
static const char *const g_line_text_442[] = { "Сервитор спит.", "Я — тоже, если сумею." };
static const char *const g_line_tags_443[] = { "calm" };
static const char *const g_line_text_444[] = { "Тень под крылом.", "Там не страшно." };
static const char *const g_line_tags_445[] = { "calm" };
static const char *const g_line_text_446[] = { "Крыло не дрогнет.", "Дрожит только воздух." };
static const char *const g_line_tags_447[] = { "calm" };
static const char *const g_line_text_448[] = { "Пусть падают брызги.", "Чаша подставлена." };
static const char *const g_line_tags_449[] = { "calm" };
static const char *const g_line_text_450[] = { "Война — ремесло.", "Тишина — ремесло тоже." };
static const char *const g_line_tags_451[] = { "calm" };
static const char *const g_line_text_452[] = { "Долг переживёт меня.", "Я — никогда. И ладно." };
static const char *const g_line_tags_453[] = { "calm" };
static const char *const g_line_text_454[] = { "Слышу брата в воксе.", "Он дышит. Хорошо." };
static const char *const g_line_tags_455[] = { "calm" };
static const char *const g_line_text_456[] = { "Броня помнит раны.", "Я помню имена." };
static const char *const g_line_tags_457[] = { "calm" };
static const char *const g_line_text_458[] = { "Алтарь не требует.", "Он просто ждёт." };
static const char *const g_line_tags_459[] = { "calm" };
static const char *const g_line_text_460[] = { "Небо — не здесь.", "Но крылья всё равно болят." };
static const char *const g_line_tags_461[] = { "calm" };
static const char *const g_line_text_462[] = { "Один вдох — одно слово.", "Одно слово — Сангвинию." };
static const char *const g_line_tags_463[] = { "calm" };
static const char *const g_line_text_464[] = { "Реликварий пуст.", "Святость — в том, кто несёт." };
static const char *const g_line_tags_465[] = { "calm" };
static const char *const g_line_text_466[] = { "Песня звёздных литаний.", "Тихо. Слушай." };
static const char *const g_line_tags_467[] = { "calm" };
static const char *const g_line_text_468[] = { "Красный — цвет клятвы.", "Не только крови." };
static const char *const g_line_tags_469[] = { "calm" };
static const char *const g_line_text_470[] = { "Смерть — не враг.", "Враг — забыть брата." };
static const char *const g_line_tags_471[] = { "calm" };
static const char *const g_line_text_472[] = { "Мой гнев под замком.", "Ключ — в уставе." };
static const char *const g_line_tags_473[] = { "calm" };
static const char *const g_line_text_474[] = { "Тишина после боя.", "Громче любого выстрела." };
static const char *const g_line_tags_475[] = { "calm" };
static const char *const g_line_text_476[] = { "Я устал.", "Но долг ещё не устал." };
static const char *const g_line_tags_477[] = { "calm" };
static const char *const g_line_text_478[] = { "Покорми особь вовремя.", "Голодный Астартес грызёт мебель." };
static const char *const g_line_tags_479[] = { "advice" };
static const char *const g_line_text_480[] = { "Дай ему поспать.", "Недосып — путь к Ярости." };
static const char *const g_line_tags_481[] = { "advice" };
static const char *const g_line_text_482[] = { "Броня с трещиной?", "Ремонт дешевле, чем починка." };
static const char *const g_line_tags_483[] = { "advice" };
static const char *const g_line_text_484[] = { "Искусство не для красоты.", "Оно для ровного тона." };
static const char *const g_line_tags_485[] = { "advice" };
static const char *const g_line_text_486[] = { "Красная чаша — друг.", "Но не вместо ужина." };
static const char *const g_line_tags_487[] = { "advice" };
static const char *const g_line_text_488[] = { "Тренируйся до пота.", "Пот не красный — уже хорошо." };
static const char *const g_line_tags_489[] = { "advice" };
static const char *const g_line_text_490[] = { "Зачистка — это уборка.", "С метлой в руке." };
static const char *const g_line_tags_491[] = { "advice" };
static const char *const g_line_text_492[] = { "Генокрад в вентиляции —", "это не кот. Это повестка." };
static const char *const g_line_tags_493[] = { "advice" };
static const char *const g_line_text_494[] = { "Заряжай батарею.", "Севший сканер ищет тебя сам." };
static const char *const g_line_tags_495[] = { "advice" };
static const char *const g_line_text_496[] = { "Не запускай Жажду до ста.", "Потом пить будет некого." };
static const char *const g_line_tags_497[] = { "advice" };
static const char *const g_line_text_498[] = { "Смена плана полезна.", "Приказы тоже иногда мнение." };
static const char *const g_line_tags_499[] = { "advice" };
static const char *const g_line_text_500[] = { "Перед сном сними шлем.", "Внутри не станет тише, но легче." };
static const char *const g_line_tags_501[] = { "advice" };
static const char *const g_line_text_502[] = { "Молись, но не только.", "Молитва не заряжает батарею." };
static const char *const g_line_tags_503[] = { "advice" };
static const char *const g_line_text_504[] = { "Кушай первым.", "Вторым доедает Рота Смерти." };
static const char *const g_line_tags_505[] = { "advice" };
static const char *const g_line_text_506[] = { "Осмотри броню в темноте.", "Свет выдаёт, а трещина нет." };
static const char *const g_line_tags_507[] = { "advice" };
static const char *const g_line_text_508[] = { "Паёк — не чаша.", "Не путай, если пьёшь из обеих." };
static const char *const g_line_tags_509[] = { "advice" };
static const char *const g_line_text_510[] = { "Не злись на сервитора.", "Он мёртв и всё равно старается." };
static const char *const g_line_tags_511[] = { "advice" };
static const char *const g_line_text_512[] = { "Раз в сутки — сон.", "Глаз, что не закрывал, тускнеет." };
static const char *const g_line_tags_513[] = { "advice" };
static const char *const g_line_text_514[] = { "Рану лечат сразу.", "Потом её лечат вместе с вдовой." };
static const char *const g_line_tags_515[] = { "advice" };
static const char *const g_line_text_516[] = { "Проверь вокс-канал.", "Тишина бывает не молитвой." };
static const char *const g_line_tags_517[] = { "advice" };
static const char *const g_line_text_518[] = { "Пила — тоже инструмент.", "Не спорь с ней в переулке." };
static const char *const g_line_tags_519[] = { "advice" };
static const char *const g_line_text_520[] = { "Не давай Совету повода.", "Он найдёт не тот, так этот." };
static const char *const g_line_tags_521[] = { "advice" };
static const char *const g_line_text_522[] = { "Кровь на клинке смывают.", "Кровь в вольте — нет." };
static const char *const g_line_tags_523[] = { "advice" };
static const char *const g_line_text_524[] = { "Отдых — тоже приказ.", "Просто его реже объявляют." };
static const char *const g_line_tags_525[] = { "advice" };
static const char *const g_line_text_526[] = { "Следи за чёрным ужасом.", "Он растёт от недосыпа." };
static const char *const g_line_tags_527[] = { "advice" };
static const char *const g_line_text_528[] = { "Чини доспех с утра.", "Вечером он чинит тебя." };
static const char *const g_line_tags_529[] = { "advice" };
static const char *const g_line_text_530[] = { "Не бойся тишины.", "Бойся, когда стихнет вокс." };
static const char *const g_line_tags_531[] = { "advice" };
static const char *const g_line_text_532[] = { "Генокрада ищи парами.", "Второй всегда смотрит вверх." };
static const char *const g_line_tags_533[] = { "advice" };
static const char *const g_line_text_534[] = { "Чаша — после боя.", "До боя она наливает сама." };
static const char *const g_line_tags_535[] = { "advice" };
static const char *const g_line_text_536[] = { "Не спрашивай сержанта,", "почему. Спрашивай, куда." };
static const char *const g_line_tags_537[] = { "advice" };
static const char *const g_line_text_538[] = { "Держи паёк сухим.", "Иначе чаша получит добавку." };
static const char *const g_line_tags_539[] = { "advice" };
static const char *const g_line_text_540[] = { "Усталость не врёт.", "Врёт только гордость." };
static const char *const g_line_tags_541[] = { "advice" };
static const char *const g_line_text_542[] = { "Ремонт — это молитва", "с гаечным ключом." };
static const char *const g_line_tags_543[] = { "advice" };
static const char *const g_line_text_544[] = { "Не спорь с техножрецом.", "Он уже спорол ругательство." };
static const char *const g_line_tags_545[] = { "advice" };
static const char *const g_line_text_546[] = { "Считай до десяти.", "Потом — снова до десяти." };
static const char *const g_line_tags_547[] = { "advice" };
static const char *const g_line_text_548[] = { "Фонарь береги.", "Свет — редкая роскошь в темноте." };
static const char *const g_line_tags_549[] = { "advice" };
static const char *const g_line_text_550[] = { "Не будь как мы:", "мы три дня не спали. И что?" };
static const char *const g_line_tags_551[] = { "advice" };
static const char *const g_line_text_552[] = { "Смени фильтр.", "В отсеке пахнет красным не зря." };
static const char *const g_line_tags_553[] = { "advice" };
static const char *const g_line_text_554[] = { "Дай брату слово.", "Молчание хорошо дозировать." };
static const char *const g_line_tags_555[] = { "advice" };
static const char *const g_line_text_556[] = { "Сначала осмотрись.", "Геройство не отменяет вентиляции." };
static const char *const g_line_tags_557[] = { "advice" };
static const char *const g_line_text_558[] = { "Броня почернела не от грязи.", "Она почернела от выбора." };
static const char *const g_line_tags_559[] = { "death_company" };
static const char *const g_line_text_560[] = { "Красный крест на чёрном.", "Это не знак. Это приговор." };
static const char *const g_line_tags_561[] = { "death_company" };
static const char *const g_line_text_562[] = { "Мне не нужен приказ.", "Мне нужен враг." };
static const char *const g_line_tags_563[] = { "death_company" };
static const char *const g_line_text_564[] = { "Устав ещё существует.", "Он просто больше не для меня." };
static const char *const g_line_tags_565[] = { "death_company" };
static const char *const g_line_text_566[] = { "Чёрные крылья зовут по имени.", "Я слышу оттуда своё." };
static const char *const g_line_tags_567[] = { "death_company" };
static const char *const g_line_text_568[] = { "Командующий кричит в вокс.", "Я выключил вокс." };
static const char *const g_line_tags_569[] = { "death_company" };
static const char *const g_line_text_570[] = { "Последний бой не выбирают.", "Его узнаёшь по тишине." };
static const char *const g_line_tags_571[] = { "death_company" };
static const char *const g_line_text_572[] = { "Сангвиний пал ради нас.", "Я не смею пасть иначе." };
static const char *const g_line_tags_573[] = { "death_company" };
static const char *const g_line_text_574[] = { "Братья клянутся в верности.", "Я клянусь только в ярости." };
static const char *const g_line_tags_575[] = { "death_company" };
static const char *const g_line_text_576[] = { "Сегодня я не вернусь в строй.", "Сегодня я войду в легенду." };
static const char *const g_line_tags_577[] = { "death_company" };
static const char *const g_line_text_578[] = { "Красный крест — шрам на броне.", "Шрамы души я не рисую." };
static const char *const g_line_tags_579[] = { "death_company" };
static const char *const g_line_text_580[] = { "Мне предлагали знамя.", "Я попросил его сжечь." };
static const char *const g_line_tags_581[] = { "death_company" };
static const char *const g_line_text_582[] = { "Чёрная броня не блестит.", "Ей незачем." };
static const char *const g_line_tags_583[] = { "death_company" };
static const char *const g_line_text_584[] = { "Впереди — рёв и тьма.", "Позади — пустые койки." };
static const char *const g_line_tags_585[] = { "death_company" };
static const char *const g_line_text_586[] = { "Молись, если ещё умеешь.", "Мне уже некогда." };
static const char *const g_line_tags_587[] = { "death_company" };
static const char *const g_line_text_588[] = { "Я слышу зов крыльев во сне.", "Просыпаюсь уже в броне." };
static const char *const g_line_tags_589[] = { "death_company" };
static const char *const g_line_text_590[] = { "Приказ был: держать строй.", "Я держу удар." };
static const char *const g_line_tags_591[] = { "death_company" };
static const char *const g_line_text_592[] = { "Смерть — не награда.", "Но и не наказание." };
static const char *const g_line_tags_593[] = { "death_company" };
static const char *const g_line_text_594[] = { "Капеллан молчит рядом.", "Он знает: слова не помогут." };
static const char *const g_line_tags_595[] = { "death_company" };
static const char *const g_line_text_596[] = { "Чёрный крест на чёрной броне.", "Его видно только изнутри." };
static const char *const g_line_tags_597[] = { "death_company" };
static const char *const g_line_text_598[] = { "Я помню каждый свой шаг.", "Он вёл сюда." };
static const char *const g_line_tags_599[] = { "death_company" };
static const char *const g_line_text_600[] = { "Рота идёт последней.", "Так и должно быть." };
static const char *const g_line_tags_601[] = { "death_company" };
static const char *const g_line_text_602[] = { "Я сплю между боями.", "Во сне я ещё человек." };
static const char *const g_line_tags_603[] = { "dreadnought" };
static const char *const g_line_text_604[] = { "Саркофаг скрипит на повороте.", "Это броня. Не кости." };
static const char *const g_line_tags_605[] = { "dreadnought" };
static const char *const g_line_text_606[] = { "Я помню, как держал меч.", "Память ещё служит." };
static const char *const g_line_tags_607[] = { "dreadnought" };
static const char *const g_line_text_608[] = { "Голос из динамиков — мой.", "Я узнаю его с трудом." };
static const char *const g_line_tags_609[] = { "dreadnought" };
static const char *const g_line_text_610[] = { "Библиарий в железе.", "Тишина здесь тоже кричит." };
static const char *const g_line_tags_611[] = { "dreadnought" };
static const char *const g_line_text_612[] = { "Разбудите меня, когда буду нужен.", "Нет. Когда будет поздно." };
static const char *const g_line_tags_613[] = { "dreadnought" };
static const char *const g_line_text_614[] = { "Я не чувствую холода.", "Я не чувствую многого." };
static const char *const g_line_tags_615[] = { "dreadnought" };
static const char *const g_line_text_616[] = { "Тело осталось на той стене.", "Я всё ещё смотрю на неё." };
static const char *const g_line_tags_617[] = { "dreadnought" };
static const char *const g_line_text_618[] = { "Враги считают меня машиной.", "Братья знают: я всё ещё здесь." };
static const char *const g_line_tags_619[] = { "dreadnought" };
static const char *const g_line_text_620[] = { "Каждое пробуждение — боль.", "Каждое сражение — милосердие." };
static const char *const g_line_tags_621[] = { "dreadnought" };
static const char *const g_line_text_622[] = { "Я зову это жизнью.", "Другого слова у меня нет." };
static const char *const g_line_tags_623[] = { "dreadnought" };
static const char *const g_line_text_624[] = { "Мне снится моё лицо.", "Оно было моложе." };
static const char *const g_line_tags_625[] = { "dreadnought" };
static const char *const g_line_text_626[] = { "Сервоприводы поют вместо сердца.", "Песня старая." };
static const char *const g_line_tags_627[] = { "dreadnought" };
static const char *const g_line_text_628[] = { "Я — реликвия, что ещё стреляет.", "Не молитесь на меня." };
static const char *const g_line_tags_629[] = { "dreadnought" };
static const char *const g_line_text_630[] = { "Из динамиков — голос, что был мной.", "Он всё ещё зовёт братьев." };
static const char *const g_line_tags_631[] = { "dreadnought" };
static const char *const g_line_text_632[] = { "Ты пришёл к алтарю, ангел.", "Оставь крылья у порога." };
static const char *const g_line_tags_633[] = { "boss", "magus_cult" };
static const char *const g_line_text_634[] = { "Мой Патриарх голоден.", "Ты пахнешь как ужин." };
static const char *const g_line_tags_635[] = { "boss", "magus_cult" };
static const char *const g_line_text_636[] = { "Сдайся — и я сохраню тебя.", "Не целиком, конечно." };
static const char *const g_line_tags_637[] = { "boss", "magus_cult" };
static const char *const g_line_text_638[] = { "Твои гены — просто черновик.", "Мы напишем чище." };
static const char *const g_line_tags_639[] = { "boss", "magus_cult" };
static const char *const g_line_text_640[] = { "Три поколения ждали тебя.", "Ещё одно — и мы равны." };
static const char *const g_line_tags_641[] = { "boss", "magus_cult" };
static const char *const g_line_text_642[] = { "Я вижу все твои исходы.", "Ни один не хорош." };
static const char *const g_line_tags_643[] = { "boss", "magus_cult" };
static const char *const g_line_text_644[] = { "Бог-Император? Он не отвечал нашим.", "Зато ответил Голод." };
static const char *const g_line_tags_645[] = { "boss", "magus_cult" };
static const char *const g_line_text_646[] = { "Опусти болтер, и я расскажу,", "что вырастет из твоего тела." };
static const char *const g_line_tags_647[] = { "boss", "magus_cult" };
static const char *const g_line_text_648[] = { "Я голоден на уровне вида.", "Ты — уровень первый." };
static const char *const g_line_tags_649[] = { "boss", "patriarch" };
static const char *const g_line_text_650[] = { "Мой рой уже под твоей кожей.", "Ты чувствуешь, как он растёт?" };
static const char *const g_line_tags_651[] = { "boss", "patriarch" };
static const char *const g_line_text_652[] = { "Красный ангел, чёрный ангел.", "Все вы на вкус одинаковы." };
static const char *const g_line_tags_653[] = { "boss", "patriarch" };
static const char *const g_line_text_654[] = { "Мы не завоевание. Мы — завтра.", "Ты можешь сдаться сейчас." };
static const char *const g_line_tags_655[] = { "boss", "patriarch" };
static const char *const g_line_text_656[] = { "Каждый твой брат — мой будущий рот.", "Считай, сколько их." };
static const char *const g_line_tags_657[] = { "boss", "patriarch" };
static const char *const g_line_text_658[] = { "Я зову, и ты слышишь.", "Это уже не твои мысли." };
static const char *const g_line_tags_659[] = { "boss", "patriarch" };
static const char *const g_line_text_660[] = { "Ты убиваешь моих детей.", "Я рожу новых. Уже." };
static const char *const g_line_tags_661[] = { "boss", "patriarch" };
static const char *const g_line_text_662[] = { "Иди ко мне, ангел.", "Мой рой хочет ужинать." };
static const char *const g_line_tags_663[] = { "boss", "patriarch" };
static const char *const g_line_text_664[] = { "Воздух горячий и сладкий.", "Сладкий — это плохо.", "Это уже не воздух." };
static const char *const g_line_tags_665[] = { "sector", "reactor" };
static const char *const g_line_text_666[] = { "Здесь даже тени светятся.", "Я стараюсь не смотреть." };
static const char *const g_line_tags_667[] = { "sector", "reactor" };
static const char *const g_line_text_668[] = { "Радиация — не враг.", "Враг — тот, кто считает дозы." };
static const char *const g_line_tags_669[] = { "sector", "reactor" };
static const char *const g_line_text_670[] = { "Пахнет кислотой и мёдом.", "Мёд — ложь.", "Кислота — правда." };
static const char *const g_line_tags_671[] = { "sector", "hive" };
static const char *const g_line_text_672[] = { "Они всё прибывают.", "Мы всё ещё стоим.", "Пока так." };
static const char *const g_line_tags_673[] = { "sector", "hive" };
static const char *const g_line_text_674[] = { "Когти скребут в темноте.", "Пусть скребут.", "Это они нас боятся." };
static const char *const g_line_tags_675[] = { "sector", "hive" };
static const char *const g_line_text_676[] = { "Статуи смотрят в спину.", "Я привык. Почти." };
static const char *const g_line_tags_677[] = { "sector", "cathedral" };
static const char *const g_line_text_678[] = { "Хор поёт без ртов.", "Я слышу слова.", "Не те слова." };
static const char *const g_line_tags_679[] = { "sector", "cathedral" };
static const char *const g_line_text_680[] = { "Ладан, кровь и пыль.", "Знакомая литургия." };
static const char *const g_line_tags_681[] = { "sector", "cathedral" };
static const char *const g_line_text_682[] = { "Ржавчина съела трап.", "Трап не жалко.", "Себя бы не отдать." };
static const char *const g_line_tags_683[] = { "sector", "flooded" };
static const char *const g_line_text_684[] = { "Тишина густая, как ил.", "И пахнет так же." };
static const char *const g_line_tags_685[] = { "sector", "flooded" };
static const char *const g_line_text_686[] = { "Булькнуло. Я обернулся.", "Оно не обернулось." };
static const char *const g_line_tags_687[] = { "sector", "flooded" };
static const char *const g_line_text_688[] = { "Экраны что-то шепчут.", "Магус записывает.", "Не шёпот." };
static const char *const g_line_tags_689[] = { "sector", "bridge" };
static const char *const g_line_text_690[] = { "Тут много экранов.", "Ни один не показывает спасибо." };
static const char *const g_line_tags_691[] = { "sector", "bridge" };
static const char *const g_line_text_692[] = { "Кресло капитана пустует.", "Садиться не мой чин.", "Стою и смотрю в звёзды." };
static const char *const g_line_tags_693[] = { "sector", "bridge" };
static const char *const g_line_text_694[] = { "Стены стали мягче.", "Плохой знак.", "Хуже, если вкуснее." };
static const char *const g_line_tags_695[] = { "sector", "warp" };
static const char *const g_line_text_696[] = { "За дверью — моё отражение.", "Оно улыбается первым." };
static const char *const g_line_tags_697[] = { "sector", "warp" };
static const char *const g_line_text_698[] = { "Тишина звенит на одной ноте.", "Я запомнил её. Напрасно." };
static const char *const g_line_tags_699[] = { "sector", "warp" };
static const char *const g_line_text_700[] = { "Мне выдали броню и страх.", "Броня по размеру." };
static const char *const g_line_tags_701[] = { "career" };
static const char *const g_line_text_702[] = { "Старший брат сказал: беги.", "Я не понял куда." };
static const char *const g_line_tags_703[] = { "career" };
static const char *const g_line_text_704[] = { "Ружьё тяжелее меня.", "Ничего. Привыкну." };
static const char *const g_line_tags_705[] = { "career" };
static const char *const g_line_text_706[] = { "Я ещё не видел крови.", "Только слышал.", "Говорят, она пахнет." };
static const char *const g_line_tags_707[] = { "career" };
static const char *const g_line_text_708[] = { "Молитва не помогает.", "Но я продолжу. Вдруг." };
static const char *const g_line_tags_709[] = { "career" };
static const char *const g_line_text_710[] = { "Сегодня я — щит брата.", "Завтра — что-то большее.", "Или наоборот." };
static const char *const g_line_tags_711[] = { "career" };
static const char *const g_line_text_712[] = { "Я читаю план боя.", "План читает меня." };
static const char *const g_line_tags_713[] = { "career" };
static const char *const g_line_text_714[] = { "Думать — тоже оружие.", "Просто медленнее." };
static const char *const g_line_tags_715[] = { "career" };
static const char *const g_line_text_716[] = { "Мой выстрел — чей-то план.", "Я не знаю, чей." };
static const char *const g_line_tags_717[] = { "career" };
static const char *const g_line_text_718[] = { "Брат стреляет, я считаю.", "Считаю — значит, живы." };
static const char *const g_line_tags_719[] = { "career" };
static const char *const g_line_text_720[] = { "Патрон стоит молитвы.", "Я экономлю оба." };
static const char *const g_line_tags_721[] = { "career" };
static const char *const g_line_text_722[] = { "Я научился не мигать.", "Глаза сдают. Броня нет." };
static const char *const g_line_tags_723[] = { "career" };
static const char *const g_line_text_724[] = { "В терминаторской броне", "не слышно даже себя.", "Это лечит." };
static const char *const g_line_tags_725[] = { "career" };
static const char *const g_line_text_726[] = { "Дверь? Я сам дверь.", "Стену — тоже я." };
static const char *const g_line_tags_727[] = { "career" };
static const char *const g_line_text_728[] = { "Когти — ересь.", "Мои кулаки — аргумент." };
static const char *const g_line_tags_729[] = { "career" };
static const char *const g_line_text_730[] = { "Я шёл вперёд, когда все пали.", "Остались только я и он." };
static const char *const g_line_tags_731[] = { "career" };
static const char *const g_line_text_732[] = { "Внутри брони жарко.", "Внутри меня — спокойно." };
static const char *const g_line_tags_733[] = { "career" };
static const char *const g_line_text_734[] = { "Мне не нужен щит.", "Щит — для тех, кто жить хочет." };
static const char *const g_line_tags_735[] = { "career" };
static const char *const g_line_text_736[] = { "Золото тяжёлое.", "Но не тяжелее молчания." };
static const char *const g_line_tags_737[] = { "career" };
static const char *const g_line_text_738[] = { "Крылья — не дар.", "Это приговор, который", "приятно носить." };
static const char *const g_line_tags_739[] = { "career" };
static const char *const g_line_text_740[] = { "Я не летаю. Я снисхожу.", "Ненадолго." };
static const char *const g_line_tags_741[] = { "career" };
static const char *const g_line_text_742[] = { "Золотой доспех не пачкается.", "Всё остальное — пачкается." };
static const char *const g_line_tags_743[] = { "career" };
static const char *const g_line_text_744[] = { "На меня смотрят снизу.", "Я помню это чувство." };
static const char *const g_line_tags_745[] = { "career" };
static const char *const g_line_text_746[] = { "Я — лицо Ангела.", "Лицо усталое, но всё ещё лицо." };
static const char *const g_line_tags_747[] = { "career" };
static const char *const g_line_text_748[] = { "Нашёл под палубой старый ключ.", "Дверей к нему нет.", "Это ли не чудо." };
static const char *const g_line_tags_749[] = { "event" };
static const char *const g_line_text_750[] = { "Брат говорит: кровь — свято.", "Я говорю: попробуй отмыть.", "Спорим третий час." };
static const char *const g_line_tags_751[] = { "event" };
static const char *const g_line_text_752[] = { "Сирена молчит.", "Тишина громче.", "Я достал болтер." };
static const char *const g_line_tags_753[] = { "event" };
static const char *const g_line_text_754[] = { "В вентиляции стихло.", "Обычно там кто-то дышит.", "Не пойду проверять." };
static const char *const g_line_tags_755[] = { "event" };
static const char *const g_line_text_756[] = { "В сухпайке снова черви.", "Хорошо, что не спрашивают,", "какой свежести." };
static const char *const g_line_tags_757[] = { "event" };
static const char *const g_line_text_758[] = { "Сломался автомат с водой.", "Придётся пить вино.", "Страдания наши велики." };
static const char *const g_line_tags_759[] = { "event" };
static const char *const g_line_text_760[] = { "Пелена на глазах.", "Считаю до десяти.", "На семи бросил." };
static const char *const g_line_tags_761[] = { "event" };
static const char *const g_line_text_762[] = { "Фонарь мигнул трижды.", "Это не фонарь.", "Фонарь бы извинился." };
static const char *const g_line_tags_763[] = { "event" };
static const char *const g_line_text_764[] = { "Нашёл в нише чей-то череп.", "Свежий. Улыбается.", "Помолился. Он тоже." };
static const char *const g_line_tags_765[] = { "event" };
static const char *const g_line_text_766[] = { "Спор с братом о форме крыльев.", "Его крылья — ересь.", "Мои — тоже, но красивее." };
static const char *const g_line_tags_767[] = { "event" };
static const char *const g_line_text_768[] = { "Второй день тишина в трубах.", "Я даже скучаю по скрипу.", "По чужому скрипу." };
static const char *const g_line_tags_769[] = { "event" };
static const char *const g_line_text_770[] = { "Во рту сухо, как в пустыне.", "Вспомнил про вино.", "Вспомнил, что не пью." };
static const char *const g_line_tags_771[] = { "event" };
static const char *const g_line_text_772[] = { "Магус просит не смотреть", "на его новый сервочереп.", "Я и не смотрел. Он кивает." };
static const char *const g_line_tags_773[] = { "event" };
static const char *const g_line_text_774[] = { "Дверь заклинило изнутри.", "С той стороны стучат.", "Стучу в ответ. В ритм." };
static const char *const g_line_tags_775[] = { "event" };
static const char *const g_line_text_776[] = { "Нашёл записку: «Не входи».", "Дверь уже открыта.", "Записка устарела." };
static const char *const g_line_tags_777[] = { "event" };
static const char *const g_line_text_778[] = { "Крыса в трапе — не тварь.", "Почти брат.", "Почти бессмертный." };
static const char *const g_line_tags_779[] = { "event" };
static const char *const g_line_text_780[] = { "Из улья опять подкрепления.", "Их всё больше.", "Нас всё меньше.", "Арифметика не в нашу пользу." };
static const char *const g_line_tags_781[] = { "event" };
static const char *const g_line_text_782[] = { "Сержант велел драить палубу.", "Я неофит. Я драю.", "И свою душу заодно." };
static const char *const g_line_tags_783[] = { "event" };
static const char *const g_line_text_784[] = { "Свет в соборе включился сам.", "Статуи перестали смотреть.", "Я всё равно не верю." };
static const char *const g_line_tags_785[] = { "event" };
static const char *const g_line_text_786[] = { "В трюме вода убывает.", "Уходит туда, где мы были.", "Вежливо." };
static const char *const g_line_tags_787[] = { "event" };
static const char *const g_line_text_788[] = { "Стены шепчут моё имя.", "С ошибкой в ударении.", "Обидно." };
static const char *const g_line_tags_789[] = { "event" };
static const char *const g_line_text_790[] = { "Рация поймала чужие голоса.", "Один говорит: «спасибо».", "Не нам." };
static const char *const g_line_tags_791[] = { "event" };
static const char *const g_line_text_792[] = { "Порвался ремень болтера.", "Пришлось прикрутить", "проводом из вентиляции." };
static const char *const g_line_tags_793[] = { "event" };
static const char *const g_line_text_794[] = { "Тишина. Ни звука, ни тени.", "Брат, ты ещё дышишь?", "— Дышу. Скучно." };
static const char *const g_line_tags_795[] = { "event" };
static const char *const g_line_text_796[] = { "Горло сухое, как песок.", "Пахнет солью и железом." };
static const char *const g_line_tags_797[] = { "thirst" };
static const char *const g_line_text_798[] = { "Слюна солёная.", "Язык ищет железо." };
static const char *const g_line_tags_799[] = { "thirst" };
static const char *const g_line_text_800[] = { "Шлем душит.", "Хочется сорвать его." };
static const char *const g_line_tags_801[] = { "thirst" };
static const char *const g_line_text_802[] = { "Чаша шепчет из темноты.", "Не слушай. Поздно." };
static const char *const g_line_tags_803[] = { "thirst" };
static const char *const g_line_text_804[] = { "Зверь под бронёй скребёт когтем.", "Ещё немного — и вырвется." };
static const char *const g_line_tags_805[] = { "thirst" };
static const char *const g_line_text_806[] = { "Кровь пахнет теплом.", "Я голоден." };
static const char *const g_line_tags_807[] = { "thirst" };
static const char *const g_line_text_808[] = { "Соль на губах.", "Откуда она, если я не плакал?" };
static const char *const g_line_tags_809[] = { "thirst" };
static const char *const g_line_text_810[] = { "Руки дрожат.", "Не от страха. От голода." };
static const char *const g_line_tags_811[] = { "thirst" };
static const char *const g_line_text_812[] = { "Красная пелена на глазах.", "Мир стал проще." };
static const char *const g_line_tags_813[] = { "thirst" };
static const char *const g_line_text_814[] = { "Я слышу стук сердца.", "Не своего." };
static const char *const g_line_tags_815[] = { "thirst" };
static const char *const g_line_text_816[] = { "Зубы ноют.", "Хотят вцепиться." };
static const char *const g_line_tags_817[] = { "thirst" };
static const char *const g_line_text_818[] = { "В горле сухо,", "а слюна солёная." };
static const char *const g_line_tags_819[] = { "thirst" };
static const char *const g_line_text_820[] = { "Голос чаши тише шёпота,", "громче крика." };
static const char *const g_line_tags_821[] = { "thirst" };
static const char *const g_line_text_822[] = { "Сними шлем.", "Только на миг. Дыши." };
static const char *const g_line_tags_823[] = { "thirst" };
static const char *const g_line_text_824[] = { "Нет, не снимай.", "Там зверь дышит твоим ртом." };
static const char *const g_line_tags_825[] = { "thirst" };
static const char *const g_line_text_826[] = { "Хочется есть.", "Не хлеба." };
static const char *const g_line_tags_827[] = { "thirst" };
static const char *const g_line_text_828[] = { "Запах тёплой меди.", "Откуда он, если все мертвы?" };
static const char *const g_line_tags_829[] = { "thirst" };
static const char *const g_line_text_830[] = { "Внутри что-то рычит.", "Это не желудок." };
static const char *const g_line_tags_831[] = { "thirst" };
static const char *const g_line_text_832[] = { "Броня тёплая.", "Под ней — зверь." };
static const char *const g_line_tags_833[] = { "thirst" };
static const char *const g_line_text_834[] = { "Я считаю вдохи.", "На третьем уже не могу." };
static const char *const g_line_tags_835[] = { "thirst" };
static const char *const g_line_text_836[] = { "Соль. Железо. Голод.", "Три слова вместо молитвы." };
static const char *const g_line_tags_837[] = { "thirst" };
static const char *const g_line_text_838[] = { "Пить хочется так,", "что зубы сводит." };
static const char *const g_line_tags_839[] = { "thirst" };
static const char *const g_line_text_840[] = { "Чаша знает моё имя.", "Я забыл его первым." };
static const char *const g_line_tags_841[] = { "thirst" };
static const char *const g_line_text_842[] = { "Не смотри на братьев.", "Слишком тёплые." };
static const char *const g_line_tags_843[] = { "thirst" };
static const char *const g_line_text_844[] = { "Когти скребут изнутри.", "Броня крепка. Пока что." };
static const char *const g_line_tags_845[] = { "thirst" };
static const char *const g_line_text_846[] = { "Я держусь за клинок.", "Он держит меня." };
static const char *const g_line_tags_847[] = { "thirst" };
static const char *const g_line_text_848[] = { "Голод старше меня.", "Он был до меня." };
static const char *const g_line_tags_849[] = { "thirst" };
static const char *const g_line_text_850[] = { "Ещё шаг.", "Только не к своим." };
static const char *const g_line_tags_851[] = { "thirst" };
static const char *const g_line_text_852[] = { "Дыхание горячее.", "Шлем раскалён изнутри." };
static const char *const g_line_tags_853[] = { "thirst" };
static const char *const g_line_text_854[] = { "Хочется выть.", "Или пить. Не помню." };
static const char *const g_line_tags_855[] = { "thirst" };
static const char *const g_line_text_856[] = { "Слюна течёт сквозь решётку.", "Стыдно. И голодно." };
static const char *const g_line_tags_857[] = { "thirst" };
static const char *const g_line_text_858[] = { "Красное на вкус", "как забытое слово." };
static const char *const g_line_tags_859[] = { "thirst" };
static const char *const g_line_text_860[] = { "Зверь под броней", "примеряет мои руки." };
static const char *const g_line_tags_861[] = { "thirst" };
static const char *const g_line_text_862[] = { "Я не должен снимать шлем.", "Но пальцы уже тянутся." };
static const char *const g_line_tags_863[] = { "thirst" };
static const char *const g_line_text_864[] = { "Кровь стучит в висках.", "Чужая. Нашёл?" };
static const char *const g_line_tags_865[] = { "thirst" };
static const char *const g_line_text_866[] = { "Соль на языке,", "железо на зубах." };
static const char *const g_line_tags_867[] = { "thirst" };
static const char *const g_line_text_868[] = { "Голос чаши зовёт.", "Я не помню, кто я." };
static const char *const g_line_tags_869[] = { "thirst" };
static const char *const g_line_text_870[] = { "Просто дыши.", "Дыхание пахнет кровью." };
static const char *const g_line_tags_871[] = { "thirst" };
static const char *const g_line_text_872[] = { "Один глоток.", "Всего один. Никогда не хватает." };
static const char *const g_line_tags_873[] = { "thirst" };
static const char *const g_line_text_874[] = { "Я ещё человек.", "Пока что. Пока что." };
static const char *const g_line_tags_875[] = { "thirst" };
static const char *const g_line_text_876[] = { "Стена падает.", "Это снова Терра." };
static const char *const g_line_tags_877[] = { "rage" };
static const char *const g_line_text_878[] = { "Ты предал меня!", "Ты... кто ты вообще?" };
static const char *const g_line_tags_879[] = { "rage" };
static const char *const g_line_text_880[] = { "Тени идут.", "Я знаю, кем они были." };
static const char *const g_line_tags_881[] = { "rage" };
static const char *const g_line_text_882[] = { "Чёрные крылья.", "Они растут из моей спины." };
static const char *const g_line_tags_883[] = { "rage" };
static const char *const g_line_text_884[] = { "Враг за спиной.", "Всегда за спиной." };
static const char *const g_line_tags_885[] = { "rage" };
static const char *const g_line_text_886[] = { "Брат, это ты?", "Нет. Ты пахнешь пеплом." };
static const char *const g_line_tags_887[] = { "rage" };
static const char *const g_line_text_888[] = { "Ворота пали.", "Я не успел." };
static const char *const g_line_tags_889[] = { "rage" };
static const char *const g_line_text_890[] = { "Рёв рвётся из горла.", "Я не помню, как начал." };
static const char *const g_line_tags_891[] = { "rage" };
static const char *const g_line_text_892[] = { "Кто командир?", "Этот голос — голос предателя." };
static const char *const g_line_tags_893[] = { "rage" };
static const char *const g_line_text_894[] = { "Огонь в небе.", "Небо горит уже вечность." };
static const char *const g_line_tags_895[] = { "rage" };
static const char *const g_line_text_896[] = { "Я узнал тебя, изменник.", "Нет. Не узнал." };
static const char *const g_line_tags_897[] = { "rage" };
static const char *const g_line_text_898[] = { "Они среди нас.", "Все. Каждый." };
static const char *const g_line_tags_899[] = { "rage" };
static const char *const g_line_text_900[] = { "Пепел на языке.", "Город мёртв. Снова." };
static const char *const g_line_tags_901[] = { "rage" };
static const char *const g_line_text_902[] = { "Я кричу.", "Или это кто-то другой?" };
static const char *const g_line_tags_903[] = { "rage" };
static const char *const g_line_text_904[] = { "Брат протянул руку.", "Я почти отрубил её." };
static const char *const g_line_tags_905[] = { "rage" };
static const char *const g_line_text_906[] = { "Сколько их?!", "Сколько ещё теней?!" };
static const char *const g_line_tags_907[] = { "rage" };
static const char *const g_line_text_908[] = { "Чёрные перья на полу.", "Откуда они здесь?" };
static const char *const g_line_tags_909[] = { "rage" };
static const char *const g_line_text_910[] = { "Ты сказал приказ?", "Я не слышал. Только рёв." };
static const char *const g_line_tags_911[] = { "rage" };
static const char *const g_line_text_912[] = { "Свет погас.", "Теперь враги везде." };
static const char *const g_line_tags_913[] = { "rage" };
static const char *const g_line_text_914[] = { "Я помню стены.", "Я помню, как они рухнули." };
static const char *const g_line_tags_915[] = { "rage" };
static const char *const g_line_text_916[] = { "Не подходи!", "Я не знаю, кто ты." };
static const char *const g_line_tags_917[] = { "rage" };
static const char *const g_line_text_918[] = { "Кровь на перчатке.", "Чья? Не помню." };
static const char *const g_line_tags_919[] = { "rage" };
static const char *const g_line_text_920[] = { "Рычание в черепе.", "Оно моё. Или его?" };
static const char *const g_line_tags_921[] = { "rage" };
static const char *const g_line_text_922[] = { "Ты был рядом, предатель.", "Ты был рядом. Ты." };
static const char *const g_line_tags_923[] = { "rage" };
static const char *const g_line_text_924[] = { "Терра зовёт.", "Или это я зову Терру?" };
static const char *const g_line_tags_925[] = { "rage" };
static const char *const g_line_text_926[] = { "Тени шевелятся.", "Нет. Наступают." };
static const char *const g_line_tags_927[] = { "rage" };
static const char *const g_line_text_928[] = { "Крылья раскрываются.", "Чёрные. Широкие. Мои?" };
static const char *const g_line_tags_929[] = { "rage" };
static const char *const g_line_text_930[] = { "Все враги.", "Даже тот, кто похож на брата." };
static const char *const g_line_tags_931[] = { "rage" };
static const char *const g_line_text_932[] = { "Я не помню твоего лица.", "Но помню твоё предательство." };
static const char *const g_line_tags_933[] = { "rage" };
static const char *const g_line_text_934[] = { "Рёв.", "Слова кончились." };
static const char *const g_line_tags_935[] = { "rage" };
static const char *const g_line_text_936[] = { "За стеной враг.", "Стена — во мне." };
static const char *const g_line_tags_937[] = { "rage" };
static const char *const g_line_text_938[] = { "Скажи, что ты не он.", "Скажи скорее." };
static const char *const g_line_tags_939[] = { "rage" };
static const char *const g_line_text_940[] = { "Осада не кончилась.", "Она никогда не кончалась." };
static const char *const g_line_tags_941[] = { "rage" };
static const char *const g_line_text_942[] = { "Пепел. Кровь. Огонь.", "Терра. Терра. Терра." };
static const char *const g_line_tags_943[] = { "rage" };
static const char *const g_line_text_944[] = { "Тени среди братьев.", "Братья среди теней." };
static const char *const g_line_tags_945[] = { "rage" };
static const char *const g_line_text_946[] = { "Я снова кричу.", "Кажется, уже годами." };
static const char *const g_line_tags_947[] = { "rage" };
static const char *const g_line_text_948[] = { "Убей его, пока можешь.", "Кого? Себя?" };
static const char *const g_line_tags_949[] = { "rage" };
static const char *const g_line_text_950[] = { "Командир, где ты?", "Нет. Ты не он. Ты — враг." };
static const char *const g_line_tags_951[] = { "rage" };
static const char *const g_line_text_952[] = { "Чёрные крылья шумят.", "Они снимут меня с земли." };
static const char *const g_line_tags_953[] = { "rage" };
static const char *const g_line_text_954[] = { "Ярость громче мысли.", "Я ничего не помню, кроме боя." };
static const char *const g_line_tags_955[] = { "rage" };
static const char *const g_relic_flavor_956[] = { "Страница 47 обгорела.", "Как и её автор." };
static const char *const g_relic_flavor_957[] = { "Имена, имена, имена.", "Все чужие." };
static const char *const g_relic_flavor_958[] = { "Слова знакомые.", "Смысл — нет." };
static const char *const g_relic_flavor_959[] = { "Последняя запись:", "«Не открывать трюм №4»." };
static const char *const g_relic_flavor_960[] = { "Она тёплая.", "Она ждёт." };
static const char *const g_relic_flavor_961[] = { "Их путь окончен.", "Наш — продолжается." };
static const char *const g_relic_flavor_962[] = { "Металл помнит удар.", "И хочет ещё." };
static const char *const g_relic_flavor_963[] = { "Капитан носил его.", "Недолго." };
static const char *const g_relic_flavor_964[] = { "Оно не горит.", "Проверяли." };
static const char *const g_relic_flavor_965[] = { "Края тёплые.", "Всегда." };
static const char *const g_relic_flavor_966[] = { "На лезвии — соль.", "И что-то ещё." };
static const char *const g_relic_flavor_967[] = { "Она смотрит в ответ.", "Вежливо." };
static const char *const g_boss_intro_968[] = { "Он улыбается четырьмя губами.", "Стены улыбаются вместе с ним." };
static const wah_content_boss_attack g_boss_atk_969 = { "Психический разряд", 8u, 2u };
static const wah_content_boss_attack g_boss_atk_970 = { "Коготь-посох", 6u, 1u };
static const wah_content_boss_attack g_boss_attacks_971[] = { g_boss_atk_969, g_boss_atk_970 };
static const char *const g_boss_intro_972[] = { "Он старше скитальца.", "И голоднее его." };
static const wah_content_boss_attack g_boss_atk_973 = { "Разрыв когтями", 11u, 1u };
static const wah_content_boss_attack g_boss_atk_974 = { "Вой улья", 9u, 5u };
static const wah_content_boss_attack g_boss_atk_975 = { "Хватка", 10u, 3u };
static const wah_content_boss_attack g_boss_attacks_976[] = { g_boss_atk_973, g_boss_atk_974, g_boss_atk_975 };
static const char *const g_branch_flavor_977[] = { "Ещё не брат.", "Уже не ребёнок." };
static const char *const g_branch_flavor_978[] = { "Броня села по плечу.", "Теперь — держать линию." };
static const char *const g_branch_flavor_979[] = { "Небо — тоже коридор.", "Только короче." };
static const char *const g_branch_excl_980[] = { "branch_terminator" };
static const char *const g_branch_flavor_981[] = { "Шаг тяжёлый.", "Зато не скрипит." };
static const char *const g_branch_excl_982[] = { "branch_stormtrooper" };
static const char *const g_branch_flavor_983[] = { "Золото не греет.", "Оно светит." };
static const char *const g_branch_flavor_984[] = { "Ярость в железе.", "Навсегда." };
static const char *const g_branch_flavor_985[] = { "Разум в саркофаге.", "Светится в темноте." };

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
    { "e_urgent_patch_hull", "Заварить пробоину", 4u, g_ev_text_252, 2u, g_ev_choices_259, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 5 },
    { "e_base_quiet_hour", "Тихий час в казарме", 3u, g_ev_text_260, 2u, g_ev_choices_267, 2u, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 10 },
    { "e_curse_vent_whisper", "Шёпот из вентиляции", 1u, g_ev_text_268, 2u, g_ev_choices_275, 2u, { 4u, 0, 0, 40, 0, 0, 0, NULL, NULL }, 9 },
    { "e_career_mentor", "Взгляд наставника", 2u, g_ev_text_276, 2u, g_ev_choices_283, 2u, { 16u, 0, 0, 0, 0, 1, 0, NULL, NULL }, 10 }
};

const wah_content_line wch_lines[WCH_LINES_COUNT] = {
    { "skin_flesh_1", 8u, g_line_text_284, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_285 },
    { "skin_flesh_2", 8u, g_line_text_286, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_287 },
    { "skin_flesh_3", 8u, g_line_text_288, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_289 },
    { "skin_verm_1", 8u, g_line_text_290, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_291 },
    { "skin_verm_2", 8u, g_line_text_292, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_293 },
    { "skin_verm_3", 8u, g_line_text_294, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_295 },
    { "skin_lam_1", 8u, g_line_text_296, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_297 },
    { "skin_lam_2", 8u, g_line_text_298, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_299 },
    { "skin_lam_3", 8u, g_line_text_300, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_301 },
    { "calm_1", 0u, g_line_text_302, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_303 },
    { "calm_2", 0u, g_line_text_304, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_305 },
    { "calm_3", 0u, g_line_text_306, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_307 },
    { "calm_4", 0u, g_line_text_308, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_309 },
    { "calm_5", 0u, g_line_text_310, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_311 },
    { "calm_6", 0u, g_line_text_312, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_313 },
    { "thirst_1", 1u, g_line_text_314, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_315 },
    { "thirst_2", 1u, g_line_text_316, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_317 },
    { "thirst_3", 1u, g_line_text_318, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_319 },
    { "thirst_4", 1u, g_line_text_320, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_321 },
    { "thirst_5", 1u, g_line_text_322, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_323 },
    { "thirst_6", 1u, g_line_text_324, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_325 },
    { "rage_1", 2u, g_line_text_326, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_327 },
    { "rage_2", 2u, g_line_text_328, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_329 },
    { "rage_3", 2u, g_line_text_330, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_331 },
    { "rage_4", 2u, g_line_text_332, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_333 },
    { "rage_5", 2u, g_line_text_334, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_335 },
    { "rage_6", 2u, g_line_text_336, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_337 },
    { "dc_1", 3u, g_line_text_338, 2u, NULL, { 32u, 0, 0, 0, 0, 0, 1, NULL, NULL }, 1u, g_line_tags_339 },
    { "dc_2", 3u, g_line_text_340, 2u, NULL, { 32u, 0, 0, 0, 0, 0, 1, NULL, NULL }, 1u, g_line_tags_341 },
    { "dc_3", 3u, g_line_text_342, 2u, NULL, { 32u, 0, 0, 0, 0, 0, 1, NULL, NULL }, 1u, g_line_tags_343 },
    { "dc_4", 3u, g_line_text_344, 2u, NULL, { 32u, 0, 0, 0, 0, 0, 1, NULL, NULL }, 1u, g_line_tags_345 },
    { "dread_1", 4u, g_line_text_346, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_347 },
    { "dread_2", 4u, g_line_text_348, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_349 },
    { "dread_3", 4u, g_line_text_350, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_351 },
    { "sector_reactor_1", 5u, g_line_text_352, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "reactor", NULL }, 2u, g_line_tags_353 },
    { "sector_hive_1", 5u, g_line_text_354, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "hive", NULL }, 2u, g_line_tags_355 },
    { "sector_cathedral_1", 5u, g_line_text_356, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "cathedral", NULL }, 2u, g_line_tags_357 },
    { "sector_flooded_1", 5u, g_line_text_358, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "flooded", NULL }, 2u, g_line_tags_359 },
    { "sector_bridge_1", 5u, g_line_text_360, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "bridge", NULL }, 2u, g_line_tags_361 },
    { "sector_warp_1", 5u, g_line_text_362, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "warp", NULL }, 2u, g_line_tags_363 },
    { "boss_magus_1", 6u, g_line_text_364, 2u, NULL, { 128u, 0, 0, 0, 0, 0, 0, NULL, "magus_cult" }, 2u, g_line_tags_365 },
    { "boss_magus_2", 6u, g_line_text_366, 2u, NULL, { 128u, 0, 0, 0, 0, 0, 0, NULL, "magus_cult" }, 2u, g_line_tags_367 },
    { "boss_patriarch_1", 6u, g_line_text_368, 2u, NULL, { 128u, 0, 0, 0, 0, 0, 0, NULL, "patriarch" }, 2u, g_line_tags_369 },
    { "boss_patriarch_2", 6u, g_line_text_370, 2u, NULL, { 128u, 0, 0, 0, 0, 0, 0, NULL, "patriarch" }, 2u, g_line_tags_371 },
    { "advice_1", 7u, g_line_text_372, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_373 },
    { "advice_2", 7u, g_line_text_374, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_375 },
    { "advice_3", 7u, g_line_text_376, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_377 },
    { "advice_4", 7u, g_line_text_378, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_379 },
    { "advice_5", 7u, g_line_text_380, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_381 },
    { "advice_6", 7u, g_line_text_382, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_383 },
    { "career_1", 8u, g_line_text_384, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_385 },
    { "career_2", 8u, g_line_text_386, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_387 },
    { "career_3", 8u, g_line_text_388, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_389 },
    { "event_1", 9u, g_line_text_390, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_391 },
    { "event_2", 9u, g_line_text_392, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_393 },
    { "event_3", 9u, g_line_text_394, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_395 },
    { "event_4", 9u, g_line_text_396, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_397 },
    { "calm_001", 0u, g_line_text_398, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_399 },
    { "calm_002", 0u, g_line_text_400, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_401 },
    { "calm_003", 0u, g_line_text_402, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_403 },
    { "calm_004", 0u, g_line_text_404, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_405 },
    { "calm_005", 0u, g_line_text_406, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_407 },
    { "calm_006", 0u, g_line_text_408, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_409 },
    { "calm_007", 0u, g_line_text_410, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_411 },
    { "calm_008", 0u, g_line_text_412, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_413 },
    { "calm_009", 0u, g_line_text_414, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_415 },
    { "calm_010", 0u, g_line_text_416, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_417 },
    { "calm_011", 0u, g_line_text_418, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_419 },
    { "calm_012", 0u, g_line_text_420, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_421 },
    { "calm_013", 0u, g_line_text_422, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_423 },
    { "calm_014", 0u, g_line_text_424, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_425 },
    { "calm_015", 0u, g_line_text_426, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_427 },
    { "calm_016", 0u, g_line_text_428, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_429 },
    { "calm_017", 0u, g_line_text_430, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_431 },
    { "calm_018", 0u, g_line_text_432, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_433 },
    { "calm_019", 0u, g_line_text_434, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_435 },
    { "calm_020", 0u, g_line_text_436, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_437 },
    { "calm_021", 0u, g_line_text_438, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_439 },
    { "calm_022", 0u, g_line_text_440, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_441 },
    { "calm_023", 0u, g_line_text_442, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_443 },
    { "calm_024", 0u, g_line_text_444, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_445 },
    { "calm_025", 0u, g_line_text_446, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_447 },
    { "calm_026", 0u, g_line_text_448, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_449 },
    { "calm_027", 0u, g_line_text_450, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_451 },
    { "calm_028", 0u, g_line_text_452, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_453 },
    { "calm_029", 0u, g_line_text_454, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_455 },
    { "calm_030", 0u, g_line_text_456, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_457 },
    { "calm_031", 0u, g_line_text_458, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_459 },
    { "calm_032", 0u, g_line_text_460, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_461 },
    { "calm_033", 0u, g_line_text_462, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_463 },
    { "calm_034", 0u, g_line_text_464, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_465 },
    { "calm_035", 0u, g_line_text_466, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_467 },
    { "calm_036", 0u, g_line_text_468, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_469 },
    { "calm_037", 0u, g_line_text_470, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_471 },
    { "calm_038", 0u, g_line_text_472, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_473 },
    { "calm_039", 0u, g_line_text_474, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_475 },
    { "calm_040", 0u, g_line_text_476, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_477 },
    { "advice_001", 7u, g_line_text_478, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_479 },
    { "advice_002", 7u, g_line_text_480, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_481 },
    { "advice_003", 7u, g_line_text_482, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_483 },
    { "advice_004", 7u, g_line_text_484, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_485 },
    { "advice_005", 7u, g_line_text_486, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_487 },
    { "advice_006", 7u, g_line_text_488, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_489 },
    { "advice_007", 7u, g_line_text_490, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_491 },
    { "advice_008", 7u, g_line_text_492, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_493 },
    { "advice_009", 7u, g_line_text_494, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_495 },
    { "advice_010", 7u, g_line_text_496, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_497 },
    { "advice_011", 7u, g_line_text_498, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_499 },
    { "advice_012", 7u, g_line_text_500, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_501 },
    { "advice_013", 7u, g_line_text_502, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_503 },
    { "advice_014", 7u, g_line_text_504, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_505 },
    { "advice_015", 7u, g_line_text_506, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_507 },
    { "advice_016", 7u, g_line_text_508, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_509 },
    { "advice_017", 7u, g_line_text_510, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_511 },
    { "advice_018", 7u, g_line_text_512, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_513 },
    { "advice_019", 7u, g_line_text_514, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_515 },
    { "advice_020", 7u, g_line_text_516, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_517 },
    { "advice_021", 7u, g_line_text_518, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_519 },
    { "advice_022", 7u, g_line_text_520, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_521 },
    { "advice_023", 7u, g_line_text_522, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_523 },
    { "advice_024", 7u, g_line_text_524, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_525 },
    { "advice_025", 7u, g_line_text_526, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_527 },
    { "advice_026", 7u, g_line_text_528, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_529 },
    { "advice_027", 7u, g_line_text_530, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_531 },
    { "advice_028", 7u, g_line_text_532, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_533 },
    { "advice_029", 7u, g_line_text_534, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_535 },
    { "advice_030", 7u, g_line_text_536, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_537 },
    { "advice_031", 7u, g_line_text_538, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_539 },
    { "advice_032", 7u, g_line_text_540, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_541 },
    { "advice_033", 7u, g_line_text_542, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_543 },
    { "advice_034", 7u, g_line_text_544, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_545 },
    { "advice_035", 7u, g_line_text_546, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_547 },
    { "advice_036", 7u, g_line_text_548, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_549 },
    { "advice_037", 7u, g_line_text_550, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_551 },
    { "advice_038", 7u, g_line_text_552, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_553 },
    { "advice_039", 7u, g_line_text_554, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_555 },
    { "advice_040", 7u, g_line_text_556, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_557 },
    { "dc_001", 3u, g_line_text_558, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_559 },
    { "dc_002", 3u, g_line_text_560, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_561 },
    { "dc_003", 3u, g_line_text_562, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_563 },
    { "dc_004", 3u, g_line_text_564, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_565 },
    { "dc_005", 3u, g_line_text_566, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_567 },
    { "dc_006", 3u, g_line_text_568, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_569 },
    { "dc_007", 3u, g_line_text_570, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_571 },
    { "dc_008", 3u, g_line_text_572, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_573 },
    { "dc_009", 3u, g_line_text_574, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_575 },
    { "dc_010", 3u, g_line_text_576, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_577 },
    { "dc_011", 3u, g_line_text_578, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_579 },
    { "dc_012", 3u, g_line_text_580, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_581 },
    { "dc_013", 3u, g_line_text_582, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_583 },
    { "dc_014", 3u, g_line_text_584, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_585 },
    { "dc_015", 3u, g_line_text_586, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_587 },
    { "dc_016", 3u, g_line_text_588, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_589 },
    { "dc_017", 3u, g_line_text_590, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_591 },
    { "dc_018", 3u, g_line_text_592, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_593 },
    { "dc_019", 3u, g_line_text_594, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_595 },
    { "dc_020", 3u, g_line_text_596, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_597 },
    { "dc_021", 3u, g_line_text_598, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_599 },
    { "dc_022", 3u, g_line_text_600, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_601 },
    { "dr_001", 4u, g_line_text_602, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_603 },
    { "dr_002", 4u, g_line_text_604, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_605 },
    { "dr_003", 4u, g_line_text_606, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_607 },
    { "dr_004", 4u, g_line_text_608, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_609 },
    { "dr_005", 4u, g_line_text_610, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_611 },
    { "dr_006", 4u, g_line_text_612, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_613 },
    { "dr_007", 4u, g_line_text_614, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_615 },
    { "dr_008", 4u, g_line_text_616, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_617 },
    { "dr_009", 4u, g_line_text_618, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_619 },
    { "dr_010", 4u, g_line_text_620, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_621 },
    { "dr_011", 4u, g_line_text_622, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_623 },
    { "dr_012", 4u, g_line_text_624, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_625 },
    { "dr_013", 4u, g_line_text_626, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_627 },
    { "dr_014", 4u, g_line_text_628, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_629 },
    { "dr_015", 4u, g_line_text_630, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_631 },
    { "magus_001", 6u, g_line_text_632, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_633 },
    { "magus_002", 6u, g_line_text_634, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_635 },
    { "magus_003", 6u, g_line_text_636, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_637 },
    { "magus_004", 6u, g_line_text_638, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_639 },
    { "magus_005", 6u, g_line_text_640, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_641 },
    { "magus_006", 6u, g_line_text_642, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_643 },
    { "magus_007", 6u, g_line_text_644, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_645 },
    { "magus_008", 6u, g_line_text_646, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_647 },
    { "patriarch_001", 6u, g_line_text_648, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_649 },
    { "patriarch_002", 6u, g_line_text_650, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_651 },
    { "patriarch_003", 6u, g_line_text_652, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_653 },
    { "patriarch_004", 6u, g_line_text_654, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_655 },
    { "patriarch_005", 6u, g_line_text_656, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_657 },
    { "patriarch_006", 6u, g_line_text_658, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_659 },
    { "patriarch_007", 6u, g_line_text_660, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_661 },
    { "patriarch_008", 6u, g_line_text_662, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 2u, g_line_tags_663 },
    { "sector_reactor_2", 5u, g_line_text_664, 3u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "reactor", NULL }, 2u, g_line_tags_665 },
    { "sector_reactor_3", 5u, g_line_text_666, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "reactor", NULL }, 2u, g_line_tags_667 },
    { "sector_reactor_4", 5u, g_line_text_668, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "reactor", NULL }, 2u, g_line_tags_669 },
    { "sector_hive_2", 5u, g_line_text_670, 3u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "hive", NULL }, 2u, g_line_tags_671 },
    { "sector_hive_3", 5u, g_line_text_672, 3u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "hive", NULL }, 2u, g_line_tags_673 },
    { "sector_hive_4", 5u, g_line_text_674, 3u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "hive", NULL }, 2u, g_line_tags_675 },
    { "sector_cathedral_2", 5u, g_line_text_676, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "cathedral", NULL }, 2u, g_line_tags_677 },
    { "sector_cathedral_3", 5u, g_line_text_678, 3u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "cathedral", NULL }, 2u, g_line_tags_679 },
    { "sector_cathedral_4", 5u, g_line_text_680, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "cathedral", NULL }, 2u, g_line_tags_681 },
    { "sector_flooded_2", 5u, g_line_text_682, 3u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "flooded", NULL }, 2u, g_line_tags_683 },
    { "sector_flooded_3", 5u, g_line_text_684, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "flooded", NULL }, 2u, g_line_tags_685 },
    { "sector_flooded_4", 5u, g_line_text_686, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "flooded", NULL }, 2u, g_line_tags_687 },
    { "sector_bridge_2", 5u, g_line_text_688, 3u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "bridge", NULL }, 2u, g_line_tags_689 },
    { "sector_bridge_3", 5u, g_line_text_690, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "bridge", NULL }, 2u, g_line_tags_691 },
    { "sector_bridge_4", 5u, g_line_text_692, 3u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "bridge", NULL }, 2u, g_line_tags_693 },
    { "sector_warp_2", 5u, g_line_text_694, 3u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "warp", NULL }, 2u, g_line_tags_695 },
    { "sector_warp_3", 5u, g_line_text_696, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "warp", NULL }, 2u, g_line_tags_697 },
    { "sector_warp_4", 5u, g_line_text_698, 2u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "warp", NULL }, 2u, g_line_tags_699 },
    { "career_stage1_1", 8u, g_line_text_700, 2u, NULL, { 16u, 0, 0, 0, 0, 1, 0, NULL, NULL }, 1u, g_line_tags_701 },
    { "career_stage1_2", 8u, g_line_text_702, 2u, NULL, { 16u, 0, 0, 0, 0, 1, 0, NULL, NULL }, 1u, g_line_tags_703 },
    { "career_stage1_3", 8u, g_line_text_704, 2u, NULL, { 16u, 0, 0, 0, 0, 1, 0, NULL, NULL }, 1u, g_line_tags_705 },
    { "career_stage1_4", 8u, g_line_text_706, 3u, NULL, { 16u, 0, 0, 0, 0, 1, 0, NULL, NULL }, 1u, g_line_tags_707 },
    { "career_stage1_5", 8u, g_line_text_708, 2u, NULL, { 16u, 0, 0, 0, 0, 1, 0, NULL, NULL }, 1u, g_line_tags_709 },
    { "career_stage1_6", 8u, g_line_text_710, 3u, NULL, { 16u, 0, 0, 0, 0, 1, 0, NULL, NULL }, 1u, g_line_tags_711 },
    { "career_stage2_1", 8u, g_line_text_712, 2u, NULL, { 16u, 0, 0, 0, 0, 2, 0, NULL, NULL }, 1u, g_line_tags_713 },
    { "career_stage2_2", 8u, g_line_text_714, 2u, NULL, { 16u, 0, 0, 0, 0, 2, 0, NULL, NULL }, 1u, g_line_tags_715 },
    { "career_stage2_3", 8u, g_line_text_716, 2u, NULL, { 16u, 0, 0, 0, 0, 2, 0, NULL, NULL }, 1u, g_line_tags_717 },
    { "career_stage2_4", 8u, g_line_text_718, 2u, NULL, { 16u, 0, 0, 0, 0, 2, 0, NULL, NULL }, 1u, g_line_tags_719 },
    { "career_stage2_5", 8u, g_line_text_720, 2u, NULL, { 16u, 0, 0, 0, 0, 2, 0, NULL, NULL }, 1u, g_line_tags_721 },
    { "career_stage2_6", 8u, g_line_text_722, 2u, NULL, { 16u, 0, 0, 0, 0, 2, 0, NULL, NULL }, 1u, g_line_tags_723 },
    { "career_stage3_1", 8u, g_line_text_724, 3u, NULL, { 16u, 0, 0, 0, 0, 3, 0, NULL, NULL }, 1u, g_line_tags_725 },
    { "career_stage3_2", 8u, g_line_text_726, 2u, NULL, { 16u, 0, 0, 0, 0, 3, 0, NULL, NULL }, 1u, g_line_tags_727 },
    { "career_stage3_3", 8u, g_line_text_728, 2u, NULL, { 16u, 0, 0, 0, 0, 3, 0, NULL, NULL }, 1u, g_line_tags_729 },
    { "career_stage3_4", 8u, g_line_text_730, 2u, NULL, { 16u, 0, 0, 0, 0, 3, 0, NULL, NULL }, 1u, g_line_tags_731 },
    { "career_stage3_5", 8u, g_line_text_732, 2u, NULL, { 16u, 0, 0, 0, 0, 3, 0, NULL, NULL }, 1u, g_line_tags_733 },
    { "career_stage3_6", 8u, g_line_text_734, 2u, NULL, { 16u, 0, 0, 0, 0, 3, 0, NULL, NULL }, 1u, g_line_tags_735 },
    { "career_stage4_1", 8u, g_line_text_736, 2u, NULL, { 16u, 0, 0, 0, 0, 4, 0, NULL, NULL }, 1u, g_line_tags_737 },
    { "career_stage4_2", 8u, g_line_text_738, 3u, NULL, { 16u, 0, 0, 0, 0, 4, 0, NULL, NULL }, 1u, g_line_tags_739 },
    { "career_stage4_3", 8u, g_line_text_740, 2u, NULL, { 16u, 0, 0, 0, 0, 4, 0, NULL, NULL }, 1u, g_line_tags_741 },
    { "career_stage4_4", 8u, g_line_text_742, 2u, NULL, { 16u, 0, 0, 0, 0, 4, 0, NULL, NULL }, 1u, g_line_tags_743 },
    { "career_stage4_5", 8u, g_line_text_744, 2u, NULL, { 16u, 0, 0, 0, 0, 4, 0, NULL, NULL }, 1u, g_line_tags_745 },
    { "career_stage4_6", 8u, g_line_text_746, 2u, NULL, { 16u, 0, 0, 0, 0, 4, 0, NULL, NULL }, 1u, g_line_tags_747 },
    { "event_001", 9u, g_line_text_748, 3u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_749 },
    { "event_002", 9u, g_line_text_750, 3u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_751 },
    { "event_003", 9u, g_line_text_752, 3u, NULL, { 1u, 60, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_753 },
    { "event_004", 9u, g_line_text_754, 3u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_755 },
    { "event_005", 9u, g_line_text_756, 3u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_757 },
    { "event_006", 9u, g_line_text_758, 3u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_759 },
    { "event_007", 9u, g_line_text_760, 3u, NULL, { 1u, 75, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_761 },
    { "event_008", 9u, g_line_text_762, 3u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_763 },
    { "event_009", 9u, g_line_text_764, 3u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_765 },
    { "event_010", 9u, g_line_text_766, 3u, NULL, { 16u, 0, 0, 0, 0, 4, 0, NULL, NULL }, 1u, g_line_tags_767 },
    { "event_011", 9u, g_line_text_768, 3u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_769 },
    { "event_012", 9u, g_line_text_770, 3u, NULL, { 4u, 0, 0, 70, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_771 },
    { "event_013", 9u, g_line_text_772, 3u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "bridge", NULL }, 1u, g_line_tags_773 },
    { "event_014", 9u, g_line_text_774, 3u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_775 },
    { "event_015", 9u, g_line_text_776, 3u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_777 },
    { "event_016", 9u, g_line_text_778, 3u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_779 },
    { "event_017", 9u, g_line_text_780, 4u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "hive", NULL }, 1u, g_line_tags_781 },
    { "event_018", 9u, g_line_text_782, 3u, NULL, { 16u, 0, 0, 0, 0, 1, 0, NULL, NULL }, 1u, g_line_tags_783 },
    { "event_019", 9u, g_line_text_784, 3u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "cathedral", NULL }, 1u, g_line_tags_785 },
    { "event_020", 9u, g_line_text_786, 3u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "flooded", NULL }, 1u, g_line_tags_787 },
    { "event_021", 9u, g_line_text_788, 3u, NULL, { 64u, 0, 0, 0, 0, 0, 0, "warp", NULL }, 1u, g_line_tags_789 },
    { "event_022", 9u, g_line_text_790, 3u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_791 },
    { "event_023", 9u, g_line_text_792, 3u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_793 },
    { "event_024", 9u, g_line_text_794, 3u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_795 },
    { "thirst_001", 1u, g_line_text_796, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_797 },
    { "thirst_002", 1u, g_line_text_798, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_799 },
    { "thirst_003", 1u, g_line_text_800, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_801 },
    { "thirst_004", 1u, g_line_text_802, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_803 },
    { "thirst_005", 1u, g_line_text_804, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_805 },
    { "thirst_006", 1u, g_line_text_806, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_807 },
    { "thirst_007", 1u, g_line_text_808, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_809 },
    { "thirst_008", 1u, g_line_text_810, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_811 },
    { "thirst_009", 1u, g_line_text_812, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_813 },
    { "thirst_010", 1u, g_line_text_814, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_815 },
    { "thirst_011", 1u, g_line_text_816, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_817 },
    { "thirst_012", 1u, g_line_text_818, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_819 },
    { "thirst_013", 1u, g_line_text_820, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_821 },
    { "thirst_014", 1u, g_line_text_822, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_823 },
    { "thirst_015", 1u, g_line_text_824, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_825 },
    { "thirst_016", 1u, g_line_text_826, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_827 },
    { "thirst_017", 1u, g_line_text_828, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_829 },
    { "thirst_018", 1u, g_line_text_830, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_831 },
    { "thirst_019", 1u, g_line_text_832, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_833 },
    { "thirst_020", 1u, g_line_text_834, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_835 },
    { "thirst_021", 1u, g_line_text_836, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_837 },
    { "thirst_022", 1u, g_line_text_838, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_839 },
    { "thirst_023", 1u, g_line_text_840, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_841 },
    { "thirst_024", 1u, g_line_text_842, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_843 },
    { "thirst_025", 1u, g_line_text_844, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_845 },
    { "thirst_026", 1u, g_line_text_846, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_847 },
    { "thirst_027", 1u, g_line_text_848, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_849 },
    { "thirst_028", 1u, g_line_text_850, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_851 },
    { "thirst_029", 1u, g_line_text_852, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_853 },
    { "thirst_030", 1u, g_line_text_854, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_855 },
    { "thirst_031", 1u, g_line_text_856, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_857 },
    { "thirst_032", 1u, g_line_text_858, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_859 },
    { "thirst_033", 1u, g_line_text_860, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_861 },
    { "thirst_034", 1u, g_line_text_862, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_863 },
    { "thirst_035", 1u, g_line_text_864, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_865 },
    { "thirst_036", 1u, g_line_text_866, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_867 },
    { "thirst_037", 1u, g_line_text_868, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_869 },
    { "thirst_038", 1u, g_line_text_870, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_871 },
    { "thirst_039", 1u, g_line_text_872, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_873 },
    { "thirst_040", 1u, g_line_text_874, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_875 },
    { "rage_001", 2u, g_line_text_876, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_877 },
    { "rage_002", 2u, g_line_text_878, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_879 },
    { "rage_003", 2u, g_line_text_880, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_881 },
    { "rage_004", 2u, g_line_text_882, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_883 },
    { "rage_005", 2u, g_line_text_884, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_885 },
    { "rage_006", 2u, g_line_text_886, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_887 },
    { "rage_007", 2u, g_line_text_888, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_889 },
    { "rage_008", 2u, g_line_text_890, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_891 },
    { "rage_009", 2u, g_line_text_892, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_893 },
    { "rage_010", 2u, g_line_text_894, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_895 },
    { "rage_011", 2u, g_line_text_896, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_897 },
    { "rage_012", 2u, g_line_text_898, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_899 },
    { "rage_013", 2u, g_line_text_900, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_901 },
    { "rage_014", 2u, g_line_text_902, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_903 },
    { "rage_015", 2u, g_line_text_904, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_905 },
    { "rage_016", 2u, g_line_text_906, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_907 },
    { "rage_017", 2u, g_line_text_908, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_909 },
    { "rage_018", 2u, g_line_text_910, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_911 },
    { "rage_019", 2u, g_line_text_912, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_913 },
    { "rage_020", 2u, g_line_text_914, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_915 },
    { "rage_021", 2u, g_line_text_916, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_917 },
    { "rage_022", 2u, g_line_text_918, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_919 },
    { "rage_023", 2u, g_line_text_920, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_921 },
    { "rage_024", 2u, g_line_text_922, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_923 },
    { "rage_025", 2u, g_line_text_924, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_925 },
    { "rage_026", 2u, g_line_text_926, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_927 },
    { "rage_027", 2u, g_line_text_928, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_929 },
    { "rage_028", 2u, g_line_text_930, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_931 },
    { "rage_029", 2u, g_line_text_932, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_933 },
    { "rage_030", 2u, g_line_text_934, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_935 },
    { "rage_031", 2u, g_line_text_936, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_937 },
    { "rage_032", 2u, g_line_text_938, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_939 },
    { "rage_033", 2u, g_line_text_940, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_941 },
    { "rage_034", 2u, g_line_text_942, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_943 },
    { "rage_035", 2u, g_line_text_944, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_945 },
    { "rage_036", 2u, g_line_text_946, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_947 },
    { "rage_037", 2u, g_line_text_948, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_949 },
    { "rage_038", 2u, g_line_text_950, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_951 },
    { "rage_039", 2u, g_line_text_952, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_953 },
    { "rage_040", 2u, g_line_text_954, 2u, NULL, { 0u, 0, 0, 0, 0, 0, 0, NULL, NULL }, 1u, g_line_tags_955 }
};

const wah_content_relic wch_relics[WCH_RELICS_COUNT] = {
    { "plate_reactor_log", "Журнал реакторной", 0u, 0u, "reactor", "Обрывки замеров радиации и чей-то почерк на полях.", { 0, 0, 0, 0, 0, 50, 0, 0 }, g_relic_flavor_956, 2u, NULL },
    { "plate_hive_roster", "Список улья", 0u, 0u, "hive", "Перечень гнёзд и короткие пометки о выводке.", { 0, 0, 0, 0, 0, 0, 50, 0 }, g_relic_flavor_957, 2u, NULL },
    { "plate_cathedral_psalm", "Псалом собора", 0u, 1u, "cathedral", "Молитва, переписанная чужими руками.", { 0, 0, 0, 0, 5, 0, 0, 0 }, g_relic_flavor_958, 2u, NULL },
    { "plate_bridge_command", "Командный планшет", 4u, 2u, "bridge", "Приказы капитана скитальца последних суток.", { 0, 0, 0, 0, 0, 100, 100, 0 }, g_relic_flavor_959, 2u, NULL },
    { "seed_patriarch", "Геносемя Патриарха", 1u, 2u, "hive", "Тяжёлая капсула с чужой жизнью внутри.", { 0, 0, 0, 5, 0, 0, 0, 0 }, g_relic_flavor_960, 2u, NULL },
    { "seed_fallen", "Геносемя павших", 1u, 1u, "hive", "Капсулы братьев, не дошедших до выхода.", { 0, 0, 0, 0, 0, 50, 0, 0 }, g_relic_flavor_961, 2u, NULL },
    { "fragment_reactor_plate", "Фрагмент брони реактора", 2u, 0u, "reactor", "Оплавившийся наплечник с оплавленным крестом.", { 0, 0, 5, 0, 0, 0, 0, 0 }, g_relic_flavor_962, 2u, NULL },
    { "fragment_bridge_gorget", "Горжет с мостика", 2u, 1u, "bridge", "Целая пластина старого доспеха.", { 0, 0, 8, 0, 0, 0, 0, 0 }, g_relic_flavor_963, 2u, NULL },
    { "relic_sanguinius_feather", "Перо Сангвиния", 3u, 2u, "cathedral", "Реликвия, которую нельзя доказать и нельзя потерять.", { 10, 0, 0, 0, 0, 0, 0, 0 }, g_relic_flavor_964, 2u, NULL },
    { "relic_blood_chalice", "Красная чаша", 3u, 2u, "warp", "Чаша, полная независимо от того, сколько из неё пили.", { 0, 0, 0, 0, 8, 0, 0, 0 }, g_relic_flavor_965, 2u, NULL },
    { "relic_ancient_blade", "Древний клинок", 3u, 1u, "flooded", "Меч, переживший трюм и его хозяев.", { 8, 0, 0, 0, 0, 0, 0, 0 }, g_relic_flavor_966, 2u, NULL },
    { "relic_warp_gear", "Шестерня варпа", 3u, 1u, "warp", "Шестерёнка, которая иногда крутится сама.", { 0, 8, 0, 0, 0, 0, 0, 1 }, g_relic_flavor_967, 2u, NULL }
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
    { "magus_cult", "Магус культа", 0u, "bridge", "hybrid_magus", 60u, 8u, g_boss_attacks_971, 2u, 2u, g_boss_intro_968, 2u, "plate_bridge_command", 80u, 100u },
    { "patriarch", "Патриарх", 1u, "hive", "genestealer_patriarch", 100u, 10u, g_boss_attacks_976, 3u, 0u, g_boss_intro_972, 2u, "seed_patriarch", 180u, 220u }
};

const wah_content_branch wch_branches[WCH_BRANCHES_COUNT] = {
    { "career_neophyte", "Неофит", 0u, -1, 0, 0u, NULL, 0u, { 0, { 0, 0, 0, 0 }, 0, 0, 0 }, 0, { { 0, 0, 0, 0 }, 1000, 1000, 0, 0 }, "Начало пути: скаут без полного доспеха.", g_branch_flavor_977, 2u, NULL },
    { "career_tactical", "Тактический десантник", 0u, 0, 1, 0u, NULL, 0u, { 1, { 30, 0, 0, 0 }, 0, 0, 0 }, 0, { { 0, 0, 0, 0 }, 1000, 1000, 0, 0 }, "100 XP: полный доспех и место в строю.", g_branch_flavor_978, 2u, NULL },
    { "branch_stormtrooper", "Штурмовик", 1u, 1, 2, 1u, g_branch_excl_980, 1u, { 1, { 0, 32, 0, 0 }, 0, 0, 0 }, 1, { { 0, 0, 0, 0 }, 1000, 1100, 0, 0 }, "300 XP: прыжковый ранец и скорость.", g_branch_flavor_979, 2u, NULL },
    { "branch_terminator", "Терминатор 1-й роты", 1u, 1, 3, 1u, g_branch_excl_982, 1u, { 1, { 0, 0, 0, 32 }, 0, 0, 0 }, 1, { { 0, 0, 0, 0 }, 1000, 1000, 10, 1 }, "300 XP: тактический доспех и тяжёлый шаг.", g_branch_flavor_981, 2u, NULL },
    { "career_sanguinary_guard", "Сангвинарная гвардия", 0u, -1, 4, 0u, NULL, 0u, { 1, { 0, 0, 35, 0 }, 0, 0, 0 }, 1, { { 0, 0, 0, 0 }, 1150, 1000, 5, 0 }, "700 XP и любая ветка 3-й ступени: золотой доспех и крылья.", g_branch_flavor_983, 2u, NULL },
    { "rubicon_furioso", "Дредноут Фуриозо", 2u, -1, 5, 0u, NULL, 0u, { 1, { 0, 0, 0, 0 }, 2, 0, 0 }, 1, { { 0, 0, 0, 0 }, 1300, 1000, 0, 0 }, "Рубикон при Воле ниже 60: саркофаг Фуриозо.", g_branch_flavor_984, 2u, NULL },
    { "rubicon_librarian", "Библиарий-дредноут", 2u, -1, 6, 0u, NULL, 0u, { 1, { 0, 0, 0, 0 }, 2, 0, 1 }, 1, { { 0, 0, 0, 0 }, 1200, 1000, 0, 0 }, "Рубикон при Воле 60 и выше: саркофаг Библиария.", g_branch_flavor_985, 2u, NULL }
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
