#include "wav.h"
#include <string.h>
static unsigned u16(const uint8_t *p) { return (unsigned)p[0]|((unsigned)p[1]<<8); }
static uint32_t u32(const uint8_t *p) { return (uint32_t)u16(p)|((uint32_t)u16(p+2)<<16); }
static void put16(uint8_t *p,unsigned n) { p[0]=n; p[1]=n>>8; }
static void put32(uint8_t *p,uint32_t n) { put16(p,n); put16(p+2,n>>16); }
void lume_wav_header(uint8_t h[44],unsigned rate,unsigned channels,size_t frames)
{
    size_t bytes=frames*channels*2;
    memcpy(h,"RIFF",4); put32(h+4,36+bytes); memcpy(h+8,"WAVEfmt ",8);
    put32(h+16,16); put16(h+20,1); put16(h+22,channels); put32(h+24,rate);
    put32(h+28,rate*channels*2); put16(h+32,channels*2); put16(h+34,16);
    memcpy(h+36,"data",4); put32(h+40,bytes);
}
bool lume_wav_parse(const uint8_t *d,size_t n,lume_wav_t *w)
{
    if (!d || !w || n<44 || memcmp(d,"RIFF",4) || memcmp(d+8,"WAVE",4)) return false;
    size_t end=(size_t)u32(d+4)+8;
    if (end>n || end<12) return false;
    unsigned rate=0,ch=0; const uint8_t *samples=NULL; size_t bytes=0;
    for (size_t i=12;i+8<=end;) {
        uint32_t len=u32(d+i+4); size_t pos=i+8;
        if (len>end-pos) return false;
        if (!memcmp(d+i,"fmt ",4)) {
            if (len<16 || u16(d+pos)!=1 || u16(d+pos+14)!=16) return false;
            ch=u16(d+pos+2); rate=u32(d+pos+4);
            if ((ch!=1 && ch!=2) || rate<8000 || rate>48000 ||
                u16(d+pos+12)!=ch*2) return false;
        } else if (!memcmp(d+i,"data",4)) { samples=d+pos; bytes=len; }
        size_t step=(size_t)len+(len&1u);
        if (step>end-pos) break;
        i=pos+step;
    }
    if (!rate || !ch || !samples || !bytes || bytes%(ch*2)) return false;
    *w=(lume_wav_t){samples,bytes/(ch*2),rate,ch};
    return true;
}
int16_t lume_wav_sample(const lume_wav_t *w,size_t i)
{
    if (!w || i>=w->frames) return 0;
    const uint8_t *p=w->samples+i*w->channels*2;
    int a=(int16_t)u16(p);
    return (int16_t)(w->channels==2?(a+(int16_t)u16(p+2))/2:a);
}
