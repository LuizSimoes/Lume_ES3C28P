#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "canvas.h"
#include "display.h"
int main(void)
{
    uint8_t stripe[240*16*2]={0};
    assert(lume_canvas_text_width("DIGA OLÁ ESP",2)==lume_canvas_text_width("DIGA OLA ESP",2));
    lume_canvas_target(stripe);
    lume_canvas_text(0,4,2,"Á",0,0xffff);
    assert(stripe[(0*240+4)*2]==0xff);  // acento acima da letra
    assert(stripe[(4*240+4)*2]==0xff);  // letra A
    puts("Acento OK");
}
