#pragma once
#include <stdbool.h>

typedef enum {
    LUME_M_READY, LUME_M_LISTENING, LUME_M_SPEAKING, LUME_M_MUTED, LUME_M_MENU, LUME_M_INITIAL, LUME_M_FOLLOWUP, LUME_M_WAIT_NAME
} lume_mascote_state_t;
typedef enum {
    LUME_M_BLUE, LUME_M_PURPLE, LUME_M_MINT, LUME_M_ORANGE
} lume_mascote_color_t;
typedef enum {
    LUME_M_NONE, LUME_M_TOGGLE_MIC, LUME_M_TOGGLE_MENU,
    LUME_M_START, LUME_M_SLEEP, LUME_M_VOLUME, LUME_M_BATTERY, LUME_M_TOOLS
} lume_mascote_action_t;

// Área ampliada do botão MIC em pixels da tela.
enum { LUME_MIC_HIT_X=168, LUME_MIC_HIT_Y=0, LUME_MIC_HIT_W=72, LUME_MIC_HIT_H=72 };

// Desenho em faixas de 16 linhas, como no firmware da placa.
void lume_mascote_draw(lume_mascote_state_t state,lume_mascote_color_t color,
                       bool mic_enabled,int phase,int top);
lume_mascote_action_t lume_mascote_hit(lume_mascote_state_t state,int x,int y);
