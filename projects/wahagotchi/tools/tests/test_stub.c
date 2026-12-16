#include <assert.h>
#include <stddef.h>
#include <string.h>

#include "content.h"
#include "core.h"

int main(void)
{
    const char *ver = wah_core_version();
    assert(ver != NULL);
    assert(strcmp(ver, WAH_CORE_VERSION) == 0);
    assert(WAH_SCREEN_WIDTH == 240);
    assert(WAH_SCREEN_HEIGHT == 240);
    assert(WAH_SAVE_BLOB_MAX == 2048);

    const wah_content_index *idx = wah_content_get();
    assert(idx != NULL);
    assert(idx->schema_version == WAH_CONTENT_SCHEMA_VERSION);
    assert(idx->orders_count == WCH_ORDERS_COUNT);
    assert(idx->sectors_count == WCH_SECTORS_COUNT);
    assert(idx->enemies_count == WCH_ENEMIES_COUNT);
    assert(idx->equipment_count == WCH_EQUIPMENT_COUNT);
    assert(idx->events_count == WCH_EVENTS_COUNT);
    assert(idx->day_orders_count == WCH_DAY_ORDERS_COUNT);
    assert(idx->lines_count == WCH_LINES_COUNT);
    assert(idx->relics_count == WCH_RELICS_COUNT);
    assert(idx->achievements_count == WCH_ACHIEVEMENTS_COUNT);
    assert(idx->bosses_count == WCH_BOSSES_COUNT);
    assert(idx->branches_count == WCH_BRANCHES_COUNT);
    return 0;
}
