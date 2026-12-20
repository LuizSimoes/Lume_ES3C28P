#include "alert_tone.h"
// Quatro grupos de três bipes, com pausas e rampas curtas nas bordas.
size_t lume_alert_render(lume_alert_t *s,int16_t *out,size_t capacity)
{
    if (!s || !out) return 0;
    static const int16_t wave[32]={0,6393,12539,18204,23170,27245,30273,32137,
        32767,32137,30273,27245,23170,18204,12539,6393,0,-6393,-12539,-18204,
        -23170,-27245,-30273,-32137,-32767,-32137,-30273,-27245,-23170,-18204,-12539,-6393};
    enum { RATE=16000, SLOT=RATE/3, SOUND=RATE/5, GROUP=RATE*2, TOTAL=RATE*8, FADE=160 };
    size_t n=0;
    while (n<capacity && s->frame<TOTAL) {
        unsigned pos=s->frame%GROUP, slot=pos%SLOT;
        int32_t sample=0;
        if (pos<3*SLOT && slot<SOUND) {
            uint32_t step=(pos/SLOT==1)?295279002u:236223201u;
            int32_t gain=26000;
            if (slot<FADE) gain=gain*(int32_t)slot/FADE;
            if (SOUND-slot<FADE) gain=gain*(int32_t)(SOUND-slot)/FADE;
            sample=wave[s->phase>>27]*gain/32767;
            s->phase+=step;
        } else s->phase=0;
        out[2*n]=out[2*n+1]=(int16_t)sample;
        ++n; ++s->frame;
    }
    return n;
}
