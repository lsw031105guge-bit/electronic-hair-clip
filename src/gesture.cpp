#include "gesture.h"
#include "config.h"
#include "imu_service.h"
#include <Arduino.h>
#include <string.h>
#include <math.h>

/* Sliding window of gyro/acc samples for short-window classification (F02). */
#define WIN_LEN 32   /* ~600ms at 52Hz */
typedef struct {
    float gx, gy, gz;
    float amag;
    uint32_t t;
} win_t;

static win_t win[WIN_LEN];
static int win_head;
static bool win_full;

static gesture_t pending;       /* last recognised, consumed by take() */
static uint32_t last_gesture_ms; /* cooldown */
static bool motion_armed;
static uint32_t quiet_since;
static bool tilt_latched;

/* accumulators for alternating peak detection (shake) */
static float gyro_yaw_peak;
static float gyro_pitch_peak;
static float gyro_mag_peak;     /* 三轴角速度模值峰值, 轴向无关 */
static float acc_peak;

static int tilt_state;          /* 0 none, -1 L, +1 R */
static uint32_t tilt_since;

void gesture_init(void)
{
    memset(win, 0, sizeof(win));
    win_head = 0;
    win_full = false;
    pending = GEST_NONE;
    last_gesture_ms = 0;
    motion_armed = false;
    quiet_since = 0;
    tilt_latched = false;
    gyro_yaw_peak = 0;
    gyro_pitch_peak = 0;
    gyro_mag_peak = 0;
    acc_peak = 0;
    tilt_state = 0;
    tilt_since = 0;
}

static float fabsf2(float v) { return v < 0 ? -v : v; }

static void push(const imu_sample_t *s, uint32_t now)
{
    win[win_head].gx = s->gx;
    win[win_head].gy = s->gy;
    win[win_head].gz = s->gz;
    win[win_head].amag = imu_service_acc_mag();
    win[win_head].t = now;
    win_head = (win_head + 1) % WIN_LEN;
    if (win_head == 0) win_full = true;
}

static void emit(gesture_t g, uint32_t now)
{
    pending = g;
    last_gesture_ms = now;
    motion_armed = false;
    quiet_since = 0;
}

void gesture_feed(const imu_sample_t *s, uint32_t now_ms)
{
    if (!imu_service_baseline_ready()) {
        push(s, now_ms);
        return;
    }
    push(s, now_ms);

    /* peak tracking over the window */
    float yaw_peak = 0, pitch_peak = 0, gmag_peak = 0, amax = 0;
    int n = win_full ? WIN_LEN : win_head;
    for (int i = 0; i < n; i++) {
        float gx = win[i].gx, gy = win[i].gy, gz = win[i].gz;
        float gmag = sqrtf(gx * gx + gy * gy + gz * gz);  /* 三轴模值, 轴向无关 */
        if (fabsf2(gz) > fabsf2(yaw_peak))   yaw_peak   = gz;   /* Z = yaw  (head turn) */
        if (fabsf2(gx) > fabsf2(pitch_peak)) pitch_peak = gx;   /* X = pitch (nod) */
        if (gmag > gmag_peak) gmag_peak = gmag;
        if (win[i].amag > amax) amax = win[i].amag;
    }
    gyro_yaw_peak   = yaw_peak;
    gyro_pitch_peak = pitch_peak;
    gyro_mag_peak   = gmag_peak;
    acc_peak = amax;

    const float nod_th=GEST_NOD_TH_DEGS*(float)M_PI/180.0f, shake_th=GEST_SHAKE_TH_DEGS*(float)M_PI/180.0f, quick_th=GEST_QUICK_TH_DEGS*(float)M_PI/180.0f;
    const float RAD2DPS = 180.0f / (float)M_PI;
    const float gx = s->gx, gy = s->gy, gz = s->gz;
    const float current_gmag = sqrtf(gx * gx + gy * gy + gz * gz);
    const float current_roll = imu_service_roll_deg();

    /* Edge-triggered recognition: after one gesture, require at least 250 ms
     * of genuinely quiet, near-neutral posture before accepting another one.
     * A held angle, old window peak, or gyro DC offset can no longer repeatedly
     * charge ENERGY while the product is stationary. */
    const bool neutral = current_gmag < (18.0f / RAD2DPS) &&
                         fabsf2(imu_service_acc_mag() - 1.0f) < 0.12f;
    if (fabsf2(current_roll) < 10.0f) tilt_latched = false;
    if (!motion_armed) {
        if (neutral) {
            if (quiet_since == 0) quiet_since = now_ms;
            if (now_ms - quiet_since >= 250) motion_armed = true;
        } else {
            quiet_since = 0;
        }
        return;
    }
    if (now_ms - last_gesture_ms < GESTURE_COOLDOWN_MS) return;

    /* Classify the current threshold crossing, not a stale maximum retained
     * in the 600 ms diagnostics window. */
    if (current_gmag >= quick_th || fabsf2(imu_service_acc_mag() - 1.0f) > 0.55f) {
        emit(GEST_JOLT, now_ms);
        LOG_I("GST", "JOLT gmag=%.1f acc=%.2f", current_gmag * RAD2DPS, imu_service_acc_mag());
        return;
    }

    if (fabsf2(gx) >= nod_th && fabsf2(gx) >= fabsf2(gy) && fabsf2(gx) >= fabsf2(gz)) {
        emit(GEST_NOD, now_ms);
        LOG_I("GST", "NOD pitch=%.1f", gx * RAD2DPS);
        return;
    }

    if (current_gmag >= shake_th) {
        emit(GEST_SHAKE, now_ms);
        LOG_I("GST", "SHAKE gmag=%.1f", current_gmag * RAD2DPS);
        return;
    }

    /* TILT: sustained roll angle */
    float roll = current_roll;
    if (!tilt_latched && fabsf2(roll) >= GEST_TILT_DEG) {
        if (tilt_state == 0) {
            tilt_state = (roll < 0) ? -1 : +1;
            tilt_since = now_ms;
        }
        if (now_ms - tilt_since >= GEST_TILT_HOLD_MS && tilt_state != 0) {
            emit(tilt_state < 0 ? GEST_TILT_L : GEST_TILT_R, now_ms);
            tilt_latched = true;
            tilt_state = 0;
        }
    } else {
        tilt_state = 0;
    }
}

gesture_t gesture_take(uint32_t now_ms)
{
    gesture_t g = pending;
    pending = GEST_NONE;
    return g;
}

void gesture_debug(float *gyro_peak, float *acc_peak_out, float *roll)
{
    float p = (fabsf2(gyro_yaw_peak) > fabsf2(gyro_pitch_peak))
              ? gyro_yaw_peak : gyro_pitch_peak;
    if (gyro_peak) *gyro_peak = p;
    if (acc_peak_out) *acc_peak_out = acc_peak;
    if (roll) *roll = imu_service_roll_deg();
}
