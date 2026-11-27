#include "imu_service.h"
#include "config.h"

#include <Arduino.h>
#include <Wire.h>
#include "LSM6DS3.h"
#include <math.h>

/* XIAO nRF52840 Plus onboard LSM6DS3 (I2C 0x6A, SDA=D4/SCL=D5). */
static LSM6DS3 myIMU(I2C_MODE, 0x6A);
static bool imu_ok = false;

/* I2C scan result: first ACK'ed address (0 = none / not scanned).
 * Populated only when begin() fails, to diagnose missing IMU. */
static uint8_t i2c_found = 0;

/* low-pass state */
static float lpx, lpy, lpz;   /* accel g */
static float lgx, lgy, lgz;   /* gyro rad/s */
static float gyro_bias_x, gyro_bias_y, gyro_bias_z;
static float gyro_bias_sum_x, gyro_bias_sum_y, gyro_bias_sum_z;
static bool  first = true;

/* baseline */
static float base_roll_deg;
static uint32_t baseline_n;
static float baseline_roll_sum;

static float acc_mag_g;

#define DPS_TO_RAD  (3.14159265f / 180.0f)

/* Scan I2C bus 1..126, return first address that ACKs (0 = none). */
static uint8_t scan_i2c(void)
{
    for (uint8_t a = 1; a < 127; a++) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() == 0) return a;
    }
    return 0;
}

static uint8_t read_who_am_i(void)
{
    Wire.beginTransmission(0x6A);
    Wire.write(0x0F);
    if (Wire.endTransmission(false) != 0) return 0;
    if (Wire.requestFrom((uint8_t)0x6A, (uint8_t)1) != 1) return 0;
    return Wire.read();
}

static float roll_from_accel(float ax, float ay, float az)
{
    return atan2f(ax, sqrtf(ay * ay + az * az)) * 180.0f / 3.14159265f;
}

int imu_service_init(void)
{
    Wire.begin();
    Wire.setClock(400000);
    /* tighten ranges for gesture sensitivity (±4g, ±500dps) */
    myIMU.settings.accelRange = 4;
    myIMU.settings.gyroRange = 500;
    int begin_result = myIMU.begin();
    uint8_t who = read_who_am_i();
    if (begin_result != 0 && who != 0x69) {
        LOG_E("IMU", "begin failed, scanning I2C bus...");
        i2c_found = scan_i2c();
        LOG_E("IMU", "I2C scan -> 0x%02X", i2c_found);
        imu_ok = false;
        return -1;
    }
    imu_ok = true;
    i2c_found = 0x6A;
    baseline_n = 0;
    baseline_roll_sum = 0.0f;
    gyro_bias_x = gyro_bias_y = gyro_bias_z = 0.0f;
    gyro_bias_sum_x = gyro_bias_sum_y = gyro_bias_sum_z = 0.0f;
    first = true;
    LOG_I("IMU", "init ok begin=%d who=0x%02X D14=INT1", begin_result, who);
    return 0;
}

int imu_service_read(imu_sample_t *out)
{
    if (!imu_ok) return -1;

    /* Seeed LSM6DS3 returns accel in g, gyro in dps -> convert to rad/s */
    float ax = myIMU.readFloatAccelX();
    float ay = myIMU.readFloatAccelY();
    float az = myIMU.readFloatAccelZ();
    float gx = myIMU.readFloatGyroX() * DPS_TO_RAD;
    float gy = myIMU.readFloatGyroY() * DPS_TO_RAD;
    float gz = myIMU.readFloatGyroZ() * DPS_TO_RAD;

    if (first) {
        lpx = ax; lpy = ay; lpz = az;
        lgx = gx; lgy = gy; lgz = gz;
        first = false;
    } else {
        float al = IMU_LP_ALPHA;
        lpx = lpx + al * (ax - lpx);
        lpy = lpy + al * (ay - lpy);
        lpz = lpz + al * (az - lpz);
        lgx = lgx + al * (gx - lgx);
        lgy = lgy + al * (gy - lgy);
        lgz = lgz + al * (gz - lgz);
    }

    acc_mag_g = sqrtf(ax * ax + ay * ay + az * az);

    /* accumulate baseline roll for ~1.5s */
    if (baseline_n < (uint32_t)((IMU_BASELINE_MS / IMU_SAMPLE_PERIOD_MS))) {
        baseline_roll_sum += roll_from_accel(lpx, lpy, lpz);
        gyro_bias_sum_x += lgx;
        gyro_bias_sum_y += lgy;
        gyro_bias_sum_z += lgz;
        baseline_n++;
        if (baseline_n == (uint32_t)(IMU_BASELINE_MS / IMU_SAMPLE_PERIOD_MS)) {
            base_roll_deg = baseline_roll_sum / baseline_n;
            gyro_bias_x = gyro_bias_sum_x / baseline_n;
            gyro_bias_y = gyro_bias_sum_y / baseline_n;
            gyro_bias_z = gyro_bias_sum_z / baseline_n;
            LOG_I("IMU", "baseline roll=%.1f gyro_bias=%.3f,%.3f,%.3f rad/s",
                  base_roll_deg, gyro_bias_x, gyro_bias_y, gyro_bias_z);
        }
    }

    out->ax = lpx; out->ay = lpy; out->az = lpz;
    if (!imu_service_baseline_ready()) {
        /* Calibration samples must never be interpreted as user motion. */
        out->gx = out->gy = out->gz = 0.0f;
    } else {
        out->gx = lgx - gyro_bias_x;
        out->gy = lgy - gyro_bias_y;
        out->gz = lgz - gyro_bias_z;

        /* Slowly follow residual temperature drift only while unmistakably
         * stationary. This prevents a fixed gyro offset from creating fake
         * gestures and increasing ENERGY while the device is on a table. */
        float corrected_mag = sqrtf(out->gx * out->gx + out->gy * out->gy + out->gz * out->gz);
        if (corrected_mag < 0.10f && fabsf(acc_mag_g - 1.0f) < 0.08f) {
            const float k = 0.002f;
            gyro_bias_x += k * (lgx - gyro_bias_x);
            gyro_bias_y += k * (lgy - gyro_bias_y);
            gyro_bias_z += k * (lgz - gyro_bias_z);
        }
    }

    return 0;
}

bool imu_service_baseline_ready(void)
{
    return baseline_n >= (uint32_t)(IMU_BASELINE_MS / IMU_SAMPLE_PERIOD_MS);
}

float imu_service_roll_deg(void)
{
    float r = roll_from_accel(lpx, lpy, lpz) - base_roll_deg;
    if (r > 180.0f) r -= 360.0f;
    if (r < -180.0f) r += 360.0f;
    return r;
}

float imu_service_acc_mag(void) { return acc_mag_g; }

/* First I2C address that ACKed during the post-failure scan (0 = none).
 * 0x6A when begin() succeeded. Used by the on-screen diagnostic. */
uint8_t imu_service_i2c_found(void) { return i2c_found; }

/* True when imu_service_init() completed successfully. */
bool imu_service_ok(void) { return imu_ok; }
