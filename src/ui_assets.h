#ifndef EARRING_UI_ASSETS_H
#define EARRING_UI_ASSETS_H

#include <stdint.h>

/* ---- RGB565 palette (deep bg + high-contrast subject, PRD §6.1) ------- */
#define RGB565(r, g, b) \
    (uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | (((b) & 0xF8) >> 3))

#define COL_BG          RGB565(15, 18, 30)    /* deep cool bg */
#define COL_BG_WARM     RGB565(30, 18, 20)    /* warm alt */
#define COL_WHITE       RGB565(245, 245, 245)
#define COL_BLACK       RGB565(8, 8, 12)
#define COL_EYE_WHITE   RGB565(240, 240, 240)
#define COL_PUPIL       RGB565(20, 20, 30)
#define COL_HAPPY       RGB565(255, 196, 60)  /* gold */
#define COL_SHY         RGB565(255, 130, 150) /* pink */
#define COL_ANGRY       RGB565(255, 80, 70)
#define COL_SPEECHLESS  RGB565(150, 170, 200) /* grey-blue */
#define COL_DIZZY       RGB565(180, 130, 240) /* purple */
#define COL_HEART       RGB565(255, 90, 120)
#define COL_BIRD        RGB565(110, 200, 240) /* sky blue body */
#define COL_BIRD_DARK   RGB565(40, 120, 170)
#define COL_BIRD_BEAK   RGB565(255, 190, 60)
#define COL_LEAF        RGB565(90, 200, 130)
#define COL_BAR         RGB565(80, 210, 240)
#define COL_DIM         RGB565(70, 70, 90)
#define COL_ACCENT      RGB565(255, 220, 90)

/* ---- Expression (F01) ------------------------------------------------- */
typedef enum {
    FACE_NORMAL = 0,
    FACE_HAPPY,
    FACE_SHY,
    FACE_ANGRY,
    FACE_SPEECHLESS,
    FACE_DIZZY,
    FACE_COUNT
} face_t;

/* ---- Gesture (F02) ---------------------------------------------------- */
typedef enum {
    GEST_NONE = 0,
    GEST_NOD,
    GEST_SHAKE,
    GEST_TILT_L,
    GEST_TILT_R,
    GEST_JOLT,
    GEST_TAP,        /* light tap / knock */
} gesture_t;

/* ---- Bird state (F03) ------------------------------------------------- */
typedef enum {
    BIRD_IDLE = 0,
    BIRD_TILT_L,
    BIRD_TILT_R,
    BIRD_FLAP,
    BIRD_SHY,
    BIRD_SURPRISED,
    BIRD_SLEEP,
    BIRD_COUNT
} bird_t;

/* ---- Status card (F05) ------------------------------------------------ */
typedef enum {
    STATUS_BUSY = 0,
    STATUS_FREE,
    STATUS_HAPPY,
    STATUS_FOCUS,
    STATUS_COUNT
} status_card_t;

/* ---- App mode (PRD §4.1) ---------------------------------------------- */
typedef enum {
    MODE_EXPRESSION = 0,
    MODE_BIRD,
    MODE_REACTIVE,
    MODE_STATUS,
    MODE_SLEEP,
    MODE_RECORD,   /* P1 placeholder */
    MODE_COUNT
} app_mode_t;

#endif /* EARRING_UI_ASSETS_H */
