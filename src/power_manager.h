#ifndef EARRING_POWER_MANAGER_H
#define EARRING_POWER_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "ui_assets.h"

/* Power manager (F06): Awake -> Dim(20s) -> Sleep(30s).
 * Sleep closes backlight + panel sleep + stops DMIC; tap/button wakes and
 * restores the previous mode. DEBUG_ALWAYS_ON bypasses for bench testing. */

typedef enum {
    POWER_AWAKE = 0,
    POWER_DIM,
    POWER_SLEEP,
} power_state_t;

void power_init(void);

/* Called by app_state on any user interaction to reset the idle timer. */
void power_poke(void);

/* Periodic tick; transitions states based on idle timers. Returns current. */
power_state_t power_tick(uint32_t now_ms);

/* Force a wake-up (tap / button). */
void power_wake(void);

power_state_t power_state(void);
bool power_sleeping(void);

#endif /* EARRING_POWER_MANAGER_H */
