#ifndef AURA_MUSIC_SERVICE_H
#define AURA_MUSIC_SERVICE_H

#include <stdint.h>
#include <stdbool.h>

/* BLE now-playing bridge.
 *
 * iOS: reads Apple Media Service directly after the phone pairs with
 *      "AURA Earring" in Bluetooth settings.
 * Android (and optional iOS companion app): accepts newline-delimited fields
 *      through Nordic UART Service; see README for the small wire protocol.
 */
void music_service_init(void);
void music_service_tick(uint32_t now_ms);

bool music_service_connected(void);
bool music_service_ready(void);
bool music_service_has_track(void);
bool music_service_playing(void);
const char *music_service_title(void);
const char *music_service_artist(void);
const char *music_service_album(void);
uint32_t music_service_elapsed_s(uint32_t now_ms);
uint32_t music_service_duration_s(void);
bool music_service_has_artwork(void);
const uint16_t *music_service_artwork(void); /* 64x64 RGB565 */

#endif
