/* Тесты cgo_zlib: векторы (stored/fixed/RLE) + все 491 кадр CGFA из assets.bin. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cgo_zlib.h"

static int checks, fails;

#define CHECK(cond) do { \
    checks++; \
    if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); fails++; } \
} while (0)

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void test_vectors(void)
{
    /* zlib.compress(b"hello", 9) — фиксированное дерево */
    static const uint8_t hello[] = {
        0x78, 0xDA, 0xCB, 0x48, 0xCD, 0xC9, 0xC9, 0x07, 0x00, 0x06, 0x2C, 0x02, 0x15
    };
    /* zlib.compress(b"abcdefgh-0123456789" * 3, 0) — stored (BTYPE=00) */
    static const uint8_t stored[] = {
        0x78, 0x01, 0x01, 0x39, 0x00, 0xC6, 0xFF,
        0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x2D, 0x30, 0x31, 0x32,
        0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39,
        0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x2D, 0x30, 0x31, 0x32,
        0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39,
        0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x2D, 0x30, 0x31, 0x32,
        0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39,
        0xEA, 0x6E, 0x10, 0x1B
    };
    /* zlib.compress(b"A" * 300, 9) — фиксированное дерево + повтор длины */
    static const uint8_t runa[] = {
        0x78, 0xDA, 0x73, 0x74, 0x1C, 0x05, 0xC4, 0x02, 0x00, 0xCB, 0x9E, 0x4C, 0x2D
    };
    uint8_t out[1024];
    size_t n = 0;

    CHECK(cgo_zlib_inflate(hello, sizeof(hello), out, sizeof(out), &n) == CGO_Z_OK);
    CHECK(n == 5 && memcmp(out, "hello", 5) == 0);
    {
        const char *expect = "abcdefgh-0123456789abcdefgh-0123456789abcdefgh-0123456789";
        CHECK(cgo_zlib_inflate(stored, sizeof(stored), out, sizeof(out), &n) == CGO_Z_OK);
        CHECK(n == 57 && memcmp(out, expect, 57) == 0);
    }
    CHECK(cgo_zlib_inflate(runa, sizeof(runa), out, sizeof(out), &n) == CGO_Z_OK);
    CHECK(n == 300 && out[0] == 'A' && out[299] == 'A');
    /* границы ошибок */
    CHECK(cgo_zlib_inflate(hello, sizeof(hello), out, 4, &n) == CGO_Z_ERR_OUT);
    CHECK(cgo_zlib_inflate(hello, sizeof(hello) - 2, out, sizeof(out), &n) == CGO_Z_ERR_DATA);
    CHECK(cgo_zlib_inflate(hello, sizeof(hello), out, sizeof(out), NULL) == CGO_Z_OK);
    {
        uint8_t bad[sizeof(hello)];
        memcpy(bad, hello, sizeof(hello));
        bad[sizeof(hello) - 1] ^= 0x01u;
        CHECK(cgo_zlib_inflate(bad, sizeof(bad), out, sizeof(out), &n) == CGO_Z_ERR_ADLER);
        CHECK(cgo_zlib_inflate(hello, 0, out, sizeof(out), &n) == CGO_Z_ERR_ARG);
        CHECK(cgo_zlib_inflate(hello, sizeof(hello), NULL, sizeof(out), &n) == CGO_Z_ERR_ARG);
    }
}

static int test_archive(const char *path)
{
    FILE *f = fopen(path, "rb");
    uint8_t *blob;
    long sz;
    uint8_t *out;
    uint32_t gfx_off, gfx_sz, total;
    uint16_t gcount;
    uint32_t table;
    int gi;
    int frames = 0;

    if (!f) {
        printf("FAIL: не открыть %s\n", path);
        fails++;
        return -1;
    }
    fseek(f, 0, SEEK_END);
    sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    blob = (uint8_t *)malloc((size_t)sz);
    if (!blob || fread(blob, 1, (size_t)sz, f) != (size_t)sz) {
        printf("FAIL: чтение %s\n", path);
        fails++;
        fclose(f);
        free(blob);
        return -1;
    }
    fclose(f);
    CHECK(sz > 128 && memcmp(blob, "CGAS", 4) == 0 && blob[4] == 2);
    total = rd32(blob + 76);
    CHECK(total == (uint32_t)sz);
    gfx_off = rd32(blob + 68);
    gfx_sz = rd32(blob + 72);
    CHECK((uint64_t)gfx_off + gfx_sz == (uint64_t)sz);
    CHECK(gfx_sz > 12 && memcmp(blob + gfx_off, "CGFA", 4) == 0);
    CHECK(rd16(blob + gfx_off + 6) == 22);
    table = rd32(blob + gfx_off + 8);
    gcount = rd16(blob + gfx_off + 6);
    out = (uint8_t *)malloc(65536);
    CHECK(out != NULL);
    if (!out) { free(blob); return -1; }
    for (gi = 0; gi < gcount; gi++) {
        const uint8_t *g = blob + table + 16 * gi;
        uint16_t id = rd16(g), w = rd16(g + 2), h = rd16(g + 4);
        uint8_t bpp = g[6], flags = g[7];
        uint32_t cnt = rd32(g + 8), foff = rd32(g + 12);
        uint32_t fi;
        (void)id;
        CHECK(bpp == 4 || bpp == 8);
        for (fi = 0; fi < cnt; fi++) {
            const uint8_t *fe = blob + foff + 12 * fi;
            uint32_t doff = rd32(fe), clen = rd32(fe + 4), rlen = rd32(fe + 8);
            size_t n = 0;
            int rc;
            uint16_t ncol;
            size_t pix_bytes = (bpp == 4) ? ((size_t)w * h / 2) : ((size_t)w * h);

            CHECK((uint64_t)doff + clen <= (uint64_t)sz);
            rc = cgo_zlib_inflate(blob + doff, clen, out, 65536, &n);
            if (rc != CGO_Z_OK || n != rlen) {
                printf("FAIL frame grp %d (0x%04X) [%u]: rc=%d n=%zu rlen=%u\n",
                       gi, id, fi, rc, n, rlen);
                fails++;
                checks++;
                continue;
            }
            ncol = rd16(out);
            CHECK(rlen == 2u + 2u * ncol + pix_bytes);
            if (bpp == 4) {
                uint32_t j;
                uint16_t maxi = 0;
                for (j = 0; j < (uint32_t)w * h / 2 && maxi <= ncol; j++) {
                    uint8_t b = out[2 + 2 * ncol + j];
                    if ((b >> 4) > maxi) maxi = (uint16_t)(b >> 4);
                    if ((b & 15) > maxi) maxi = (uint16_t)(b & 15);
                }
                if (flags & 1u) CHECK(maxi <= ncol);
                else CHECK(maxi < ncol);
            } else {
                uint32_t j;
                uint16_t maxi = 0;
                for (j = 0; j < (uint32_t)w * h; j++) {
                    uint8_t b = out[2 + 2 * ncol + j];
                    if (b > maxi) maxi = b;
                }
                if (flags & 1u) CHECK(maxi <= ncol);
                else CHECK(maxi < ncol);
            }
            frames++;
        }
    }
    free(out);
    free(blob);
    printf("CGFA frames checked: %d\n", frames);
    CHECK(frames == 491);
    return 0;
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "assets/chaosgochi/assets.bin";
    test_vectors();
    test_archive(path);
    printf("%d checks, %d fails\n", checks, fails);
    if (fails == 0) printf("zlib tests PASS\n");
    return fails ? 1 : 0;
}
