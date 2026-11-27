#include "power_manager.h"
#include "config.h"
#include "screen_hal.h"
#include <Arduino.h>

static power_state_t s_state = POWER_AWAKE;
static uint32_t s_last_active;

void power_init(void)
{
    s_state = POWER_AWAKE;
    s_last_active = millis();
    sh_bl_set_pct(BL_ON_DUTTY_PCT);
}

void power_poke(void)
{
    s_last_active = millis();
    if (s_state != POWER_AWAKE) {
        power_wake();
    }
}

void power_wake(void)
{
    if (s_state == POWER_SLEEP) {
        sh_panel_sleep(false);
    }
    s_state = POWER_AWAKE;
    sh_bl_set_pct(BL_ON_DUTTY_PCT);
    s_last_active = millis();
    LOG_I("PWR", "awake");
}

power_state_t power_tick(uint32_t now_ms)
{
#if DEBUG_ALWAYS_ON
    s_state = POWER_AWAKE;
    return s_state;
#else
    if (s_state == POWER_AWAKE) {
        if (now_ms - s_last_active >= IDLE_SLEEP_MS) {
            s_state = POWER_SLEEP;
            sh_panel_sleep(true);
            LOG_I("PWR", "sleep");
        } else if (now_ms - s_last_active >= IDLE_DIM_MS) {
            s_state = POWER_DIM;
            sh_bl_set_pct(BL_DIM_DUTTY_PCT);
            LOG_I("PWR", "dim");
        }
    } else if (s_state == POWER_DIM) {
        if (now_ms - s_last_active >= IDLE_SLEEP_MS) {
            s_state = POWER_SLEEP;
            sh_panel_sleep(true);
            LOG_I("PWR", "sleep");
        }
    }
    return s_state;
#endif
}

power_state_t power_state(void) { return s_state; }
bool power_sleeping(void) { return s_state == POWER_SLEEP; }
