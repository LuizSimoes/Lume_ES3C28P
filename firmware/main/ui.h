#pragma once
#include <stdbool.h>
#include "esp_err.h"
#include "mascote.h"

typedef enum {
    UI_BOOT, UI_HOME, UI_WINDOW, UI_WAKE, UI_LISTEN, UI_PLAY, UI_MUTED,
    UI_MENU, UI_SLEEP_CONFIRM, UI_CALIBRATE, UI_FULL, UI_ERROR,
    UI_TIME, UI_TIMER_SETUP, UI_ALARM_SETUP, UI_TIME_ALERT, UI_CALC, UI_TRAIN
} ui_view_t;
typedef enum {
    ACT_NONE, ACT_START, ACT_WAKE, ACT_MIC, ACT_MENU, ACT_BACK,
    ACT_CANCEL, ACT_STOP, ACT_SLEEP, ACT_CONFIRM_SLEEP, ACT_VOLUME,
    ACT_CALIBRATE, ACT_MELODY, ACT_DISMISS, ACT_ANSWER_FACE, ACT_ANSWER_PREV, ACT_ANSWER_NEXT,
    ACT_TIME, ACT_TIMER_SETUP, ACT_ALARM_SETUP, ACT_TIMER_MIN_DOWN, ACT_TIMER_MIN_UP,
    ACT_TIMER_SEC_DOWN, ACT_TIMER_SEC_UP, ACT_ALARM_HOUR_DOWN, ACT_ALARM_HOUR_UP,
    ACT_ALARM_MIN_DOWN, ACT_ALARM_MIN_UP, ACT_TIMER_SET, ACT_TIMER_CANCEL,
    ACT_ALARM_SET, ACT_ALARM_CANCEL, ACT_TIMER_TEST, ACT_CALC,
    ACT_CALC_0, ACT_CALC_1, ACT_CALC_2, ACT_CALC_3, ACT_CALC_4,
    ACT_CALC_5, ACT_CALC_6, ACT_CALC_7, ACT_CALC_8, ACT_CALC_9,
    ACT_CALC_ADD, ACT_CALC_SUB, ACT_CALC_MUL, ACT_CALC_DIV, ACT_CALC_EQ,
    ACT_CALC_DOT, ACT_CALC_CLEAR, ACT_CALC_TALK, ACT_CALC_TRAIN, ACT_TRAIN_RESET
} ui_action_t;
typedef struct {
    ui_view_t view;
    bool muted, thinking, answer_visible;
    int answer_page;
    char answer[512], notice[32];
    int battery_mv, percent, volume, calibration, phase;
    char clock_text[16], alert_text[24];
    int timer_left, timer_edit, alarm_hour, alarm_minute, alarm_edit_hour, alarm_edit_minute;
    bool alarm_active;
    char calc_text[64], calc_status[32], train_label[20];
    int train_sample;
} ui_state_t;
esp_err_t lume_ui_draw(const ui_state_t *state,bool face_only);
esp_err_t lume_ui_draw_mic(const ui_state_t *state);
esp_err_t lume_ui_draw_status(const ui_state_t *state);
ui_action_t lume_ui_hit(ui_view_t view,int x,int y);
void lume_ui_cal_target(int index,int *x,int *y);

int lume_ui_answer_pages(const char *answer);

esp_err_t lume_ui_draw_panel(const ui_state_t *state);

lume_mascote_color_t lume_ui_mascot_color(const ui_state_t *state);
