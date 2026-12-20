#include "local_words.h"
#include "wav.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
static unsigned char store[10000]; static size_t stored;
esp_err_t lume_settings_words_get(void *p,size_t *n) {
    if (!stored || *n<stored) return 1;
    memcpy(p,store,stored); *n=stored; return 0;
}
esp_err_t lume_settings_words_set(const void *p,size_t n) {
    if (n>sizeof(store)) return 1;
    memcpy(store,p,n); stored=n; return 0;
}
static void feature(int id,int sample,unsigned char *out)
{
    enum { N=16000 }; static unsigned char wav[44+N*2];
    // Tom com frequência e envelope distintos por token para testar a mecânica.
    lume_wav_header(wav,16000,1,N);
    unsigned phase=0;
    for (int i=0;i<N;++i) {
        unsigned step=(unsigned)(id*47+sample*2+80);
        phase+=step;
        int x=((phase&256)?1:-1)*(i>2000 && i<12500?5000:0);
        wav[44+2*i]=(unsigned char)x; wav[45+2*i]=(unsigned char)((unsigned)x>>8);
    }
    assert(lume_words_feature(wav,sizeof(wav),out)==0);
}
int main(void)
{
    unsigned char f[LUME_WORD_FEATURE_BYTES];
    lume_words_init(); assert(!lume_words_ready()); lume_words_train_begin();
    for (int i=0;i<LUME_WORD_COUNT;++i) for (int j=0;j<LUME_WORD_SAMPLES;++j) {
        feature(i,j,f); assert(lume_words_train_add(i,j,f));
    }
    assert(lume_words_train_save()==0); lume_words_init(); assert(lume_words_ready());
    for (int i=0;i<LUME_WORD_COUNT;++i) {
        feature(i,0,f); int score,second; int m=lume_words_match(f,&score,&second);
        if (m!=i) { fprintf(stderr,"token %d -> %d (%d,%d)\n",i,m,score,second); return 1; }
        assert(lume_word_key(i)!=0);
    }
    puts("Voz local: mecânica OK"); return 0;
}
