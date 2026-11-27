#ifndef AURA_BIRD_ASSET_H
#define AURA_BIRD_ASSET_H
#include <stdint.h>
#define AURA_BIRD_W 236
#define AURA_BIRD_H 157
#define AURA_BIRD_COUNT 5
extern const char *const aura_bird_names[AURA_BIRD_COUNT];
extern const uint16_t aura_bird_rgb565[AURA_BIRD_COUNT][AURA_BIRD_W*AURA_BIRD_H];
extern const uint8_t aura_bird_alpha4[AURA_BIRD_COUNT][(AURA_BIRD_W*AURA_BIRD_H+1)/2];
#endif
