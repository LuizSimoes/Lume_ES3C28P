#include "battery_math.h"
#include <stddef.h>

int lume_battery_percent(int mv)
{
    // Curva indicativa para LiPo 1S. Conferir com multímetro na unidade.
    static const int v[]={3300,3500,3600,3700,3800,3900,4000,4100,4180};
    static const int p[]={0,5,10,20,40,60,78,90,100};
    if (mv<2500 || mv>4500) return -1;
    if (mv<=v[0]) return 0;
    for (size_t i=1;i<sizeof(v)/sizeof(v[0]);++i)
        if (mv<v[i]) return p[i-1]+(mv-v[i-1])*(p[i]-p[i-1])/(v[i]-v[i-1]);
    return 100;
}

bool lume_battery_estimate_update(lume_battery_estimate_t *s,int mv,unsigned elapsed_seconds)
{
    if (!s) return false;
    if (mv<2500 || mv>4500) { s->previous_high=false; s->stable_seconds=0; return s->pending; }
    if (mv<4100) { s->latched=false; s->pending=false; }
    if (mv>=4180 && mv<=4300) {
        if (s->previous_high) {
            unsigned add=elapsed_seconds>60?60:elapsed_seconds;
            if (s->stable_seconds<60) s->stable_seconds+=add;
        } else s->stable_seconds=0;
        s->previous_high=true;
        if (s->stable_seconds>=60 && !s->latched) {
            s->latched=true; s->pending=true;
        }
    } else { s->previous_high=false; s->stable_seconds=0; }
    return s->pending;
}
