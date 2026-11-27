#ifndef EARRING_ANIMATION_H
#define EARRING_ANIMATION_H

#include <stdint.h>
#include "ui_assets.h"

/* Animation engine (PRD §7): maps (mode, event, time) -> a drawn frame.
 * Holds the current expression/bird/status and action timeouts. */

void anim_init(void);

/* Notify the engine of an input event. */
void anim_on_gesture(gesture_t g);
void anim_on_audio(uint8_t level);     /* 0..100 */
void anim_on_burst(void);              /* sudden loud -> bird surprised */
void anim_on_touch(int x, int y);      /* V1: 屏幕触摸，触发涟漪 */
void anim_touch_down(int x, int y, uint32_t now_ms);
void anim_touch_move(int x, int y, uint32_t now_ms);
void anim_touch_up(int x, int y, uint32_t now_ms);
/* True once when a left swipe on the final bird asks for the zodiac deck. */
bool anim_take_zodiac_request(void);

/* Per-frame tick: draws the current mode's frame into the framebuffer.
 * now_ms = uptime ms. Caller flushes after. */
void anim_tick(uint32_t now_ms);

/* Current mode (set by app_state). */
void anim_set_mode(app_mode_t m);
app_mode_t anim_mode(void);

#endif /* EARRING_ANIMATION_H */
