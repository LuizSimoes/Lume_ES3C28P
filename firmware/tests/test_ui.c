#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "ui.h"
#include "display.h"
#include "canvas.h"
#include "mascote.h"

esp_err_t lume_display_render(int y0,int y1,lume_draw_fn draw,void *context)
{
    static uint8_t stripe[240*16*2];
    assert(y0>=0 && y1<=320 && y0%16==0 && y1%16==0);
    lume_canvas_target(stripe);
    for (int y=y0;y<y1;y+=16) draw(y,context);
    return ESP_OK;
}
int main(void)
{
    assert(lume_ui_hit(UI_HOME,120,150)==ACT_START);
    assert(lume_ui_hit(UI_WAKE,120,150)==ACT_NONE);
    for (int v=UI_HOME;v<=UI_MUTED;++v) {
        assert(lume_ui_hit((ui_view_t)v,168,0)==ACT_MIC);
        assert(lume_ui_hit((ui_view_t)v,239,71)==ACT_MIC);
        assert(lume_ui_hit((ui_view_t)v,180,60)==ACT_MIC);
        assert(lume_ui_hit((ui_view_t)v,214,24)==ACT_MIC);
    }
    assert(lume_mascote_hit(LUME_M_INITIAL,168,0)==LUME_M_TOGGLE_MIC);
    assert(lume_mascote_hit(LUME_M_MUTED,239,71)==LUME_M_TOGGLE_MIC);
    assert(lume_ui_hit(UI_HOME,167,71)!=ACT_MIC);
    assert(lume_ui_hit(UI_HOME,168,72)!=ACT_MIC);
    assert(lume_ui_hit(UI_MENU,40,75)==ACT_MIC);
    assert(lume_ui_hit(UI_HOME,214,294)==ACT_MENU);
    assert(lume_ui_hit(UI_MUTED,120,150)==ACT_NONE);
    assert(lume_ui_hit(UI_WINDOW,45,296)==ACT_CANCEL);
    assert(lume_ui_hit(UI_PLAY,45,296)==ACT_STOP);
    assert(lume_ui_hit(UI_MENU,40,110)==ACT_SLEEP);
    assert(lume_ui_hit(UI_MENU,40,220)==ACT_TIME);
    assert(lume_ui_hit(UI_MENU,40,260)==ACT_CALC);
    assert(lume_ui_hit(UI_CALC,30,98)==ACT_CALC_7);
    assert(lume_ui_hit(UI_CALC,200,215)==ACT_CALC_ADD);
    assert(lume_ui_hit(UI_CALC,110,256)==ACT_CALC_TALK);
    assert(lume_ui_hit(UI_TRAIN,90,185)==ACT_CALC_TALK);
    assert(lume_ui_hit(UI_TIME,60,130)==ACT_TIMER_SETUP);
    assert(lume_ui_hit(UI_TIMER_SETUP,60,295)==ACT_TIMER_TEST);
    assert(lume_ui_hit(UI_HOME,-1,30)==ACT_NONE);
    ui_state_t colors={.view=UI_HOME};
    assert(lume_ui_mascot_color(&colors)==LUME_M_MINT);
    colors.thinking=true; colors.view=UI_PLAY;
    assert(lume_ui_mascot_color(&colors)==LUME_M_BLUE);
    colors.thinking=false;
    assert(lume_ui_mascot_color(&colors)==LUME_M_PURPLE);
    colors.view=UI_MUTED;
    assert(lume_ui_mascot_color(&colors)==LUME_M_ORANGE);
    colors.view=UI_WINDOW; colors.notice[0]='E';
    assert(lume_ui_mascot_color(&colors)==LUME_M_ORANGE);
    for (int i=UI_BOOT;i<=UI_ERROR;++i) {
        ui_state_t s={.view=(ui_view_t)i,.battery_mv=3850,.percent=65,.volume=2};
        assert(lume_ui_draw(&s,false)==ESP_OK);
        assert(lume_ui_draw_status(&s)==ESP_OK);
        assert(lume_ui_draw_mic(&s)==ESP_OK);
    }
    puts("Interface OK");
    return 0;
}
