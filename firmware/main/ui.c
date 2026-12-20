#include "ui.h"
#include "display.h"
#include "canvas.h"
#include "mascote.h"
#include <string.h>
#include <stdio.h>

#define C(v) ((uint16_t)((((v)>>19)&31)<<11 | (((v)>>10)&63)<<5 | (((v)>>3)&31)))
enum { BG=C(0x070f20), PANEL=C(0x14263c), EDGE=C(0x254763),
       WHITE=C(0xe5f9ff), DIM=C(0x91adc5), CYAN=C(0x72f3ff), AMBER=C(0xffb75c) };
typedef struct { const ui_state_t *s; } scene_t;
static void center(int y,int scale,const char *text,int top,uint16_t color)
{
    int width=((int)strlen(text)*6-1)*scale;
    lume_canvas_text((240-width)/2,y,scale,text,top,color);
}
static void button(int x,int y,int w,int h,const char *label,int top,uint16_t color)
{
    lume_canvas_round_rect(x,y,w,h,10,top,EDGE);
    lume_canvas_round_rect(x+1,y+1,w-2,h-2,9,top,PANEL);
    int width=((int)strlen(label)*6-1)*2;
    lume_canvas_text(x+(w-width)/2,y+(h-14)/2,2,label,top,color);
}
static void battery(const ui_state_t *s,int top)
{
    lume_canvas_round_rect(12,14,21,12,3,top,DIM);
    lume_canvas_round_rect(14,16,17,8,2,top,BG);
    lume_canvas_rect(33,18,2,4,top,DIM);
    if (s->battery_mv>=2500 && s->battery_mv<=4500) {
        int w=1+s->percent*13/100;
        if (w>14) w=14;
        lume_canvas_round_rect(15,17,w,6,2,top,CYAN);
    }
}
static lume_mascote_state_t mascot(ui_view_t v)
{
    switch (v) {
    case UI_WINDOW: return LUME_M_FOLLOWUP;
    case UI_WAKE: return LUME_M_WAIT_NAME;
    case UI_LISTEN: return LUME_M_LISTENING;
    case UI_PLAY: return LUME_M_SPEAKING;
    case UI_MUTED: return LUME_M_MUTED;
    default: return LUME_M_INITIAL;
    }
}
static void menu(const ui_state_t *s,int top)
{
    lume_canvas_rect(0,0,240,320,top,BG);
    lume_canvas_text(14,15,2,"CONTROLES",top,WHITE);
    char bat[30];
    if (s->battery_mv>=2500 && s->battery_mv<=4500)
        snprintf(bat,sizeof(bat),"BAT %d%%  %d.%02dV",s->percent,s->battery_mv/1000,
                 (s->battery_mv%1000)/10);
    else snprintf(bat,sizeof(bat),"BAT --");
    lume_canvas_text(14,37,1,bat,top,DIM);
    const char *volume=s->volume==0?"VOLUME BAIXO":s->volume==1?"VOLUME MEDIO":"VOLUME ALTO";
    const char *labels[]={s->muted?"REATIVAR MIC":"SILENCIAR MIC","SUSPENDER",volume,
                          "CALIBRAR TOUCH","MELODIA","TEMPO E ALARME","CALCULADORA"};
    for (int i=0;i<7;++i) button(12,52+i*32,216,29,labels[i],top,WHITE);
    button(160,280,68,32,"VOLTAR",top,CYAN);
}
static void time_screen(const ui_state_t *s,int top)
{
    char label[40];
    if (s->view==UI_TIME) {
        center(12,2,"TEMPO",top,WHITE);
        center(42,3,s->clock_text,top,CYAN);
        if (s->timer_left) snprintf(label,sizeof(label),"TIMER %02d:%02d",s->timer_left/60,s->timer_left%60);
        else snprintf(label,sizeof(label),"TIMER INATIVO");
        center(79,1,label,top,DIM);
        if (s->alarm_active) snprintf(label,sizeof(label),"ALARME %02d:%02d",s->alarm_hour,s->alarm_minute);
        else snprintf(label,sizeof(label),"ALARME INATIVO");
        center(94,1,label,top,DIM);
        button(12,112,216,40,"TEMPORIZADOR",top,WHITE);
        button(12,158,216,40,"ALARME",top,WHITE);
        if (s->timer_left) button(12,205,216,32,"CANCELAR TIMER",top,AMBER);
        if (s->alarm_active) button(12,242,216,32,"CANCELAR ALARME",top,AMBER);
        button(150,280,78,32,"VOLTAR",top,CYAN);
    } else if (s->view==UI_TIMER_SETUP) {
        center(16,2,"TEMPORIZADOR",top,WHITE);
        snprintf(label,sizeof(label),"%02d:%02d",s->timer_edit/60,s->timer_edit%60);
        center(55,4,label,top,CYAN);
        center(105,1,"MINUTOS E SEGUNDOS",top,DIM);
        button(12,125,104,38,"- MIN",top,WHITE); button(124,125,104,38,"+ MIN",top,WHITE);
        button(12,170,104,38,"- SEG",top,WHITE); button(124,170,104,38,"+ SEG",top,WHITE);
        button(12,220,216,38,"INICIAR",top,CYAN);
        button(12,280,120,32,"TESTE 3S",top,WHITE);
        button(150,280,78,32,"VOLTAR",top,CYAN);
    } else if (s->view==UI_ALARM_SETUP) {
        center(16,2,"ALARME",top,WHITE);
        center(55,4,"",top,CYAN);
        snprintf(label,sizeof(label),"%02d:%02d",s->alarm_edit_hour,s->alarm_edit_minute);
        center(55,4,label,top,CYAN);
        center(105,1,"HORA E MINUTO",top,DIM);
        button(12,125,104,38,"- HORA",top,WHITE); button(124,125,104,38,"+ HORA",top,WHITE);
        button(12,170,104,38,"- MIN",top,WHITE); button(124,170,104,38,"+ MIN",top,WHITE);
        button(12,220,216,38,"PROGRAMAR",top,CYAN);
        button(150,280,78,32,"VOLTAR",top,CYAN);
    } else {
        center(92,3,"ATENCAO",top,AMBER);
        center(145,2,s->alert_text,top,WHITE);
        button(12,260,216,48,"OK",top,CYAN);
    }
}
static const ui_action_t calc_actions[4][4]={
    {ACT_CALC_7,ACT_CALC_8,ACT_CALC_9,ACT_CALC_DIV},
    {ACT_CALC_4,ACT_CALC_5,ACT_CALC_6,ACT_CALC_MUL},
    {ACT_CALC_1,ACT_CALC_2,ACT_CALC_3,ACT_CALC_SUB},
    {ACT_CALC_0,ACT_CALC_DOT,ACT_CALC_EQ,ACT_CALC_ADD}
};
static const char *calc_labels[4][4]={{"7","8","9","/"},{"4","5","6","*"},
                                      {"1","2","3","-"},{"0",".","=","+"}};
static void small_button(int x,int y,int w,int h,const char *label,int top,uint16_t color)
{
    lume_canvas_round_rect(x,y,w,h,7,top,EDGE);
    lume_canvas_round_rect(x+1,y+1,w-2,h-2,6,top,PANEL);
    int scale=lume_canvas_text_width(label,2)<=w-6?2:1;
    lume_canvas_text(x+(w-lume_canvas_text_width(label,scale))/2,
                     y+(h-7*scale)/2,scale,label,top,color);
}
static void calc_screen(const ui_state_t *s,int top)
{
    if (s->view==UI_TRAIN) {
        center(12,2,"TREINO LOCAL",top,WHITE);
        center(51,1,"DIGA A PALAVRA",top,DIM);
        center(78,3,s->train_label,top,CYAN);
        char sample[30]; snprintf(sample,sizeof(sample),"AMOSTRA %d DE 2",s->train_sample);
        center(112,2,sample,top,DIM);
        center(141,1,s->calc_status,top,AMBER);
        button(12,165,216,38,"FALAR",top,CYAN);
        button(12,215,216,38,"RECOMECAR",top,WHITE);
        button(150,280,78,32,"VOLTAR",top,CYAN); return;
    }
    center(6,2,"CALCULADORA",top,WHITE);
    lume_canvas_round_rect(6,26,228,38,7,top,EDGE);
    const char *text=s->calc_text[0]?s->calc_text:"0";
    if (strlen(text)>18) text+=strlen(text)-18;
    lume_canvas_text(12,37,2,text,top,CYAN);
    center(67,1,s->calc_status,top,AMBER);
    for (int r=0;r<4;++r) for (int c=0;c<4;++c)
        small_button(6+c*58,82+r*39,54,35,calc_labels[r][c],top,c==3?CYAN:WHITE);
    small_button(6,241,70,34,"LIMPAR",top,WHITE);
    small_button(82,241,70,34,"FALAR",top,CYAN);
    small_button(158,241,76,34,"TREINAR",top,WHITE);
    button(150,282,78,32,"VOLTAR",top,CYAN);
}
void lume_ui_cal_target(int index,int *x,int *y)
{
    static const int xs[3]={24,216,24},ys[3]={88,88,288};
    int i=index>=0 && index<3?index:0;
    *x=xs[i]; *y=ys[i];
}
// Quebra por palavras e preserva os caracteres UTF-8 entre páginas.
static const char *next_line(const char *p,char line[96])
{
    const char *start=p,*last_space=NULL;
    int glyphs=0;
    while (*p && glyphs<18 && (size_t)(p-start)<90) {
        if (*p==' ') last_space=p;
        ++p;
        while (((unsigned char)*p&0xc0)==0x80) ++p;
        ++glyphs;
    }
    const char *end=p;
    if (*p && *p!=' ' && last_space && last_space>start) end=last_space;
    size_t n=(size_t)(end-start);
    memcpy(line,start,n); line[n]=0;
    while (*end==' ') ++end;
    return end;
}
int lume_ui_answer_pages(const char *answer)
{
    if (!answer || !*answer) return 0;
    int lines=0; char line[96];
    while (*answer) { answer=next_line(answer,line); ++lines; }
    return (lines+7)/8;
}
lume_mascote_color_t lume_ui_mascot_color(const ui_state_t *s)
{
    if (!s) return LUME_M_MINT;
    if (s->notice[0] || s->view==UI_MUTED || s->view==UI_ERROR ||
        s->view==UI_SLEEP_CONFIRM || s->view==UI_FULL) return LUME_M_ORANGE;
    if (s->thinking) return LUME_M_BLUE;
    if (s->view==UI_PLAY) return LUME_M_PURPLE;
    return LUME_M_MINT;
}
static uint16_t state_accent(const ui_state_t *s)
{
    switch (lume_ui_mascot_color(s)) {
    case LUME_M_BLUE: return C(0x6a9fff);
    case LUME_M_PURPLE: return C(0xb08aff);
    case LUME_M_ORANGE: return AMBER;
    default: return C(0x79f2dd);
    }
}
static void answer_panel(const ui_state_t *s,int top)
{
    lume_canvas_round_rect(8,65,224,190,12,top,state_accent(s));
    lume_canvas_round_rect(9,66,222,188,11,top,PANEL);
    lume_canvas_text(18,70,1,"RESPOSTA",top,state_accent(s));
    const char *p=s->answer; char line[96]; int skip=s->answer_page*8;
    while (*p && skip-->0) p=next_line(p,line);
    for (int i=0;i<8 && *p;++i) {
        p=next_line(p,line);
        lume_canvas_text(18,84+i*17,2,line,top,WHITE);
    }
    lume_canvas_text(18,231,1,"ANT",top,DIM);
    lume_canvas_text(99,231,1,"ROSTO",top,CYAN);
    lume_canvas_text(193,231,1,"PROX",top,DIM);
}
static void draw(int top,void *context)
{
    const ui_state_t *s=((scene_t *)context)->s;
    if (s->view>=UI_HOME && s->view<=UI_MUTED) {
        lume_mascote_draw(s->thinking?LUME_M_READY:mascot(s->view),lume_ui_mascot_color(s),!s->muted,s->phase,top);
        battery(s,top);
        if (s->answer_visible && s->answer[0]) answer_panel(s,top);
        if (s->thinking || s->notice[0]) {
            const char *msg=s->thinking?"PENSANDO":s->notice;
            lume_canvas_rect(0,258,240,20,top,BG);
            lume_canvas_text((240-lume_canvas_text_width(msg,2))/2,262,2,msg,top,s->thinking?state_accent(s):AMBER);
        }
        if (s->view==UI_LISTEN || s->view==UI_PLAY || s->view==UI_WINDOW)
            button(12,280,90,32,s->view==UI_PLAY?"PARAR":"CANCELAR",top,AMBER);
        return;
    }
    lume_canvas_rect(0,0,240,320,top,BG);
    if (s->view==UI_MENU) { menu(s,top); return; }
    if (s->view>=UI_TIME && s->view<=UI_TIME_ALERT) { time_screen(s,top); return; }
    if (s->view==UI_CALC || s->view==UI_TRAIN) { calc_screen(s,top); return; }
    if (s->view==UI_BOOT) {
        center(68,5,"LUME",top,CYAN);
        center(144,2,"LUIZ FREITAS",top,WHITE);
        center(182,2,"DEZ 2026",top,DIM);
        center(225,2,"M2.8",top,DIM);
    } else if (s->view==UI_CALIBRATE) {
        int x,y; lume_ui_cal_target(s->calibration,&x,&y);
        center(12,2,"CALIBRAR TOUCH",top,WHITE);
        lume_canvas_circle(x,y,14,top,EDGE);
        lume_canvas_circle(x,y,10,top,CYAN);
        lume_canvas_circle(x,y,6,top,BG);
        lume_canvas_line(x-16,y,x+16,y,top,WHITE);
        lume_canvas_line(x,y-16,x,y+16,top,WHITE);
    } else {
        center(112,3,s->view==UI_SLEEP_CONFIRM?"SUSPENDER?":
               s->view==UI_FULL?"BAT CHEIA":"ERRO",top,(s->view==UI_ERROR || s->view==UI_SLEEP_CONFIRM || s->view==UI_FULL)?AMBER:WHITE);
        if (s->view==UI_ERROR && s->notice[0])
            center(166,2,s->notice,top,DIM);
        else center(166,2,s->view==UI_FULL?"CARGA ESTIMADA":
               s->view==UI_ERROR?"VEJA O MONITOR":"CONFIRMAR",top,DIM);
        if (s->view==UI_SLEEP_CONFIRM) {
            button(12,260,105,48,"SIM",top,AMBER);
            button(123,260,105,48,"VOLTAR",top,CYAN);
        } else button(12,260,216,48,"OK",top,CYAN);
    }
}
esp_err_t lume_ui_draw(const ui_state_t *s,bool face_only)
{
    if (!s) return ESP_ERR_INVALID_ARG;
    scene_t scene={s};
    return lume_display_render(face_only?48:0,face_only?272:320,draw,&scene);
}
esp_err_t lume_ui_draw_status(const ui_state_t *s)
{
    if (!s) return ESP_ERR_INVALID_ARG;
    scene_t scene={s};
    return lume_display_render(256,320,draw,&scene);
}
esp_err_t lume_ui_draw_mic(const ui_state_t *s)
{
    if (!s) return ESP_ERR_INVALID_ARG;
    scene_t scene={s};
    return lume_display_render(0,64,draw,&scene);
}
static bool inside(int x,int y,int l,int t,int w,int h)
{
    return x>=l && x<l+w && y>=t && y<t+h;
}
ui_action_t lume_ui_hit(ui_view_t v,int x,int y)
{
    if (!inside(x,y,0,0,240,320)) return ACT_NONE;
    if (v==UI_MENU) {
        if (inside(x,y,160,280,68,32)) return ACT_BACK;
        const ui_action_t a[]={ACT_MIC,ACT_SLEEP,ACT_VOLUME,ACT_CALIBRATE,ACT_MELODY,ACT_TIME,ACT_CALC};
        for (int i=0;i<7;++i) if (inside(x,y,12,52+i*32,216,29)) return a[i];
        return ACT_NONE;
    }
    if (v>=UI_HOME && v<=UI_MUTED) {
        if (inside(x,y,LUME_MIC_HIT_X,LUME_MIC_HIT_Y,LUME_MIC_HIT_W,LUME_MIC_HIT_H)) return ACT_MIC;
        if (inside(x,y,194,273,42,44)) return ACT_MENU;
        if ((v==UI_WINDOW || v==UI_LISTEN || v==UI_PLAY) && inside(x,y,9,276,96,40))
            return v==UI_PLAY?ACT_STOP:ACT_CANCEL;
        if (v==UI_HOME) return ACT_START;
        return ACT_NONE;
    }
    if (v==UI_CALC || v==UI_TRAIN) {
        if (inside(x,y,150,280,78,36)) return ACT_BACK;
        if (v==UI_TRAIN) {
            if (inside(x,y,12,165,216,38)) return ACT_CALC_TALK;
            if (inside(x,y,12,215,216,38)) return ACT_TRAIN_RESET;
        } else {
            for (int r=0;r<4;++r) for (int c=0;c<4;++c)
                if (inside(x,y,6+c*58,82+r*39,54,35)) return calc_actions[r][c];
            if (inside(x,y,6,241,70,34)) return ACT_CALC_CLEAR;
            if (inside(x,y,82,241,70,34)) return ACT_CALC_TALK;
            if (inside(x,y,158,241,76,34)) return ACT_CALC_TRAIN;
        }
        return ACT_NONE;
    }
    if (v==UI_TIME || v==UI_TIMER_SETUP || v==UI_ALARM_SETUP) {
        if (inside(x,y,150,280,78,32)) return ACT_BACK;
        if (v==UI_TIMER_SETUP && inside(x,y,12,280,120,32)) return ACT_TIMER_TEST;
        if (v==UI_TIME) {
            if (inside(x,y,12,112,216,40)) return ACT_TIMER_SETUP;
            if (inside(x,y,12,158,216,40)) return ACT_ALARM_SETUP;
            if (inside(x,y,12,205,216,32)) return ACT_TIMER_CANCEL;
            if (inside(x,y,12,242,216,32)) return ACT_ALARM_CANCEL;
        } else {
            bool timer=v==UI_TIMER_SETUP;
            if (inside(x,y,12,125,104,38)) return timer?ACT_TIMER_MIN_DOWN:ACT_ALARM_HOUR_DOWN;
            if (inside(x,y,124,125,104,38)) return timer?ACT_TIMER_MIN_UP:ACT_ALARM_HOUR_UP;
            if (inside(x,y,12,170,104,38)) return timer?ACT_TIMER_SEC_DOWN:ACT_ALARM_MIN_DOWN;
            if (inside(x,y,124,170,104,38)) return timer?ACT_TIMER_SEC_UP:ACT_ALARM_MIN_UP;
            if (inside(x,y,12,220,216,38)) return timer?ACT_TIMER_SET:ACT_ALARM_SET;
        }
        return ACT_NONE;
    }
    if (v==UI_TIME_ALERT && inside(x,y,12,260,216,48)) return ACT_DISMISS;
    if (v==UI_SLEEP_CONFIRM) {
        if (inside(x,y,12,260,105,48)) return ACT_CONFIRM_SLEEP;
        if (inside(x,y,123,260,105,48)) return ACT_BACK;
    }
    if ((v==UI_FULL || v==UI_ERROR) && inside(x,y,12,260,216,48)) return ACT_DISMISS;
    return ACT_NONE;
}

esp_err_t lume_ui_draw_panel(const ui_state_t *s)
{
    if (!s) return ESP_ERR_INVALID_ARG;
    scene_t scene={s};
    return lume_display_render(64,256,draw,&scene);
}
