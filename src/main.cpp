#include "config.h"
#include "screen_hal.h"
#include "imu_service.h"
#include "gesture.h"
#include "audio_service.h"
#include "animation.h"
#include "power_manager.h"
#include "app_state.h"
#include "music_service.h"

#include <Arduino.h>
#include <Adafruit_TinyUSB.h>

static uint32_t next_frame = 0;

void setup(void)
{
    Serial.begin(115200);
    /* wait briefly for USB CDC to come up (don't block forever) */
    for (int i = 0; i < 30 && !Serial; i++) delay(10);

    LOG_I("MAIN", "Smart Emotion Earring boot (nRF52840 + JD9853A)");

    bool lcd_ok = (screen_hal_init() == 0);
    if (!lcd_ok) {
        LOG_E("MAIN", "screen init failed");
    }

    /* boot splash so the panel is alive early */
    sh_clear(COL_BG);
    sh_draw_text(SCR_W / 2 - 30, SCR_H / 2, "EARRING", COL_ACCENT, 2);
    sh_draw_text(SCR_W / 2 - 18, SCR_H / 2 + 24, "boot...", COL_DIM, 1);
    sh_flush();

    bool imu_ok = (imu_service_init() == 0);    /* begins 1-2s static baseline */
    audio_service_init();  /* PDM stream starts on demand */
    music_service_init();
    app_state_init();

    /* Visible hardware self-test: never hide the failing subsystem behind a
     * generic ERROR screen. Short button switches Bird/Zodiac after boot. */
    if (lcd_ok) {
        sh_clear(RGB565(7, 10, 25));
        sh_draw_text(104, 34, "AURA HARDWARE", COL_WHITE, 1);
        sh_draw_text(74, 62, "LCD", COL_DIM, 1);
        sh_draw_text(170, 62, lcd_ok ? "OK" : "FAIL", lcd_ok ? COL_LEAF : COL_ANGRY, 1);
        sh_draw_text(74, 80, "TOUCH", COL_DIM, 1);
        sh_draw_text(170, 80, sh_touch_ready() ? "OK" : "FAIL", sh_touch_ready() ? COL_LEAF : COL_ANGRY, 1);
        sh_draw_text(74, 98, "IMU", COL_DIM, 1);
        sh_draw_text(170, 98, imu_ok ? "OK" : "FAIL", imu_ok ? COL_LEAF : COL_ANGRY, 1);
        sh_draw_text(68, 126, "SWIPE: BIRD / ZODIAC", COL_DIM, 1);
        sh_flush();
        delay(1400);
    }

    LOG_I("MAIN", "entering main loop");
    next_frame = millis();
}

void loop(void)
{
    uint32_t now = millis();
    uint32_t period = (anim_mode() == MODE_BIRD) ? BIRD_FRAME_PERIOD_MS
                                                 : UI_FRAME_PERIOD_MS;
    if (now >= next_frame) {
        app_state_tick(now);
        next_frame = now + period;
    }
    uint32_t remaining = (next_frame > now) ? (next_frame - now) : 0;
    if (remaining == 0) remaining = 1;
    delay(remaining);
}
