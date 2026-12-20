#pragma once
#include <stdbool.h>
#include <stddef.h>
#define LUME_CALC_LEN 64
typedef struct { char text[LUME_CALC_LEN]; bool finished, error; } lume_calc_t;
void lume_calc_clear(lume_calc_t *c);
void lume_calc_key(lume_calc_t *c,char key);
