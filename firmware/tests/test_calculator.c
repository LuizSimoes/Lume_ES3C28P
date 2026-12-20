#include "calculator.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static void keys(lume_calc_t *c,const char *s) { while (*s) lume_calc_key(c,*s++); }
int main(void)
{
    lume_calc_t c={0};
    keys(&c,"12+3*4="); assert(!c.error && !strcmp(c.text,"24"));
    keys(&c,"8/2="); assert(!c.error && !strcmp(c.text,"4"));
    keys(&c,"+2="); assert(!c.error && !strcmp(c.text,"6"));
    keys(&c,"C.5+1.25="); assert(!c.error && !strcmp(c.text,"1.75"));
    keys(&c,"C-5+2="); assert(!c.error && !strcmp(c.text,"-3"));
    keys(&c,"C1/0="); assert(c.error);
    keys(&c,"7+1="); assert(!c.error && !strcmp(c.text,"8"));
    keys(&c,"C2+3*4-6/2="); assert(!c.error && !strcmp(c.text,"11"));
    puts("Calculadora OK"); return 0;
}
