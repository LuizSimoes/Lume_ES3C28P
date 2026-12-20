#include "alert_tone.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
int main(void)
{
    enum { N=16000*8 };
    int16_t *a=calloc(2*N,sizeof(*a)),*b=calloc(2*N,sizeof(*b));
    assert(a && b);
    lume_alert_t x={0},y={0};
    assert(lume_alert_render(&x,a,N)==N && !lume_alert_render(&x,a,1));
    size_t pos=0;
    while (pos<N) {
        size_t want=N-pos>137?137:N-pos;
        size_t n=lume_alert_render(&y,b+2*pos,want); assert(n==want); pos+=n;
    }
    assert(!memcmp(a,b,2*N*sizeof(*a)));
    int peak=0,bursts=0,was=0;
    for (int i=0;i<N;++i) {
        assert(a[2*i]==a[2*i+1]);
        int v=abs(a[2*i]); if (v>peak) peak=v;
    }
    for (int i=0;i<N;i+=160) {
        int energy=0;
        for (int j=0;j<160;++j) if (abs(a[2*(i+j)])>500) ++energy;
        int on=energy>0; if (on && !was) ++bursts; was=on;
    }
    assert(peak>25000 && peak<=26000 && bursts==12);
    free(a);free(b);puts("Aviso sonoro OK");return 0;
}
