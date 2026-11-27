#ifndef AURA_MUSIC_PAGE_H
#define AURA_MUSIC_PAGE_H

#include <stdint.h>
#include <stdbool.h>

void music_page_init(void);
void music_page_touch_down(int x, int y, uint32_t now);
void music_page_touch_move(int x, int y, uint32_t now);
void music_page_touch_up(int x, int y, uint32_t now);
bool music_page_take_zodiac_request(void);
void music_page_tick(uint32_t now);

#endif
