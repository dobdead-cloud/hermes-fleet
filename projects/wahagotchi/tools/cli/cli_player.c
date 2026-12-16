#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "combat.h"
#include "core.h"
#include "game.h"
#include "progression.h"
#include "save.h"
#include "tick.h"

static void print_status(const wah_game *g)
{
    const wah_fighter *f = &g->fighter;
    int i;

    printf("День %u, тик %llu | состояние: %s\n", (unsigned)g->day,
           (unsigned long long)g->tick, fsm_state_name(g->state));
    printf("Боец: %s [%s], ступень %u", f->name, wah_skin_name(f->skin),
           (unsigned)f->career_stage);
    if (f->flag_black_rage) {
        printf(", РОТА СМЕРТИ");
    } else if (f->flag_black_rage == 0) {
        printf(", не в Роте Смерти");
    }
    if (f->branch == WAH_BRANCH_STORMTROOPER) {
        printf(", ветка: Штурмовик");
    } else if (f->branch == WAH_BRANCH_TERMINATOR) {
        printf(", ветка: Терминатор");
    }
    if (f->dreadnought == WAH_DREAD_FURIOSO) {
        printf(", Дредноут Фуриозо");
    } else if (f->dreadnought == WAH_DREAD_LIBRARIAN) {
        printf(", Библиарий-дредноут");
    }
    printf("\n");
    printf("Статы: Сила %u Ловкость %u Воля %u Выносливость %u | XP %u\n",
           (unsigned)f->stats.strength, (unsigned)f->stats.agility, (unsigned)f->stats.will,
           (unsigned)f->stats.endurance, (unsigned)f->xp);
    printf("Уход: Сытость %u Энергия %u Снаряжение %u Традиция %u\n",
           (unsigned)f->care.satiety, (unsigned)f->care.energy,
           (unsigned)f->care.equipment, (unsigned)f->care.tradition);
    printf("Изъян: Жажда %u Ярость %u\n", (unsigned)f->curse.thirst,
           (unsigned)f->curse.rage);
    printf("Реквизиция: %d, геносемя: %u, реликвий: %u, травм: %u, вылазок: %u\n",
           (int)f->requisition, (unsigned)f->gene_seed, (unsigned)f->relic_count,
           (unsigned)f->injury_count, (unsigned)f->missions);
    for (i = 0; i < (int)f->injury_count && i < WAH_MAX_INJURIES; i++) {
        printf("  травма: %s (%s)\n", wah_injury_name(f->injuries[i].kind),
               f->injuries[i].severity == WAH_SEVERITY_HEAVY ? "тяжёлая" : "лёгкая");
    }
    printf("Приказ дня: ");
    if (g->day_order_id < WAH_DAY_ORDERS_COUNT && g->order_day == g->day) {
        printf("%s\n", events_order_name(g->day_order_id));
    } else if (g->order_pending) {
        printf("не выдан (order offer / order pick N)\n");
    } else {
        printf("нет\n");
    }
    if (g->mission.status == WAH_MISSION_ACTIVE) {
        printf("Зачистка: %s, %s, %.1f/%.1f мин | блипы: %u (дозор %u, пропуск %u, "
               "засад %u) | окно %u мс\n",
               combat_sector_name(g->mission.sector),
               combat_equipment_name(g->mission.equipment),
               (double)g->mission.elapsed_ms / 60000.0,
               (double)g->mission.duration_ms / 60000.0, (unsigned)g->mission.blips_spawned,
               (unsigned)g->mission.blips_dodged, (unsigned)g->mission.blips_missed,
               (unsigned)g->mission.ambushes, (unsigned)g->mission.blip_window_ms);
        if (g->mission.blip_active) {
            printf("  АКТИВНЫЙ БЛИП: %s, возраст %u мс\n",
                   radar_blip_kind_name(g->mission.blip_kind),
                   (unsigned)(g->mission.elapsed_ms - g->mission.blip_born_ms));
        }
    } else if (g->mission.status == WAH_MISSION_DONE ||
               g->mission.status == WAH_MISSION_RETREAT) {
        printf("Последняя зачистка: %s | XP +%u, реквизиция %+d, находок %u\n",
               g->mission.status == WAH_MISSION_RETREAT ? "отступление" : "завершена",
               (unsigned)g->mission.xp_gained, (int)g->mission.req_gained,
               (unsigned)g->mission.finds_gained);
    }
    if (g->memorial_count > 0u) {
        printf("Мемориал: %u записей | хроника: %u записей\n", (unsigned)g->memorial_count,
               (unsigned)g->chronicle_count);
    }
    if (g->urgent_active) {
        printf("Срочная операция: %s, до тика %u\n", events_urgent_name(g->urgent_kind),
               (unsigned)g->urgent_deadline_tick);
    }
}

static void print_help(void)
{
    printf("Команды:\n"
           "  status | tick <мин> | sleep | wake\n"
           "  order offer | order pick <0..2>\n"
           "  feed | heal | art | cup | train <0..3> | branch <storm|term>\n"
           "  mission <0..5> <0..2> <5|15|45> | advance <сек> | dozor | retreat | ack\n"
           "  boss <0|1> | rubicon <0|1> | successor <0..3>\n"
           "  menu | menu next | menu prev | menu back\n"
           "  save <файл> | load <файл> | help | quit\n");
}

static void print_menu(const wah_game *g)
{
    uint8_t count = fsm_menu_visible_count(g);
    uint8_t i;

    printf("Меню (курсор %u/%u):\n", (unsigned)(g->menu_cursor + 1u), (unsigned)count);
    for (i = 0; i < count; i++) {
        uint8_t item = fsm_menu_item_at(g, i);
        printf("%c %u. %s\n", (i == g->menu_cursor) ? '>' : ' ', (unsigned)i,
               fsm_menu_item_name(item));
    }
}

int main(int argc, char **argv)
{
    wah_game g;
    uint64_t seed = 20261216u;
    char line[256];
    uint8_t skin = WAH_SKIN_BLOOD_ANGELS;

    if (argc > 1 && strcmp(argv[1], "--help") == 0) {
        printf("CLI-плеер ядра «Вахагочи» (этап 1). Запуск: %s [--seed N]\n", argv[0]);
        printf("Ввод с stdin, команды — help.\n");
        return 0;
    }
    if (argc > 2 && strcmp(argv[1], "--seed") == 0) {
        seed = (uint64_t)strtoull(argv[2], NULL, 10);
    }
    game_init(&g, seed, skin);
    printf("Вахагочи — текстовый CLI (ядро %s). Команды: help\n", wah_core_version());
    for (;;) {
        size_t len;
        char cmd[64];
        printf("> ");
        fflush(stdout);
        if (fgets(line, sizeof(line), stdin) == NULL) {
            break;
        }
        len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }
        if (len == 0) {
            continue;
        }
        if (sscanf(line, "%63s", cmd) != 1) {
            continue;
        }
        if (strcmp(cmd, "quit") == 0 || strcmp(cmd, "exit") == 0) {
            break;
        } else if (strcmp(cmd, "help") == 0) {
            print_help();
        } else if (strcmp(cmd, "status") == 0) {
            print_status(&g);
        } else if (strcmp(cmd, "tick") == 0) {
            int n = 0;
            if (sscanf(line, "%*s %d", &n) == 1 && n > 0) {
                tick_advance(&g, (uint32_t)n);
                printf("Прошло минут: %d\n", n);
            } else {
                printf("tick <мин>\n");
            }
        } else if (strcmp(cmd, "sleep") == 0) {
            fsm_sleep(&g);
            printf("Состояние: %s\n", fsm_state_name(g.state));
        } else if (strcmp(cmd, "wake") == 0) {
            fsm_wake(&g);
            printf("Состояние: %s\n", fsm_state_name(g.state));
        } else if (strcmp(cmd, "order") == 0) {
            char sub[32] = "";
            int n = 0;
            if (sscanf(line, "%*s %31s %d", sub, &n) >= 1) {
                if (strcmp(sub, "offer") == 0) {
                    events_offer_day_orders(&g);
                    printf("Приказы дня: 0) %s | 1) %s | 2) %s\n",
                           events_order_name(g.order_offer[0]),
                           events_order_name(g.order_offer[1]),
                           events_order_name(g.order_offer[2]));
                } else if (strcmp(sub, "pick") == 0) {
                    if (events_choose_day_order(&g, (uint8_t)n) == 0) {
                        printf("Выбран приказ: %s\n", events_order_name(g.day_order_id));
                        if (g.state == ST_ORDER) {
                            fsm_to_main(&g);
                        }
                    } else {
                        printf("Неверный выбор\n");
                    }
                } else {
                    printf("order offer | order pick <0..2>\n");
                }
            } else {
                printf("order offer | order pick <0..2>\n");
            }
        } else if (strcmp(cmd, "feed") == 0) {
            int rc = game_action_feed(&g);
            printf("%s\n", rc == 0 ? "Накормлен." : (rc == -2 ? "Рота Смерти не слушается." : "Мало реквизиции."));
        } else if (strcmp(cmd, "heal") == 0) {
            int rc = game_action_heal(&g);
            printf("%s\n", rc == 0 ? "Апотекарий отработал." : (rc == -2 ? "Рота Смерти: лечить нельзя." : "Мало реквизиции."));
        } else if (strcmp(cmd, "art") == 0) {
            int rc = game_action_art(&g);
            printf("%s\n", rc == 0 ? "Искусство успокаивает." : "Рота Смерти: Искусство недоступно.");
        } else if (strcmp(cmd, "cup") == 0) {
            int rc = game_action_chalice(&g);
            printf("%s\n", rc == 0 ? "Ритуал Красной чаши завершён." : "Рота Смерти: чаша недоступна.");
        } else if (strcmp(cmd, "train") == 0) {
            int stat = -1;
            if (sscanf(line, "%*s %d", &stat) == 1 && stat >= 0 && stat < WAH_STAT_COUNT) {
                int rc = game_action_train(&g, (uint8_t)stat);
                printf("%s\n", rc == 0 ? "Тренировка завершена." : (rc == -2 ? "Рота Смерти: тренировка недоступна." : "Не хватает Энергии."));
            } else {
                printf("train <0..3>: 0 Сила, 1 Ловкость, 2 Воля, 3 Выносливость\n");
            }
        } else if (strcmp(cmd, "branch") == 0) {
            char b[16] = "";
            if (sscanf(line, "%*s %15s", b) == 1) {
                uint8_t br = (strcmp(b, "term") == 0) ? WAH_BRANCH_TERMINATOR
                                                       : WAH_BRANCH_STORMTROOPER;
                int rc = progression_choose_branch(&g, br);
                printf("%s\n", rc == 0 ? "Ветка выбрана." : "Ветка пока недоступна (нужно 300 XP и 2-я ступень).");
            }
        } else if (strcmp(cmd, "mission") == 0) {
            int sec = 0;
            int eq = 0;
            int dur = 0;
            if (sscanf(line, "%*s %d %d %d", &sec, &eq, &dur) == 3) {
                fsm_enter_mission_brief(&g, (uint8_t)sec, (uint8_t)eq, (uint8_t)dur);
                if (g.state != ST_MISSION_BRIEF) {
                    printf("Неверные параметры (отсек 0..5, снаряжение 0..2, длительность 5/15/45).\n");
                } else if (fsm_launch_mission(&g) == 0) {
                    printf("Зачистка началась: %s / %s / %d мин. Ждём блипов; advance <сек>, dozor, retreat.\n",
                           combat_sector_name((uint8_t)sec), combat_equipment_name((uint8_t)eq),
                           dur);
                }
            } else {
                printf("mission <отсек 0..5> <снаряжение 0..2> <5|15|45>\n");
            }
        } else if (strcmp(cmd, "advance") == 0) {
            int sec = 0;
            if (sscanf(line, "%*s %d", &sec) == 1 && sec > 0) {
                if (g.state == ST_AMBUSH) {
                    printf("Сначала ack (засада).\n");
                } else if (g.state != ST_RADAR || g.mission.status != WAH_MISSION_ACTIVE) {
                    printf("Нет активной зачистки.\n");
                } else {
                    fsm_radar_advance(&g, (uint32_t)sec * 1000u);
                    printf("Время зачистки: %.1f/%.1f мин, состояние: %s\n",
                           (double)g.mission.elapsed_ms / 60000.0,
                           (double)g.mission.duration_ms / 60000.0,
                           fsm_state_name(g.state));
                    if (g.state == ST_AMBUSH) {
                        printf("ЗАСАДА! ack.\n");
                    }
                }
            } else {
                printf("advance <сек>\n");
            }
        } else if (strcmp(cmd, "dozor") == 0) {
            int rc = fsm_radar_dozor(&g);
            if (rc == 1) {
                printf("ДОЗОР: блип пойман (+опыт, +реквизиция).\n");
            } else if (rc == 0) {
                printf("Пустой дозор (без штрафа).\n");
            } else {
                printf("Нет активной зачистки.\n");
            }
        } else if (strcmp(cmd, "retreat") == 0) {
            if (g.state == ST_RADAR || g.state == ST_AMBUSH) {
                fsm_radar_retreat(&g);
                printf("Отступление. Штраф реквизицией. Состояние: %s\n",
                       fsm_state_name(g.state));
            } else {
                printf("Нет активной зачистки.\n");
            }
        } else if (strcmp(cmd, "ack") == 0) {
            if (g.state == ST_AMBUSH) {
                fsm_ambush_ack(&g);
                printf("Состояние: %s\n", fsm_state_name(g.state));
            } else if (g.state == ST_RESULT) {
                fsm_result_ack(&g);
                printf("Состояние: %s\n", fsm_state_name(g.state));
            } else if (g.state == ST_DEATH) {
                fsm_death_ack(&g);
                printf("Состояние: %s (successor <скин>)\n", fsm_state_name(g.state));
            } else if (g.state == ST_RUBICON) {
                printf("Нужно решение Рубикона: rubicon 0 (Примарис) или 1 (саркофаг).\n");
            } else {
                printf("Нечего подтверждать (состояние %s).\n", fsm_state_name(g.state));
            }
        } else if (strcmp(cmd, "boss") == 0) {
            int id = 0;
            wah_boss_result out;
            if (sscanf(line, "%*s %d", &id) == 1) {
                if (id < 0 || id > 1) {
                    id = 0;
                }
                combat_boss_fight(&g, (uint8_t)id, &out);
                printf("Бой с %s: %u ходов, урон %u, %s%s. Состояние: %s\n",
                       combat_boss_name((uint8_t)id), (unsigned)out.turns,
                       (unsigned)out.damage_dealt, out.win ? "победа" : "поражение",
                       out.died ? ", гибель" : (out.win ? "" : ", травма"),
                       fsm_state_name(g.state));
            } else {
                printf("boss <0|1>\n");
            }
        } else if (strcmp(cmd, "rubicon") == 0) {
            int ch = 0;
            if (sscanf(line, "%*s %d", &ch) == 1) {
                int out;
                if (g.state != ST_RUBICON && !g.fighter.pending_rubicon) {
                    printf("Рубикон не требуется.\n");
                } else {
                    g.state = ST_RUBICON;
                    out = progression_resolve_rubicon(&g, (uint8_t)ch);
                    if (out == WAH_RUBICON_PRIMARIS) {
                        printf("Рубикон пройден: Примарис.\n");
                    } else if (out == WAH_RUBICON_DREADNOUGHT) {
                        printf("Рубикон: саркофаг (%s).\n",
                               g.fighter.dreadnought == WAH_DREAD_LIBRARIAN
                                   ? "Библиарий-дредноут"
                                   : "Дредноут Фуриозо");
                    } else if (out == WAH_RUBICON_DEATH) {
                        printf("Рубикон: гибель.\n");
                    } else {
                        printf("Неверный выбор.\n");
                    }
                    printf("Состояние: %s\n", fsm_state_name(g.state));
                }
            } else {
                printf("rubicon <0|1>\n");
            }
        } else if (strcmp(cmd, "successor") == 0) {
            int sk = 0;
            if (sscanf(line, "%*s %d", &sk) == 1 && sk >= 0 && sk < WAH_SKIN_COUNT) {
                if (g.state == ST_DEATH) {
                    fsm_death_ack(&g);
                }
                if (g.state == ST_MEMORIAL) {
                    fsm_memorial_successor(&g);
                }
                if (g.state == ST_NEW_RECRUIT) {
                    fsm_confirm_recruit(&g, (uint8_t)sk);
                    printf("Новый боец: %s [%s]\n", g.fighter.name, wah_skin_name(g.fighter.skin));
                } else {
                    printf("Наследник сейчас не требуется (состояние %s).\n",
                           fsm_state_name(g.state));
                }
            } else {
                printf("successor <0..3>\n");
            }
        } else if (strcmp(cmd, "menu") == 0) {
            char sub[16] = "";
            if (sscanf(line, "%*s %15s", sub) == 1) {
                if (strcmp(sub, "next") == 0) {
                    (void)fsm_menu_move(&g, 1);
                    print_menu(&g);
                } else if (strcmp(sub, "prev") == 0) {
                    (void)fsm_menu_move(&g, -1);
                    print_menu(&g);
                } else if (strcmp(sub, "back") == 0) {
                    if (g.state == ST_MENU) {
                        g.state = ST_MAIN;
                    }
                    printf("Состояние: %s\n", fsm_state_name(g.state));
                } else {
                    printf("menu | menu next | menu prev | menu back\n");
                }
            } else {
                fsm_open_menu(&g);
                if (g.state == ST_MENU) {
                    print_menu(&g);
                } else {
                    printf("Меню недоступно (состояние %s).\n", fsm_state_name(g.state));
                }
            }
        } else if (strcmp(cmd, "save") == 0) {
            char path[200] = "";
            uint8_t buf[WAH_SAVE_BLOB_MAX];
            size_t sz;
            FILE *fp;
            if (sscanf(line, "%*s %199s", path) == 1) {
                sz = save_serialize(&g, buf, sizeof(buf));
                fp = (sz > 0u) ? fopen(path, "wb") : NULL;
                if (fp == NULL) {
                    printf("Не удалось сохранить.\n");
                } else {
                    size_t wr = fwrite(buf, 1u, sz, fp);
                    fclose(fp);
                    printf("Сохранено %u байт (записано %u)\n", (unsigned)sz, (unsigned)wr);
                }
            } else {
                printf("save <файл>\n");
            }
        } else if (strcmp(cmd, "load") == 0) {
            char path[200] = "";
            uint8_t buf[WAH_SAVE_BLOB_MAX + 1];
            size_t rd;
            FILE *fp;
            int rc;
            if (sscanf(line, "%*s %199s", path) == 1) {
                fp = fopen(path, "rb");
                if (fp == NULL) {
                    printf("Файл не открыт.\n");
                } else {
                    rd = fread(buf, 1u, sizeof(buf), fp);
                    fclose(fp);
                    rc = save_deserialize(&g, buf, rd);
                    if (rc == 0) {
                        printf("Загружено (%u байт), состояние: %s\n", (unsigned)rd,
                               fsm_state_name(g.state));
                    } else {
                        printf("Ошибка загрузки: %d\n", rc);
                    }
                }
            } else {
                printf("load <файл>\n");
            }
        } else {
            printf("Неизвестная команда: %s (help)\n", cmd);
        }
    }
    return 0;
}
