#include "mascote.h"
#include "display.h"
#include "canvas.h"
#include <stdint.h>
#include <string.h>

#define C(v) ((uint16_t)((((v)>>19)&31)<<11 | (((v)>>10)&63)<<5 | (((v)>>3)&31)))
enum {
    BG=C(0x070f20), VISOR=C(0x081329), RIM=C(0x15234a),
    WHITE=C(0xe5f9ff), DIM=C(0x91adc5), PANEL=C(0x14263c),
    EDGE=C(0x254763), MINT=C(0x77f5df), AMBER=C(0xffb75c), SHADOW=C(0x040a16)
};
typedef struct { uint16_t light,base,dark,eye; } palette_t;
static const palette_t palettes[]={
    {C(0x6a9fff),C(0x3478f6),C(0x2144a8),C(0x9bd8ff)},
    {C(0xb08aff),C(0x8048e8),C(0x5125a7),C(0xd6baff)},
    {C(0x79f2dd),C(0x20c9b2),C(0x087e80),C(0xa2fff0)},
    {C(0xffb365),C(0xf47b32),C(0xbe4820),C(0xffdf75)}
};
static uint16_t mix(uint16_t a,uint16_t b,int n,int d)
{
    if (n<0) n=0;
    if (n>d) n=d;
    int r=((a>>11)*(d-n)+(b>>11)*n)/d;
    int g=(((a>>5)&63)*(d-n)+((b>>5)&63)*n)/d;
    int bl=((a&31)*(d-n)+(b&31)*n)/d;
    return (uint16_t)((r<<11)|(g<<5)|bl);
}
// Ellipse scanlines keep the working buffer limited to the current stripe.
static int extent(int rx,int ry,int dy)
{
    if (dy < -ry || dy > ry) return -1;
    int lo=0,hi=rx;
    int64_t limit=(int64_t)rx*rx*ry*ry;
    while (lo<hi) {
        int x=(lo+hi+1)/2;
        if ((int64_t)x*x*ry*ry+(int64_t)dy*dy*rx*rx<=limit) lo=x;
        else hi=x-1;
    }
    return lo;
}
static void ellipse(int x,int y,int rx,int ry,int top,uint16_t color)
{
    int lo=y-ry>top?y-ry:top, hi=y+ry<top+15?y+ry:top+15;
    for (int yy=lo;yy<=hi;++yy) {
        int span=extent(rx,ry,yy-y);
        if (span>=0) lume_canvas_rect(x-span,yy,span*2+1,1,top,color);
    }
}
static void shell(const palette_t *p,int top)
{
    ellipse(120,249,65,6,top,SHADOW);
    ellipse(120,153,91,96,top,RIM);
    int lo=57>top?57:top, hi=245<top+15?245:top+15;
    for (int y=lo;y<=hi;++y) {
        int span=extent(89,94,y-151);
        if (span<0) continue;
        uint16_t c=y<151?mix(p->light,p->base,y-57,94):
                          mix(p->base,p->dark,y-151,94);
        lume_canvas_rect(120-span,y,span*2+1,1,top,c);
    }
    // Pequeno reflexo na carcaça.
    ellipse(85,77,15,2,top,mix(p->light,WHITE,1,5));
    ellipse(120,148,73,45,top,p->dark);
    ellipse(120,147,71,43,top,RIM);
    ellipse(120,147,69,41,top,VISOR);
}
static void smile(int x,int y,int top,uint16_t color)
{
    for (int i=-9;i<=9;++i) {
        int yy=y+3-(i*i*3/81);
        lume_canvas_round_rect(x+i,yy,2,2,1,top,color);
    }
}
static void face(lume_mascote_state_t state,const palette_t *p,int phase,int top)
{
    bool blink=state==LUME_M_MUTED || ((state==LUME_M_READY || state==LUME_M_INITIAL || state==LUME_M_WAIT_NAME) && phase==3);
    int gaze=state==LUME_M_READY?(phase==1?2:phase==2?-2:0):0;
    if (blink) {
        lume_canvas_round_rect(87,142,17,3,1,top,p->eye);
        lume_canvas_round_rect(137,142,17,3,1,top,p->eye);
    } else {
        ellipse(95+gaze,142,8,(state==LUME_M_LISTENING || state==LUME_M_FOLLOWUP)?15:13,top,p->eye);
        ellipse(145+gaze,142,8,(state==LUME_M_LISTENING || state==LUME_M_FOLLOWUP)?15:13,top,p->eye);
    }
    if (state==LUME_M_SPEAKING) {
        static const int wave[4][7]={{3,6,10,15,10,6,3},{4,10,6,13,8,11,4},
                                    {3,6,13,8,15,7,3},{4,8,11,6,12,7,4}};
        for (int i=0;i<7;++i) {
            int h=wave[phase&3][i];
            lume_canvas_round_rect(109+4*i,168-h/2,2,h,1,top,p->eye);
        }
    } else if ((state==LUME_M_LISTENING || state==LUME_M_FOLLOWUP)) {
        lume_canvas_round_rect(115,165,10,5,2,top,p->eye);
    } else smile(120,165,top,p->eye);
}
static void mic_icon(int x,int y,int top,bool enabled)
{
    uint16_t c=enabled?MINT:DIM;
    lume_canvas_round_rect(x+6,y+1,6,11,3,top,c);
    lume_canvas_line(x+3,y+8,x+3,y+12,top,c);
    lume_canvas_line(x+3,y+12,x+9,y+16,top,c);
    lume_canvas_line(x+9,y+16,x+15,y+12,top,c);
    lume_canvas_line(x+15,y+12,x+15,y+8,top,c);
    lume_canvas_rect(x+8,y+16,2,3,top,c);
    lume_canvas_rect(x+5,y+19,8,1,top,c);
    if (!enabled) {
        lume_canvas_line(x,y+19,x+18,y+1,top,AMBER);
        lume_canvas_line(x+1,y+19,x+19,y+1,top,AMBER);
    }
}
static void controls(bool mic_enabled,int top)
{
    lume_canvas_round_rect(180,4,56,56,15,top,EDGE);
    lume_canvas_round_rect(181,5,54,54,14,top,PANEL);
    mic_icon(198,10,top,mic_enabled);
    const char *mic_label=mic_enabled?"MIC":"LIGAR";
    int width=((int)strlen(mic_label)*6-1);
    lume_canvas_text(208-width/2,38,1,mic_label,top,mic_enabled?MINT:AMBER);
    lume_canvas_round_rect(197,276,36,36,11,top,EDGE);
    lume_canvas_round_rect(198,277,34,34,10,top,PANEL);
    for (int i=0;i<3;++i) lume_canvas_round_rect(207,286+6*i,16,2,1,top,WHITE);
}
static void menu(bool mic_enabled,int top)
{
    lume_canvas_text(14,17,2,"CONTROLES",top,WHITE);
    mic_icon(206,14,top,mic_enabled);
    static const char *labels[]={"SUSPENDER","VOLUME","BATERIA","FERRAMENTAS"};
    for (int i=0;i<4;++i) {
        int y=59+i*51;
        lume_canvas_round_rect(12,y,216,43,12,top,EDGE);
        lume_canvas_round_rect(13,y+1,214,41,11,top,PANEL);
        lume_canvas_text(28,y+14,2,labels[i],top,WHITE);
        lume_canvas_line(207,y+17,212,y+22,top,DIM);
        lume_canvas_line(212,y+22,207,y+27,top,DIM);
    }
    lume_canvas_round_rect(197,276,36,36,11,top,EDGE);
    lume_canvas_round_rect(198,277,34,34,10,top,PANEL);
    lume_canvas_line(207,286,223,302,top,WHITE);
    lume_canvas_line(223,286,207,302,top,WHITE);
}
void lume_mascote_draw(lume_mascote_state_t state,lume_mascote_color_t color,
                       bool mic_enabled,int phase,int top)
{
    if ((unsigned)color>=sizeof(palettes)/sizeof(palettes[0])) color=LUME_M_BLUE;
    if (phase<0) phase=0;
    lume_canvas_rect(0,0,240,320,top,BG);
    if (state==LUME_M_MENU) { menu(mic_enabled,top); return; }
    if (state==LUME_M_MUTED) mic_enabled=false;
    const palette_t *p=&palettes[color];
    shell(p,top); face(state,p,phase,top); controls(mic_enabled,top);
    const char *label=state==LUME_M_INITIAL?"TOQUE PARA INICIAR":
                      state==LUME_M_FOLLOWUP?"FALE AGORA":
                      state==LUME_M_WAIT_NAME?"DIGA OLÁ ESP":
                      state==LUME_M_LISTENING?"OUVINDO":
                      state==LUME_M_SPEAKING?"CONVERSANDO":
                      !mic_enabled?"MIC MUDO":"DIGA OLÁ ESP";
    int width=lume_canvas_text_width(label,2);
    lume_canvas_text((240-width)/2,262,2,label,top,state==LUME_M_INITIAL?WHITE:!mic_enabled?AMBER:DIM);
}
static bool inside(int x,int y,int l,int t,int w,int h)
{
    return x>=l && x<l+w && y>=t && y<t+h;
}
lume_mascote_action_t lume_mascote_hit(lume_mascote_state_t state,int x,int y)
{
    if (inside(x,y,LUME_MIC_HIT_X,LUME_MIC_HIT_Y,LUME_MIC_HIT_W,LUME_MIC_HIT_H)) return LUME_M_TOGGLE_MIC;
    if (inside(x,y,197,276,36,36)) return LUME_M_TOGGLE_MENU;
    if (state==LUME_M_MENU) {
        if (inside(x,y,12,59,216,43)) return LUME_M_SLEEP;
        if (inside(x,y,12,110,216,43)) return LUME_M_VOLUME;
        if (inside(x,y,12,161,216,43)) return LUME_M_BATTERY;
        if (inside(x,y,12,212,216,43)) return LUME_M_TOOLS;
    }
    if (state==LUME_M_INITIAL && inside(x,y,0,0,240,320)) return LUME_M_START;
    return LUME_M_NONE;
}
