#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "wake.h"
#include "esp_wn_models.h"
#include "model_path.h"

static srmodel_list_t models;
static model_iface_data_t model;
static int calls;
static int16_t first;
srmodel_list_t *esp_srmodel_init(const char *s) { assert(!strcmp(s,"model")); return &models; }
char *esp_srmodel_filter(srmodel_list_t *m,const char *a,const char *b)
{ assert(m==&models && !strcmp(a,"wn10") && !strcmp(b,"pt_olaesp")); return "wn10_pt_olaesp"; }
void esp_srmodel_deinit(srmodel_list_t *m) { (void)m; }
static model_iface_data_t *create(const void *n,int mode)
{ assert(!strcmp(n,"wn10_pt_olaesp") && mode==DET_MODE_95); return &model; }
static int chunk(model_iface_data_t *m) { assert(m==&model); return 512; }
static int rate(model_iface_data_t *m) { (void)m; return 16000; }
static int channels(model_iface_data_t *m) { (void)m; return 1; }
static int detect(model_iface_data_t *m,int16_t *data)
{ assert(m==&model); first=data[0]; return ++calls==2; }
static void clean(model_iface_data_t *m) { (void)m; assert(!"clean nao deve ser chamado"); }
static void destroy(model_iface_data_t *m) { (void)m; }
static float threshold(model_iface_data_t *m,int i) { (void)m; assert(i==1); return 0.6f; }
static const esp_wn_iface_t iface={create,chunk,rate,channels,threshold,detect,clean,destroy};
const esp_wn_iface_t *esp_wn_handle_from_name(const char *n)
{ assert(!strcmp(n,"wn10_pt_olaesp")); return &iface; }
int main(void)
{
    int16_t samples[512]={0};
    samples[0]=INT16_MAX;
    assert(lume_wake_init()==ESP_OK);
    lume_wake_clear_input();
    assert(!lume_wake_feed(samples,256));
    lume_wake_clear_input();
    assert(!lume_wake_feed(samples,512));
    assert(calls==1 && first==INT16_MAX);
    assert(lume_wake_feed(samples,512));
    lume_wake_clear_input();
    assert(calls==2);
    for (int i=0;i<63;++i) assert(!lume_wake_feed(samples,256));
    assert(calls==33);
    puts("Adaptador WakeNet OK");
}
