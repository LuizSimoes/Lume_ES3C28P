#pragma once
#include <stdint.h>

// Destino de uma faixa RGB565 de 240 por 16 pixels.
void lume_canvas_target(uint8_t *target);

int lume_canvas_text_width(const char *text,int scale);
