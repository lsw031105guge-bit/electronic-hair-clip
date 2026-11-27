#ifndef AURA_ZODIAC_H
#define AURA_ZODIAC_H
#include <stdint.h>
void zodiac_init(void);
void zodiac_touch_down(int x,int y,uint32_t now);
void zodiac_touch_move(int x,int y,uint32_t now);
void zodiac_touch_up(int x,int y,uint32_t now);
void zodiac_tick(uint32_t now);
void zodiac_show_first(void);
void zodiac_show_last(void);
bool zodiac_take_bird_request(void);
bool zodiac_take_music_request(void);
#endif
