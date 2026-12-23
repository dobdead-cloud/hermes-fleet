#include "emu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cgo_zlib.h"

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }
static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int parse_blob(EmuAssets *a, uint8_t *buf, size_t sz)
{
    const uint32_t *u = (const uint32_t *)(const void *)(buf + 12);
    uint32_t clip_off = rd32(buf + 12);
    uint32_t bg_off = rd32(buf + 16);
    uint32_t pidx = rd32(buf + 20);
    uint32_t pdata = rd32(buf + 24);
    uint32_t aidx = rd32(buf + 28);
    uint32_t adata = rd32(buf + 32);
    uint32_t gfx_off = rd32(buf + 68);
    uint32_t gfx_sz = rd32(buf + 72);
    int i;
    (void)u;
    if (sz < 128 || memcmp(buf, "CGAS", 4) != 0 || buf[4] != 2) {
        return -1;
    }
    if (rd32(buf + 76) != (uint32_t)sz || (uint64_t)gfx_off + gfx_sz > (uint64_t)sz) {
        return -1;
    }
    memset(a, 0, sizeof(*a));
    a->blob = buf;
    a->len = sz;
    a->clip_off = clip_off; a->bg_off = bg_off; a->pidx_off = pidx;
    a->pdata_off = pdata; a->aidx_off = aidx; a->adata_off = adata;
    a->lair_fx_off = rd32(buf + 36); a->lair_fx_sz = rd32(buf + 40);
    a->ritual_fx_off = rd32(buf + 44); a->ritual_fx_sz = rd32(buf + 48);
    a->seal_off = rd32(buf + 52); a->seal_sz = rd32(buf + 56);
    a->fidx_off = rd32(buf + 60); a->fdata_off = rd32(buf + 64);
    a->gfx_off = gfx_off; a->gfx_sz = gfx_sz;
    if (memcmp(buf + gfx_off, "CGFA", 4) == 0) {
        a->gcount = rd16(buf + gfx_off + 6);
        a->gtable = rd32(buf + gfx_off + 8);
    }
    for (i = 0; i < 14; i++) {
        a->audio_off[i] = rd32(buf + aidx + 8 * i);
        a->audio_sizes[i] = (uint16_t)rd32(buf + aidx + 8 * i + 4);
        a->bg_sizes[i] = 28832u;
    }
    return 0;
}

int emu_assets_load_mem(EmuAssets *a, const uint8_t *data, size_t len)
{
    uint8_t *copy;
    uint8_t *aligned;

    if (!a || !data || len < 128) return -1;
    /* копия нужна только потому, что blob в EmuAssets без const; mmap-область
     * во флеше читается напрямую — копировать не требуется. */
    copy = (uint8_t *)data;
    aligned = copy;
    if (parse_blob(a, aligned, len) != 0) {
        return -1;
    }
    a->owned = 0;
    return 0;
}

int emu_assets_load(EmuAssets *a, const char *path)
{
    FILE *f;
    long sz;
    uint8_t *buf;

    memset(a, 0, sizeof(*a));
    f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "emu: не открыть %s\n", path);
        return -1;
    }
    fseek(f, 0, SEEK_END);
    sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 128 || sz > 16 * 1024 * 1024) {
        fclose(f);
        return -1;
    }
    buf = (uint8_t *)malloc((size_t)sz);
    if (!buf) {
        fclose(f);
        return -1;
    }
    if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        fclose(f);
        free(buf);
        return -1;
    }
    fclose(f);
    if (parse_blob(a, buf, (size_t)sz) != 0) {
        fprintf(stderr, "emu: %s не CGAS v2\n", path);
        free(buf);
        memset(a, 0, sizeof(*a));
        return -1;
    }
    a->owned = 1;
    return 0;
}

void emu_assets_free(EmuAssets *a)
{
    if (a->blob && a->owned) {
        free(a->blob);
    }
    memset(a, 0, sizeof(*a));
}

static uint8_t g_raw[65536];
static uint16_t g_pal[256];

int emu_gfx_get(EmuAssets *a, uint16_t id, uint32_t frame, EmuGfxFrame *out)
{
    uint32_t gi;
    const uint8_t *tbl;
    int found = 0;
    uint16_t w = 0, h = 0;
    uint8_t bpp = 0, flags = 0;
    uint32_t cnt = 0, foff = 0;

    if (!a || !a->blob || !out || !a->gcount) {
        return -1;
    }
    tbl = a->blob + a->gtable;
    for (gi = 0; gi < a->gcount; gi++) {
        const uint8_t *g = tbl + 16 * gi;
        if (rd16(g) == id) {
            w = rd16(g + 2);
            h = rd16(g + 4);
            bpp = g[6];
            flags = g[7];
            cnt = rd32(g + 8);
            foff = rd32(g + 12);
            found = 1;
            break;
        }
    }
    if (!found || frame >= cnt) {
        return -1;
    }
    {
        const uint8_t *fe = a->blob + foff + 12 * frame;
        uint32_t doff = rd32(fe), clen = rd32(fe + 4), rlen = rd32(fe + 8);
        size_t got = 0;
        uint16_t nc;
        int rc;
        if ((size_t)doff + clen > a->len || rlen > sizeof(g_raw)) {
            return -1;
        }
        rc = cgo_zlib_inflate(a->blob + doff, clen, g_raw, sizeof(g_raw), &got);
        if (rc != CGO_Z_OK || got != rlen) {
            return -1;
        }
        nc = rd16(g_raw);
        if (nc > 256 || rlen != 2u + 2u * nc +
            ((bpp == 4) ? ((uint32_t)w * h / 2u) : ((uint32_t)w * h))) {
            return -1;
        }
        {
            uint16_t i;
            for (i = 0; i < nc; i++) {
                g_pal[i] = rd16(g_raw + 2 + 2 * i);
            }
        }
        out->pix = g_raw + 2 + 2 * nc;
        out->pal = g_pal;
        out->ncolors = nc;
        out->w = w;
        out->h = h;
        out->bpp = bpp;
        out->alpha = (flags & 1u) ? 1 : 0;
    }
    return 0;
}
