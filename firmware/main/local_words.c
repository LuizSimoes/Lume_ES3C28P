#include "local_words.h"
#include "wav.h"
#include "settings.h"
#include <math.h>
#include <string.h>
#include <stdint.h>
#include <limits.h>

// Espectro de 256 pontos, oito bandas e 24 quadros normalizados no tempo.
enum { N=256, F=24, B=8, HOP=160, MAGIC=0x4c575031 };
typedef struct {
    uint32_t magic;
    int8_t data[LUME_WORD_COUNT][LUME_WORD_SAMPLES][F*B];
} templates_t;
static templates_t active, training;
static bool ready;
static const char *labels[]={"ZERO","UM","DOIS","TRES","QUATRO","CINCO","SEIS","SETE",
                            "OITO","NOVE","MAIS","MENOS","VEZES","DIVIDIDO","IGUAL","VIRGULA"};
static const char keys[]="0123456789+-*/=.";
const char *lume_word_label(int i) { return i>=0 && i<LUME_WORD_COUNT?labels[i]:""; }
char lume_word_key(int i) { return i>=0 && i<LUME_WORD_COUNT?keys[i]:0; }
void lume_words_init(void)
{
    size_t n=sizeof(active);
    ready=lume_settings_words_get(&active,&n)==ESP_OK && n==sizeof(active) && active.magic==MAGIC;
    if (!ready) memset(&active,0,sizeof(active));
}
bool lume_words_ready(void) { return ready; }
void lume_words_train_begin(void) { memset(&training,0,sizeof(training)); training.magic=MAGIC; }
bool lume_words_train_add(int t,int sample,const uint8_t *feature)
{
    if (t<0 || t>=LUME_WORD_COUNT || sample<0 || sample>=LUME_WORD_SAMPLES || !feature) return false;
    memcpy(training.data[t][sample],feature,F*B); return true;
}
esp_err_t lume_words_train_save(void)
{
    esp_err_t e=lume_settings_words_set(&training,sizeof(training));
    if (e==ESP_OK) { active=training; ready=true; }
    memset(&training,0,sizeof(training)); return e;
}
static void spectrum(const lume_wav_t *w,size_t pos,float band[B])
{
    float re[N],im[N];
    for (int i=0;i<N;++i) {
        float win=0.54f-0.46f*cosf(6.2831853f*i/(N-1));
        re[i]=(float)lume_wav_sample(w,pos+i)*win; im[i]=0;
    }
    for (unsigned i=1,j=0;i<N;++i) {
        unsigned bit=N>>1; for (;j&bit;bit>>=1) j^=bit; j^=bit;
        if (i<j) { float x=re[i];re[i]=re[j];re[j]=x; }
    }
    for (int len=2;len<=N;len<<=1) {
        float ar=cosf(-6.2831853f/len),ai=sinf(-6.2831853f/len);
        for (int i=0;i<N;i+=len) {
            float wr=1,wi=0;
            for (int j=0;j<len/2;++j) {
                int a=i+j,b=a+len/2;
                float tr=wr*re[b]-wi*im[b],ti=wr*im[b]+wi*re[b];
                re[b]=re[a]-tr; im[b]=im[a]-ti; re[a]+=tr; im[a]+=ti;
                float t=wr*ar-wi*ai; wi=wr*ai+wi*ar; wr=t;
            }
        }
    }
    const int edges[B+1]={2,4,7,11,17,25,38,58,105};
    for (int b=0;b<B;++b) {
        float e=0;
        for (int k=edges[b];k<edges[b+1];++k) e+=re[k]*re[k]+im[k]*im[k];
        band[b]=logf(1+e);
    }
}
int lume_words_feature(const uint8_t *wav,size_t length,uint8_t *feature)
{
    lume_wav_t w;
    if (!feature || !lume_wav_parse(wav,length,&w) || w.rate!=16000 || w.frames<N) return -1;
    // Energia em quadros de 10 ms para retirar silêncio inicial e final.
    size_t frames=(w.frames-N)/HOP+1, first=frames,last=0;
    double peak=0;
    for (size_t f=0;f<frames;++f) {
        double e=0;
        for (int i=0;i<N;i+=4) { double x=lume_wav_sample(&w,f*HOP+i); e+=x*x; }
        if (e>peak) peak=e;
    }
    if (peak<100000) return -1;
    for (size_t f=0;f<frames;++f) {
        double e=0;
        for (int i=0;i<N;i+=4) { double x=lume_wav_sample(&w,f*HOP+i); e+=x*x; }
        if (e>=peak*0.035) { if (first==frames) first=f; last=f; }
    }
    if (first==frames || last-first<8 || last-first>250) return -1;
    if (first>1) first-=2;
    if (last+2<frames) last+=2;
    for (int t=0;t<F;++t) {
        size_t f=first+(last-first)*t/(F-1);
        float band[B],mean=0; spectrum(&w,f*HOP,band);
        for (int b=0;b<B;++b) mean+=band[b]/B;
        int8_t *dst=(int8_t *)feature+t*B;
        for (int b=0;b<B;++b) {
            int x=(int)lroundf((band[b]-mean)*8);
            dst[b]=(int8_t)(x< -127?-127:x>127?127:x);
        }
    }
    return 0;
}
static int distance(const int8_t *a,const int8_t *b)
{
    int prev[F+1],cur[F+1];
    for (int j=0;j<=F;++j) prev[j]=j?10000000:0;
    for (int i=1;i<=F;++i) {
        cur[0]=10000000;
        for (int j=1;j<=F;++j) {
            int cost=0;
            for (int k=0;k<B;++k) {
                int d=a[(i-1)*B+k]-b[(j-1)*B+k]; cost+=d<0?-d:d;
            }
            int v=prev[j]<cur[j-1]?prev[j]:cur[j-1];
            if (prev[j-1]<v) v=prev[j-1];
            cur[j]=v+cost;
        }
        memcpy(prev,cur,sizeof(prev));
    }
    return prev[F]/(F*B);
}
int lume_words_match(const uint8_t *feature,int *score,int *runner_up)
{
    if (!ready || !feature) return -1;
    int best=INT_MAX,second=INT_MAX,index=-1;
    for (int t=0;t<LUME_WORD_COUNT;++t) {
        int d=INT_MAX;
        for (int s=0;s<LUME_WORD_SAMPLES;++s) {
            int x=distance((const int8_t *)feature,active.data[t][s]);
            if (x<d) d=x;
        }
        if (d<best) { second=best;best=d;index=t; }
        else if (d<second) second=d;
    }
    if (score) *score=best;
    if (runner_up) *runner_up=second;
    // Rejeita amostras distantes ou muito próximas de duas palavras.
    if (best>65 || second-best<3) return -1;
    return index;
}
