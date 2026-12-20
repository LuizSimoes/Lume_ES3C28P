#include "wav.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    uint8_t b[52]={0}; lume_wav_t w;
    lume_wav_header(b,24000,2,2);
    b[44]=0xe8; b[45]=0x03; b[46]=0xd0; b[47]=0x07;
    b[48]=0x18; b[49]=0xfc; b[50]=0x30; b[51]=0xf8;
    assert(lume_wav_parse(b,sizeof(b),&w));
    assert(w.rate==24000 && w.channels==2 && w.frames==2);
    assert(lume_wav_sample(&w,0)==1500 && lume_wav_sample(&w,1)==-1500);
    assert(!lume_wav_parse(b,sizeof(b)-1,&w));
    b[20]=3; assert(!lume_wav_parse(b,sizeof(b),&w));
    b[20]=1; b[36]='X'; assert(!lume_wav_parse(b,sizeof(b),&w));
    puts("WAV OK");
}
