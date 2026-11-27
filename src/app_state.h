#ifndef EARRING_APP_STATE_H
#define EARRING_APP_STATE_H

#include <stdint.h>
#include <stdbool.h>
#include "ui_assets.h"
#include "gesture.h"
#include "power_manager.h"

/* App state machine (PRD §4): mode cycling, event arbitration (§4.3), and
 * power coordination. Single main loop drives it via tick(). */

void app_state_init(void);

/* Button press: short = cycle mode, long>=1.5s = P1 record entry (stub). */
void app_state_on_button(bool short_press);

/* IMU tap wake signal from gesture classifier. */
void app_state_on_tap(void);

/* Main per-frame update: feeds IMU/audio, classifies gestures, arbitrates,
 * runs animation + power. now_ms = uptime ms. */
void app_state_tick(uint32_t now_ms);

app_mode_t app_state_mode(void);

#endif /* EARRING_APP_STATE_H */
