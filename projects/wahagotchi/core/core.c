#include "core.h"
#include "content.h"

const char *wah_core_version(void)
{
    return WAH_CORE_VERSION;
}

const wah_content_index *wah_content_get(void)
{
    static const wah_content_index empty = {0};
    return &empty;
}
