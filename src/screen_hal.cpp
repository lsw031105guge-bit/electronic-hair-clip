#include "screen_hal.h"
#include "config.h"

#include <Arduino.h>
#include <Adafruit_TinyUSB.h>
#include <Seeed_GFX.h>
#include "board/boards/XIAO_LCD_Board.h"
#include "driver/tft/Driver_JD9853A.h"
#include "panel/Panel_TFT.h"
#include "touch/Touch_AXS5106L.h"
#include <math.h>

/* 1.47" Touch Display (XIAO nRF52840 Plus): JD9853A 172x320.
 * Board template params are the nRF52840 Plus GPIO numbers for RST/BL. */
static constexpr int8_t LCD_RST_PIN = 38;
static constexpr int8_t LCD_BL_PIN  = 37;

static Seeed_GFX display;
static Touch_AXS5106L touch(-1, D7, Wire, 172, 320);

/* Full-screen RGB565 framebuffer (~107.5 KiB). */
static uint16_t fb[SCR_W * SCR_H];
static bool panel_on = true;
static bool inited = false;
static bool touch_ok = false;

int screen_hal_init(void)
{
    if (!display.begin<Board_XIAO_1inch47_Touch_Display<LCD_RST_PIN, LCD_BL_PIN>,
                      Config_Seeed_1inch47_Touch_JD9853A>()) {
        LOG_E("SH", "display begin failed: %s", display.lastResult().message);
        return -1;
    }
    inited = true;
    display.setRotation(1);   /* 1 = landscape 320x172 (V1 飞鸟横屏) */
    touch_ok = display.attachTouch(touch, display.panel().driver().bus());
    if (!touch_ok) LOG_E("SH", "touch attach failed: %s", display.lastResult().message);
    sh_clear(COL_BG);
    sh_flush();
    sh_bl_set_pct(BL_ON_DUTTY_PCT);
    LOG_I("SH", "init ok %dx%d", SCR_W, SCR_H);
    return 0;
}

/* ---- pixel + primitives (panel-agnostic, operate on RAM fb) ------------- */
static inline void px(int x, int y, uint16_t c)
{
    if ((unsigned)x < SCR_W && (unsigned)y < SCR_H) {
        fb[y * SCR_W + x] = c;
    }
}

void sh_clear(uint16_t color)
{
    for (int i = 0; i < SCR_W * SCR_H; i++) fb[i] = color;
}

void sh_set_pixel(int x, int y, uint16_t c) { px(x, y, c); }
uint16_t sh_get_pixel(int x, int y)
{
    return ((unsigned)x < SCR_W && (unsigned)y < SCR_H) ? fb[y * SCR_W + x] : 0;
}

void sh_fill_rect(int x, int y, int w, int h, uint16_t c)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            px(x + i, y + j, c);
}

void sh_draw_rect(int x, int y, int w, int h, uint16_t c)
{
    sh_draw_hline(x, y, w, c);
    sh_draw_hline(x, y + h - 1, w, c);
    sh_draw_vline(x, y, h, c);
    sh_draw_vline(x + w - 1, y, h, c);
}

void sh_draw_hline(int x, int y, int w, uint16_t c)
{
    for (int i = 0; i < w; i++) px(x + i, y, c);
}

void sh_draw_vline(int x, int y, int h, uint16_t c)
{
    for (int j = 0; j < h; j++) px(x, y + j, c);
}

void sh_draw_line(int x0, int y0, int x1, int y1, uint16_t c)
{
    int dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int sx = (x0 < x1) ? 1 : -1;
    int dy = -((y1 > y0) ? (y1 - y0) : (y0 - y1));
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        px(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void sh_draw_circle(int cx, int cy, int r, uint16_t c, bool fill)
{
    if (r <= 0) { px(cx, cy, c); return; }
    int x = -r, y = 0, err = 2 - 2 * r;
    do {
        if (fill) {
            sh_draw_hline(cx + x, cy + y, -2 * x + 1, c);
            sh_draw_hline(cx + x, cy - y, -2 * x + 1, c);
        } else {
            px(cx - x, cy + y, c); px(cx + x, cy + y, c);
            px(cx + x, cy - y, c); px(cx - x, cy - y, c);
        }
        r = err;
        if (r <= y) err += ++y * 2 + 1;
        if (r > x || err > y) err += ++x * 2 + 1;
    } while (x < 0);
}

/* ---- ellipse (软件实现，画到 framebuffer) ----------------------------- */
void sh_draw_ellipse(int cx, int cy, int rx, int ry, uint16_t c, bool fill)
{
    if (rx <= 0 || ry <= 0) { px(cx, cy, c); return; }
    if (fill) {
        for (int dy = -ry; dy <= ry; dy++) {
            float t = (float)dy / (float)ry;
            float v = 1.0f - t * t;
            if (v < 0.0f) v = 0.0f;
            int dx = (int)((float)rx * sqrtf(v));
            sh_draw_hline(cx - dx, cy + dy, 2 * dx + 1, c);
        }
    } else {
        int steps = rx + ry;
        if (steps < 32) steps = 32;
        for (int i = 0; i < steps; i++) {
            float a = (float)i * 2.0f * 3.14159265f / (float)steps;
            int x = cx + (int)((float)rx * cosf(a));
            int y = cy + (int)((float)ry * sinf(a));
            px(x, y, c);
        }
    }
}

/* ---- minimal font (printable ASCII subset 32-90) --------------------- */
static const uint8_t F5x7[][5] = {
    /* ' ' */ {0x00,0x00,0x00,0x00,0x00},
    /* ! */   {0x00,0x00,0x5F,0x00,0x00},
    /* " */   {0x00,0x07,0x00,0x07,0x00},
    /* # */   {0x14,0x7F,0x14,0x7F,0x14},
    /* $ */   {0x24,0x2A,0x7F,0x2A,0x12},
    /* % */   {0x23,0x13,0x08,0x64,0x62},
    /* & */   {0x36,0x49,0x55,0x22,0x50},
    /* ' */   {0x00,0x05,0x03,0x00,0x00},
    /* ( */   {0x00,0x1C,0x22,0x41,0x00},
    /* ) */   {0x00,0x41,0x22,0x1C,0x00},
    /* * */   {0x08,0x2A,0x1C,0x2A,0x08},
    /* + */   {0x08,0x08,0x3E,0x08,0x08},
    /* , */   {0x00,0x50,0x30,0x00,0x00},
    /* - */   {0x08,0x08,0x08,0x08,0x08},
    /* . */   {0x00,0x60,0x60,0x00,0x00},
    /* / */   {0x20,0x10,0x08,0x04,0x02},
    /* 0 */   {0x3E,0x51,0x49,0x45,0x3E},
    /* 1 */   {0x00,0x42,0x7F,0x40,0x00},
    /* 2 */   {0x42,0x61,0x51,0x49,0x46},
    /* 3 */   {0x21,0x41,0x45,0x4B,0x31},
    /* 4 */   {0x18,0x14,0x12,0x7F,0x10},
    /* 5 */   {0x27,0x45,0x45,0x45,0x39},
    /* 6 */   {0x3C,0x4A,0x49,0x49,0x30},
    /* 7 */   {0x01,0x71,0x09,0x05,0x03},
    /* 8 */   {0x36,0x49,0x49,0x49,0x36},
    /* 9 */   {0x06,0x49,0x49,0x29,0x1E},
    /* : */   {0x00,0x36,0x36,0x00,0x00},
    /* ; */   {0x00,0x56,0x36,0x00,0x00},
    /* < */   {0x00,0x08,0x14,0x22,0x41},
    /* = */   {0x14,0x14,0x14,0x14,0x14},
    /* > */   {0x41,0x22,0x14,0x08,0x00},
    /* ? */   {0x02,0x01,0x51,0x09,0x06},
    /* @ */   {0x32,0x49,0x79,0x41,0x3E},
    /* A */   {0x7E,0x11,0x11,0x11,0x7E},
    /* B */   {0x7F,0x49,0x49,0x49,0x36},
    /* C */   {0x3E,0x41,0x41,0x41,0x22},
    /* D */   {0x7F,0x41,0x41,0x22,0x1C},
    /* E */   {0x7F,0x49,0x49,0x49,0x41},
    /* F */   {0x7F,0x09,0x09,0x01,0x01},
    /* G */   {0x3E,0x41,0x49,0x49,0x7A},
    /* H */   {0x7F,0x08,0x08,0x08,0x7F},
    /* I */   {0x00,0x41,0x7F,0x41,0x00},
    /* J */   {0x20,0x40,0x41,0x3F,0x01},
    /* K */   {0x7F,0x08,0x14,0x22,0x41},
    /* L */   {0x7F,0x40,0x40,0x40,0x40},
    /* M */   {0x7F,0x02,0x04,0x02,0x7F},
    /* N */   {0x7F,0x04,0x08,0x10,0x7F},
    /* O */   {0x3E,0x41,0x41,0x41,0x3E},
    /* P */   {0x7F,0x09,0x09,0x09,0x06},
    /* Q */   {0x3E,0x41,0x51,0x21,0x5E},
    /* R */   {0x7F,0x09,0x19,0x29,0x46},
    /* S */   {0x46,0x49,0x49,0x49,0x31},
    /* T */   {0x01,0x01,0x7F,0x01,0x01},
    /* U */   {0x3F,0x40,0x40,0x40,0x3F},
    /* V */   {0x1F,0x20,0x40,0x20,0x1F},
    /* W */   {0x7F,0x20,0x18,0x20,0x7F},
    /* X */   {0x63,0x14,0x08,0x14,0x63},
    /* Y */   {0x03,0x04,0x78,0x04,0x03},
    /* Z */   {0x61,0x51,0x49,0x45,0x43},
};

void sh_draw_char(int x, int y, char ch, uint16_t fg, uint8_t scale)
{
    if (ch < ' ' || ch > 'Z') ch = ' ';
    const uint8_t *g = F5x7[ch - ' '];
    for (int col = 0; col < 5; col++) {
        uint8_t bits = g[col];
        for (int row = 0; row < 7; row++) {
            if (bits & (1 << row)) {
                sh_fill_rect(x + col * scale, y + row * scale, scale, scale, fg);
            }
        }
    }
}

void sh_draw_text(int x, int y, const char *s, uint16_t fg, uint8_t scale)
{
    int cx = x;
    for (; *s; s++) {
        sh_draw_char(cx, y, *s, fg, scale);
        cx += (5 + 1) * scale;
    }
}

/* ---- flush whole framebuffer to JD9853A over SPI ---------------------- */
void sh_flush(void)
{
    if (!inited || !panel_on) return;
    display.pushImage(0, 0, SCR_W, SCR_H, fb);
}

/* ---- touch (AXS5106L, 坐标已按 setRotation 映射到横屏 320x172) -------- */
bool sh_touch(int *x, int *y)
{
    if (!inited) return false;
    int32_t tx, ty;
    if (display.getTouch(&tx, &ty)) {
        if (x) *x = (int)tx;
        if (y) *y = (int)ty;
        return true;
    }
    return false;
}

bool sh_touch_ready(void) { return touch_ok; }

/* ---- backlight + panel power (F06) ------------------------------------ */
void sh_bl_set_pct(int pct)
{
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    /* nRF52 analogWrite is 8-bit (0..255). */
    analogWrite(LCD_BL_PIN, (pct * 255) / 100);
}

void sh_panel_sleep(bool en)
{
    panel_on = !en;
    if (!inited) return;
    if (en) {
        sh_bl_set_pct(0);
        sh_clear(COL_BLACK);
        sh_flush();
    } else {
        sh_bl_set_pct(BL_ON_DUTTY_PCT);
    }
}
