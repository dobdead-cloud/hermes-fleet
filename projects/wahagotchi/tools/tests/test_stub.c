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
    assert(idx->schema_version == 0);
    assert(idx->orders_count == 0);
    assert(idx->sectors_count == 0);
    assert(idx->enemies_count == 0);
    assert(idx->equipment_count == 0);
    assert(idx->events_count == 0);
    assert(idx->day_orders_count == 0);
    assert(idx->lines_count == 0);
    assert(idx->relics_count == 0);
    assert(idx->achievements_count == 0);
    assert(idx->bosses_count == 0);
    assert(idx->branches_count == 0);
    return 0;
}
