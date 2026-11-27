#include "app_state.h"
#include "config.h"
#include "screen_hal.h"
#include "imu_service.h"
#include "gesture.h"
#include "audio_service.h"
#include "animation.h"
#include "power_manager.h"
#include "zodiac.h"
#include "music_page.h"
#include "music_service.h"
#include <Arduino.h>

/* =============================================================================
 *  V1 应用层 (横屏全息飞鸟)
 *    - 飞鸟与十二星座组成一条连续的左右滑动导航
 *    - 屏幕常亮: 不进入 sleep/调光 (DEBUG_ALWAYS_ON)
 *    - 触摸 AXS5106L -> anim_on_touch (涟漪)
 *    - IMU: 50Hz 采样、零偏校准、单次越阈动作识别
 *    - 音频/录音: 已禁用
 * ========================================================================== */

/* 触摸去抖 */
static bool touch_was_down = false;
static int last_tx = 160, last_ty = 86;
typedef enum { PAGE_BIRD, PAGE_ZODIAC, PAGE_MUSIC } deck_page_t;
static deck_page_t deck_page = PAGE_BIRD;
void app_state_init(void)
{
    anim_init();
    zodiac_init();
    music_page_init();
    power_init();
    gesture_init();

    /* V1: 强制飞鸟模式 */
    anim_set_mode(MODE_BIRD);

    LOG_I("APP", "V1 bird + zodiac swipe deck init");
}

void app_state_on_button(bool short_press)
{
    (void)short_press; /* Navigation is touch-only. */
}

void app_state_on_tap(void)
{
    power_poke();
}

/* IMU 六轴原始数据串口打印 (DEBUG_IMU). 10Hz 节流, 避免刷屏. */
static void imu_debug_print(const imu_sample_t *s, uint32_t now)
{
#if DEBUG_IMU
    static uint32_t last_print;
    if (now - last_print < 100) return;     /* 10Hz */
    last_print = now;
    /* accel: g, gyro: rad/s (imu_service 已把 dps->rad/s) */
    LOG_I("IMU", "ax=%.2f ay=%.2f az=%.2f | gx=%.3f gy=%.3f gz=%.3f | roll=%.1f amag=%.2f",
          s->ax, s->ay, s->az,
          s->gx, s->gy, s->gz,
          imu_service_roll_deg(), imu_service_acc_mag());
#else
    (void)s; (void)now;
#endif
}

void app_state_tick(uint32_t now_ms)
{
    /* V1: 屏幕常亮, 不处理 sleep 分支 */

    /* ---- IMU 采样 + 六轴打印 (50Hz) ---- */
    static uint32_t last_imu;
    if (now_ms - last_imu >= IMU_SAMPLE_PERIOD_MS) {
        last_imu = now_ms;
        imu_sample_t s;
        if (imu_service_read(&s) == 0) {
            imu_debug_print(&s, now_ms);
            /* gesture_feed 暂不接入事件识别 (M4); 保留调用以维持基线采集 */
            gesture_feed(&s, now_ms);
            gesture_t g = gesture_take(now_ms);
            if (g != GEST_NONE && deck_page == PAGE_BIRD) { anim_on_gesture(g); power_poke(); }
        }
    }

    /* ---- 触摸 -> 涟漪 ---- */
    int tx, ty;
    bool touch_down = sh_touch(&tx, &ty);
    if (touch_down) { last_tx=tx; last_ty=ty; if(!touch_was_down){if(deck_page==PAGE_ZODIAC)zodiac_touch_down(tx,ty,now_ms);else if(deck_page==PAGE_MUSIC)music_page_touch_down(tx,ty,now_ms);else anim_touch_down(tx,ty,now_ms);}else{if(deck_page==PAGE_ZODIAC)zodiac_touch_move(tx,ty,now_ms);else if(deck_page==PAGE_MUSIC)music_page_touch_move(tx,ty,now_ms);else anim_touch_move(tx,ty,now_ms);} power_poke(); }
    else if (touch_was_down) {
        if(deck_page==PAGE_ZODIAC) {
            zodiac_touch_up(last_tx,last_ty,now_ms);
            if(zodiac_take_bird_request()) {
                deck_page=PAGE_BIRD;
                anim_set_mode(MODE_BIRD);
                LOG_I("APP", "swipe -> final bird");
            } else if(zodiac_take_music_request()) {
                deck_page=PAGE_MUSIC;
                LOG_I("APP", "swipe -> now playing");
            }
        } else if(deck_page==PAGE_MUSIC) {
            music_page_touch_up(last_tx,last_ty,now_ms);
            if(music_page_take_zodiac_request()) {
                deck_page=PAGE_ZODIAC;
                zodiac_show_last();
                LOG_I("APP", "swipe -> PISCES");
            }
        } else {
            anim_touch_up(last_tx,last_ty,now_ms);
            if(anim_take_zodiac_request()) {
                deck_page=PAGE_ZODIAC;
                zodiac_show_first();
                anim_set_mode(MODE_STATUS);
                LOG_I("APP", "swipe -> ARIES");
            }
        }
    }
    touch_was_down = touch_down;

    /* ---- 渲染 ---- */
    music_service_tick(now_ms);
    if(deck_page==PAGE_ZODIAC) zodiac_tick(now_ms);
    else if(deck_page==PAGE_MUSIC) music_page_tick(now_ms);
    else anim_tick(now_ms);
    sh_flush();
}

app_mode_t app_state_mode(void) { return anim_mode(); }
