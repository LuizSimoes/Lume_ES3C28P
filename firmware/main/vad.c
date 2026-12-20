#include "vad.h"

void lume_vad_init(lume_vad_t *v) { *v=(lume_vad_t){.noise=64}; }
lume_vad_event_t lume_vad_step(lume_vad_t *v,int rms,int ms)
{
    if (!v || rms<0 || ms<=0 || ms>1000) return VAD_NONE;
    int threshold=v->noise*5/2+20;
    if (threshold<110) threshold=110;
    bool voiced=rms>=threshold;
    if (!v->active) {
        if (voiced) v->onset_ms+=ms;
        else {
            v->onset_ms=0;
            v->noise+=(rms-v->noise)/16;
            if (v->noise<16) v->noise=16;
        }
        if (v->onset_ms>=64) {
            v->active=true; v->voice_ms=v->onset_ms; v->silence_ms=0;
            return VAD_START;
        }
    } else {
        if (voiced) { v->voice_ms+=ms; v->silence_ms=0; }
        else v->silence_ms+=ms;
        if (v->silence_ms>=750) return v->voice_ms>=200?VAD_END_VALID:VAD_END_SHORT;
    }
    return VAD_NONE;
}
