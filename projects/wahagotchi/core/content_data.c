/*
 * Сгенерировано tools/content/pack.py из JSON-файлов tools/content/ — руками не править.
 * Таблицы контента v3; источник — JSON-файлы tools/content/.
 */
#include "content.h"

static const wah_content_relic_param g_relic_params_1[] = { { WCH_RP_XP_BONUS_PCT, 3 } };
static const wah_content_relic_param g_relic_params_2[] = { { WCH_RP_AUSPEX_COOLDOWN_PCT, -30 } };
static const wah_content_relic_param g_relic_params_3[] = { { WCH_RP_CRIT_WINDOW_BONUS_PCT, 5 } };
static const wah_content_relic_param g_relic_params_4[] = { { WCH_RP_TIMER_REPAIR_PCT, -15 } };
static const wah_content_relic_param g_relic_params_5[] = { { WCH_RP_COMBAT_RAGE_GROWTH_PCT, -50 } };
static const wah_content_relic_param g_relic_params_6[] = { { WCH_RP_ARMOR_MAX_BONUS, 10 } };
static const wah_content_relic_param g_relic_params_7[] = { { WCH_RP_TIMER_HEAL_PCT, -15 } };
static const wah_content_relic_param g_relic_params_8[] = { { WCH_RP_PATROL_LOOT_BONUS_PCT, 1 } };
static const wah_content_relic_param g_relic_params_9[] = { { WCH_RP_PASSIVE_THIRST_PCT, -10 } };
static const wah_content_relic_param g_relic_params_10[] = { { WCH_RP_DAY_ORDER_REWARD_PCT, 50 } };
static const wah_content_relic_param g_relic_params_11[] = { { WCH_RP_MELEE_BLOCK_PCT, 15 } };
static const wah_content_relic_param g_relic_params_12[] = { { WCH_RP_COOLING_BONUS_PCT, 20 }, { WCH_RP_HEAT_GAIN_PCT, -15 } };
static const wah_content_relic_param g_relic_params_13[] = { { WCH_RP_ARMOR_MAX_BONUS, 15 } };
static const wah_content_relic_param g_relic_params_14[] = { { WCH_RP_TIMER_PRAYER_PCT, -10 } };
static const wah_content_relic_param g_relic_params_15[] = { { WCH_RP_XP_BONUS_PCT, 5 } };
static const wah_content_relic_param g_relic_params_16[] = { { WCH_RP_CRIT_WINDOW_BONUS_PCT, 8 } };
static const wah_content_relic_param g_relic_params_17[] = { { WCH_RP_EVAC_CHANCE_PCT, 15 } };
static const wah_content_relic_param g_relic_params_18[] = { { WCH_RP_HP_MAX_BONUS, 15 } };
static const wah_content_relic_param g_relic_params_19[] = { { WCH_RP_PATROL_DURATION_PCT, -5 }, { WCH_RP_PATROL_DAMAGE_REDUCE_PCT, -10 } };
static const wah_content_relic_param g_relic_params_20[] = { { WCH_RP_POST_BATTLE_THIRST_PCT, -15 } };
static const wah_content_relic_param g_relic_params_21[] = { { WCH_RP_PARRY_WINDOW_PCT, 15 } };
static const wah_content_relic_param g_relic_params_22[] = { { WCH_RP_DREAD_SAVE_BONUS_PCT, 15 } };
static const wah_content_relic_param g_relic_params_23[] = { { WCH_RP_PATROL_LOOT_BONUS_PCT, 3 }, { WCH_RP_RELIC_FIND_MISSION_PCT, 8 } };
static const wah_content_relic_param g_relic_params_24[] = { { WCH_RP_PRAYER_RAGE_EXTRA, 2 } };
static const wah_content_relic_param g_relic_params_25[] = { { WCH_RP_ARMOR_DAMAGE_TAKEN_PCT, -15 } };
static const wah_content_relic_param g_relic_params_26[] = { { WCH_RP_FALL_RESIST_BONUS_PCT, 12 } };
static const wah_content_relic_param g_relic_params_27[] = { { WCH_RP_CRIT_WINDOW_BONUS_PCT, 12 } };
static const wah_content_relic_param g_relic_params_28[] = { { WCH_RP_AUSPEX_COOLDOWN_PCT, -35 } };
static const wah_content_relic_param g_relic_params_29[] = { { WCH_RP_HP_MAX_BONUS, 20 }, { WCH_RP_ARMOR_MAX_BONUS, 20 } };
static const wah_content_relic_param g_relic_params_30[] = { { WCH_RP_PATROL_LOOT_BONUS_PCT, 5 }, { WCH_RP_RELIC_FIND_MISSION_PCT, 15 }, { WCH_RP_TIER3_LOOT_BONUS_PCT, 15 } };
static const wah_content_relic_param g_relic_params_31[] = { { WCH_RP_PASSIVE_THIRST_PCT, -25 }, { WCH_RP_COMBAT_RAGE_ALL_PCT, -25 } };
static const wah_content_relic_param g_relic_params_32[] = { { WCH_RP_XP_BONUS_PCT, 20 }, { WCH_RP_HP_MAX_PCT, 20 }, { WCH_RP_ARMOR_MAX_PCT, 20 } };
static const wah_content_relic_param g_relic_params_33[] = { { WCH_RP_GUARD_KEY, 1 } };
static const wah_content_relic_param g_relic_params_34[] = { { WCH_RP_CENTER_AUTOKILL_SINGLE, 1 } };
static const wah_content_relic_param g_relic_params_35[] = { { WCH_RP_DIM_NO_MISS, 1 } };
static const wah_content_relic_param g_relic_params_36[] = { { WCH_RP_MISS_NO_RAGE, 1 } };
static const wah_content_relic_param g_relic_params_37[] = { { WCH_RP_DREAD_SAVE_GUARANTEE, 100 } };
static const wah_content_relic_param g_relic_params_38[] = { { WCH_RP_BEAM_SPEED_PCT, 15 }, { WCH_RP_BLIP_FADE_PCT, 15 } };
static const wah_content_relic_param g_relic_params_39[] = { { WCH_RP_INSTANT_FINISH_PCT, 15 } };
static const wah_content_relic_param g_relic_params_40[] = { { WCH_RP_HEAT_GAIN_PCT, -50 }, { WCH_RP_AMMO_MAX_BONUS, 5 } };
static const char *const g_day_text_41[] = { "Дисциплина важнее скорости.", "Каждый шаг — по уставу." };
static const char *const g_day_text_42[] = { "Больше опыта, больше усталости.", "И больше Жажды к вечеру." };
static const char *const g_day_text_43[] = { "Служба приносит реквизицию.", "И блипы на радаре чаще." };
static const char *const g_day_text_44[] = { "Ритуал гасит Ярость, но будит Жажду.", "Пей медленно." };
static const char *const g_day_text_45[] = { "Больше находок и реквизиции.", "И больше блипов на радаре." };
static const char *const g_day_text_46[] = { "Отдых и молитва.", "Ярость отступает на шаг." };
static const char *const g_day_text_47[] = { "Уход за бронёй и оружием.", "Броня крепче, ствол холоднее." };
static const char *const g_day_text_48[] = { "Слова о Сангвинии.", "Голос твёрдый, как камень." };
static const char *const g_day_text_49[] = { "Риск и добыча выше.", "Блипы сыплются чаще." };
static const char *const g_day_text_50[] = { "Служба павшим.", "Скромная реквизиция, тихая Ярость." };
static const char *const g_line_text_51[] = { "Сангвиний направляет мой клинок.", "Дыхание ровное, броня тёплая." };
static const char *const g_line_tags_52[] = { "calm" };
static const char *const g_line_text_53[] = { "Здесь тихо.", "Слышно, как поёт металл." };
static const char *const g_line_tags_54[] = { "calm" };
static const char *const g_line_text_55[] = { "Я не боюсь тени.", "Тень тоже знает моё имя." };
static const char *const g_line_tags_56[] = { "calm" };
static const char *const g_line_text_57[] = { "Помни, зачем мы здесь.", "Остальное — детали." };
static const char *const g_line_tags_58[] = { "calm" };
static const char *const g_line_text_59[] = { "Каждый вдох — молитва.", "Каждый выдох — обещание." };
static const char *const g_line_tags_60[] = { "calm" };
static const char *const g_line_text_61[] = { "Ангел не спешит.", "Ангел не прощает." };
static const char *const g_line_tags_62[] = { "calm" };
static const char *const g_line_text_63[] = { "Пить.", "Просто пить. Почему вы медлите?" };
static const char *const g_line_tags_64[] = { "thirst" };
static const char *const g_line_text_65[] = { "Я слышу, как бьётся кровь", "у тебя в горле, брат." };
static const char *const g_line_tags_66[] = { "thirst" };
static const char *const g_line_text_67[] = { "Чаша. Красная чаша.", "Ну же." };
static const char *const g_line_tags_68[] = { "thirst" };
static const char *const g_line_text_69[] = { "Голод — это не слабость.", "Это зов, и он всё громче." };
static const char *const g_line_tags_70[] = { "thirst" };
static const char *const g_line_text_71[] = { "Мои руки дрожат не от страха.", "От предвкушения." };
static const char *const g_line_tags_72[] = { "thirst" };
static const char *const g_line_text_73[] = { "Ещё один залп.", "Ещё немного. Я держусь." };
static const char *const g_line_tags_74[] = { "thirst" };
static const char *const g_line_text_75[] = { "Трон. Осада. Предатель.", "Я слышу зов земли... чужой земли." };
static const char *const g_line_tags_76[] = { "rage" };
static const char *const g_line_text_77[] = { "Хорус? Ты пришёл сюда, Хорус?", "Нет. Это не он. Не он." };
static const char *const g_line_tags_78[] = { "rage" };
static const char *const g_line_text_79[] = { "Сжечь. Всё сжечь.", "И пепел развеять." };
static const char *const g_line_tags_80[] = { "rage" };
static const char *const g_line_text_81[] = { "Командир, это не наши.", "Ничего. Я всё равно ударю." };
static const char *const g_line_tags_82[] = { "rage" };
static const char *const g_line_text_83[] = { "Стены шепчут.", "Стены врут. Я знаю." };
static const char *const g_line_tags_84[] = { "rage" };
static const char *const g_line_text_85[] = { "Битва длится вечность.", "Я не помню, где началась." };
static const char *const g_line_tags_86[] = { "rage" };
static const char *const g_line_text_87[] = { "Чёрная броня. Красные кресты.", "Так теперь." };
static const char *const g_line_tags_88[] = { "death_company" };
static const char *const g_line_text_89[] = { "Не отдавайте приказов.", "Я не услышу." };
static const char *const g_line_tags_90[] = { "death_company" };
static const char *const g_line_text_91[] = { "Последний бой — не самый худший.", "Худшее — ждать его." };
static const char *const g_line_tags_92[] = { "death_company" };
static const char *const g_line_text_93[] = { "Сангвиний смотрит.", "И, кажется, молчит." };
static const char *const g_line_tags_94[] = { "death_company" };
static const char *const g_line_text_95[] = { "Я жив. Насколько — вопрос.", "Саркофаг гудит, как сердце." };
static const char *const g_line_tags_96[] = { "dreadnought" };
static const char *const g_line_text_97[] = { "Двести лет я сплю.", "И просыпаюсь, чтобы убивать." };
static const char *const g_line_tags_98[] = { "dreadnought" };
static const char *const g_line_text_99[] = { "Тело — железо.", "Клятва — всё ещё плоть." };
static const char *const g_line_tags_100[] = { "dreadnought" };
static const char *const g_line_text_101[] = { "Реактор дышит в темноте.", "Светится злой пылью." };
static const char *const g_line_tags_102[] = { "sector", "reactor" };
static const char *const g_line_text_103[] = { "Улей не спит.", "Улей ждёт, когда ты устанешь." };
static const char *const g_line_tags_104[] = { "sector", "hive" };
static const char *const g_line_text_105[] = { "Здесь молились.", "Теперь молятся иначе." };
static const char *const g_line_tags_106[] = { "sector", "cathedral" };
static const char *const g_line_text_107[] = { "Вода по колено.", "И что-то кружит рядом." };
static const char *const g_line_tags_108[] = { "sector", "flooded" };
static const char *const g_line_text_109[] = { "Мостик пуст.", "Капитан старается не смотреть на нас." };
static const char *const g_line_tags_110[] = { "sector", "bridge" };
static const char *const g_line_text_111[] = { "Воздух пахнет фиолетовым.", "Не дыши. Или дыши глубже." };
static const char *const g_line_tags_112[] = { "sector", "warp" };
static const char *const g_line_text_113[] = { "Столько ртов. Столько обещаний.", "Ни одно не сдержит." };
static const char *const g_line_tags_114[] = { "boss", "patriarch" };
static const char *const g_line_text_115[] = { "Патриарх пробует мой разум.", "Мой разум пробует его на вкус." };
static const char *const g_line_tags_116[] = { "boss", "patriarch" };
static const char *const g_line_text_117[] = { "Сытость — не роскошь.", "Голодный грызёт вреднее." };
static const char *const g_line_tags_118[] = { "advice" };
static const char *const g_line_text_119[] = { "Красная чаша спасает Ярость.", "И искушает Жажду." };
static const char *const g_line_tags_120[] = { "advice" };
static const char *const g_line_text_121[] = { "Искусство — тоже оружие.", "Тише Молота." };
static const char *const g_line_tags_122[] = { "advice" };
static const char *const g_line_text_123[] = { "Рота Смерти не слушает.", "Не доводи Ярость до ста." };
static const char *const g_line_tags_124[] = { "advice" };
static const char *const g_line_text_125[] = { "Тренировка — это обет.", "Сначала чаша, потом приказ." };
static const char *const g_line_tags_126[] = { "advice" };
static const char *const g_line_text_127[] = { "На главном — полоски.", "Цифры живут в карточке." };
static const char *const g_line_tags_128[] = { "advice" };
static const char *const g_line_text_129[] = { "Неофит? Было.", "Теперь я воюю как брат." };
static const char *const g_line_tags_130[] = { "career" };
static const char *const g_line_text_131[] = { "Золотой доспех — не награда.", "Это долг." };
static const char *const g_line_tags_132[] = { "career" };
static const char *const g_line_text_133[] = { "Только не смотри в глаза.", "В глазах — чужая зима." };
static const char *const g_line_tags_134[] = { "event" };
static const char *const g_line_text_135[] = { "Этот шум слышали ещё до нас.", "Скиталец помнит." };
static const char *const g_line_tags_136[] = { "event" };
static const char *const g_line_text_137[] = { "Запах масла и старой крови.", "Один из них недавно был здесь." };
static const char *const g_line_tags_138[] = { "event" };
static const char *const g_line_text_139[] = { "За переборкой шаги.", "Медленные. Уверенные." };
static const char *const g_line_tags_140[] = { "event" };
static const char *const g_line_text_141[] = { "Броня тёплая.", "Значит, ты ещё жив." };
static const char *const g_line_tags_142[] = { "calm" };
static const char *const g_line_text_143[] = { "Тишина в отсеке.", "Это голос Сангвиния." };
static const char *const g_line_tags_144[] = { "calm" };
static const char *const g_line_text_145[] = { "Крылья сложены.", "Но помнят небо." };
static const char *const g_line_tags_146[] = { "calm" };
static const char *const g_line_text_147[] = { "Кровь в жилах поёт.", "Тихо, на одной ноте." };
static const char *const g_line_tags_148[] = { "calm" };
static const char *const g_line_text_149[] = { "Чаша полна.", "Пей медленно, брат." };
static const char *const g_line_tags_150[] = { "calm" };
static const char *const g_line_text_151[] = { "Долг не тяжелее.", "Он просто всегда с тобой." };
static const char *const g_line_tags_152[] = { "calm" };
static const char *const g_line_text_153[] = { "Слышишь, как капает?", "Это часы или кровь." };
static const char *const g_line_tags_154[] = { "calm" };
static const char *const g_line_text_155[] = { "Доспех чист.", "Душа — тоже, почти." };
static const char *const g_line_tags_156[] = { "calm" };
static const char *const g_line_text_157[] = { "Мой клинок спит.", "Но глаз не закрывает." };
static const char *const g_line_tags_158[] = { "calm" };
static const char *const g_line_text_159[] = { "Сангвиний смотрит.", "Молча. Этого довольно." };
static const char *const g_line_tags_160[] = { "calm" };
static const char *const g_line_text_161[] = { "Реактор гудит.", "Как сердце, что не устало." };
static const char *const g_line_tags_162[] = { "calm" };
static const char *const g_line_text_163[] = { "Между боями — тишина.", "Она длится ровно вдох." };
static const char *const g_line_tags_164[] = { "calm" };
static const char *const g_line_text_165[] = { "Крыло касается стали.", "Сталь отвечает теплом." };
static const char *const g_line_tags_166[] = { "calm" };
static const char *const g_line_text_167[] = { "Не спеши прощать себя.", "Сначала — приказ." };
static const char *const g_line_tags_168[] = { "calm" };
static const char *const g_line_text_169[] = { "Реликвия стара.", "Но всё ещё тёплая на ощупь." };
static const char *const g_line_tags_170[] = { "calm" };
static const char *const g_line_text_171[] = { "Братья рядом.", "Их молчание — молитва." };
static const char *const g_line_tags_172[] = { "calm" };
static const char *const g_line_text_173[] = { "Я считаю вдохи.", "До одного их меньше." };
static const char *const g_line_tags_174[] = { "calm" };
static const char *const g_line_text_175[] = { "Свеча у алтаря.", "Пламя ровное, как пульс." };
static const char *const g_line_tags_176[] = { "calm" };
static const char *const g_line_text_177[] = { "Кровь — не вина.", "Это цена. Уже уплачено." };
static const char *const g_line_tags_178[] = { "calm" };
static const char *const g_line_text_179[] = { "В шлеме тихо.", "Мир подождёт." };
static const char *const g_line_tags_180[] = { "calm" };
static const char *const g_line_text_181[] = { "Сангвиний пал.", "Но не всё, что пало, умерло." };
static const char *const g_line_tags_182[] = { "calm" };
static const char *const g_line_text_183[] = { "Красная печать на броне.", "Молчаливая клятва." };
static const char *const g_line_tags_184[] = { "calm" };
static const char *const g_line_text_185[] = { "Сервитор спит.", "Я — тоже, если сумею." };
static const char *const g_line_tags_186[] = { "calm" };
static const char *const g_line_text_187[] = { "Тень под крылом.", "Там не страшно." };
static const char *const g_line_tags_188[] = { "calm" };
static const char *const g_line_text_189[] = { "Крыло не дрогнет.", "Дрожит только воздух." };
static const char *const g_line_tags_190[] = { "calm" };
static const char *const g_line_text_191[] = { "Пусть падают брызги.", "Чаша подставлена." };
static const char *const g_line_tags_192[] = { "calm" };
static const char *const g_line_text_193[] = { "Война — ремесло.", "Тишина — ремесло тоже." };
static const char *const g_line_tags_194[] = { "calm" };
static const char *const g_line_text_195[] = { "Долг переживёт меня.", "Я — никогда. И ладно." };
static const char *const g_line_tags_196[] = { "calm" };
static const char *const g_line_text_197[] = { "Слышу брата в воксе.", "Он дышит. Хорошо." };
static const char *const g_line_tags_198[] = { "calm" };
static const char *const g_line_text_199[] = { "Броня помнит раны.", "Я помню имена." };
static const char *const g_line_tags_200[] = { "calm" };
static const char *const g_line_text_201[] = { "Алтарь не требует.", "Он просто ждёт." };
static const char *const g_line_tags_202[] = { "calm" };
static const char *const g_line_text_203[] = { "Небо — не здесь.", "Но крылья всё равно болят." };
static const char *const g_line_tags_204[] = { "calm" };
static const char *const g_line_text_205[] = { "Один вдох — одно слово.", "Одно слово — Сангвинию." };
static const char *const g_line_tags_206[] = { "calm" };
static const char *const g_line_text_207[] = { "Реликварий пуст.", "Святость — в том, кто несёт." };
static const char *const g_line_tags_208[] = { "calm" };
static const char *const g_line_text_209[] = { "Песня звёздных литаний.", "Тихо. Слушай." };
static const char *const g_line_tags_210[] = { "calm" };
static const char *const g_line_text_211[] = { "Красный — цвет клятвы.", "Не только крови." };
static const char *const g_line_tags_212[] = { "calm" };
static const char *const g_line_text_213[] = { "Смерть — не враг.", "Враг — забыть брата." };
static const char *const g_line_tags_214[] = { "calm" };
static const char *const g_line_text_215[] = { "Мой гнев под замком.", "Ключ — в уставе." };
static const char *const g_line_tags_216[] = { "calm" };
static const char *const g_line_text_217[] = { "Тишина после боя.", "Громче любого выстрела." };
static const char *const g_line_tags_218[] = { "calm" };
static const char *const g_line_text_219[] = { "Я устал.", "Но долг ещё не устал." };
static const char *const g_line_tags_220[] = { "calm" };
static const char *const g_line_text_221[] = { "Покорми особь вовремя.", "Голодный Астартес грызёт мебель." };
static const char *const g_line_tags_222[] = { "advice" };
static const char *const g_line_text_223[] = { "Дай ему поспать.", "Недосып — путь к Ярости." };
static const char *const g_line_tags_224[] = { "advice" };
static const char *const g_line_text_225[] = { "Броня с трещиной?", "Ремонт дешевле, чем починка." };
static const char *const g_line_tags_226[] = { "advice" };
static const char *const g_line_text_227[] = { "Искусство не для красоты.", "Оно для ровного тона." };
static const char *const g_line_tags_228[] = { "advice" };
static const char *const g_line_text_229[] = { "Красная чаша — друг.", "Но не вместо ужина." };
static const char *const g_line_tags_230[] = { "advice" };
static const char *const g_line_text_231[] = { "Тренируйся до пота.", "Пот не красный — уже хорошо." };
static const char *const g_line_tags_232[] = { "advice" };
static const char *const g_line_text_233[] = { "Зачистка — это уборка.", "С метлой в руке." };
static const char *const g_line_tags_234[] = { "advice" };
static const char *const g_line_text_235[] = { "Генокрад в вентиляции —", "это не кот. Это повестка." };
static const char *const g_line_tags_236[] = { "advice" };
static const char *const g_line_text_237[] = { "Заряжай батарею.", "Севший сканер ищет тебя сам." };
static const char *const g_line_tags_238[] = { "advice" };
static const char *const g_line_text_239[] = { "Не запускай Жажду до ста.", "Потом пить будет некого." };
static const char *const g_line_tags_240[] = { "advice" };
static const char *const g_line_text_241[] = { "Смена плана полезна.", "Приказы тоже иногда мнение." };
static const char *const g_line_tags_242[] = { "advice" };
static const char *const g_line_text_243[] = { "Перед сном сними шлем.", "Внутри не станет тише, но легче." };
static const char *const g_line_tags_244[] = { "advice" };
static const char *const g_line_text_245[] = { "Молись, но не только.", "Молитва не заряжает батарею." };
static const char *const g_line_tags_246[] = { "advice" };
static const char *const g_line_text_247[] = { "Кушай первым.", "Вторым доедает Рота Смерти." };
static const char *const g_line_tags_248[] = { "advice" };
static const char *const g_line_text_249[] = { "Осмотри броню в темноте.", "Свет выдаёт, а трещина нет." };
static const char *const g_line_tags_250[] = { "advice" };
static const char *const g_line_text_251[] = { "Паёк — не чаша.", "Не путай, если пьёшь из обеих." };
static const char *const g_line_tags_252[] = { "advice" };
static const char *const g_line_text_253[] = { "Не злись на сервитора.", "Он мёртв и всё равно старается." };
static const char *const g_line_tags_254[] = { "advice" };
static const char *const g_line_text_255[] = { "Раз в сутки — сон.", "Глаз, что не закрывал, тускнеет." };
static const char *const g_line_tags_256[] = { "advice" };
static const char *const g_line_text_257[] = { "Рану лечат сразу.", "Потом её лечат вместе с вдовой." };
static const char *const g_line_tags_258[] = { "advice" };
static const char *const g_line_text_259[] = { "Проверь вокс-канал.", "Тишина бывает не молитвой." };
static const char *const g_line_tags_260[] = { "advice" };
static const char *const g_line_text_261[] = { "Пила — тоже инструмент.", "Не спорь с ней в переулке." };
static const char *const g_line_tags_262[] = { "advice" };
static const char *const g_line_text_263[] = { "Не давай Совету повода.", "Он найдёт не тот, так этот." };
static const char *const g_line_tags_264[] = { "advice" };
static const char *const g_line_text_265[] = { "Кровь на клинке смывают.", "Кровь в вольте — нет." };
static const char *const g_line_tags_266[] = { "advice" };
static const char *const g_line_text_267[] = { "Отдых — тоже приказ.", "Просто его реже объявляют." };
static const char *const g_line_tags_268[] = { "advice" };
static const char *const g_line_text_269[] = { "Следи за чёрным ужасом.", "Он растёт от недосыпа." };
static const char *const g_line_tags_270[] = { "advice" };
static const char *const g_line_text_271[] = { "Чини доспех с утра.", "Вечером он чинит тебя." };
static const char *const g_line_tags_272[] = { "advice" };
static const char *const g_line_text_273[] = { "Не бойся тишины.", "Бойся, когда стихнет вокс." };
static const char *const g_line_tags_274[] = { "advice" };
static const char *const g_line_text_275[] = { "Генокрада ищи парами.", "Второй всегда смотрит вверх." };
static const char *const g_line_tags_276[] = { "advice" };
static const char *const g_line_text_277[] = { "Чаша — после боя.", "До боя она наливает сама." };
static const char *const g_line_tags_278[] = { "advice" };
static const char *const g_line_text_279[] = { "Не спрашивай сержанта,", "почему. Спрашивай, куда." };
static const char *const g_line_tags_280[] = { "advice" };
static const char *const g_line_text_281[] = { "Держи паёк сухим.", "Иначе чаша получит добавку." };
static const char *const g_line_tags_282[] = { "advice" };
static const char *const g_line_text_283[] = { "Усталость не врёт.", "Врёт только гордость." };
static const char *const g_line_tags_284[] = { "advice" };
static const char *const g_line_text_285[] = { "Ремонт — это молитва", "с гаечным ключом." };
static const char *const g_line_tags_286[] = { "advice" };
static const char *const g_line_text_287[] = { "Не спорь с техножрецом.", "Он уже спорол ругательство." };
static const char *const g_line_tags_288[] = { "advice" };
static const char *const g_line_text_289[] = { "Считай до десяти.", "Потом — снова до десяти." };
static const char *const g_line_tags_290[] = { "advice" };
static const char *const g_line_text_291[] = { "Фонарь береги.", "Свет — редкая роскошь в темноте." };
static const char *const g_line_tags_292[] = { "advice" };
static const char *const g_line_text_293[] = { "Не будь как мы:", "мы три дня не спали. И что?" };
static const char *const g_line_tags_294[] = { "advice" };
static const char *const g_line_text_295[] = { "Смени фильтр.", "В отсеке пахнет красным не зря." };
static const char *const g_line_tags_296[] = { "advice" };
static const char *const g_line_text_297[] = { "Дай брату слово.", "Молчание хорошо дозировать." };
static const char *const g_line_tags_298[] = { "advice" };
static const char *const g_line_text_299[] = { "Сначала осмотрись.", "Геройство не отменяет вентиляции." };
static const char *const g_line_tags_300[] = { "advice" };
static const char *const g_line_text_301[] = { "Броня почернела не от грязи.", "Она почернела от выбора." };
static const char *const g_line_tags_302[] = { "death_company" };
static const char *const g_line_text_303[] = { "Красный крест на чёрном.", "Это не знак. Это приговор." };
static const char *const g_line_tags_304[] = { "death_company" };
static const char *const g_line_text_305[] = { "Мне не нужен приказ.", "Мне нужен враг." };
static const char *const g_line_tags_306[] = { "death_company" };
static const char *const g_line_text_307[] = { "Устав ещё существует.", "Он просто больше не для меня." };
static const char *const g_line_tags_308[] = { "death_company" };
static const char *const g_line_text_309[] = { "Чёрные крылья зовут по имени.", "Я слышу оттуда своё." };
static const char *const g_line_tags_310[] = { "death_company" };
static const char *const g_line_text_311[] = { "Командующий кричит в вокс.", "Я выключил вокс." };
static const char *const g_line_tags_312[] = { "death_company" };
static const char *const g_line_text_313[] = { "Последний бой не выбирают.", "Его узнаёшь по тишине." };
static const char *const g_line_tags_314[] = { "death_company" };
static const char *const g_line_text_315[] = { "Сангвиний пал ради нас.", "Я не смею пасть иначе." };
static const char *const g_line_tags_316[] = { "death_company" };
static const char *const g_line_text_317[] = { "Братья клянутся в верности.", "Я клянусь только в ярости." };
static const char *const g_line_tags_318[] = { "death_company" };
static const char *const g_line_text_319[] = { "Сегодня я не вернусь в строй.", "Сегодня я войду в легенду." };
static const char *const g_line_tags_320[] = { "death_company" };
static const char *const g_line_text_321[] = { "Красный крест — шрам на броне.", "Шрамы души я не рисую." };
static const char *const g_line_tags_322[] = { "death_company" };
static const char *const g_line_text_323[] = { "Мне предлагали знамя.", "Я попросил его сжечь." };
static const char *const g_line_tags_324[] = { "death_company" };
static const char *const g_line_text_325[] = { "Чёрная броня не блестит.", "Ей незачем." };
static const char *const g_line_tags_326[] = { "death_company" };
static const char *const g_line_text_327[] = { "Впереди — рёв и тьма.", "Позади — пустые койки." };
static const char *const g_line_tags_328[] = { "death_company" };
static const char *const g_line_text_329[] = { "Молись, если ещё умеешь.", "Мне уже некогда." };
static const char *const g_line_tags_330[] = { "death_company" };
static const char *const g_line_text_331[] = { "Я слышу зов крыльев во сне.", "Просыпаюсь уже в броне." };
static const char *const g_line_tags_332[] = { "death_company" };
static const char *const g_line_text_333[] = { "Приказ был: держать строй.", "Я держу удар." };
static const char *const g_line_tags_334[] = { "death_company" };
static const char *const g_line_text_335[] = { "Смерть — не награда.", "Но и не наказание." };
static const char *const g_line_tags_336[] = { "death_company" };
static const char *const g_line_text_337[] = { "Капеллан молчит рядом.", "Он знает: слова не помогут." };
static const char *const g_line_tags_338[] = { "death_company" };
static const char *const g_line_text_339[] = { "Чёрный крест на чёрной броне.", "Его видно только изнутри." };
static const char *const g_line_tags_340[] = { "death_company" };
static const char *const g_line_text_341[] = { "Я помню каждый свой шаг.", "Он вёл сюда." };
static const char *const g_line_tags_342[] = { "death_company" };
static const char *const g_line_text_343[] = { "Рота идёт последней.", "Так и должно быть." };
static const char *const g_line_tags_344[] = { "death_company" };
static const char *const g_line_text_345[] = { "Я сплю между боями.", "Во сне я ещё человек." };
static const char *const g_line_tags_346[] = { "dreadnought" };
static const char *const g_line_text_347[] = { "Саркофаг скрипит на повороте.", "Это броня. Не кости." };
static const char *const g_line_tags_348[] = { "dreadnought" };
static const char *const g_line_text_349[] = { "Я помню, как держал меч.", "Память ещё служит." };
static const char *const g_line_tags_350[] = { "dreadnought" };
static const char *const g_line_text_351[] = { "Голос из динамиков — мой.", "Я узнаю его с трудом." };
static const char *const g_line_tags_352[] = { "dreadnought" };
static const char *const g_line_text_353[] = { "Библиарий в железе.", "Тишина здесь тоже кричит." };
static const char *const g_line_tags_354[] = { "dreadnought" };
static const char *const g_line_text_355[] = { "Разбудите меня, когда буду нужен.", "Нет. Когда будет поздно." };
static const char *const g_line_tags_356[] = { "dreadnought" };
static const char *const g_line_text_357[] = { "Я не чувствую холода.", "Я не чувствую многого." };
static const char *const g_line_tags_358[] = { "dreadnought" };
static const char *const g_line_text_359[] = { "Тело осталось на той стене.", "Я всё ещё смотрю на неё." };
static const char *const g_line_tags_360[] = { "dreadnought" };
static const char *const g_line_text_361[] = { "Враги считают меня машиной.", "Братья знают: я всё ещё здесь." };
static const char *const g_line_tags_362[] = { "dreadnought" };
static const char *const g_line_text_363[] = { "Каждое пробуждение — боль.", "Каждое сражение — милосердие." };
static const char *const g_line_tags_364[] = { "dreadnought" };
static const char *const g_line_text_365[] = { "Я зову это жизнью.", "Другого слова у меня нет." };
static const char *const g_line_tags_366[] = { "dreadnought" };
static const char *const g_line_text_367[] = { "Мне снится моё лицо.", "Оно было моложе." };
static const char *const g_line_tags_368[] = { "dreadnought" };
static const char *const g_line_text_369[] = { "Сервоприводы поют вместо сердца.", "Песня старая." };
static const char *const g_line_tags_370[] = { "dreadnought" };
static const char *const g_line_text_371[] = { "Я — реликвия, что ещё стреляет.", "Не молитесь на меня." };
static const char *const g_line_tags_372[] = { "dreadnought" };
static const char *const g_line_text_373[] = { "Из динамиков — голос, что был мной.", "Он всё ещё зовёт братьев." };
static const char *const g_line_tags_374[] = { "dreadnought" };
static const char *const g_line_text_375[] = { "Я голоден на уровне вида.", "Ты — уровень первый." };
static const char *const g_line_tags_376[] = { "boss", "patriarch" };
static const char *const g_line_text_377[] = { "Мой рой уже под твоей кожей.", "Ты чувствуешь, как он растёт?" };
static const char *const g_line_tags_378[] = { "boss", "patriarch" };
static const char *const g_line_text_379[] = { "Красный ангел, чёрный ангел.", "Все вы на вкус одинаковы." };
static const char *const g_line_tags_380[] = { "boss", "patriarch" };
static const char *const g_line_text_381[] = { "Мы не завоевание. Мы — завтра.", "Ты можешь сдаться сейчас." };
static const char *const g_line_tags_382[] = { "boss", "patriarch" };
static const char *const g_line_text_383[] = { "Каждый твой брат — мой будущий рот.", "Считай, сколько их." };
static const char *const g_line_tags_384[] = { "boss", "patriarch" };
static const char *const g_line_text_385[] = { "Я зову, и ты слышишь.", "Это уже не твои мысли." };
static const char *const g_line_tags_386[] = { "boss", "patriarch" };
static const char *const g_line_text_387[] = { "Ты убиваешь моих детей.", "Я рожу новых. Уже." };
static const char *const g_line_tags_388[] = { "boss", "patriarch" };
static const char *const g_line_text_389[] = { "Иди ко мне, ангел.", "Мой рой хочет ужинать." };
static const char *const g_line_tags_390[] = { "boss", "patriarch" };
static const char *const g_line_text_391[] = { "Воздух горячий и сладкий.", "Сладкий — это плохо.", "Это уже не воздух." };
static const char *const g_line_tags_392[] = { "sector", "reactor" };
static const char *const g_line_text_393[] = { "Здесь даже тени светятся.", "Я стараюсь не смотреть." };
static const char *const g_line_tags_394[] = { "sector", "reactor" };
static const char *const g_line_text_395[] = { "Радиация — не враг.", "Враг — тот, кто считает дозы." };
static const char *const g_line_tags_396[] = { "sector", "reactor" };
static const char *const g_line_text_397[] = { "Пахнет кислотой и мёдом.", "Мёд — ложь.", "Кислота — правда." };
static const char *const g_line_tags_398[] = { "sector", "hive" };
static const char *const g_line_text_399[] = { "Они всё прибывают.", "Мы всё ещё стоим.", "Пока так." };
static const char *const g_line_tags_400[] = { "sector", "hive" };
static const char *const g_line_text_401[] = { "Когти скребут в темноте.", "Пусть скребут.", "Это они нас боятся." };
static const char *const g_line_tags_402[] = { "sector", "hive" };
static const char *const g_line_text_403[] = { "Статуи смотрят в спину.", "Я привык. Почти." };
static const char *const g_line_tags_404[] = { "sector", "cathedral" };
static const char *const g_line_text_405[] = { "Хор поёт без ртов.", "Я слышу слова.", "Не те слова." };
static const char *const g_line_tags_406[] = { "sector", "cathedral" };
static const char *const g_line_text_407[] = { "Ладан, кровь и пыль.", "Знакомая литургия." };
static const char *const g_line_tags_408[] = { "sector", "cathedral" };
static const char *const g_line_text_409[] = { "Ржавчина съела трап.", "Трап не жалко.", "Себя бы не отдать." };
static const char *const g_line_tags_410[] = { "sector", "flooded" };
static const char *const g_line_text_411[] = { "Тишина густая, как ил.", "И пахнет так же." };
static const char *const g_line_tags_412[] = { "sector", "flooded" };
static const char *const g_line_text_413[] = { "Булькнуло. Я обернулся.", "Оно не обернулось." };
static const char *const g_line_tags_414[] = { "sector", "flooded" };
static const char *const g_line_text_415[] = { "Экраны что-то шепчут.", "Магус записывает.", "Не шёпот." };
static const char *const g_line_tags_416[] = { "sector", "bridge" };
static const char *const g_line_text_417[] = { "Тут много экранов.", "Ни один не показывает спасибо." };
static const char *const g_line_tags_418[] = { "sector", "bridge" };
static const char *const g_line_text_419[] = { "Кресло капитана пустует.", "Садиться не мой чин.", "Стою и смотрю в звёзды." };
static const char *const g_line_tags_420[] = { "sector", "bridge" };
static const char *const g_line_text_421[] = { "Стены стали мягче.", "Плохой знак.", "Хуже, если вкуснее." };
static const char *const g_line_tags_422[] = { "sector", "warp" };
static const char *const g_line_text_423[] = { "За дверью — моё отражение.", "Оно улыбается первым." };
static const char *const g_line_tags_424[] = { "sector", "warp" };
static const char *const g_line_text_425[] = { "Тишина звенит на одной ноте.", "Я запомнил её. Напрасно." };
static const char *const g_line_tags_426[] = { "sector", "warp" };
static const char *const g_line_text_427[] = { "Мне выдали броню и страх.", "Броня по размеру." };
static const char *const g_line_tags_428[] = { "career" };
static const char *const g_line_text_429[] = { "Старший брат сказал: беги.", "Я не понял куда." };
static const char *const g_line_tags_430[] = { "career" };
static const char *const g_line_text_431[] = { "Ружьё тяжелее меня.", "Ничего. Привыкну." };
static const char *const g_line_tags_432[] = { "career" };
static const char *const g_line_text_433[] = { "Я ещё не видел крови.", "Только слышал.", "Говорят, она пахнет." };
static const char *const g_line_tags_434[] = { "career" };
static const char *const g_line_text_435[] = { "Молитва не помогает.", "Но я продолжу. Вдруг." };
static const char *const g_line_tags_436[] = { "career" };
static const char *const g_line_text_437[] = { "Сегодня я — щит брата.", "Завтра — что-то большее.", "Или наоборот." };
static const char *const g_line_tags_438[] = { "career" };
static const char *const g_line_text_439[] = { "Я читаю план боя.", "План читает меня." };
static const char *const g_line_tags_440[] = { "career" };
static const char *const g_line_text_441[] = { "Думать — тоже оружие.", "Просто медленнее." };
static const char *const g_line_tags_442[] = { "career" };
static const char *const g_line_text_443[] = { "Мой выстрел — чей-то план.", "Я не знаю, чей." };
static const char *const g_line_tags_444[] = { "career" };
static const char *const g_line_text_445[] = { "Брат стреляет, я считаю.", "Считаю — значит, живы." };
static const char *const g_line_tags_446[] = { "career" };
static const char *const g_line_text_447[] = { "Патрон стоит молитвы.", "Я экономлю оба." };
static const char *const g_line_tags_448[] = { "career" };
static const char *const g_line_text_449[] = { "Я научился не мигать.", "Глаза сдают. Броня нет." };
static const char *const g_line_tags_450[] = { "career" };
static const char *const g_line_text_451[] = { "В терминаторской броне", "не слышно даже себя.", "Это лечит." };
static const char *const g_line_tags_452[] = { "career" };
static const char *const g_line_text_453[] = { "Дверь? Я сам дверь.", "Стену — тоже я." };
static const char *const g_line_tags_454[] = { "career" };
static const char *const g_line_text_455[] = { "Когти — ересь.", "Мои кулаки — аргумент." };
static const char *const g_line_tags_456[] = { "career" };
static const char *const g_line_text_457[] = { "Я шёл вперёд, когда все пали.", "Остались только я и он." };
static const char *const g_line_tags_458[] = { "career" };
static const char *const g_line_text_459[] = { "Внутри брони жарко.", "Внутри меня — спокойно." };
static const char *const g_line_tags_460[] = { "career" };
static const char *const g_line_text_461[] = { "Мне не нужен щит.", "Щит — для тех, кто жить хочет." };
static const char *const g_line_tags_462[] = { "career" };
static const char *const g_line_text_463[] = { "Золото тяжёлое.", "Но не тяжелее молчания." };
static const char *const g_line_tags_464[] = { "career" };
static const char *const g_line_text_465[] = { "Крылья — не дар.", "Это приговор, который", "приятно носить." };
static const char *const g_line_tags_466[] = { "career" };
static const char *const g_line_text_467[] = { "Я не летаю. Я снисхожу.", "Ненадолго." };
static const char *const g_line_tags_468[] = { "career" };
static const char *const g_line_text_469[] = { "Золотой доспех не пачкается.", "Всё остальное — пачкается." };
static const char *const g_line_tags_470[] = { "career" };
static const char *const g_line_text_471[] = { "На меня смотрят снизу.", "Я помню это чувство." };
static const char *const g_line_tags_472[] = { "career" };
static const char *const g_line_text_473[] = { "Я — лицо Ангела.", "Лицо усталое, но всё ещё лицо." };
static const char *const g_line_tags_474[] = { "career" };
static const char *const g_line_text_475[] = { "Нашёл под палубой старый ключ.", "Дверей к нему нет.", "Это ли не чудо." };
static const char *const g_line_tags_476[] = { "event" };
static const char *const g_line_text_477[] = { "Брат говорит: кровь — свято.", "Я говорю: попробуй отмыть.", "Спорим третий час." };
static const char *const g_line_tags_478[] = { "event" };
static const char *const g_line_text_479[] = { "Сирена молчит.", "Тишина громче.", "Я достал болтер." };
static const char *const g_line_tags_480[] = { "event" };
static const char *const g_line_text_481[] = { "В вентиляции стихло.", "Обычно там кто-то дышит.", "Не пойду проверять." };
static const char *const g_line_tags_482[] = { "event" };
static const char *const g_line_text_483[] = { "В сухпайке снова черви.", "Хорошо, что не спрашивают,", "какой свежести." };
static const char *const g_line_tags_484[] = { "event" };
static const char *const g_line_text_485[] = { "Сломался автомат с водой.", "Придётся пить вино.", "Страдания наши велики." };
static const char *const g_line_tags_486[] = { "event" };
static const char *const g_line_text_487[] = { "Пелена на глазах.", "Считаю до десяти.", "На семи бросил." };
static const char *const g_line_tags_488[] = { "event" };
static const char *const g_line_text_489[] = { "Фонарь мигнул трижды.", "Это не фонарь.", "Фонарь бы извинился." };
static const char *const g_line_tags_490[] = { "event" };
static const char *const g_line_text_491[] = { "Нашёл в нише чей-то череп.", "Свежий. Улыбается.", "Помолился. Он тоже." };
static const char *const g_line_tags_492[] = { "event" };
static const char *const g_line_text_493[] = { "Спор с братом о форме крыльев.", "Его крылья — ересь.", "Мои — тоже, но красивее." };
static const char *const g_line_tags_494[] = { "event" };
static const char *const g_line_text_495[] = { "Второй день тишина в трубах.", "Я даже скучаю по скрипу.", "По чужому скрипу." };
static const char *const g_line_tags_496[] = { "event" };
static const char *const g_line_text_497[] = { "Во рту сухо, как в пустыне.", "Вспомнил про вино.", "Вспомнил, что не пью." };
static const char *const g_line_tags_498[] = { "event" };
static const char *const g_line_text_499[] = { "Магус просит не смотреть", "на его новый сервочереп.", "Я и не смотрел. Он кивает." };
static const char *const g_line_tags_500[] = { "event" };
static const char *const g_line_text_501[] = { "Дверь заклинило изнутри.", "С той стороны стучат.", "Стучу в ответ. В ритм." };
static const char *const g_line_tags_502[] = { "event" };
static const char *const g_line_text_503[] = { "Нашёл записку: «Не входи».", "Дверь уже открыта.", "Записка устарела." };
static const char *const g_line_tags_504[] = { "event" };
static const char *const g_line_text_505[] = { "Крыса в трапе — не тварь.", "Почти брат.", "Почти бессмертный." };
static const char *const g_line_tags_506[] = { "event" };
static const char *const g_line_text_507[] = { "Из улья опять подкрепления.", "Их всё больше.", "Нас всё меньше.", "Арифметика не в нашу пользу." };
static const char *const g_line_tags_508[] = { "event" };
static const char *const g_line_text_509[] = { "Сержант велел драить палубу.", "Я неофит. Я драю.", "И свою душу заодно." };
static const char *const g_line_tags_510[] = { "event" };
static const char *const g_line_text_511[] = { "Свет в соборе включился сам.", "Статуи перестали смотреть.", "Я всё равно не верю." };
static const char *const g_line_tags_512[] = { "event" };
static const char *const g_line_text_513[] = { "В трюме вода убывает.", "Уходит туда, где мы были.", "Вежливо." };
static const char *const g_line_tags_514[] = { "event" };
static const char *const g_line_text_515[] = { "Стены шепчут моё имя.", "С ошибкой в ударении.", "Обидно." };
static const char *const g_line_tags_516[] = { "event" };
static const char *const g_line_text_517[] = { "Рация поймала чужие голоса.", "Один говорит: «спасибо».", "Не нам." };
static const char *const g_line_tags_518[] = { "event" };
static const char *const g_line_text_519[] = { "Порвался ремень болтера.", "Пришлось прикрутить", "проводом из вентиляции." };
static const char *const g_line_tags_520[] = { "event" };
static const char *const g_line_text_521[] = { "Тишина. Ни звука, ни тени.", "Брат, ты ещё дышишь?", "— Дышу. Скучно." };
static const char *const g_line_tags_522[] = { "event" };
static const char *const g_line_text_523[] = { "Горло сухое, как песок.", "Пахнет солью и железом." };
static const char *const g_line_tags_524[] = { "thirst" };
static const char *const g_line_text_525[] = { "Слюна солёная.", "Язык ищет железо." };
static const char *const g_line_tags_526[] = { "thirst" };
static const char *const g_line_text_527[] = { "Шлем душит.", "Хочется сорвать его." };
static const char *const g_line_tags_528[] = { "thirst" };
static const char *const g_line_text_529[] = { "Чаша шепчет из темноты.", "Не слушай. Поздно." };
static const char *const g_line_tags_530[] = { "thirst" };
static const char *const g_line_text_531[] = { "Зверь под бронёй скребёт когтем.", "Ещё немного — и вырвется." };
static const char *const g_line_tags_532[] = { "thirst" };
static const char *const g_line_text_533[] = { "Кровь пахнет теплом.", "Я голоден." };
static const char *const g_line_tags_534[] = { "thirst" };
static const char *const g_line_text_535[] = { "Соль на губах.", "Откуда она, если я не плакал?" };
static const char *const g_line_tags_536[] = { "thirst" };
static const char *const g_line_text_537[] = { "Руки дрожат.", "Не от страха. От голода." };
static const char *const g_line_tags_538[] = { "thirst" };
static const char *const g_line_text_539[] = { "Красная пелена на глазах.", "Мир стал проще." };
static const char *const g_line_tags_540[] = { "thirst" };
static const char *const g_line_text_541[] = { "Я слышу стук сердца.", "Не своего." };
static const char *const g_line_tags_542[] = { "thirst" };
static const char *const g_line_text_543[] = { "Зубы ноют.", "Хотят вцепиться." };
static const char *const g_line_tags_544[] = { "thirst" };
static const char *const g_line_text_545[] = { "В горле сухо,", "а слюна солёная." };
static const char *const g_line_tags_546[] = { "thirst" };
static const char *const g_line_text_547[] = { "Голос чаши тише шёпота,", "громче крика." };
static const char *const g_line_tags_548[] = { "thirst" };
static const char *const g_line_text_549[] = { "Сними шлем.", "Только на миг. Дыши." };
static const char *const g_line_tags_550[] = { "thirst" };
static const char *const g_line_text_551[] = { "Нет, не снимай.", "Там зверь дышит твоим ртом." };
static const char *const g_line_tags_552[] = { "thirst" };
static const char *const g_line_text_553[] = { "Хочется есть.", "Не хлеба." };
static const char *const g_line_tags_554[] = { "thirst" };
static const char *const g_line_text_555[] = { "Запах тёплой меди.", "Откуда он, если все мертвы?" };
static const char *const g_line_tags_556[] = { "thirst" };
static const char *const g_line_text_557[] = { "Внутри что-то рычит.", "Это не желудок." };
static const char *const g_line_tags_558[] = { "thirst" };
static const char *const g_line_text_559[] = { "Броня тёплая.", "Под ней — зверь." };
static const char *const g_line_tags_560[] = { "thirst" };
static const char *const g_line_text_561[] = { "Я считаю вдохи.", "На третьем уже не могу." };
static const char *const g_line_tags_562[] = { "thirst" };
static const char *const g_line_text_563[] = { "Соль. Железо. Голод.", "Три слова вместо молитвы." };
static const char *const g_line_tags_564[] = { "thirst" };
static const char *const g_line_text_565[] = { "Пить хочется так,", "что зубы сводит." };
static const char *const g_line_tags_566[] = { "thirst" };
static const char *const g_line_text_567[] = { "Чаша знает моё имя.", "Я забыл его первым." };
static const char *const g_line_tags_568[] = { "thirst" };
static const char *const g_line_text_569[] = { "Не смотри на братьев.", "Слишком тёплые." };
static const char *const g_line_tags_570[] = { "thirst" };
static const char *const g_line_text_571[] = { "Когти скребут изнутри.", "Броня крепка. Пока что." };
static const char *const g_line_tags_572[] = { "thirst" };
static const char *const g_line_text_573[] = { "Я держусь за клинок.", "Он держит меня." };
static const char *const g_line_tags_574[] = { "thirst" };
static const char *const g_line_text_575[] = { "Голод старше меня.", "Он был до меня." };
static const char *const g_line_tags_576[] = { "thirst" };
static const char *const g_line_text_577[] = { "Ещё шаг.", "Только не к своим." };
static const char *const g_line_tags_578[] = { "thirst" };
static const char *const g_line_text_579[] = { "Дыхание горячее.", "Шлем раскалён изнутри." };
static const char *const g_line_tags_580[] = { "thirst" };
static const char *const g_line_text_581[] = { "Хочется выть.", "Или пить. Не помню." };
static const char *const g_line_tags_582[] = { "thirst" };
static const char *const g_line_text_583[] = { "Слюна течёт сквозь решётку.", "Стыдно. И голодно." };
static const char *const g_line_tags_584[] = { "thirst" };
static const char *const g_line_text_585[] = { "Красное на вкус", "как забытое слово." };
static const char *const g_line_tags_586[] = { "thirst" };
static const char *const g_line_text_587[] = { "Зверь под броней", "примеряет мои руки." };
static const char *const g_line_tags_588[] = { "thirst" };
static const char *const g_line_text_589[] = { "Я не должен снимать шлем.", "Но пальцы уже тянутся." };
static const char *const g_line_tags_590[] = { "thirst" };
static const char *const g_line_text_591[] = { "Кровь стучит в висках.", "Чужая. Нашёл?" };
static const char *const g_line_tags_592[] = { "thirst" };
static const char *const g_line_text_593[] = { "Соль на языке,", "железо на зубах." };
static const char *const g_line_tags_594[] = { "thirst" };
static const char *const g_line_text_595[] = { "Голос чаши зовёт.", "Я не помню, кто я." };
static const char *const g_line_tags_596[] = { "thirst" };
static const char *const g_line_text_597[] = { "Просто дыши.", "Дыхание пахнет кровью." };
static const char *const g_line_tags_598[] = { "thirst" };
static const char *const g_line_text_599[] = { "Один глоток.", "Всего один. Никогда не хватает." };
static const char *const g_line_tags_600[] = { "thirst" };
static const char *const g_line_text_601[] = { "Я ещё человек.", "Пока что. Пока что." };
static const char *const g_line_tags_602[] = { "thirst" };
static const char *const g_line_text_603[] = { "Стена падает.", "Это снова Терра." };
static const char *const g_line_tags_604[] = { "rage" };
static const char *const g_line_text_605[] = { "Ты предал меня!", "Ты... кто ты вообще?" };
static const char *const g_line_tags_606[] = { "rage" };
static const char *const g_line_text_607[] = { "Тени идут.", "Я знаю, кем они были." };
static const char *const g_line_tags_608[] = { "rage" };
static const char *const g_line_text_609[] = { "Чёрные крылья.", "Они растут из моей спины." };
static const char *const g_line_tags_610[] = { "rage" };
static const char *const g_line_text_611[] = { "Враг за спиной.", "Всегда за спиной." };
static const char *const g_line_tags_612[] = { "rage" };
static const char *const g_line_text_613[] = { "Брат, это ты?", "Нет. Ты пахнешь пеплом." };
static const char *const g_line_tags_614[] = { "rage" };
static const char *const g_line_text_615[] = { "Ворота пали.", "Я не успел." };
static const char *const g_line_tags_616[] = { "rage" };
static const char *const g_line_text_617[] = { "Рёв рвётся из горла.", "Я не помню, как начал." };
static const char *const g_line_tags_618[] = { "rage" };
static const char *const g_line_text_619[] = { "Кто командир?", "Этот голос — голос предателя." };
static const char *const g_line_tags_620[] = { "rage" };
static const char *const g_line_text_621[] = { "Огонь в небе.", "Небо горит уже вечность." };
static const char *const g_line_tags_622[] = { "rage" };
static const char *const g_line_text_623[] = { "Я узнал тебя, изменник.", "Нет. Не узнал." };
static const char *const g_line_tags_624[] = { "rage" };
static const char *const g_line_text_625[] = { "Они среди нас.", "Все. Каждый." };
static const char *const g_line_tags_626[] = { "rage" };
static const char *const g_line_text_627[] = { "Пепел на языке.", "Город мёртв. Снова." };
static const char *const g_line_tags_628[] = { "rage" };
static const char *const g_line_text_629[] = { "Я кричу.", "Или это кто-то другой?" };
static const char *const g_line_tags_630[] = { "rage" };
static const char *const g_line_text_631[] = { "Брат протянул руку.", "Я почти отрубил её." };
static const char *const g_line_tags_632[] = { "rage" };
static const char *const g_line_text_633[] = { "Сколько их?!", "Сколько ещё теней?!" };
static const char *const g_line_tags_634[] = { "rage" };
static const char *const g_line_text_635[] = { "Чёрные перья на полу.", "Откуда они здесь?" };
static const char *const g_line_tags_636[] = { "rage" };
static const char *const g_line_text_637[] = { "Ты сказал приказ?", "Я не слышал. Только рёв." };
static const char *const g_line_tags_638[] = { "rage" };
static const char *const g_line_text_639[] = { "Свет погас.", "Теперь враги везде." };
static const char *const g_line_tags_640[] = { "rage" };
static const char *const g_line_text_641[] = { "Я помню стены.", "Я помню, как они рухнули." };
static const char *const g_line_tags_642[] = { "rage" };
static const char *const g_line_text_643[] = { "Не подходи!", "Я не знаю, кто ты." };
static const char *const g_line_tags_644[] = { "rage" };
static const char *const g_line_text_645[] = { "Кровь на перчатке.", "Чья? Не помню." };
static const char *const g_line_tags_646[] = { "rage" };
static const char *const g_line_text_647[] = { "Рычание в черепе.", "Оно моё. Или его?" };
static const char *const g_line_tags_648[] = { "rage" };
static const char *const g_line_text_649[] = { "Ты был рядом, предатель.", "Ты был рядом. Ты." };
static const char *const g_line_tags_650[] = { "rage" };
static const char *const g_line_text_651[] = { "Терра зовёт.", "Или это я зову Терру?" };
static const char *const g_line_tags_652[] = { "rage" };
static const char *const g_line_text_653[] = { "Тени шевелятся.", "Нет. Наступают." };
static const char *const g_line_tags_654[] = { "rage" };
static const char *const g_line_text_655[] = { "Крылья раскрываются.", "Чёрные. Широкие. Мои?" };
static const char *const g_line_tags_656[] = { "rage" };
static const char *const g_line_text_657[] = { "Все враги.", "Даже тот, кто похож на брата." };
static const char *const g_line_tags_658[] = { "rage" };
static const char *const g_line_text_659[] = { "Я не помню твоего лица.", "Но помню твоё предательство." };
static const char *const g_line_tags_660[] = { "rage" };
static const char *const g_line_text_661[] = { "Рёв.", "Слова кончились." };
static const char *const g_line_tags_662[] = { "rage" };
static const char *const g_line_text_663[] = { "За стеной враг.", "Стена — во мне." };
static const char *const g_line_tags_664[] = { "rage" };
static const char *const g_line_text_665[] = { "Скажи, что ты не он.", "Скажи скорее." };
static const char *const g_line_tags_666[] = { "rage" };
static const char *const g_line_text_667[] = { "Осада не кончилась.", "Она никогда не кончалась." };
static const char *const g_line_tags_668[] = { "rage" };
static const char *const g_line_text_669[] = { "Пепел. Кровь. Огонь.", "Терра. Терра. Терра." };
static const char *const g_line_tags_670[] = { "rage" };
static const char *const g_line_text_671[] = { "Тени среди братьев.", "Братья среди теней." };
static const char *const g_line_tags_672[] = { "rage" };
static const char *const g_line_text_673[] = { "Я снова кричу.", "Кажется, уже годами." };
static const char *const g_line_tags_674[] = { "rage" };
static const char *const g_line_text_675[] = { "Убей его, пока можешь.", "Кого? Себя?" };
static const char *const g_line_tags_676[] = { "rage" };
static const char *const g_line_text_677[] = { "Командир, где ты?", "Нет. Ты не он. Ты — враг." };
static const char *const g_line_tags_678[] = { "rage" };
static const char *const g_line_text_679[] = { "Чёрные крылья шумят.", "Они снимут меня с земли." };
static const char *const g_line_tags_680[] = { "rage" };
static const char *const g_line_text_681[] = { "Ярость громче мысли.", "Я ничего не помню, кроме боя." };
static const char *const g_line_tags_682[] = { "rage" };
static const char *const g_line_text_683[] = { "Тяжёлое оружие тяжёлое.", "Зато враг это запомнит." };
static const char *const g_line_text_684[] = { "Две очереди — одна молитва.", "Иногда наоборот." };
static const char *const g_line_text_685[] = { "Полная броня села.", "Теперь можно и в улей." };
static const char *const g_line_text_686[] = { "Ствол греется быстро.", "Я — медленнее." };
static const char *const g_line_text_687[] = { "Скаут стрелял реже.", "Я стреляю убедительнее." };
static const char *const g_line_text_688[] = { "Держим коридор.", "Или он держит нас." };
static const char *const g_line_text_689[] = { "Небо — тоже коридор.", "Только короче." };
static const char *const g_line_text_690[] = { "Прыжковый ранец шумит.", "Пусть враг слышит гром." };
static const char *const g_line_text_691[] = { "Цепной меч поёт.", "Не хором, но громко." };
static const char *const g_line_text_692[] = { "Удар в центр — парировать.", "Окно коротко, как жизнь." };
static const char *const g_line_text_693[] = { "Когти близко. Это хорошо.", "Ближе — значит, мимо." };
static const char *const g_line_text_694[] = { "Я не падаю.", "Я снижаюсь к цели." };
static const char *const g_line_text_695[] = { "Сержант не кричит.", "Сержант приказывает." };
static const char *const g_line_text_696[] = { "Ауспекс-импульс: вижу всех.", "Выбирайте, кого первым." };
static const char *const g_line_text_697[] = { "Штурмболтер отвечает.", "Без лишних слов." };
static const char *const g_line_text_698[] = { "Силовой меч молчит.", "Ему и не нужно." };
static const char *const g_line_text_699[] = { "Пять минут — это много.", "Если знать, зачем." };
static const char *const g_line_text_700[] = { "За мной, братья.", "Я уже впереди." };

const char *const wch_names[WCH_NAMES_COUNT] = { "Лоренцо", "Гидеон", "Клаудио", "Калистарий", "Валенсио", "Гориэль", "Заэль", "Дейно", "Ноктис", "Омнио", "Сципион", "Леон", "Рафаэль", "Аверн", "Маркус", "Лукас", "Рафен", "Аркио", "Кассиан", "Мерос", "Зефон", "Корбуло", "Алактус", "Альфеус" };

const wah_content_rank wch_ranks[WCH_RANKS_COUNT] = {
    { "scout", 0u, "Скаут", 1u, 5u, 0u, 850u, "лёгкая броня, болт-пистолет и нож", "Базовые выстрелы; парирования нет.", "Начало пути: лёгкая броня и болт-пистолет; зачистка 2 мин, патруль 1 ч.", 1u, 1u },
    { "devastator", 1u, "Опустошитель", 6u, 10u, 850u, 2050u, "силовой доспех (полная шкала AR), тяжёлое оружие", "Очередь 2 выстрела, быстрый перегрев.", "Полная шкала AR и тяжёлое оружие; зачистка 2 мин, патруль 1/2 ч.", 1u, 3u },
    { "stormtrooper", 2u, "Штурмовик", 11u, 15u, 2050u, 3800u, "прыжковый ранец, цепной меч и пистолет", "Парирование в центре [B]: окно 0.4 с, +8% TH; TH в бою растёт на 20% быстрее.", "Прыжковый ранец и цепной меч; зачистка 2 мин, патруль 1/2 ч.", 1u, 3u },
    { "tactical", 3u, "Тактик", 16u, 20u, 3800u, 6250u, "болтер, широкое окно идеального выстрела", "Широкое окно крита; открываются патрули 3 ч.", "Болтер и тактика: зачистка 2 мин, патруль 1/2/3 ч.", 1u, 7u },
    { "sergeant", 4u, "Сержант", 21u, 25u, 6250u, 9600u, "штурмболтер и силовой меч", "[C] Ауспекс-импульс: подсветка всех блипов 3.0 с, кулдаун 45 с.", "Штурмболтер, силовой меч и Ауспекс-импульс; зачистка 2 мин, патруль 1/2/3 ч.", 1u, 7u },
    { "terminator", 5u, "Терминатор", 26u, 30u, 9600u, 14200u, "терминаторская броня, тяжёлое вооружение", "Высокое поглощение урона и долгая прочистка клина — 5 нажатий [A].", "Терминаторская броня и высокий урон; зачистка 2 мин, патруль 1/2/3 ч.", 1u, 7u },
    { "sanguinary_guard", 6u, "Сангвинарная гвардия", 31u, 35u, 14200u, 21000u, "золотой доспех, крылья, глефа Энкармин", "Условие перехода: без срыва и ≥2 реликвии IV тира, включая «Перо из крыла Примарха».", "Золотой доспех и крылья Сангвиния; зачистка 2 мин, патруль 1/2/3 ч.", 1u, 7u }
};

const wah_content_place wch_places[WCH_PLACES_COUNT] = {
    { "reactor", "Реакторный" },
    { "hive", "Ксено-улей" },
    { "cathedral", "Древний собор-храм" },
    { "flooded", "Затопленный трюм" },
    { "bridge", "Капитанский мостик" },
    { "warp", "Варп-разлом" }
};

const wah_content_enemy wch_enemies[WCH_ENEMIES_COUNT] = {
    { "genestealer_single", "Одиночный генокрад", 0u, 30u, 2u, 1u, 0u, 15u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, "Эталонный убийца: 1–2 попадания, идёт к центру по одному кольцу за оборот.", NULL },
    { "genestealer_swarm", "Стая", 1u, 50u, 3u, 2u, 0u, 12u, 0u, 0u, 1u, 0u, 1u, 0u, 0u, 0u, 0u, "2–3 попадания; шире и мигает на радаре; урон по AR при касании центра.", NULL },
    { "genestealer_jumper", "Быстрый прыгун", 2u, 25u, 2u, 1u, 0u, 18u, 0u, 1u, 2u, 0u, 1u, 0u, 0u, 0u, 0u, "Стартует со среднего кольца и идёт на два кольца за оборот.", NULL },
    { "cultist_shooter", "Культист-стрелок", 3u, 25u, 2u, 1u, 0u, 10u, 0u, 1u, 0u, 2u, 1u, 0u, 0u, 0u, 0u, "Стоит на среднем кольце; через 2 оборота стреляет по AR.", NULL },
    { "patriarch", "Патриарх", 4u, 100u, 5u, 3u, 20u, 0u, 35u, 0u, 1u, 0u, 2u, 50u, 1u, 270u, 300u, "100 HP, 2 фазы: фаза 1 — 5 попаданий по 20 HP, удар −35% AR/HP и отскок; фаза 2 — «вентиляция»: пропуск 1 оборота и выход на среднем кольце.", NULL }
};

const wah_content_relic wch_relics[WCH_RELICS_COUNT] = {
    { "token_10th_company", "Жетон 10-й роты", 1u, "+3% к получаемому XP.", g_relic_params_1, 1u },
    { "cracked_auspex", "Треснувший ауспекс", 1u, "−30% к перезарядке Ауспекс-импульса на радаре.", g_relic_params_2, 1u },
    { "bolter_shell_mk2", "Гильза болтера МК II", 1u, "+5% к шансу крита (окно идеального выстрела).", g_relic_params_3, 1u },
    { "techpriest_infoplate", "Инфопланшет техножреца", 1u, "−15% к времени ремонта брони.", g_relic_params_4, 1u },
    { "parchment_oath", "Клятва на пергаменте", 1u, "−50% к росту Ярости за прорыв цели к центру.", g_relic_params_5, 1u },
    { "ceramite_shard", "Осколок керамита", 1u, "+10 к максимальному запасу Брони.", g_relic_params_6, 1u },
    { "amasec_flask", "Фляга с амасеком", 1u, "−15% к времени лечения в Апотекарионе.", g_relic_params_7, 1u },
    { "servo_skull_scout", "Сервочереп-разведчик", 1u, "+1 п.п. к шансу найти реликвию в патруле.", g_relic_params_8, 1u },
    { "baal_prayerbook", "Молитвенник Баала", 1u, "−10% к пассивному росту Жажды.", g_relic_params_9, 1u },
    { "genestealer_tooth", "Зуб генокрада", 1u, "+50% к награде за Приказ дня.", g_relic_params_10, 1u },
    { "chaplain_purity_seal", "Печать чистоты Капеллана", 2u, "15% шанс: удар генокрада без урона (Жажда всё равно растёт).", g_relic_params_11, 1u },
    { "plasma_cooler", "Охладитель плазмы", 2u, "+20% к скорости остывания ствола и −15% к нагреву на радаре.", g_relic_params_12, 2u },
    { "death_wing_pauldron", "Наплечник Крыла Смерти", 2u, "+15 к максимальному запасу Брони.", g_relic_params_13, 1u },
    { "sculptor_knife", "Резцовый нож скульптора", 2u, "−10% к времени Молитвы.", g_relic_params_14, 1u },
    { "standard_fragment", "Фрагмент штандарта", 2u, "+5% к получаемому XP.", g_relic_params_15, 1u },
    { "lascannon_catalyst", "Катализатор лазпушки", 2u, "+8% к шансу крита (окно идеального выстрела).", g_relic_params_16, 1u },
    { "apothecary_medallion", "Медальон Апотекария", 2u, "15% шанс эвакуации при 0 HP в бою: выживает с 1 HP, тяжёлое ранение.", g_relic_params_17, 1u },
    { "black_carapace_sample", "Чёрный панцирь (образец)", 2u, "+15 к максимальному запасу Здоровья.", g_relic_params_18, 1u },
    { "warp_navigator_compass", "Компас Варп-навигатора", 2u, "−5% к длительности патрулей и −10% к урону в патрулях.", g_relic_params_19, 2u },
    { "baal_painter_brush", "Кисть художника Баала", 2u, "−15% к росту Жажды после боя.", g_relic_params_20, 1u },
    { "company_champion_blade", "Клинок Чемпиона роты", 3u, "+15% к окну парирования в засаде (больше времени на [B]).", g_relic_params_21, 1u },
    { "lithonius_skull", "Череп Литониуса", 3u, "+15% к шансу спасения в Дредноута при HP = 0.", g_relic_params_22, 1u },
    { "ancient_cogitator", "Древний когитатор", 3u, "+3 п.п. к шансу найти реликвию в патруле, +8 п.п. в миссиях.", g_relic_params_23, 2u },
    { "sanguinary_priest_chalice", "Чаша Сангвинарного жреца", 3u, "Молитва дополнительно −2 Ярости (6 ч) / −5 (12 ч).", g_relic_params_24, 1u },
    { "cataphractii_plate", "Бронеплита «Катафракт»", 3u, "−15% к входящему урону по Броне (бой и патруль).", g_relic_params_25, 1u },
    { "librarian_folio", "Фолиант Библиариума", 3u, "+12% к сопротивлению срыву в Роту при Ярости 100.", g_relic_params_26, 1u },
    { "veteran_storm_claw", "Грозовой коготь ветерана", 3u, "+12% к шансу крита (окно идеального выстрела).", g_relic_params_27, 1u },
    { "reactor_heart", "Сердце Реактора", 3u, "−35% к перезарядке Ауспекс-импульса.", g_relic_params_28, 1u },
    { "angel_wing_relief", "Крыло Ангела (рельеф)", 3u, "+20 к Здоровью и +20 к Броне.", g_relic_params_29, 2u },
    { "curse_of_curse_blood", "Кровь «Греха Проклятия»", 3u, "+5 п.п. к шансу найти реликвию в патруле, +15 п.п. в миссиях и +15 к весу тира III в случайном луте (радар, патруль).", g_relic_params_30, 3u },
    { "sanguinius_tear", "Слеза Сангвиния", 4u, "−25% к пассивной Жажде и ко всей Ярости в бою.", g_relic_params_31, 2u },
    { "dante_armor_fragment", "Фрагмент доспеха Данте", 4u, "+20% к получаемому XP, +20 к HP и +20 к AR.", g_relic_params_32, 3u },
    { "primarch_wing_feather", "Перо из крыла Примарха", 4u, "Обязательный ключ к Сангвинарной гвардии; в пуле IV тира вес ×2, повышенный шанс за победу над Патриархом.", g_relic_params_33, 1u },
    { "encarmine_shard", "Энкармин-осколок", 4u, "Автоказнь одиночных врагов при касании центра.", g_relic_params_34, 1u },
    { "hero_death_mask", "Посмертная маска Героя", 4u, "Идеальный прицел: по тусклой цели (50%) в пределах луча — попадание 100%.", g_relic_params_35, 1u },
    { "siege_of_terra_banner", "Знамя Осады Терры", 4u, "Нет роста Ярости за промахи на радаре.", g_relic_params_36, 1u },
    { "furioso_sarcophagus", "Саркофаг Фуриозо", 4u, "100% гарантия спасения в Дредноута при первой гибели.", g_relic_params_37, 1u },
    { "astronomican_crystal", "Кристалл Астрономикона", 4u, "Луч радара быстрее на 15%, блипы гаснут дольше на 15% (окно крита от затухания не зависит).", g_relic_params_38, 2u },
    { "ninth_legion_chronicle", "Хроника Девятого легиона", 4u, "15% шанс мгновенного завершения лечения, ремонта и Молитвы.", g_relic_params_39, 1u },
    { "first_captain_relic", "Реликвия Первого Капитана", 4u, "−50% к нагреву оружия на радаре и +5 патронов в магазине.", g_relic_params_40, 2u }
};

const wah_content_achievement wch_achievements[WCH_ACHIEVEMENTS_COUNT] = {
    { "ach_first_blood", "Первая кровь", "Убить 1-го врага.", 0u, 1u, NULL, 0u },
    { "ach_unstoppable", "Неудержимый", "5 мин радар без урона.", 1u, 300u, NULL, 0u },
    { "ach_cold_barrel", "Холодный ствол", "Вылазка без клина.", 2u, 1u, NULL, 0u },
    { "ach_auspex_master", "Мастер ауспекса", "10 критов подряд.", 3u, 10u, NULL, 0u },
    { "ach_patriarch_slayer", "Убийца Патриарха", "Победить босса Патриарха.", 4u, 1u, "patriarch", 0u },
    { "ach_relic_hunter", "Охотник за реликвиями", "Собрать 10 из 40 реликвий.", 5u, 10u, NULL, 0u },
    { "ach_hive_guardian", "Хранитель Скитальца", "Собрать все 40 реликвий.", 5u, 40u, NULL, 1u },
    { "ach_sanguinary_wings", "Крылья Сангвиния", "Достичь Сангвинарной гвардии.", 6u, 7u, NULL, 0u },
    { "ach_after_death", "Даже после смерти…", "Стать Дредноутом.", 7u, 1u, NULL, 1u },
    { "ach_death_company_oath", "Клятва Роты Смерти", "Пройти 3 вылазки в Роте Смерти.", 8u, 3u, NULL, 1u },
    { "ach_art_patron", "Покровитель искусств", "20 молитв/искусства.", 9u, 20u, NULL, 0u },
    { "ach_iron_will", "Железная воля", "Выполнить 15 Приказов дня.", 10u, 15u, NULL, 0u }
};

const wah_content_day_order wch_day_orders[WCH_DAY_ORDERS_COUNT] = {
    { "order_strict_review", "Строгий смотр", g_day_text_41, 2u, { 1150, 900, 0, 0, 0, 1000, 1000, 1000, 900, 1000, 1000, 1000, 0u, 0u } },
    { "order_drills", "Учения в коридорах", g_day_text_42, 2u, { 1200, 1000, 0, 1, 0, 1100, 1000, 1000, 1150, 1000, 1000, 1000, 0u, 0u } },
    { "order_watch", "Пост и бдение", g_day_text_43, 2u, { 1000, 1200, 0, 0, 0, 1000, 1000, 1000, 1000, 1100, 1100, 1000, 0u, 0u } },
    { "order_chalice_dawn", "Красная чаша на рассвете", g_day_text_44, 2u, { 1000, 1000, 0, 1, -2, 1000, 1100, 1000, 1000, 1000, 1000, 1000, 0u, 0u } },
    { "order_supply_sweep", "Зачистка складов", g_day_text_45, 2u, { 1000, 1250, 100, 0, 0, 1000, 1000, 1000, 1000, 1150, 1150, 1000, 0u, 0u } },
    { "order_quiet_hour", "Тихий час", g_day_text_46, 2u, { 900, 1000, 0, 0, -1, 1000, 1000, 1000, 900, 900, 1000, 1000, 0u, 0u } },
    { "order_forge", "Кузнечный день", g_day_text_47, 2u, { 950, 1000, 50, 0, 0, 900, 1150, 1000, 1000, 1000, 1000, 1000, 0u, 5u } },
    { "order_sermon", "Проповедь капеллана", g_day_text_48, 2u, { 1000, 1000, 0, 0, -2, 1000, 1000, 1000, 950, 1000, 1000, 1000, 0u, 0u } },
    { "order_recon", "Разведка боем", g_day_text_49, 2u, { 1250, 1000, 150, 0, 0, 1000, 1000, 1100, 1250, 1200, 1000, 1100, 0u, 0u } },
    { "order_memory_day", "День памяти", g_day_text_50, 2u, { 1000, 950, 0, 0, -2, 1000, 1000, 1000, 1000, 1000, 1000, 1000, 5u, 0u } }
};

const wah_content_line wch_lines[WCH_LINES_COUNT] = {
    { "calm_1", 0u, g_line_text_51, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_52 },
    { "calm_2", 0u, g_line_text_53, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_54 },
    { "calm_3", 0u, g_line_text_55, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_56 },
    { "calm_4", 0u, g_line_text_57, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_58 },
    { "calm_5", 0u, g_line_text_59, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_60 },
    { "calm_6", 0u, g_line_text_61, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_62 },
    { "thirst_1", 1u, g_line_text_63, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_64 },
    { "thirst_2", 1u, g_line_text_65, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_66 },
    { "thirst_3", 1u, g_line_text_67, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_68 },
    { "thirst_4", 1u, g_line_text_69, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_70 },
    { "thirst_5", 1u, g_line_text_71, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_72 },
    { "thirst_6", 1u, g_line_text_73, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_74 },
    { "rage_1", 2u, g_line_text_75, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_76 },
    { "rage_2", 2u, g_line_text_77, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_78 },
    { "rage_3", 2u, g_line_text_79, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_80 },
    { "rage_4", 2u, g_line_text_81, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_82 },
    { "rage_5", 2u, g_line_text_83, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_84 },
    { "rage_6", 2u, g_line_text_85, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_86 },
    { "dc_1", 3u, g_line_text_87, 2u, NULL, { 32u, 0u, 0u, 0u, 0u, -1, 1u, NULL, NULL }, 1u, g_line_tags_88 },
    { "dc_2", 3u, g_line_text_89, 2u, NULL, { 32u, 0u, 0u, 0u, 0u, -1, 1u, NULL, NULL }, 1u, g_line_tags_90 },
    { "dc_3", 3u, g_line_text_91, 2u, NULL, { 32u, 0u, 0u, 0u, 0u, -1, 1u, NULL, NULL }, 1u, g_line_tags_92 },
    { "dc_4", 3u, g_line_text_93, 2u, NULL, { 32u, 0u, 0u, 0u, 0u, -1, 1u, NULL, NULL }, 1u, g_line_tags_94 },
    { "dread_1", 4u, g_line_text_95, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_96 },
    { "dread_2", 4u, g_line_text_97, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_98 },
    { "dread_3", 4u, g_line_text_99, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_100 },
    { "place_reactor_1", 5u, g_line_text_101, 2u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "reactor", NULL }, 2u, g_line_tags_102 },
    { "place_hive_1", 5u, g_line_text_103, 2u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "hive", NULL }, 2u, g_line_tags_104 },
    { "place_cathedral_1", 5u, g_line_text_105, 2u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "cathedral", NULL }, 2u, g_line_tags_106 },
    { "place_flooded_1", 5u, g_line_text_107, 2u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "flooded", NULL }, 2u, g_line_tags_108 },
    { "place_bridge_1", 5u, g_line_text_109, 2u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "bridge", NULL }, 2u, g_line_tags_110 },
    { "place_warp_1", 5u, g_line_text_111, 2u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "warp", NULL }, 2u, g_line_tags_112 },
    { "patriarch_war_1", 6u, g_line_text_113, 2u, NULL, { 128u, 0u, 0u, 0u, 0u, -1, 0u, NULL, "patriarch" }, 2u, g_line_tags_114 },
    { "patriarch_war_2", 6u, g_line_text_115, 2u, NULL, { 128u, 0u, 0u, 0u, 0u, -1, 0u, NULL, "patriarch" }, 2u, g_line_tags_116 },
    { "advice_1", 7u, g_line_text_117, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_118 },
    { "advice_2", 7u, g_line_text_119, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_120 },
    { "advice_3", 7u, g_line_text_121, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_122 },
    { "advice_4", 7u, g_line_text_123, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_124 },
    { "advice_5", 7u, g_line_text_125, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_126 },
    { "advice_6", 7u, g_line_text_127, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_128 },
    { "scout_0", 9u, g_line_text_129, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 0, 0u, NULL, NULL }, 1u, g_line_tags_130 },
    { "guard_0", 15u, g_line_text_131, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 6, 0u, NULL, NULL }, 1u, g_line_tags_132 },
    { "chron_1", 8u, g_line_text_133, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_134 },
    { "chron_2", 8u, g_line_text_135, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_136 },
    { "chron_3", 8u, g_line_text_137, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_138 },
    { "chron_4", 8u, g_line_text_139, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_140 },
    { "calm_001", 0u, g_line_text_141, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_142 },
    { "calm_002", 0u, g_line_text_143, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_144 },
    { "calm_003", 0u, g_line_text_145, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_146 },
    { "calm_004", 0u, g_line_text_147, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_148 },
    { "calm_005", 0u, g_line_text_149, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_150 },
    { "calm_006", 0u, g_line_text_151, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_152 },
    { "calm_007", 0u, g_line_text_153, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_154 },
    { "calm_008", 0u, g_line_text_155, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_156 },
    { "calm_009", 0u, g_line_text_157, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_158 },
    { "calm_010", 0u, g_line_text_159, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_160 },
    { "calm_011", 0u, g_line_text_161, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_162 },
    { "calm_012", 0u, g_line_text_163, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_164 },
    { "calm_013", 0u, g_line_text_165, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_166 },
    { "calm_014", 0u, g_line_text_167, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_168 },
    { "calm_015", 0u, g_line_text_169, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_170 },
    { "calm_016", 0u, g_line_text_171, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_172 },
    { "calm_017", 0u, g_line_text_173, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_174 },
    { "calm_018", 0u, g_line_text_175, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_176 },
    { "calm_019", 0u, g_line_text_177, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_178 },
    { "calm_020", 0u, g_line_text_179, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_180 },
    { "calm_021", 0u, g_line_text_181, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_182 },
    { "calm_022", 0u, g_line_text_183, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_184 },
    { "calm_023", 0u, g_line_text_185, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_186 },
    { "calm_024", 0u, g_line_text_187, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_188 },
    { "calm_025", 0u, g_line_text_189, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_190 },
    { "calm_026", 0u, g_line_text_191, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_192 },
    { "calm_027", 0u, g_line_text_193, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_194 },
    { "calm_028", 0u, g_line_text_195, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_196 },
    { "calm_029", 0u, g_line_text_197, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_198 },
    { "calm_030", 0u, g_line_text_199, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_200 },
    { "calm_031", 0u, g_line_text_201, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_202 },
    { "calm_032", 0u, g_line_text_203, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_204 },
    { "calm_033", 0u, g_line_text_205, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_206 },
    { "calm_034", 0u, g_line_text_207, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_208 },
    { "calm_035", 0u, g_line_text_209, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_210 },
    { "calm_036", 0u, g_line_text_211, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_212 },
    { "calm_037", 0u, g_line_text_213, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_214 },
    { "calm_038", 0u, g_line_text_215, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_216 },
    { "calm_039", 0u, g_line_text_217, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_218 },
    { "calm_040", 0u, g_line_text_219, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_220 },
    { "advice_001", 7u, g_line_text_221, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_222 },
    { "advice_002", 7u, g_line_text_223, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_224 },
    { "advice_003", 7u, g_line_text_225, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_226 },
    { "advice_004", 7u, g_line_text_227, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_228 },
    { "advice_005", 7u, g_line_text_229, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_230 },
    { "advice_006", 7u, g_line_text_231, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_232 },
    { "advice_007", 7u, g_line_text_233, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_234 },
    { "advice_008", 7u, g_line_text_235, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_236 },
    { "advice_009", 7u, g_line_text_237, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_238 },
    { "advice_010", 7u, g_line_text_239, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_240 },
    { "advice_011", 7u, g_line_text_241, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_242 },
    { "advice_012", 7u, g_line_text_243, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_244 },
    { "advice_013", 7u, g_line_text_245, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_246 },
    { "advice_014", 7u, g_line_text_247, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_248 },
    { "advice_015", 7u, g_line_text_249, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_250 },
    { "advice_016", 7u, g_line_text_251, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_252 },
    { "advice_017", 7u, g_line_text_253, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_254 },
    { "advice_018", 7u, g_line_text_255, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_256 },
    { "advice_019", 7u, g_line_text_257, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_258 },
    { "advice_020", 7u, g_line_text_259, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_260 },
    { "advice_021", 7u, g_line_text_261, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_262 },
    { "advice_022", 7u, g_line_text_263, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_264 },
    { "advice_023", 7u, g_line_text_265, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_266 },
    { "advice_024", 7u, g_line_text_267, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_268 },
    { "advice_025", 7u, g_line_text_269, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_270 },
    { "advice_026", 7u, g_line_text_271, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_272 },
    { "advice_027", 7u, g_line_text_273, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_274 },
    { "advice_028", 7u, g_line_text_275, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_276 },
    { "advice_029", 7u, g_line_text_277, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_278 },
    { "advice_030", 7u, g_line_text_279, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_280 },
    { "advice_031", 7u, g_line_text_281, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_282 },
    { "advice_032", 7u, g_line_text_283, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_284 },
    { "advice_033", 7u, g_line_text_285, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_286 },
    { "advice_034", 7u, g_line_text_287, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_288 },
    { "advice_035", 7u, g_line_text_289, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_290 },
    { "advice_036", 7u, g_line_text_291, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_292 },
    { "advice_037", 7u, g_line_text_293, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_294 },
    { "advice_038", 7u, g_line_text_295, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_296 },
    { "advice_039", 7u, g_line_text_297, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_298 },
    { "advice_040", 7u, g_line_text_299, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_300 },
    { "dc_001", 3u, g_line_text_301, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_302 },
    { "dc_002", 3u, g_line_text_303, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_304 },
    { "dc_003", 3u, g_line_text_305, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_306 },
    { "dc_004", 3u, g_line_text_307, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_308 },
    { "dc_005", 3u, g_line_text_309, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_310 },
    { "dc_006", 3u, g_line_text_311, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_312 },
    { "dc_007", 3u, g_line_text_313, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_314 },
    { "dc_008", 3u, g_line_text_315, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_316 },
    { "dc_009", 3u, g_line_text_317, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_318 },
    { "dc_010", 3u, g_line_text_319, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_320 },
    { "dc_011", 3u, g_line_text_321, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_322 },
    { "dc_012", 3u, g_line_text_323, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_324 },
    { "dc_013", 3u, g_line_text_325, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_326 },
    { "dc_014", 3u, g_line_text_327, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_328 },
    { "dc_015", 3u, g_line_text_329, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_330 },
    { "dc_016", 3u, g_line_text_331, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_332 },
    { "dc_017", 3u, g_line_text_333, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_334 },
    { "dc_018", 3u, g_line_text_335, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_336 },
    { "dc_019", 3u, g_line_text_337, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_338 },
    { "dc_020", 3u, g_line_text_339, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_340 },
    { "dc_021", 3u, g_line_text_341, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_342 },
    { "dc_022", 3u, g_line_text_343, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_344 },
    { "dr_001", 4u, g_line_text_345, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_346 },
    { "dr_002", 4u, g_line_text_347, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_348 },
    { "dr_003", 4u, g_line_text_349, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_350 },
    { "dr_004", 4u, g_line_text_351, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_352 },
    { "dr_005", 4u, g_line_text_353, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_354 },
    { "dr_006", 4u, g_line_text_355, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_356 },
    { "dr_007", 4u, g_line_text_357, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_358 },
    { "dr_008", 4u, g_line_text_359, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_360 },
    { "dr_009", 4u, g_line_text_361, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_362 },
    { "dr_010", 4u, g_line_text_363, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_364 },
    { "dr_011", 4u, g_line_text_365, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_366 },
    { "dr_012", 4u, g_line_text_367, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_368 },
    { "dr_013", 4u, g_line_text_369, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_370 },
    { "dr_014", 4u, g_line_text_371, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_372 },
    { "dr_015", 4u, g_line_text_373, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_374 },
    { "patriarch_001", 6u, g_line_text_375, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 2u, g_line_tags_376 },
    { "patriarch_002", 6u, g_line_text_377, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 2u, g_line_tags_378 },
    { "patriarch_003", 6u, g_line_text_379, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 2u, g_line_tags_380 },
    { "patriarch_004", 6u, g_line_text_381, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 2u, g_line_tags_382 },
    { "patriarch_005", 6u, g_line_text_383, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 2u, g_line_tags_384 },
    { "patriarch_006", 6u, g_line_text_385, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 2u, g_line_tags_386 },
    { "patriarch_007", 6u, g_line_text_387, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 2u, g_line_tags_388 },
    { "patriarch_008", 6u, g_line_text_389, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 2u, g_line_tags_390 },
    { "place_reactor_2", 5u, g_line_text_391, 3u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "reactor", NULL }, 2u, g_line_tags_392 },
    { "place_reactor_3", 5u, g_line_text_393, 2u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "reactor", NULL }, 2u, g_line_tags_394 },
    { "place_reactor_4", 5u, g_line_text_395, 2u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "reactor", NULL }, 2u, g_line_tags_396 },
    { "place_hive_2", 5u, g_line_text_397, 3u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "hive", NULL }, 2u, g_line_tags_398 },
    { "place_hive_3", 5u, g_line_text_399, 3u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "hive", NULL }, 2u, g_line_tags_400 },
    { "place_hive_4", 5u, g_line_text_401, 3u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "hive", NULL }, 2u, g_line_tags_402 },
    { "place_cathedral_2", 5u, g_line_text_403, 2u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "cathedral", NULL }, 2u, g_line_tags_404 },
    { "place_cathedral_3", 5u, g_line_text_405, 3u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "cathedral", NULL }, 2u, g_line_tags_406 },
    { "place_cathedral_4", 5u, g_line_text_407, 2u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "cathedral", NULL }, 2u, g_line_tags_408 },
    { "place_flooded_2", 5u, g_line_text_409, 3u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "flooded", NULL }, 2u, g_line_tags_410 },
    { "place_flooded_3", 5u, g_line_text_411, 2u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "flooded", NULL }, 2u, g_line_tags_412 },
    { "place_flooded_4", 5u, g_line_text_413, 2u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "flooded", NULL }, 2u, g_line_tags_414 },
    { "place_bridge_2", 5u, g_line_text_415, 3u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "bridge", NULL }, 2u, g_line_tags_416 },
    { "place_bridge_3", 5u, g_line_text_417, 2u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "bridge", NULL }, 2u, g_line_tags_418 },
    { "place_bridge_4", 5u, g_line_text_419, 3u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "bridge", NULL }, 2u, g_line_tags_420 },
    { "place_warp_2", 5u, g_line_text_421, 3u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "warp", NULL }, 2u, g_line_tags_422 },
    { "place_warp_3", 5u, g_line_text_423, 2u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "warp", NULL }, 2u, g_line_tags_424 },
    { "place_warp_4", 5u, g_line_text_425, 2u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "warp", NULL }, 2u, g_line_tags_426 },
    { "scout_1", 9u, g_line_text_427, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 0, 0u, NULL, NULL }, 1u, g_line_tags_428 },
    { "scout_2", 9u, g_line_text_429, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 0, 0u, NULL, NULL }, 1u, g_line_tags_430 },
    { "scout_3", 9u, g_line_text_431, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 0, 0u, NULL, NULL }, 1u, g_line_tags_432 },
    { "scout_4", 9u, g_line_text_433, 3u, NULL, { 16u, 0u, 0u, 0u, 0u, 0, 0u, NULL, NULL }, 1u, g_line_tags_434 },
    { "scout_5", 9u, g_line_text_435, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 0, 0u, NULL, NULL }, 1u, g_line_tags_436 },
    { "scout_6", 9u, g_line_text_437, 3u, NULL, { 16u, 0u, 0u, 0u, 0u, 0, 0u, NULL, NULL }, 1u, g_line_tags_438 },
    { "tactical_1", 12u, g_line_text_439, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 3, 0u, NULL, NULL }, 1u, g_line_tags_440 },
    { "tactical_2", 12u, g_line_text_441, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 3, 0u, NULL, NULL }, 1u, g_line_tags_442 },
    { "tactical_3", 12u, g_line_text_443, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 3, 0u, NULL, NULL }, 1u, g_line_tags_444 },
    { "tactical_4", 12u, g_line_text_445, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 3, 0u, NULL, NULL }, 1u, g_line_tags_446 },
    { "tactical_5", 12u, g_line_text_447, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 3, 0u, NULL, NULL }, 1u, g_line_tags_448 },
    { "tactical_6", 12u, g_line_text_449, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 3, 0u, NULL, NULL }, 1u, g_line_tags_450 },
    { "terminator_1", 14u, g_line_text_451, 3u, NULL, { 16u, 0u, 0u, 0u, 0u, 5, 0u, NULL, NULL }, 1u, g_line_tags_452 },
    { "terminator_2", 14u, g_line_text_453, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 5, 0u, NULL, NULL }, 1u, g_line_tags_454 },
    { "terminator_3", 14u, g_line_text_455, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 5, 0u, NULL, NULL }, 1u, g_line_tags_456 },
    { "terminator_4", 14u, g_line_text_457, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 5, 0u, NULL, NULL }, 1u, g_line_tags_458 },
    { "terminator_5", 14u, g_line_text_459, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 5, 0u, NULL, NULL }, 1u, g_line_tags_460 },
    { "terminator_6", 14u, g_line_text_461, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 5, 0u, NULL, NULL }, 1u, g_line_tags_462 },
    { "guard_1", 15u, g_line_text_463, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 6, 0u, NULL, NULL }, 1u, g_line_tags_464 },
    { "guard_2", 15u, g_line_text_465, 3u, NULL, { 16u, 0u, 0u, 0u, 0u, 6, 0u, NULL, NULL }, 1u, g_line_tags_466 },
    { "guard_3", 15u, g_line_text_467, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 6, 0u, NULL, NULL }, 1u, g_line_tags_468 },
    { "guard_4", 15u, g_line_text_469, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 6, 0u, NULL, NULL }, 1u, g_line_tags_470 },
    { "guard_5", 15u, g_line_text_471, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 6, 0u, NULL, NULL }, 1u, g_line_tags_472 },
    { "guard_6", 15u, g_line_text_473, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 6, 0u, NULL, NULL }, 1u, g_line_tags_474 },
    { "chron_001", 8u, g_line_text_475, 3u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_476 },
    { "chron_002", 8u, g_line_text_477, 3u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_478 },
    { "chron_003", 8u, g_line_text_479, 3u, NULL, { 1u, 60u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_480 },
    { "chron_004", 8u, g_line_text_481, 3u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_482 },
    { "chron_005", 8u, g_line_text_483, 3u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_484 },
    { "chron_006", 8u, g_line_text_485, 3u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_486 },
    { "chron_007", 8u, g_line_text_487, 3u, NULL, { 1u, 75u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_488 },
    { "chron_008", 8u, g_line_text_489, 3u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_490 },
    { "chron_009", 8u, g_line_text_491, 3u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_492 },
    { "chron_010", 8u, g_line_text_493, 3u, NULL, { 16u, 0u, 0u, 0u, 0u, 6, 0u, NULL, NULL }, 1u, g_line_tags_494 },
    { "chron_011", 8u, g_line_text_495, 3u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_496 },
    { "chron_012", 8u, g_line_text_497, 3u, NULL, { 4u, 0u, 0u, 70u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_498 },
    { "chron_013", 8u, g_line_text_499, 3u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "bridge", NULL }, 1u, g_line_tags_500 },
    { "chron_014", 8u, g_line_text_501, 3u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_502 },
    { "chron_015", 8u, g_line_text_503, 3u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_504 },
    { "chron_016", 8u, g_line_text_505, 3u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_506 },
    { "chron_017", 8u, g_line_text_507, 4u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "hive", NULL }, 1u, g_line_tags_508 },
    { "chron_018", 8u, g_line_text_509, 3u, NULL, { 16u, 0u, 0u, 0u, 0u, 0, 0u, NULL, NULL }, 1u, g_line_tags_510 },
    { "chron_019", 8u, g_line_text_511, 3u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "cathedral", NULL }, 1u, g_line_tags_512 },
    { "chron_020", 8u, g_line_text_513, 3u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "flooded", NULL }, 1u, g_line_tags_514 },
    { "chron_021", 8u, g_line_text_515, 3u, NULL, { 64u, 0u, 0u, 0u, 0u, -1, 0u, "warp", NULL }, 1u, g_line_tags_516 },
    { "chron_022", 8u, g_line_text_517, 3u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_518 },
    { "chron_023", 8u, g_line_text_519, 3u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_520 },
    { "chron_024", 8u, g_line_text_521, 3u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_522 },
    { "thirst_001", 1u, g_line_text_523, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_524 },
    { "thirst_002", 1u, g_line_text_525, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_526 },
    { "thirst_003", 1u, g_line_text_527, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_528 },
    { "thirst_004", 1u, g_line_text_529, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_530 },
    { "thirst_005", 1u, g_line_text_531, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_532 },
    { "thirst_006", 1u, g_line_text_533, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_534 },
    { "thirst_007", 1u, g_line_text_535, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_536 },
    { "thirst_008", 1u, g_line_text_537, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_538 },
    { "thirst_009", 1u, g_line_text_539, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_540 },
    { "thirst_010", 1u, g_line_text_541, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_542 },
    { "thirst_011", 1u, g_line_text_543, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_544 },
    { "thirst_012", 1u, g_line_text_545, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_546 },
    { "thirst_013", 1u, g_line_text_547, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_548 },
    { "thirst_014", 1u, g_line_text_549, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_550 },
    { "thirst_015", 1u, g_line_text_551, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_552 },
    { "thirst_016", 1u, g_line_text_553, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_554 },
    { "thirst_017", 1u, g_line_text_555, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_556 },
    { "thirst_018", 1u, g_line_text_557, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_558 },
    { "thirst_019", 1u, g_line_text_559, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_560 },
    { "thirst_020", 1u, g_line_text_561, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_562 },
    { "thirst_021", 1u, g_line_text_563, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_564 },
    { "thirst_022", 1u, g_line_text_565, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_566 },
    { "thirst_023", 1u, g_line_text_567, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_568 },
    { "thirst_024", 1u, g_line_text_569, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_570 },
    { "thirst_025", 1u, g_line_text_571, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_572 },
    { "thirst_026", 1u, g_line_text_573, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_574 },
    { "thirst_027", 1u, g_line_text_575, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_576 },
    { "thirst_028", 1u, g_line_text_577, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_578 },
    { "thirst_029", 1u, g_line_text_579, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_580 },
    { "thirst_030", 1u, g_line_text_581, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_582 },
    { "thirst_031", 1u, g_line_text_583, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_584 },
    { "thirst_032", 1u, g_line_text_585, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_586 },
    { "thirst_033", 1u, g_line_text_587, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_588 },
    { "thirst_034", 1u, g_line_text_589, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_590 },
    { "thirst_035", 1u, g_line_text_591, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_592 },
    { "thirst_036", 1u, g_line_text_593, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_594 },
    { "thirst_037", 1u, g_line_text_595, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_596 },
    { "thirst_038", 1u, g_line_text_597, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_598 },
    { "thirst_039", 1u, g_line_text_599, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_600 },
    { "thirst_040", 1u, g_line_text_601, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_602 },
    { "rage_001", 2u, g_line_text_603, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_604 },
    { "rage_002", 2u, g_line_text_605, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_606 },
    { "rage_003", 2u, g_line_text_607, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_608 },
    { "rage_004", 2u, g_line_text_609, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_610 },
    { "rage_005", 2u, g_line_text_611, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_612 },
    { "rage_006", 2u, g_line_text_613, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_614 },
    { "rage_007", 2u, g_line_text_615, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_616 },
    { "rage_008", 2u, g_line_text_617, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_618 },
    { "rage_009", 2u, g_line_text_619, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_620 },
    { "rage_010", 2u, g_line_text_621, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_622 },
    { "rage_011", 2u, g_line_text_623, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_624 },
    { "rage_012", 2u, g_line_text_625, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_626 },
    { "rage_013", 2u, g_line_text_627, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_628 },
    { "rage_014", 2u, g_line_text_629, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_630 },
    { "rage_015", 2u, g_line_text_631, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_632 },
    { "rage_016", 2u, g_line_text_633, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_634 },
    { "rage_017", 2u, g_line_text_635, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_636 },
    { "rage_018", 2u, g_line_text_637, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_638 },
    { "rage_019", 2u, g_line_text_639, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_640 },
    { "rage_020", 2u, g_line_text_641, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_642 },
    { "rage_021", 2u, g_line_text_643, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_644 },
    { "rage_022", 2u, g_line_text_645, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_646 },
    { "rage_023", 2u, g_line_text_647, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_648 },
    { "rage_024", 2u, g_line_text_649, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_650 },
    { "rage_025", 2u, g_line_text_651, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_652 },
    { "rage_026", 2u, g_line_text_653, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_654 },
    { "rage_027", 2u, g_line_text_655, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_656 },
    { "rage_028", 2u, g_line_text_657, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_658 },
    { "rage_029", 2u, g_line_text_659, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_660 },
    { "rage_030", 2u, g_line_text_661, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_662 },
    { "rage_031", 2u, g_line_text_663, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_664 },
    { "rage_032", 2u, g_line_text_665, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_666 },
    { "rage_033", 2u, g_line_text_667, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_668 },
    { "rage_034", 2u, g_line_text_669, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_670 },
    { "rage_035", 2u, g_line_text_671, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_672 },
    { "rage_036", 2u, g_line_text_673, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_674 },
    { "rage_037", 2u, g_line_text_675, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_676 },
    { "rage_038", 2u, g_line_text_677, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_678 },
    { "rage_039", 2u, g_line_text_679, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_680 },
    { "rage_040", 2u, g_line_text_681, 2u, NULL, { 0u, 0u, 0u, 0u, 0u, -1, 0u, NULL, NULL }, 1u, g_line_tags_682 },
    { "devastator_1", 10u, g_line_text_683, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 1, 0u, NULL, NULL }, 0u, NULL },
    { "devastator_2", 10u, g_line_text_684, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 1, 0u, NULL, NULL }, 0u, NULL },
    { "devastator_3", 10u, g_line_text_685, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 1, 0u, NULL, NULL }, 0u, NULL },
    { "devastator_4", 10u, g_line_text_686, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 1, 0u, NULL, NULL }, 0u, NULL },
    { "devastator_5", 10u, g_line_text_687, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 1, 0u, NULL, NULL }, 0u, NULL },
    { "devastator_6", 10u, g_line_text_688, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 1, 0u, NULL, NULL }, 0u, NULL },
    { "stormtrooper_1", 11u, g_line_text_689, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 2, 0u, NULL, NULL }, 0u, NULL },
    { "stormtrooper_2", 11u, g_line_text_690, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 2, 0u, NULL, NULL }, 0u, NULL },
    { "stormtrooper_3", 11u, g_line_text_691, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 2, 0u, NULL, NULL }, 0u, NULL },
    { "stormtrooper_4", 11u, g_line_text_692, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 2, 0u, NULL, NULL }, 0u, NULL },
    { "stormtrooper_5", 11u, g_line_text_693, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 2, 0u, NULL, NULL }, 0u, NULL },
    { "stormtrooper_6", 11u, g_line_text_694, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 2, 0u, NULL, NULL }, 0u, NULL },
    { "sergeant_1", 13u, g_line_text_695, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 4, 0u, NULL, NULL }, 0u, NULL },
    { "sergeant_2", 13u, g_line_text_696, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 4, 0u, NULL, NULL }, 0u, NULL },
    { "sergeant_3", 13u, g_line_text_697, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 4, 0u, NULL, NULL }, 0u, NULL },
    { "sergeant_4", 13u, g_line_text_698, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 4, 0u, NULL, NULL }, 0u, NULL },
    { "sergeant_5", 13u, g_line_text_699, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 4, 0u, NULL, NULL }, 0u, NULL },
    { "sergeant_6", 13u, g_line_text_700, 2u, NULL, { 16u, 0u, 0u, 0u, 0u, 4, 0u, NULL, NULL }, 0u, NULL }
};

static const wah_content_index g_wch_index = {
    WAH_CONTENT_SCHEMA_VERSION,
    WCH_NAMES_COUNT,
    WCH_RANKS_COUNT,
    WCH_PLACES_COUNT,
    WCH_ENEMIES_COUNT,
    WCH_RELICS_COUNT,
    WCH_ACHIEVEMENTS_COUNT,
    WCH_DAY_ORDERS_COUNT,
    WCH_LINES_COUNT,
};

const wah_content_index *wah_content_get(void)
{
    return &g_wch_index;
}

