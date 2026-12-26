/* SPDX-License-Identifier: GPL-2.0+ */
#ifndef __KING6818_ART_H
#define __KING6818_ART_H

void king_art_init(void *fb, const u8 *font);
bool king_art_draw(int x, int y, const u8 *s, int count);
bool king_art_clear(int row, int first, int last);
bool king_art_scroll(int rows);
const char *king_art_status(void);

#endif
