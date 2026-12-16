#include "model.h"

#include <stdio.h>
#include <string.h>

static const char *const WAH_NAMES[] = {
    "Кассий", "Дориан", "Рафен", "Марло", "Тарвин", "Ивар",
    "Севаст", "Корв", "Гален", "Орен", "Тилон", "Варн",
    "Эйдан", "Рейн", "Сорн", "Кейл", "Бран", "Дариус",
    "Феликс", "Орлан", "Герон", "Марек", "Тиберий", "Ансель"
};

static const char *const WAH_EPITHETS[] = {
    "Пепел", "Заря", "Клинок", "Тишина", "Страж", "Кремень", "Завет", "Витязь"
};

void wah_generate_name(char out[WAH_NAME_MAX], wah_rng *rng)
{
    uint32_t name_idx;
    uint32_t ep_idx;
    int add_epithet;

    if (out == NULL) {
        return;
    }
    name_idx = wah_rng_bounded(rng, (uint32_t)(sizeof(WAH_NAMES) / sizeof(WAH_NAMES[0])));
    add_epithet = (int)(wah_rng_bounded(rng, 100) < 45);
    if (add_epithet) {
        ep_idx = wah_rng_bounded(rng, (uint32_t)(sizeof(WAH_EPITHETS) / sizeof(WAH_EPITHETS[0])));
        snprintf(out, WAH_NAME_MAX, "%s %s", WAH_NAMES[name_idx], WAH_EPITHETS[ep_idx]);
    } else {
        snprintf(out, WAH_NAME_MAX, "%s", WAH_NAMES[name_idx]);
    }
}

static uint8_t clamp_stat(int v)
{
    if (v < 0) {
        return 0;
    }
    if (v > WAH_STAT_MAX) {
        return (uint8_t)WAH_STAT_MAX;
    }
    return (uint8_t)v;
}

void wah_model_apply_skin(wah_fighter *f)
{
    if (f == NULL) {
        return;
    }
    switch (f->skin) {
    case WAH_SKIN_FLESH_TEARERS:
        f->stats.strength = clamp_stat((int)f->stats.strength + 5);
        f->stats.will = clamp_stat((int)f->stats.will - 5);
        break;
    case WAH_SKIN_ANGELS_VERMILLION:
        f->stats.will = clamp_stat((int)f->stats.will + 5);
        f->stats.endurance = clamp_stat((int)f->stats.endurance - 5);
        break;
    case WAH_SKIN_LAMENTERS:
        f->stats.endurance = clamp_stat((int)f->stats.endurance + 5);
        f->stats.agility = clamp_stat((int)f->stats.agility - 5);
        break;
    case WAH_SKIN_BLOOD_ANGELS:
    default:
        break;
    }
}

void wah_fighter_init(wah_fighter *f, uint8_t skin, wah_rng *rng)
{
    if (f == NULL) {
        return;
    }
    memset(f, 0, sizeof(*f));
    f->skin = (skin < WAH_SKIN_COUNT) ? skin : WAH_SKIN_BLOOD_ANGELS;
    f->care.satiety = 70;
    f->care.energy = 75;
    f->care.equipment = 65;
    f->care.tradition = 50;
    f->stats.strength = 30;
    f->stats.agility = 30;
    f->stats.will = 30;
    f->stats.endurance = 30;
    f->requisition = 100;
    f->career_stage = 1;
    f->branch = WAH_BRANCH_NONE;
    f->dreadnought = WAH_DREAD_NONE;
    f->pending_branch = 0;
    f->flag_black_rage = 0;
    f->pending_rubicon = 0;
    f->curse.thirst = 0;
    f->curse.rage = 0;
    wah_model_apply_skin(f);
    wah_generate_name(f->name, rng);
}

const char *wah_skin_name(uint8_t skin)
{
    switch (skin) {
    case WAH_SKIN_FLESH_TEARERS:
        return "Расчленители";
    case WAH_SKIN_ANGELS_VERMILLION:
        return "Ангелы Вермиллион";
    case WAH_SKIN_LAMENTERS:
        return "Плакальщики";
    case WAH_SKIN_BLOOD_ANGELS:
    default:
        return "Кровавые Ангелы";
    }
}

const char *wah_stat_name(uint8_t stat)
{
    switch (stat) {
    case WAH_STAT_STRENGTH:
        return "Сила";
    case WAH_STAT_AGILITY:
        return "Ловкость";
    case WAH_STAT_WILL:
        return "Воля";
    case WAH_STAT_ENDURANCE:
        return "Выносливость";
    default:
        return "?";
    }
}

const char *wah_injury_name(uint8_t kind)
{
    switch (kind) {
    case WAH_INJURY_LOST_LIMB:
        return "потеря конечности";
    case WAH_INJURY_LOST_EYE:
        return "потеря глаза";
    case WAH_INJURY_BURN:
        return "ожог";
    case WAH_INJURY_TBI:
        return "ЧМТ";
    case WAH_INJURY_GENE_INSTABILITY:
        return "генетическая нестабильность";
    case WAH_INJURY_CRACKED_RIBS:
        return "сломанные рёбра";
    case WAH_INJURY_NERVE_DAMAGE:
        return "повреждение нервов";
    default:
        return "травма";
    }
}

int wah_model_add_stat(wah_fighter *f, uint8_t stat, int delta)
{
    uint8_t *field;
    uint8_t old;
    uint8_t now;

    if (f == NULL || stat >= WAH_STAT_COUNT) {
        return 0;
    }
    switch (stat) {
    case WAH_STAT_STRENGTH:
        field = &f->stats.strength;
        break;
    case WAH_STAT_AGILITY:
        field = &f->stats.agility;
        break;
    case WAH_STAT_WILL:
        field = &f->stats.will;
        break;
    default:
        field = &f->stats.endurance;
        break;
    }
    old = *field;
    now = clamp_stat((int)old + delta);
    *field = now;
    return (int)now - (int)old;
}

uint8_t wah_model_heavy_injury_count(const wah_fighter *f)
{
    uint8_t i;
    uint8_t n = 0;

    if (f == NULL) {
        return 0;
    }
    for (i = 0; i < f->injury_count && i < WAH_MAX_INJURIES; i++) {
        if (f->injuries[i].severity >= WAH_SEVERITY_HEAVY) {
            n++;
        }
    }
    return n;
}
