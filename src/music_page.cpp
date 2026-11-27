#include "music_page.h"
#include "music_service.h"
#include "screen_hal.h"
#include "ui_assets.h"
#include "bird_asset.h"
#include "config.h"

#include <Arduino.h>
#include <avr/pgmspace.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define MBG       RGB565(4,7,19)
#define MLAV      RGB565(185,166,255)
#define MWHITE    RGB565(242,246,255)
#define MMUTED    RGB565(102,116,154)
#define MCYAN     RGB565(91,220,238)
#define MPINK     RGB565(215,151,255)
#define MCARD     RGB565(11,17,38)

static bool down, zodiac_requested;
static int start_x;

void music_page_init(void) { down = zodiac_requested = false; }
void music_page_touch_down(int x, int, uint32_t) { down = true; start_x = x; }
void music_page_touch_move(int, int, uint32_t) {}
void music_page_touch_up(int x, int, uint32_t)
{
    if (!down) return;
    down = false;
    if (x - start_x > 35) zodiac_requested = true;
}
bool music_page_take_zodiac_request(void)
{
    bool value = zodiac_requested;
    zodiac_requested = false;
    return value;
}

static uint32_t hash32(uint32_t x)
{
    x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x;
}

static void background(uint32_t now)
{
    /* Deep-space gradient bands and sparse moving dust. */
    sh_fill_rect(0, 0, 320, 34, RGB565(7,10,25));
    sh_fill_rect(0, 34, 320, 74, RGB565(5,8,22));
    sh_fill_rect(0, 108, 320, 64, MBG);
    for (int i = 0; i < 29; i++) {
        uint32_t q = hash32(0xB17u + i * 83u);
        int x = (q + now / (95 + (i % 5) * 21)) % 320;
        int y = ((q >> 9) + i * 11) % 172;
        sh_draw_circle(x, y, i % 13 == 0 ? 2 : 1,
                       i % 6 ? RGB565(30,43,77) : MLAV, true);
    }
    /* A soft aurora ribbon visually joins the bird and track information. */
    for (int x = 0; x < 320; x += 2) {
        int y = 143 + (int)(3.0f * sinf(x * 0.054f + now * 0.0021f));
        sh_set_pixel(x, y, RGB565(24,42,78));
        if ((x & 6) == 0) sh_set_pixel(x, y + 2, RGB565(14,29,57));
    }
}

static uint16_t blend565(uint16_t src, uint16_t dst, uint8_t alpha)
{
    int sr=(src>>11)&31, sg=(src>>5)&63, sb=src&31;
    int dr=(dst>>11)&31, dg=(dst>>5)&63, db=dst&31;
    return (uint16_t)(((sr*alpha+dr*(15-alpha))/15<<11) |
                      ((sg*alpha+dg*(15-alpha))/15<<5) |
                      ((sb*alpha+db*(15-alpha))/15));
}

static void mini_bird(uint32_t now, bool playing)
{
    const int cx = 68;
    int cy = 84 + (int)((playing ? 3.0f : 1.0f) * sinf(now * (playing ? .0044f : .0017f)));
    float angle = playing ? .045f * sinf(now * .0031f) : 0.0f;
    float breath = playing ? 1.0f + .025f * sinf(now * .0064f) : .96f;
    float sx = .49f * breath, sy = .49f / breath;
    float ca = cosf(angle), sa = sinf(angle);

    /* Halo/orbit keeps moving while music plays; paused becomes a quiet perch. */
    int orbit_rx = playing ? 57 : 52;
    sh_draw_ellipse(cx, cy + 2, orbit_rx, 31, RGB565(36,49,91), false);
    sh_draw_ellipse(cx, cy + 2, orbit_rx - 7, 24, RGB565(21,34,70), false);
    float phase = now * (playing ? .0022f : .00055f);
    int ox = cx + (int)(orbit_rx * cosf(phase));
    int oy = cy + 2 + (int)(31 * sinf(phase));
    sh_draw_circle(ox, oy, 4, RGB565(41,57,103), false);
    sh_draw_circle(ox, oy, 2, playing ? MCYAN : MMUTED, true);

    /* Reuse the existing detailed AURA bird asset at jewellery scale. */
    for (int py = 0; py < AURA_BIRD_H; py++) {
        for (int px = 0; px < AURA_BIRD_W; px++) {
            int i = py * AURA_BIRD_W + px;
            uint8_t packed = pgm_read_byte(&aura_bird_alpha4[0][i >> 1]);
            uint8_t alpha = (i & 1) ? (packed & 15) : (packed >> 4);
            if (!alpha) continue;
            if (!playing) alpha = (uint8_t)((alpha * 11) / 15 + 2);
            float lx = (px - AURA_BIRD_W * .5f) * sx;
            float ly = (py - AURA_BIRD_H * .5f) * sy;
            int x = cx + (int)(lx * ca - ly * sa);
            int y = cy + (int)(lx * sa + ly * ca);
            if ((unsigned)x >= SCR_W || (unsigned)y >= SCR_H) continue;
            uint16_t src = pgm_read_word(&aura_bird_rgb565[0][i]);
            sh_set_pixel(x, y, blend565(src, sh_get_pixel(x, y), alpha));
        }
    }

    if (playing) {
        /* Wing glints and rising notes make the static illustration feel alive. */
        for (int i = 0; i < 3; i++) {
            float p = fmodf(now * .00028f + i * .34f, 1.0f);
            int nx = 26 + i * 31 + (int)(4 * sinf(p * 6.28f));
            int ny = 127 - (int)(p * 72);
            sh_draw_circle(nx, ny, p < .6f ? 2 : 1, i & 1 ? MPINK : MCYAN, true);
        }
    } else {
        sh_draw_hline(30, 122, 77, RGB565(42,52,82));
    }
}

static void rotating_artwork(uint32_t now, bool playing)
{
    const int cx = 68, cy = 84, radius = 47;
    const uint16_t *art = music_service_artwork();
    float angle = now * (playing ? .00034f : .00004f);
    float ca = cosf(angle), sa = sinf(angle);

    sh_draw_circle(cx, cy, radius + 8, RGB565(24,33,66), true);
    sh_draw_circle(cx, cy, radius + 6, playing ? MLAV : MMUTED, false);
    sh_draw_circle(cx, cy, radius + 3, RGB565(12,17,37), true);
    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius; dx <= radius; dx++) {
            if (dx*dx + dy*dy > radius*radius) continue;
            float ux = (dx * ca + dy * sa) * (31.0f / radius);
            float uy = (-dx * sa + dy * ca) * (31.0f / radius);
            int sx = 32 + (int)ux, sy = 32 + (int)uy;
            if ((unsigned)sx < 64 && (unsigned)sy < 64)
                sh_set_pixel(cx + dx, cy + dy, art[sy * 64 + sx]);
        }
    }
    sh_draw_circle(cx, cy, 9, RGB565(8,11,24), true);
    sh_draw_circle(cx, cy, 5, playing ? MCYAN : MMUTED, false);
    sh_draw_circle(cx, cy, 2, MWHITE, true);
    if (playing) {
        int glint_x = cx + (int)(39 * cosf(-angle * .7f));
        int glint_y = cy + (int)(39 * sinf(-angle * .7f));
        sh_draw_circle(glint_x, glint_y, 2, MWHITE, true);
    }
}

static void status_pill(int x, int y, const char *label, bool active)
{
    int w = (int)strlen(label) * 6 + 14;
    uint16_t bg = active ? RGB565(16,48,65) : RGB565(22,26,48);
    uint16_t fg = active ? MCYAN : MMUTED;
    sh_fill_rect(x + 4, y, w - 8, 13, bg);
    sh_draw_circle(x + 4, y + 6, 6, bg, true);
    sh_draw_circle(x + w - 5, y + 6, 6, bg, true);
    sh_draw_circle(x + 6, y + 6, 2, fg, true);
    sh_draw_text(x + 12, y + 3, label, fg, 1);
}

static void text_window(const char *src, char *dst, size_t visible, uint32_t now)
{
    size_t len = strlen(src);
    if (len <= visible) {
        strncpy(dst, src, visible);
        dst[len] = 0;
        return;
    }
    size_t cycle = len + 4;
    size_t offset = (now / 330) % cycle;
    for (size_t i = 0; i < visible; i++) {
        size_t p = (offset + i) % cycle;
        dst[i] = p < len ? src[p] : ' ';
    }
    dst[visible] = 0;
}

static void time_text(uint32_t seconds, char out[12])
{
    snprintf(out, 12, "%lu:%02lu", (unsigned long)(seconds / 60),
             (unsigned long)(seconds % 60));
}

void music_page_tick(uint32_t now)
{
    const bool connected = music_service_connected();
    const bool media_ready = music_service_ready();
    const bool has_track = music_service_has_track();
    const bool is_playing = music_service_playing();
    sh_clear(MBG);
    background(now);

    sh_draw_text(13, 10, "AURA", MWHITE, 1);
    sh_draw_vline(45, 8, 12, RGB565(49,60,91));
    sh_draw_text(54, 10, "NOW PLAYING", MLAV, 1);
    const char *link_label = !connected ? "PAIR PHONE" :
                             (media_ready ? "LINKED" : "PAIRING");
    int pill_x = !connected ? 234 : (media_ready ? 258 : 250);
    status_pill(pill_x, 7, link_label, media_ready);
    sh_draw_hline(12, 27, 296, RGB565(24,34,63));
    if (music_service_has_artwork()) rotating_artwork(now, is_playing);
    else mini_bird(now, is_playing);

    /* Track information sits on a low-contrast glass-like panel. */
    sh_fill_rect(132, 38, 176, 101, MCARD);
    sh_draw_vline(132, 46, 84, RGB565(49,65,114));
    sh_draw_text(143, 47, is_playing ? "PLAYING" : "PAUSED", is_playing ? MCYAN : MMUTED, 1);

    char line[26];
    if (has_track) text_window(music_service_title(), line, 14, now);
    else strcpy(line, connected ? "WAITING FOR MUSIC" : "CONNECT PHONE");
    sh_draw_text(143, 63, line, MWHITE, 2);

    if (has_track && music_service_artist()[0])
        text_window(music_service_artist(), line, 24, now + 900);
    else
        strcpy(line, connected ? "OPEN A MUSIC APP" : "BLUETOOTH LE");
    sh_draw_text(143, 83, line, MLAV, 1);

    if (has_track && music_service_album()[0]) {
        text_window(music_service_album(), line, 24, now + 1700);
        sh_draw_text(143, 96, line, MMUTED, 1);
    }

    uint32_t elapsed = music_service_elapsed_s(now);
    uint32_t duration = music_service_duration_s();
    sh_fill_rect(143, 113, 153, 2, RGB565(37,44,73));
    int progress = duration ? (int)((uint64_t)elapsed * 153 / duration) : 0;
    if (progress > 153) progress = 153;
    if (progress > 0) sh_fill_rect(143, 113, progress, 2, MCYAN);
    sh_draw_circle(143 + progress, 114, 3, is_playing ? MCYAN : MWHITE, true);

    char left[12], right[12];
    time_text(elapsed, left); time_text(duration, right);
    sh_draw_text(143, 122, left, MMUTED, 1);
    sh_draw_text(267, 122, duration ? right : "--:--", MMUTED, 1);

    /* Playback glyph and a restrained audio-reactive equalizer. */
    if (is_playing) {
        sh_fill_rect(187, 147, 3, 9, MWHITE);
        sh_fill_rect(194, 147, 3, 9, MWHITE);
    } else {
        sh_draw_line(189, 146, 189, 157, MWHITE);
        sh_draw_line(189, 146, 198, 151, MWHITE);
        sh_draw_line(198, 151, 189, 157, MWHITE);
    }
    for (int i = 0; i < 5; i++) {
        int h = is_playing ? 3 + (int)(8 * (0.5f + 0.5f * sinf(now * .009f + i * 1.7f))) : 3;
        sh_fill_rect(218 + i * 6, 157 - h, 2, h, i & 1 ? MPINK : MCYAN);
    }

    for (int i = 0; i < 13; i++) {
        int x = 124 + i * 6;
        sh_draw_circle(x, 166, i == 12 ? 2 : 1,
                       i == 12 ? MCYAN : RGB565(55,67,101), true);
    }
}
