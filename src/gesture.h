#ifndef EARRING_GESTURE_H
#define EARRING_GESTURE_H

#include "imu_service.h"
#include "ui_assets.h"

/* Gesture classifier (F02): short-window 6-axis classification with dynamic
 * thresholds, per-gesture cooldown (~1s), and a static baseline requirement. */

void gesture_init(void);

/* Feed a filtered IMU sample with a timestamp (ms since boot). */
void gesture_feed(const imu_sample_t *s, uint32_t now_ms);

/* Returns the most recent recognised gesture (GEST_NONE if none) and clears it.
 * Also emits GEST_TAP on detected knock/jolt-light. */
gesture_t gesture_take(uint32_t now_ms);

/* Debug peek for tuning. */
void gesture_debug(float *gyro_peak, float *acc_peak, float *roll);

#endif /* EARRING_GESTURE_H */
