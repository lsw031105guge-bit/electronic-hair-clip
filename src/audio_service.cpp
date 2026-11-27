#include "audio_service.h"
#include "config.h"

#include <Arduino.h>
#include <Adafruit_TinyUSB.h>
#include <math.h>

/* =====================================================================
 *  PDM / 麦克风录音：暂时禁用
 *  - 按需求先把录音（板载 PDM MIC 采集 + PCM）注释掉
 *  - 原始 PDM 代码用 #if 0 保留，后续恢复录音时打开即可
 *  - 对外接口 (audio_service_init / enable / level / burst) 保持不变
 *  - Reactive 模式仍可演示：level()/burst() 返回基于时间的合成包络，
 *    驱动爱心脉动 / 音量柱 / 飞鸟受惊效果
 * ===================================================================== */
#if 0
# include <PDM.h>
/* Adafruit nRF52 core PDM library. The onboard mic is hard-wired on the
 * Sense variant (PIN_PDM_DIN/CLK/PWR set by variant.h) — no pin setup needed. */
# define SAMPLES 256
static short sampleBuffer[SAMPLES];
static volatile int samplesRead = 0;
static float noise_floor = AUDIO_NOISE_FLOOR;

static void onPDMdata(void)
{
    int bytesAvail = PDM.available();
    if (bytesAvail > (int)sizeof(sampleBuffer)) bytesAvail = sizeof(sampleBuffer);
    PDM.read((void *)sampleBuffer, bytesAvail);
    samplesRead = bytesAvail / 2;   /* 16-bit mono */
}
#endif

static volatile bool enabled = false;
static volatile uint8_t cur_level = 0;   /* 0..100 smoothed */

int audio_service_init(void)
{
    LOG_I("AUD", "init ok (mic disabled, synthetic envelope) rate=%d win=%ums",
          AUDIO_PCM_RATE, AUDIO_RMS_WIN_MS);
    return 0;
}

void audio_service_enable(bool en)
{
    enabled = en;
    if (en) {
        LOG_I("AUD", "stream start (synthetic)");
    } else {
        cur_level = 0;
        LOG_I("AUD", "stream stop");
    }
}

/* Synthetic envelope so the Reactive mode UI stays alive without the mic.
 * Slow sine + fast jitter, range 0..100. */
int audio_service_level(uint8_t *level)
{
    if (!enabled) { *level = 0; return -1; }
    uint32_t t = millis();
    float base   = 35.0f + 30.0f * sinf(t * 0.0015f);
    float jitter = 10.0f * sinf(t * 0.020f);
    float v = base + jitter;
    if (v < 0.0f)   v = 0.0f;
    if (v > 100.0f) v = 100.0f;
    cur_level = (uint8_t)v;
    *level = cur_level;
    return 0;
}

/* Simulate an occasional sudden burst (~every 8s) to trigger the bird
 * "surprised" reaction for demo purposes. */
bool audio_service_burst(void)
{
    uint32_t t = millis();
    static uint32_t last_burst = 0;
    if (last_burst == 0) last_burst = t;
    if (t - last_burst > 8000) {
        last_burst = t;
        return true;
    }
    return false;
}
