#ifndef EARRING_IMU_SERVICE_H
#define EARRING_IMU_SERVICE_H

#include <stdint.h>
#include <stdbool.h>

/* IMU service: reads LSM6DS3TR-C accel+gyro via Zephyr sensor API, applies
 * a single-pole low-pass, and captures a static baseline at boot (F02). */

typedef struct {
    float ax, ay, az;   /* accel, g */
    float gx, gy, gz;   /* gyro, rad/s */
} imu_sample_t;

int  imu_service_init(void);

/* Read one filtered sample; returns 0 on success. */
int  imu_service_read(imu_sample_t *out);

/* True until the boot baseline has finished collecting (PRD: 1-2s). */
bool imu_service_baseline_ready(void);

/* Basine-corrected tilt angle (deg) around the roll axis (head tilt L/R). */
float imu_service_roll_deg(void);

/* Accel magnitude in g. */
float imu_service_acc_mag(void);

/* Diagnostic: first I2C address that ACKed (0x6A when init ok, 0 = none). */
uint8_t imu_service_i2c_found(void);

/* True when IMU initialised successfully. */
bool imu_service_ok(void);

#endif /* EARRING_IMU_SERVICE_H */
