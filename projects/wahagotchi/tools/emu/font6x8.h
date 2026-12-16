#ifndef WAH_EMU_FONT6X8_H
#define WAH_EMU_FONT6X8_H

#include <stdint.h>

/* Растровый шрифт 6x8: глиф 5x7 в ячейке 6x8, свои глифы (кириллица, латиница,
 * цифры, знаки). Генерируется tools/emu/make_font.py. */
void font_glyph(uint32_t cp, uint8_t out_rows[7]);

#endif /* WAH_EMU_FONT6X8_H */
