/*
 * Интерфейс к сгенерированным данным контента (только чтение).
 * Этап 0: пустая заглушка; генерация из JSON — этап 2.
 */
#ifndef WAH_CONTENT_H
#define WAH_CONTENT_H

#include <stddef.h>
#include <stdint.h>

typedef struct wah_content_index {
    uint16_t schema_version;
    size_t orders_count;
    size_t sectors_count;
    size_t enemies_count;
    size_t equipment_count;
    size_t events_count;
    size_t day_orders_count;
    size_t lines_count;
    size_t relics_count;
    size_t achievements_count;
    size_t bosses_count;
    size_t branches_count;
} wah_content_index;

/* Возвращает ненулевой указатель на статическую таблицу индексов. */
const wah_content_index *wah_content_get(void);

#endif /* WAH_CONTENT_H */
