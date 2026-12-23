/* cgo_zlib — минимальный декодер zlib/DEFLATE для кадров CGFA.
 * Без зависимостей и аллокаций. Формат: zlib (RFC 1950) поверх DEFLATE
 * (RFC 1951), проверяется Adler-32. Подходит для прошивки и эмулятора. */
#ifndef CGO_ZLIB_H
#define CGO_ZLIB_H

#include <stddef.h>
#include <stdint.h>

/* Коды возврата. */
enum {
    CGO_Z_OK = 0,
    CGO_Z_ERR_ARG = -1,     /* NULL/нулевые размеры */
    CGO_Z_ERR_HEADER = -2,  /* не zlib / словарь не поддержан */
    CGO_Z_ERR_DATA = -3,    /* битый DEFLATE */
    CGO_Z_ERR_OUT = -4,     /* не хватило dst или лимит */
    CGO_Z_ERR_ADLER = -5    /* не сошлась контрольная сумма */
};

/* Распаковать zlib-поток src[0..src_len) в dst[0..dst_cap).
 * out_len (если не NULL) получает число распакованных байт.
 * Поток должен поместиться целиком; лишние байты после Adler-32 игнорируются. */
int cgo_zlib_inflate(const uint8_t *src, size_t src_len,
                     uint8_t *dst, size_t dst_cap, size_t *out_len);

#endif /* CGO_ZLIB_H */
