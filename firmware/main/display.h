#pragma once
#include <stdint.h>
#include "esp_err.h"

enum { LUME_WIDTH = 240, LUME_HEIGHT = 320 };
typedef void (*lume_draw_fn)(int top, void *context);
esp_err_t lume_display_init(void);
esp_err_t lume_display_orientation(unsigned orientation);
esp_err_t lume_display_render(int y0, int y1, lume_draw_fn draw, void *context);
void lume_canvas_rect(int x, int y, int w, int h, int top, uint16_t color);
void lume_canvas_line(int x0, int y0, int x1, int y1, int top, uint16_t color);
void lume_canvas_circle(int x, int y, int r, int top, uint16_t color);
void lume_canvas_text(int x, int y, int scale, const char *text, int top, uint16_t color);
void lume_canvas_round_rect(int x,int y,int w,int h,int radius,int top,uint16_t color);
void lume_canvas_gradient(int x,int y,int w,int h,int radius,int top,uint16_t start,uint16_t end);
void lume_canvas_soft_circle(int x,int y,int radius,int top,uint16_t color);
