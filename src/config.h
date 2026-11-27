#ifndef EARRING_CONFIG_H
#define EARRING_CONFIG_H

#include <inttypes.h>
#include <stddef.h>

/* ---- Screen geometry (JD9853A, 横屏 landscape 320x172) ----------------- */
/* 原生竖屏 172x320；V1 飞鸟需求要求横屏 320x172，由 setRotation(1) 实现。 */
#define SCR_W           320
#define SCR_H           172
#define SCR_FB_BYTES    (SCR_W * SCR_H * 2)   /* 110080 bytes RGB565 */

/* ---- Timing ----------------------------------------------------------- */
#define UI_FRAME_PERIOD_MS   50      /* 20 fps (V1 holographic bird) */
#define BIRD_FRAME_PERIOD_MS 50      /* 单一飞鸟模式，不再减半 */
#define GESTURE_COOLDOWN_MS  750     /* V1 事件冷却 650-900ms */
#define TAP_DEBOUNCE_MS      200
#define BTN_DEBOUNCE_MS      30
#define ACTION_TIMEOUT_MS    1500

/* V1：屏幕常亮，不做息屏/调光。以下保留仅供底层引用，实际不进入 sleep。 */
#define IDLE_DIM_MS          20000
#define IDLE_SLEEP_MS        30000
#define BL_DIM_DUTTY_PCT     100     /* 常亮，不调暗 */
#define BL_ON_DUTTY_PCT      100

/* ---- IMU sampling ----------------------------------------------------- */
#define IMU_SAMPLE_HZ        50      /* V1: 50Hz 起步 */
#define IMU_SAMPLE_PERIOD_MS (1000 / IMU_SAMPLE_HZ)
#define IMU_BASELINE_MS      1500    /* 1-2s 静态基准 */
#define IMU_LP_ALPHA         0.2f

/* ---- V1 动作判定启动参数（需实测标定，非最终阈值）-------------------- */
/* 文档 §5.2：先打印六轴数据确定轴向，再用这些区间做第一轮判定。 */
#define GEST_NOD_TH_DEGS     50.0f   /* 点头 pitch(gx) 峰值 °/s */
#define GEST_SHAKE_TH_DEGS   60.0f   /* 摇头: 三轴角速度模值 °/s */
#define GEST_TILT_DEG        16.0f   /* 歪头保持倾角 */
#define GEST_TILT_HOLD_MS    400
#define GEST_QUICK_TH_DEGS   150.0f  /* 用力晃: 三轴角速度模值 °/s */
#define GEST_WIN_MS          800

/* ---- Audio (V1 已禁用，保留接口) -------------------------------------- */
#define AUDIO_PCM_RATE       16000
#define AUDIO_RMS_WIN_MS     30
#define AUDIO_BLOCKS_PER_SEC (1000 / AUDIO_RMS_WIN_MS)
#define AUDIO_NOISE_FLOOR    8
#define AUDIO_BURST_TH       75

/* ---- Logging ---------------------------------------------------------- */
#ifndef LOG_LEVEL
#define LOG_LEVEL 3
#endif
/* V1 §5.3：串口打印 IMU 六轴 + 候选/接受事件。正式 UI 关文本叠层但保留串口日志。 */
#ifndef DEBUG_IMU
#define DEBUG_IMU 1
#endif
void earring_log(const char *tag, const char *fmt, ...);

#if LOG_LEVEL >= 1
#define LOG_E(tag, ...) earring_log(tag, "E: " __VA_ARGS__)
#else
#define LOG_E(tag, ...)
#endif
#if LOG_LEVEL >= 2
#define LOG_W(tag, ...) earring_log(tag, "W: " __VA_ARGS__)
#else
#define LOG_W(tag, ...)
#endif
#if LOG_LEVEL >= 3
#define LOG_I(tag, ...) earring_log(tag, "I: " __VA_ARGS__)
#else
#define LOG_I(tag, ...)
#endif
#if LOG_LEVEL >= 4
#define LOG_D(tag, ...) earring_log(tag, "D: " __VA_ARGS__)
#else
#define LOG_D(tag, ...)
#endif

#endif /* EARRING_CONFIG_H */
