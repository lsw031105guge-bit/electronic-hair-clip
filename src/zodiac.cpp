#include "zodiac.h"
#include "screen_hal.h"
#include "ui_assets.h"
#include "zodiac_font.h"
#include <Arduino.h>
#include <math.h>
#include <string.h>

/* Full-bleed wearable star map: the constellation is the jewellery surface. */
#define ZBG       RGB565(5,8,22)       /* deep indigo */
#define ZBLUE     RGB565(80,132,220)   /* constellation blue */
#define ZLAV      RGB565(191,176,255)  /* spectral lavender */
#define ZWHITE    RGB565(241,246,255)  /* moon white */
#define ZMUTED    RGB565(99,119,164)   /* distant haze */
#define ZGOLD     RGB565(244,202,116)  /* guide star */
static const char* const names[12]={"ARIES","TAURUS","GEMINI","CANCER","LEO","VIRGO","LIBRA","SCORPIO","SAGITTARIUS","CAPRICORN","AQUARIUS","PISCES"};
static uint8_t sign_id; static bool down,bird_requested,music_requested; static int sx,sy,cx,cy;
static uint32_t seed(uint32_t x){x^=x<<13;x^=x>>17;x^=x<<5;return x;}
static int starx(int i){return 72+(seed(sign_id*97+i*31+9)%226);}
static int stary(int i){return 28+(seed(sign_id*131+i*43+17)%118);}
void zodiac_init(){sign_id=0;down=false;bird_requested=false;music_requested=false;}
void zodiac_show_first(){sign_id=0;down=false;bird_requested=false;music_requested=false;}
void zodiac_show_last(){sign_id=11;down=false;bird_requested=false;music_requested=false;}
void zodiac_touch_down(int x,int y,uint32_t now){(void)now;down=true;sx=cx=x;sy=cy=y;}
void zodiac_touch_move(int x,int y,uint32_t now){(void)now;if(down){cx=x;cy=y;}}
void zodiac_touch_up(int x,int y,uint32_t now){(void)y;(void)now;if(!down)return;down=false;int dx=x-sx;if(dx>35){if(sign_id>0)sign_id--;else bird_requested=true;}else if(dx<-35){if(sign_id<11)sign_id++;else music_requested=true;}}
bool zodiac_take_bird_request(){bool r=bird_requested;bird_requested=false;return r;}
bool zodiac_take_music_request(){bool r=music_requested;music_requested=false;return r;}

static void ambient_stars(uint32_t now)
{
    /* Full-screen stellar dust; slow parallax keeps it alive without looking
     * like a dashboard animation. */
    for(int i=0;i<43;i++) {
        uint32_t q=seed(0xA53u+i*73u+sign_id*19u);
        int x=(q+now/(70+(i%7)*17))%320;
        int y=((q>>9)+i*17)%172;
        uint16_t c=(i%9==0)?ZLAV:(i%5==0?ZBLUE:ZMUTED);
        sh_draw_circle(x,y,i%17==0?2:1,c,true);
    }
}

static void constellation(uint32_t now)
{
    /* Oversized, off-centre orbits deliberately run beyond the panel edges. */
    sh_draw_ellipse(205,88,164,67,RGB565(24,40,76),false);
    sh_draw_ellipse(205,88,134,49,RGB565(18,32,64),false);
    sh_draw_ellipse(205,88,104,33,RGB565(13,26,55),false);

    /* Sparse nebula filaments are drawn behind the brighter constellation. */
    for(int i=0;i<7;i++) {
        int y=52+i*12+(int)(3*sinf(now/1800.0f+i));
        sh_draw_line(0,y,80+i*17,y-20+(i%3)*9,RGB565(10+i*2,18+i*3,42+i*5));
    }

    for(int i=0;i<8;i++) {
        int x=starx(i),y=stary(i),x2=starx((i+1)%8),y2=stary((i+1)%8);
        sh_draw_line(x,y,x2,y2,ZBLUE);
        if(i<5) sh_draw_line(x,y,starx((i+2)%8),stary((i+2)%8),RGB565(23,48,91));
    }
    for(int i=0;i<8;i++) {
        int x=starx(i),y=stary(i);
        sh_draw_circle(x,y,i%3==0?7:4,RGB565(38,53,93),false);
        if(i%3==0) sh_draw_circle(x,y,4,RGB565(53,72,119),false);
        sh_draw_circle(x,y,i%3==0?2:1,i==0?ZGOLD:ZWHITE,true);
    }

    float a=now/3200.0f+sign_id*0.41f;
    int ox=205+(int)(164*cosf(a));
    int oy=88 +(int)(67*sinf(a));
    sh_draw_circle(ox,oy,5,RGB565(55,73,115),false);
    sh_draw_circle(ox,oy,2,ZGOLD,true);
}

void zodiac_tick(uint32_t now){
 sh_clear(ZBG);
 ambient_stars(now);
 constellation(now);

 /* Floating bilingual engraving: no title bar, no card, no opaque backing. */
 sh_draw_vline(12,9,34,ZGOLD);
 zodiac_draw_chinese_name(sign_id,19,10,RGB565(18,25,49)); /* one-pixel shadow */
 zodiac_draw_chinese_name(sign_id,18,9,ZWHITE);
 sh_draw_text(20,30,names[sign_id],ZLAV,1);

 /* Jewellery-first navigation: twelve tiny lights live on the very edge. */
 for(int i=0;i<13;i++) {
     int x=124+i*6;
     sh_draw_circle(x,166,i==sign_id?2:1,i==sign_id?ZGOLD:RGB565(60,73,108),true);
 }
}
