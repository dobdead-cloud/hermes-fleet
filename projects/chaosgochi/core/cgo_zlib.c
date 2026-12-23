#include <string.h>

#include "cgo_zlib.h"

/* --- битовый поток LSB-first (как в DEFLATE) --- */
typedef struct {
    const uint8_t *in;
    size_t len;
    size_t pos;
    uint32_t buf;
    int bits;
} zbits;

static int zb_need(zbits *b, int n)
{
    while (b->bits < n) {
        if (b->pos >= b->len) {
            return -1;
        }
        b->buf |= (uint32_t)b->in[b->pos++] << b->bits;
        b->bits += 8;
    }
    return 0;
}

static int zb_get(zbits *b, int n, uint32_t *out)
{
    uint32_t mask;

    if (n == 0) {
        *out = 0u;
        return 0;
    }
    if (n < 0 || n > 24 || zb_need(b, n) != 0) {
        return -1;
    }
    mask = (1u << n) - 1u;
    *out = b->buf & mask;
    b->buf >>= n;
    b->bits -= n;
    return 0;
}

/* --- канонический Huffman (puff-подход) --- */
typedef struct {
    int16_t count[16];
    int16_t symbol[288];
} zhuff;

static int zh_build(zhuff *h, const uint8_t *lens, int n)
{
    int len;
    int sym;
    int left;
    int offs[16];

    memset(h->count, 0, sizeof(h->count));
    if (n < 1 || n > 288) {
        return -1;
    }
    for (sym = 0; sym < n; sym++) {
        if (lens[sym] > 15u) {
            return -1;
        }
        h->count[lens[sym]]++;
    }
    if (h->count[0] == (int16_t)n) {
        return 0;   /* пустое дерево (допустимо, если не используется) */
    }
    left = 1;
    for (len = 1; len <= 15; len++) {
        left <<= 1;
        left -= h->count[len];
        if (left < 0) {
            return -1;   /* переполненные длины */
        }
    }
    offs[1] = 0;
    for (len = 1; len < 15; len++) {
        offs[len + 1] = offs[len] + h->count[len];
    }
    for (sym = 0; sym < n; sym++) {
        if (lens[sym] != 0u) {
            h->symbol[offs[lens[sym]]++] = (int16_t)sym;
        }
    }
    return 0;
}

static int zh_decode(const zhuff *h, zbits *b)
{
    int len;
    int code = 0;
    int first = 0;
    int index = 0;

    for (len = 1; len <= 15; len++) {
        uint32_t bit;
        int count;

        if (zb_get(b, 1, &bit) != 0) {
            return -1;
        }
        code |= (int)bit;
        count = h->count[len];
        if (code - first < count) {
            return h->symbol[index + (code - first)];
        }
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

static const uint16_t zh_len_base[29] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59,
    67, 83, 99, 115, 131, 163, 195, 227, 258
};
static const uint8_t zh_len_extra[29] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4,
    5, 5, 5, 5, 0
};
static const uint16_t zh_dist_base[30] = {
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513,
    769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577
};
static const uint8_t zh_dist_extra[30] = {
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10,
    11, 11, 12, 12, 13, 13
};

static int zh_codes(zbits *b, uint8_t *dst, size_t cap, size_t *outpos,
                    const zhuff *lit, const zhuff *dist)
{
    for (;;) {
        int sym = zh_decode(lit, b);
        if (sym < 0) {
            return -1;
        }
        if (sym < 256) {
            if (*outpos >= cap) {
                return -2;
            }
            dst[(*outpos)++] = (uint8_t)sym;
        } else if (sym == 256) {
            return 0;
        } else {
            int li = sym - 257;
            uint32_t extra = 0u;
            uint32_t length;
            uint32_t dcode;
            uint32_t distance;
            int dsym;
            uint32_t i;

            if (li >= 29) {
                return -1;
            }
            if (zb_get(b, zh_len_extra[li], &extra) != 0) {
                return -1;
            }
            length = (uint32_t)zh_len_base[li] + extra;
            dsym = zh_decode(dist, b);
            if (dsym < 0 || dsym >= 30) {
                return -1;
            }
            dcode = 0u;
            if (zb_get(b, zh_dist_extra[dsym], &dcode) != 0) {
                return -1;
            }
            distance = (uint32_t)zh_dist_base[dsym] + dcode;
            if (distance == 0u || (size_t)distance > *outpos) {
                return -1;
            }
            if (*outpos + length > cap) {
                return -2;
            }
            for (i = 0u; i < length; i++) {
                dst[*outpos] = dst[*outpos - distance];
                (*outpos)++;
            }
        }
    }
}

static int zh_fixed(zbits *b, uint8_t *dst, size_t cap, size_t *outpos)
{
    uint8_t lens[288 + 32];
    int i;
    zhuff lit;
    zhuff dist;

    for (i = 0; i < 144; i++) lens[i] = 8u;
    for (; i < 256; i++) lens[i] = 9u;
    for (; i < 280; i++) lens[i] = 7u;
    for (; i < 288; i++) lens[i] = 8u;
    for (i = 0; i < 32; i++) lens[288 + i] = 5u;
    if (zh_build(&lit, lens, 288) != 0 || zh_build(&dist, lens + 288, 32) != 0) {
        return -1;
    }
    return zh_codes(b, dst, cap, outpos, &lit, &dist);
}

static int zh_dynamic(zbits *b, uint8_t *dst, size_t cap, size_t *outpos)
{
    static const uint8_t order[19] = {
        16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
    };
    uint32_t v = 0u;
    int hlit;
    int hdist;
    int hclen;
    uint8_t clens[19];
    uint8_t lens[288 + 32];
    zhuff cl;
    zhuff lit;
    zhuff dist;
    int i;
    int n;

    if (zb_get(b, 5, &v) != 0) return -1;
    hlit = (int)v + 257;
    if (zb_get(b, 5, &v) != 0) return -1;
    hdist = (int)v + 1;
    if (zb_get(b, 4, &v) != 0) return -1;
    hclen = (int)v + 4;
    if (hlit > 286 || hdist > 30) {
        return -1;
    }
    memset(clens, 0, sizeof(clens));
    for (i = 0; i < hclen; i++) {
        if (zb_get(b, 3, &v) != 0) return -1;
        clens[order[i]] = (uint8_t)v;
    }
    if (zh_build(&cl, clens, 19) != 0) {
        return -1;
    }
    n = hlit + hdist;
    i = 0;
    while (i < n) {
        int sym = zh_decode(&cl, b);
        if (sym < 0) {
            return -1;
        }
        if (sym < 16) {
            lens[i++] = (uint8_t)sym;
        } else {
            uint32_t rep = 0u;
            int val;
            int count;

            if (sym == 16) {
                if (i == 0) return -1;
                val = lens[i - 1];
                if (zb_get(b, 2, &rep) != 0) return -1;
                count = (int)rep + 3;
            } else if (sym == 17) {
                val = 0;
                if (zb_get(b, 3, &rep) != 0) return -1;
                count = (int)rep + 3;
            } else if (sym == 18) {
                val = 0;
                if (zb_get(b, 7, &rep) != 0) return -1;
                count = (int)rep + 11;
            } else {
                return -1;
            }
            if (i + count > n) {
                return -1;
            }
            while (count-- > 0) {
                lens[i++] = (uint8_t)val;
            }
        }
    }
    if (lens[256] == 0u) {
        return -1;   /* нет конца блока */
    }
    if (zh_build(&lit, lens, hlit) != 0 || zh_build(&dist, lens + hlit, hdist) != 0) {
        return -1;
    }
    return zh_codes(b, dst, cap, outpos, &lit, &dist);
}

static uint32_t adler32_calc(const uint8_t *data, size_t len)
{
    uint32_t a = 1u;
    uint32_t b = 0u;
    size_t i;

    for (i = 0u; i < len; i++) {
        a += data[i];
        if (a >= 65521u) a -= 65521u;
        b += a;
        if (b >= 65521u) b -= 65521u;
    }
    return (b << 16) | a;
}

int cgo_zlib_inflate(const uint8_t *src, size_t src_len,
                     uint8_t *dst, size_t dst_cap, size_t *out_len)
{
    zbits b;
    size_t outpos = 0u;
    uint32_t cmf;
    uint32_t flg;
    uint32_t last = 0u;

    if (!src || !dst || src_len < 6u || dst_cap == 0u) {
        return CGO_Z_ERR_ARG;
    }
    cmf = src[0];
    flg = src[1];
    if ((cmf & 0x0Fu) != 8u || ((cmf >> 4) & 0x0Fu) > 7u || ((cmf << 8) | flg) % 31u != 0u) {
        return CGO_Z_ERR_HEADER;
    }
    if (flg & 0x20u) {
        return CGO_Z_ERR_HEADER;   /* заготовленные словари не нужны */
    }
    b.in = src;
    b.len = src_len;
    b.pos = 2u;
    b.buf = 0u;
    b.bits = 0;
    do {
        uint32_t type;
        int rc;

        if (zb_get(&b, 1, &last) != 0 || zb_get(&b, 2, &type) != 0) {
            return CGO_Z_ERR_DATA;
        }
        if (type == 0u) {
            uint32_t len;
            uint32_t nlen;
            /* выровнять на байт: сбросить остаток текущего байта */
            if (b.bits >= 8) {
                return CGO_Z_ERR_DATA;
            }
            b.bits = 0;
            b.buf = 0u;
            if (b.pos + 4u > b.len) {
                return CGO_Z_ERR_DATA;
            }
            len = (uint32_t)b.in[b.pos] | ((uint32_t)b.in[b.pos + 1] << 8);
            nlen = (uint32_t)b.in[b.pos + 2] | ((uint32_t)b.in[b.pos + 3] << 8);
            b.pos += 4u;
            if ((len ^ 0xFFFFu) != nlen || b.pos + len > b.len) {
                return CGO_Z_ERR_DATA;
            }
            if (outpos + len > dst_cap) {
                return CGO_Z_ERR_OUT;
            }
            memcpy(dst + outpos, b.in + b.pos, len);
            outpos += len;
            b.pos += len;
        } else if (type == 1u) {
            rc = zh_fixed(&b, dst, dst_cap, &outpos);
            if (rc == -2) return CGO_Z_ERR_OUT;
            if (rc != 0) return CGO_Z_ERR_DATA;
        } else if (type == 2u) {
            rc = zh_dynamic(&b, dst, dst_cap, &outpos);
            if (rc == -2) return CGO_Z_ERR_OUT;
            if (rc != 0) return CGO_Z_ERR_DATA;
        } else {
            return CGO_Z_ERR_DATA;
        }
    } while (!last);
    /* конец DEFLATE: выровнять на байт и прочитать Adler-32 (big-endian) */
    if (b.bits >= 8) {
        return CGO_Z_ERR_DATA;
    }
    b.bits = 0;
    b.buf = 0u;
    if (b.pos + 4u > src_len) {
        return CGO_Z_ERR_DATA;
    }
    {
        uint32_t want = ((uint32_t)src[b.pos] << 24) |
                        ((uint32_t)src[b.pos + 1] << 16) |
                        ((uint32_t)src[b.pos + 2] << 8) |
                        (uint32_t)src[b.pos + 3];
        if (adler32_calc(dst, outpos) != want) {
            return CGO_Z_ERR_ADLER;
        }
    }
    if (out_len) {
        *out_len = outpos;
    }
    return CGO_Z_OK;
}
