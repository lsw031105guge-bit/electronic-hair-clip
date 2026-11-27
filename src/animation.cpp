#include "animation.h"
#include "screen_hal.h"
#include "config.h"
#include "bird_asset.h"
#include "imu_service.h"
#include <Arduino.h>
#include <avr/pgmspace.h>
#include <math.h>
#include <stdio.h>
#ifndef M_PI
#define M_PI 3.14159265358979f
#endif

/* Native 320x172 port of AURA_Original_Bird_Interactive_V3.html. */
#define BG RGB565(13,20,33)
#define GRID RGB565(20,38,59)
#define RULE RGB565(27,42,64)
#define ORBIT RGB565(56,78,112)
#define ORBIT_HI RGB565(135,157,205)
#define TEXT RGB565(229,238,255)
#define MUTED RGB565(139,162,193)
#define BIRD RGB565(226,232,248)
#define WING RGB565(174,191,231)
#define WING_D RGB565(91,112,165)
#define GLOW RGB565(190,211,252)
#define AURORA RGB565(174,185,255)

typedef enum {IDLE,NOD,SHAKE,TILT,QUICK,TOUCH,DRAG,CHARGE,SOUND,BLESS} pose_t;
typedef struct {float x,y,vx,vy;uint32_t born,life;uint8_t r;} particle_t;
static app_mode_t mode=MODE_BIRD; static pose_t pose=IDLE;
static uint32_t since,bless_until,down_at,orb_since,rng=0x41a7;
static uint8_t energy,ph,current_bird; static bool pressed,dragging,orb;
static bool zodiac_requested;
static int down_x,down_y,touch_x,touch_y,orb_x,orb_y;
static particle_t ps[28];
static float cl(float v,float a,float b){return v<a?a:v>b?b:v;}
static float lp(float a,float b,float t){return a+(b-a)*t;}
static uint32_t rnd(){rng=rng*1664525u+1013904223u;return rng;}
static void setpose(pose_t p,uint32_t n){pose=p;since=n;}
static void rot(float x,float y,float a,float*ox,float*oy){float c=cosf(a),s=sinf(a);*ox=x*c-y*s;*oy=x*s+y*c;}
static void spark(int x,int y,int n,uint32_t now){for(int i=0;i<n;i++){particle_t&p=ps[ph++%28];float a=(rnd()%6283)/1000.f,v=9+(rnd()%2300)/100.f;p={float(x),float(y),cosf(a)*v,sinf(a)*v-6,now,550+rnd()%450,uint8_t(i%3?1:2)};}}
static void addenergy(int n,uint32_t now){energy+=n;if(energy>=5){energy-=5;setpose(BLESS,now);bless_until=now+2300;spark(160,86,24,now);}}

static void rellipse(int cx,int cy,int rx,int ry,float r,uint16_t c){float px=0,py=0;for(int i=0;i<=96;i++){float a=i*2.f*M_PI/96,x,y;rot(rx*cosf(a),ry*sinf(a),r,&x,&y);if(i)sh_draw_line(cx+px,cy+py,cx+x,cy+y,c);px=x;py=y;}}
static void bez(float x0,float y0,float x1,float y1,float x2,float y2,float t,float*x,float*y){float a=1-t;*x=a*a*x0+2*a*t*x1+t*t*x2;*y=a*a*y0+2*a*t*y1+t*t*y2;}
static void wing(int bx,int by,float angle,float span,float flap,bool far,bool tint){float side=far?1:-1,tx=-105*span,ty=side*(42+flap*12),lx=0,ly=0;uint16_t fill=far?WING_D:(tint?AURORA:WING);for(int i=0;i<=22;i++){float t=i/22.f,ax,ay,bx2,by2,rx,ry,sx,sy;bez(-5,side*2,-48,side*(58+flap*10),tx,ty,t,&ax,&ay);bez(-5,side*2,-44,side*(16+flap*4),tx+10,ty-side*10,t,&bx2,&by2);rot(ax,ay,angle,&rx,&ry);rot(bx2,by2,angle,&sx,&sy);sh_draw_line(bx+rx,by+ry,bx+sx,by+sy,fill);if(i)sh_draw_line(bx+lx,by+ly,bx+rx,by+ry,far?WING:BIRD);lx=rx;ly=ry;}}
static uint16_t blend565(uint16_t s,uint16_t d,uint8_t a,bool tint){int sr=(s>>11)&31,sg=(s>>5)&63,sb=s&31;if(tint){sg=cl(sg+2,0,63);sb=cl(sb+2,0,31);}int dr=(d>>11)&31,dg=(d>>5)&63,db=d&31;return ((sr*a+dr*(15-a))/15<<11)|((sg*a+dg*(15-a))/15<<5)|((sb*a+db*(15-a))/15);}
static void bird(int cx,int cy,float angle,float span,float scale,bool tint){float e=(millis()-since)/1000.f;scale=dragging?.82f:(pose==QUICK?1.f+.16f*fmaxf(0,1-e/1.5f):(pose==BLESS?1.f+.07f*sinf(e*5):1.f));float sx=scale*(232.f/AURA_BIRD_W)*(1.f+(span-1.f)*.18f),sy=scale*(154.f/AURA_BIRD_H),ca=cosf(angle),sa=sinf(angle);for(int py=0;py<AURA_BIRD_H;py++)for(int px=0;px<AURA_BIRD_W;px++){int i=py*AURA_BIRD_W+px;uint8_t v=pgm_read_byte(&aura_bird_alpha4[current_bird][i>>1]),a=(i&1)?(v&15):(v>>4);if(!a)continue;float lx=(px-AURA_BIRD_W*.5f)*sx,ly=(py-AURA_BIRD_H*.5f)*sy;int x=cx+lx*ca-ly*sa,y=cy+lx*sa+ly*ca;if((unsigned)x>=SCR_W||(unsigned)y>=SCR_H)continue;uint16_t s=pgm_read_word(&aura_bird_rgb565[current_bird][i]);sh_set_pixel(x,y,blend565(s,sh_get_pixel(x,y),a,tint));}}
static void background(){sh_clear(BG);sh_draw_hline(0,27,320,RULE);for(int i=0;i<4;i++)sh_draw_line(15+i*9,145,49+i*9,171,GRID);sh_draw_text(12,10,"AURA",TEXT,1);sh_draw_text(60,10,aura_bird_names[current_bird],MUTED,1);sh_draw_text(229,10,"ENERGY",MUTED,1);for(int i=0;i<5;i++){sh_draw_rect(273+i*9,10,6,9,MUTED);if(i<energy)sh_fill_rect(274+i*9,11,4,7,GLOW);sh_draw_circle(142+i*9,140,i==current_bird?2:1,i==current_bird?TEXT:ORBIT_HI,true);}}
static void draworbit(uint32_t now,float tilt,bool tint){float r=-.23f+tilt*.3f;rellipse(160,91,113,34,r,tint?AURORA:ORBIT);float q=now/1000.f*.29f+1.08f,x,y;rot(113*cosf(q),34*sinf(q),r,&x,&y);sh_draw_circle(160+x,91+y,2,tint?TEXT:GLOW,true);float px=0,py=0;for(int i=0;i<=18;i++){float a=q-1.08f+1.08f*i/18,x2,y2;rot(113*cosf(a),34*sinf(a),r,&x2,&y2);if(i)sh_draw_line(160+px,91+py,160+x2,91+y2,tint?TEXT:ORBIT_HI);px=x2;py=y2;}}
static void hud(pose_t p){static const char*n[]={"CALM","FLIGHT","ECHO","CURIOUS","BURST","HELLO","CHASE","CHARGE","LISTEN","AURORA"};sh_draw_text(14,149,n[p],TEXT,1);sh_draw_text(14,161,p==IDLE?"- ALIVE":"- REACTIVE",MUTED,1);sh_draw_hline(192,154,53,ORBIT);sh_draw_circle(260,156,2,GLOW,true);sh_draw_text(266,153,"ACTIVE",MUTED,1);}
static void drawparticles(uint32_t now){for(auto&p:ps){if(!p.life||now-p.born>=p.life)continue;float q=(now-p.born)/1000.f;sh_draw_circle(p.x+p.vx*q,p.y+p.vy*q,p.r,p.r>1?TEXT:WING,true);}}

void anim_init(){mode=MODE_BIRD;pose=IDLE;since=millis();energy=ph=current_bird=0;pressed=dragging=orb=false;zodiac_requested=false;for(auto&p:ps)p.life=0;}
void anim_set_mode(app_mode_t m){mode=m;} app_mode_t anim_mode(){return mode;}
void anim_on_gesture(gesture_t g){uint32_t n=millis();if(g==GEST_NOD)setpose(NOD,n);else if(g==GEST_SHAKE)setpose(SHAKE,n);else if(g==GEST_TILT_L||g==GEST_TILT_R)setpose(TILT,n);else if(g==GEST_JOLT)setpose(QUICK,n);else if(g==GEST_TAP)setpose(TOUCH,n);if(g!=GEST_NONE){spark(160,86,g==GEST_JOLT?10:4,n);addenergy(1,n);}}
void anim_on_audio(uint8_t v){if(v>70)setpose(SOUND,millis());} void anim_on_burst(){setpose(SOUND,millis());}
void anim_touch_down(int x,int y,uint32_t n){pressed=true;dragging=false;down_x=touch_x=x;down_y=touch_y=y;down_at=n;}
void anim_touch_move(int x,int y,uint32_t n){if(!pressed)return;touch_x=x;touch_y=y;int dx=x-down_x,dy=y-down_y;if(dx*dx+dy*dy>64){dragging=true;if(pose!=DRAG)setpose(DRAG,n);if(!(rnd()&3))spark(x,y,2,n);}}
void anim_touch_up(int x,int y,uint32_t n){if(!pressed)return;uint32_t held=n-down_at;pressed=false;if(dragging){dragging=false;setpose(IDLE,n);int dx=x-down_x;if(dx>50){if(current_bird>0)current_bird--;}else if(dx<-50){if(current_bird+1<AURA_BIRD_COUNT)current_bird++;else zodiac_requested=true;}else addenergy(1,n);spark(160,86,10,n);}else if(held>550){setpose(CHARGE,n);spark(x,y,12,n);addenergy(2,n);}else{orb=true;orb_x=x;orb_y=y;orb_since=n;setpose(TOUCH,n);spark(x,y,5,n);addenergy(1,n);}}
bool anim_take_zodiac_request(){bool r=zodiac_requested;zodiac_requested=false;return r;}
void anim_on_touch(int x,int y){uint32_t n=millis();anim_touch_down(x,y,n);anim_touch_up(x,y,n);}

void anim_tick(uint32_t now){float e=(now-since)/1000.f;if(pose!=IDLE&&pose!=DRAG&&pose!=BLESS&&!pressed&&e>1.55f)setpose(IDLE,now);if(pose==BLESS&&now>bless_until)setpose(IDLE,now);pose_t shown=pose;float charge=pressed?(now-down_at)/1000.f:0;if(pressed&&!dragging&&charge>.55f)shown=CHARGE;background();float up=0,ang=0,mx=0,span=1,flap=.1f*sinf(now/625.f),ot=0;bool tint=shown==BLESS;if(shown==NOD){float p=sinf(cl(e/1.45f,0,1)*M_PI);up=22*p;span+=.15f*p;flap=.65f*p;}if(shown==SHAKE){float p=fmaxf(0,1-e/1.55f);mx=sinf(e*33)*14*p;ot=.28f*sinf(e*15)*p;}if(shown==TILT){ang=-.26f*sinf(cl(e/1.65f,0,1)*M_PI);ot=ang;}if(shown==QUICK){float p=fmaxf(0,1-e/1.5f);span+=.23f*p;up=8*p;flap=.45f*p;}if(shown==TOUCH){float p=fmaxf(0,1-e/1.6f);up=5*sinf(e*M_PI);span+=.08f*p;}if(shown==SOUND){float p=sinf(cl(e/1.55f,0,1)*M_PI);up=8*p;span+=.07f*p;}if(shown==BLESS)span+=.17f*sinf(e*5);int bx=160+mx,by=88-up+sinf(now/588.f)*2;if(dragging){bx=lp(160,touch_x,.25f);by=lp(88,touch_y,.3f);}draworbit(now,ot,tint);if(shown==SHAKE){bird(bx-17,by,ang,span,flap,true);bird(bx+17,by,ang,span,flap,true);}if(shown==QUICK)for(int j=0;j<4;j++){int o=22+j*19;sh_draw_hline(12,40+o,70,GLOW);sh_draw_hline(220,23+o,85,ORBIT_HI);}if(shown==TILT)for(int i=0;i<3;i++)sh_draw_circle(238+i*8,49+i*6,1,GLOW,true);if(shown==NOD)for(int i=0;i<3;i++)sh_draw_circle(155+i*9,45-sinf(now/333.f+i)*5,2,TEXT,true);if(shown==SOUND)for(int i=0;i<5;i++){int d=sinf(now/200.f+i)*6;sh_draw_vline(254+i*9,79-d,14+d*2,ORBIT_HI);}if(shown==BLESS)for(int i=0;i<3;i++){int r=((int)(e*42)+i*37)%105;sh_draw_circle(160,88,r,i?ORBIT:AURORA,false);}if(shown==CHARGE){float p=pressed?cl(charge/1.4f,0,1):fmaxf(0,1-e/1.3f);sh_draw_circle(160,88,41+p*46,AURORA,false);span+=p*.16f;tint=true;}bird(bx,by,ang,span,flap,tint);if(orb){float p=cl((now-orb_since)/600.f,0,1);int x=lp(orb_x,bx,p),y=lp(orb_y,by,p);sh_draw_circle(x,y,4*(1-p)+1,TEXT,true);sh_draw_circle(x,y,8*(1-p)+1,ORBIT_HI,false);if(p>=1)orb=false;}if(dragging){sh_draw_circle(touch_x,touch_y,5,TEXT,true);sh_draw_circle(touch_x,touch_y,11,ORBIT_HI,false);sh_draw_line(bx,by,touch_x,touch_y,ORBIT);}drawparticles(now);hud(shown);}
