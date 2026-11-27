#ifndef EARRING_SCREEN_HAL_H
#define EARRING_SCREEN_HAL_H

#include <stdint.h>
#include <stdbool.h>
#include "ui_assets.h"

/* Display HAL: owns a full-screen RGB565 framebuffer (横屏 320x172),
 * exposes simple drawing primitives, pushes pixels to JD9853A via Seeed_GFX2,
 * controls backlight, and reads touch (AXS5106L) through the same driver. */

int  screen_hal_init(void);

/* framebuffer primitives — operate in RAM, then flush */
void sh_clear(uint16_t color);
void sh_set_pixel(int x, int y, uint16_t c);
uint16_t sh_get_pixel(int x, int y);
void sh_fill_rect(int x, int y, int w, int h, uint16_t c);
void sh_draw_rect(int x, int y, int w, int h, uint16_t c);
void sh_draw_hline(int x, int y, int w, uint16_t c);
void sh_draw_vline(int x, int y, int h, uint16_t c);
void sh_draw_circle(int cx, int cy, int r, uint16_t c, bool fill);
void sh_draw_line(int x0, int y0, int x1, int y1, uint16_t c);
void sh_draw_ellipse(int cx, int cy, int rx, int ry, uint16_t c, bool fill);
void sh_draw_char(int x, int y, char ch, uint16_t fg, uint8_t scale);
void sh_draw_text(int x, int y, const char *s, uint16_t fg, uint8_t scale);

/* push the whole framebuffer to the panel */
void sh_flush(void);

/* Touch (AXS5106L): returns true if currently pressed; writes screen-space
 * (横屏 320x172) coords into x,y out-params. Already mapped to current rotation. */
bool sh_touch(int *x, int *y);
bool sh_touch_ready(void);

/* backlight + power (V1: 常亮，不实际息屏) */
void sh_bl_set_pct(int pct);     /* 0..100 */
void sh_panel_sleep(bool en);

#endif /* EARRING_SCREEN_HAL_H */
