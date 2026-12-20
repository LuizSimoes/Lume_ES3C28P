#include "cloud.h"
#include "settings.h"
#include "time_service.h"
#include "time_intent.h"
#include "weather.h"
#include <string.h>
#include <stdio.h>
#include <time.h>
#include <ctype.h>
#include <limits.h>
#include <stdatomic.h>
#include "cJSON.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_wifi.h"
#include "mbedtls/base64.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"

#define PSRAM (MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT)
#define MAX_BODY (2*1024*1024)
#define AUDIO_MARK "__LUME_AUDIO_PAYLOAD__"
static const char *TAG="lume_cloud";
static QueueHandle_t results, timer_requests, timer_acks;
typedef struct { bool ok; int remaining; } timer_ack_t;
static atomic_bool timer_pending;
static EventGroupHandle_t wifi_events;
static SemaphoreHandle_t wifi_lock;
static bool wifi_started, sntp_started, busy, wanted;
static atomic_bool cancelled;
enum { GOT_IP=1, DISCONNECTED=2 };
typedef struct { char q[384], a[512]; } pair_t;
static pair_t history[3];
static unsigned history_count;
typedef struct {
    uint8_t *wav;
    size_t length;
    char ssid[33], password[65], key[256];
    pair_t history[3];
    unsigned history_count;
} job_t;

static void erase(void *p,size_t n) { volatile unsigned char *v=p; while (n--) *v++=0; }
static void copy_text(char *dst,size_t cap,const char *src)
{
    if (!cap) return;
    size_t n=strlen(src);
    if (n>=cap) {
        n=cap-1;
        while (n && (((unsigned char)src[n]&0xc0)==0x80)) --n;
    }
    memcpy(dst,src,n); dst[n]=0;
}
const char *lume_cloud_message(lume_cloud_error_t e)
{
    switch (e) {
    case LUME_CLOUD_CONFIG: return "CONFIGURE USB";
    case LUME_CLOUD_WIFI: return "SEM WIFI";
    case LUME_CLOUD_CLOCK: return "ERRO RELOGIO";
    case LUME_CLOUD_AUTH: return "ERRO NA CHAVE";
    case LUME_CLOUD_QUOTA: return "LIMITE DA API";
    case LUME_CLOUD_MEMORY: return "SEM MEMORIA";
    case LUME_CLOUD_FORMAT: return "RESPOSTA INVALIDA";
    case LUME_CLOUD_CANCEL: return "CANCELADO";
    default: return "ERRO DE REDE";
    }
}
static void wifi_event(void *ctx,esp_event_base_t base,int32_t id,void *data)
{
    (void)ctx; (void)data;
    if (base==IP_EVENT && id==IP_EVENT_STA_GOT_IP) {
        xEventGroupClearBits(wifi_events,DISCONNECTED);
        xEventGroupSetBits(wifi_events,GOT_IP);
    } else if (base==WIFI_EVENT && id==WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(wifi_events,GOT_IP);
        xEventGroupSetBits(wifi_events,DISCONNECTED);
    }
}
static lume_cloud_error_t connect_wifi(const job_t *job)
{
    if (!wifi_started) {
        esp_err_t e=esp_netif_init();
        if (e!=ESP_OK && e!=ESP_ERR_INVALID_STATE) return LUME_CLOUD_WIFI;
        e=esp_event_loop_create_default();
        if (e!=ESP_OK && e!=ESP_ERR_INVALID_STATE) return LUME_CLOUD_WIFI;
        if (!esp_netif_create_default_wifi_sta()) return LUME_CLOUD_WIFI;
        wifi_init_config_t init=WIFI_INIT_CONFIG_DEFAULT();
        if (esp_wifi_init(&init)!=ESP_OK) return LUME_CLOUD_WIFI;
        wifi_events=xEventGroupCreate();
        if (!wifi_events) return LUME_CLOUD_MEMORY;
        if (esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,wifi_event,NULL)!=ESP_OK ||
            esp_event_handler_register(IP_EVENT,IP_EVENT_STA_GOT_IP,wifi_event,NULL)!=ESP_OK ||
            esp_wifi_set_storage(WIFI_STORAGE_RAM)!=ESP_OK ||
            esp_wifi_set_mode(WIFI_MODE_STA)!=ESP_OK) return LUME_CLOUD_WIFI;
        wifi_config_t cfg={0};
        memcpy(cfg.sta.ssid,job->ssid,strlen(job->ssid));
        memcpy(cfg.sta.password,job->password,strlen(job->password));
        cfg.sta.threshold.authmode=job->password[0]?WIFI_AUTH_WPA2_PSK:WIFI_AUTH_OPEN;
        e=esp_wifi_set_config(WIFI_IF_STA,&cfg);
        erase(&cfg,sizeof(cfg));
        if (e!=ESP_OK || esp_wifi_start()!=ESP_OK) return LUME_CLOUD_WIFI;
        wifi_started=true;
    }
    if (!(xEventGroupGetBits(wifi_events)&GOT_IP)) {
        xEventGroupClearBits(wifi_events,DISCONNECTED);
        if (esp_wifi_connect()!=ESP_OK) return LUME_CLOUD_WIFI;
        EventBits_t bits=xEventGroupWaitBits(wifi_events,GOT_IP|DISCONNECTED,
                                               pdFALSE,pdFALSE,pdMS_TO_TICKS(20000));
        if (!(bits&GOT_IP)) return LUME_CLOUD_WIFI;
    }
    if (!sntp_started) {
        esp_sntp_config_t cfg=ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
        if (esp_netif_sntp_init(&cfg)!=ESP_OK) return LUME_CLOUD_CLOCK;
        sntp_started=true;
    }
    if (time(NULL)<1735689600 &&
        esp_netif_sntp_sync_wait(pdMS_TO_TICKS(15000))!=ESP_OK &&
        time(NULL)<1735689600) return LUME_CLOUD_CLOCK;
    return LUME_CLOUD_OK;
}
static lume_cloud_error_t connect_locked(const job_t *j)
{
    if (!wifi_lock || xSemaphoreTake(wifi_lock,pdMS_TO_TICKS(45000))!=pdTRUE)
        return LUME_CLOUD_WIFI;
    lume_cloud_error_t e=connect_wifi(j);
    xSemaphoreGive(wifi_lock);
    return e;
}
static void network_task(void *arg)
{
    job_t *j=arg;
    lume_cloud_error_t e=connect_locked(j);
    ESP_LOGI(TAG,"Rede e hora: %s",e==LUME_CLOUD_OK?"OK":lume_cloud_message(e));
    erase(j,sizeof(*j)); heap_caps_free(j);
    vTaskDelete(NULL);
}
void lume_cloud_network_start(void)
{
    job_t *j=heap_caps_calloc(1,sizeof(*j),PSRAM);
    if (!j) return;
    if (!lume_settings_wifi(j->ssid,j->password) ||
        xTaskCreatePinnedToCore(network_task,"lume_rede",6144,j,4,NULL,1)!=pdPASS) {
        erase(j,sizeof(*j)); heap_caps_free(j);
    }
}
static bool write_all(esp_http_client_handle_t c,const char *p,size_t n)
{
    while (n && !cancelled) {
        int k=esp_http_client_write(c,p,n>4096?4096:(int)n);
        if (k<=0) return false;
        p+=k; n-=k;
    }
    return n==0;
}
static lume_cloud_error_t post(const char *model,const char *body,const uint8_t *wav,
                               size_t wav_len,const char *key,char **response)
{
    char url[180];
    snprintf(url,sizeof(url),"https://generativelanguage.googleapis.com/v1beta/models/%s:generateContent",model);
    const char *mark=wav?strstr(body,AUDIO_MARK):NULL;
    if (wav && !mark) return LUME_CLOUD_FORMAT;
    size_t before=mark?(size_t)(mark-body):strlen(body);
    size_t after=mark?strlen(mark+strlen(AUDIO_MARK)):0;
    size_t total=before+after+(wav?4*((wav_len+2)/3):0);
    if (total>INT_MAX) return LUME_CLOUD_FORMAT;
    esp_http_client_config_t config={
        .url=url,.method=HTTP_METHOD_POST,.timeout_ms=15000,
        .crt_bundle_attach=esp_crt_bundle_attach,.buffer_size=4096,.buffer_size_tx=4096,
        .disable_auto_redirect=true
    };
    esp_http_client_handle_t c=esp_http_client_init(&config);
    if (!c) return LUME_CLOUD_MEMORY;
    lume_cloud_error_t err=LUME_CLOUD_HTTP;
    char *buf=NULL; size_t used=0,cap=0;
    esp_http_client_set_header(c,"Content-Type","application/json");
    esp_http_client_set_header(c,"x-goog-api-key",key);
    if (cancelled || esp_http_client_open(c,(int)total)!=ESP_OK) goto done;
    if (!write_all(c,body,before)) goto done;
    if (wav) {
        char encoded[1025]; size_t offset=0;
        while (offset<wav_len && !cancelled) {
            size_t n=wav_len-offset, out=0;
            if (n>768) n=768; // Múltiplo de três até o último bloco.
            if (mbedtls_base64_encode((unsigned char *)encoded,sizeof(encoded),&out,
                                     wav+offset,n)!=0 || !write_all(c,encoded,out)) goto done;
            offset+=n;
        }
        if (offset!=wav_len || !write_all(c,mark+strlen(AUDIO_MARK),after)) goto done;
    }
    int64_t announced=esp_http_client_fetch_headers(c);
    int status=esp_http_client_get_status_code(c);
    ESP_LOGI(TAG,"Modelo %s HTTP %d",model,status);
    if (status==401 || status==403) { err=LUME_CLOUD_AUTH; goto done; }
    if (status==429) { err=LUME_CLOUD_QUOTA; goto done; }
    if (status!=200 || (announced<0 && !esp_http_client_is_chunked_response(c))) goto done;
    if (announced>MAX_BODY) { err=LUME_CLOUD_FORMAT; goto done; }
    cap=announced>0?(size_t)announced+1:8192;
    buf=heap_caps_malloc(cap,PSRAM);
    if (!buf) { err=LUME_CLOUD_MEMORY; goto done; }
    while (!cancelled) {
        if (announced>0 && used==(size_t)announced) break;
        if (used+1==cap) {
            if (cap>=MAX_BODY+1) { err=LUME_CLOUD_FORMAT; goto done; }
            size_t next=cap*2;
            if (next>MAX_BODY+1) next=MAX_BODY+1;
            char *p=heap_caps_realloc(buf,next,PSRAM);
            if (!p) { err=LUME_CLOUD_MEMORY; goto done; }
            buf=p; cap=next;
        }
        int n=esp_http_client_read(c,buf+used,(int)(cap-used-1>4096?4096:cap-used-1));
        if (n<0) goto done;
        if (!n) break;
        used+=(size_t)n;
    }
    if (cancelled) goto done;
    if (!used || (announced>0 && used!=(size_t)announced)) goto done;
    buf[used]=0; *response=buf; buf=NULL; err=LUME_CLOUD_OK;
done:
    if (cancelled) err=LUME_CLOUD_CANCEL;
    if (buf) { erase(buf,used); heap_caps_free(buf); }
    esp_http_client_close(c); esp_http_client_cleanup(c);
    return err;
}
static cJSON *add_object(cJSON *array)
{
    cJSON *obj=cJSON_CreateObject();
    if (!obj) return NULL;
    if (!cJSON_AddItemToArray(array,obj)) { cJSON_Delete(obj); return NULL; }
    return obj;
}
static char *question_body(const job_t *j)
{
    char prompt[3500];
    int n=snprintf(prompt,sizeof(prompt),
        "Você é Lume, assistente de mesa. Ouça e transcreva fielmente a fala em português brasileiro. "
        "Responda com clareza em até três frases curtas, no máximo 180 caracteres. "
        "Retorne somente JSON com pergunta, resposta, acao, segundos, hora, minuto, dia. "
        "Ação padrão nenhuma. Para perguntar a hora use hora. Para previsão do tempo local use clima. "
        "Para previsão de outra cidade use clima_fora. Para amanhã use dia 1, hoje dia 0. "
        "Para pedido explícito de criar temporizador use timer_criar e segundos totais. "
        "Para cancelar use timer_cancelar. Para criar alarme use alarme_criar, hora 0 a 23, "
        "minuto 0 a 59 e dia -1 se não informado, 1 se amanhã. Para cancelar use alarme_cancelar. "
        "Se faltar horário ou duração, use perguntar_timer ou perguntar_alarme. "
        "Não crie nem cancele por hipótese, negação ou pergunta conceitual. "
        "Exemplo: para 'coloque um temporizador de cinco minutos', acao timer_criar, segundos 300. "
        "Para 'programe o alarme para sete e meia', acao alarme_criar, hora 7, minuto 30, dia -1. "
        "Para campos numéricos não usados retorne null. Se não houver fala inteligível deixe pergunta e resposta vazias. "
        "O histórico abaixo é apenas contexto de conversa.\\n");
    for (unsigned i=0;i<j->history_count && n>0 && (size_t)n<sizeof(prompt);++i) {
        int k=snprintf(prompt+n,sizeof(prompt)-(size_t)n,"Pergunta: %s\\nResposta: %s\\n",
                       j->history[i].q,j->history[i].a);
        if (k<0 || (size_t)k>=sizeof(prompt)-(size_t)n) break;
        n+=k;
    }
    cJSON *root=cJSON_CreateObject();
    if (!root) return NULL;
    cJSON *contents=cJSON_AddArrayToObject(root,"contents");
    cJSON *content=contents?add_object(contents):NULL;
    cJSON *parts=content?cJSON_AddArrayToObject(content,"parts"):NULL;
    cJSON *p=parts?add_object(parts):NULL;
    bool ok=p && cJSON_AddStringToObject(p,"text",prompt);
    p=ok?add_object(parts):NULL;
    cJSON *in=p?cJSON_AddObjectToObject(p,"inlineData"):NULL;
    ok=in && cJSON_AddStringToObject(in,"mimeType","audio/wav") &&
       cJSON_AddStringToObject(in,"data",AUDIO_MARK);
    cJSON *cfg=ok?cJSON_AddObjectToObject(root,"generationConfig"):NULL;
    ok=cfg && cJSON_AddStringToObject(cfg,"responseMimeType","application/json") &&
       cJSON_AddNumberToObject(cfg,"maxOutputTokens",512);
    char *out=ok?cJSON_PrintUnformatted(root):NULL;
    cJSON_Delete(root); return out;
}
static cJSON *first_part(cJSON *root)
{
    cJSON *c=cJSON_GetObjectItemCaseSensitive(root,"candidates");
    c=cJSON_GetArrayItem(c,0);
    c=cJSON_GetObjectItemCaseSensitive(c,"content");
    c=cJSON_GetObjectItemCaseSensitive(c,"parts");
    cJSON *part=NULL;
    cJSON_ArrayForEach(part,c) {
        if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(part,"thought"))) continue;
        if (cJSON_GetObjectItemCaseSensitive(part,"text") ||
            cJSON_GetObjectItemCaseSensitive(part,"inlineData")) return part;
    }
    return NULL;
}
static bool parse_question(const char *response,lume_cloud_result_t *out)
{
    cJSON *root=cJSON_Parse(response);
    cJSON *p=first_part(root), *text=cJSON_GetObjectItemCaseSensitive(p,"text");
    cJSON *obj=cJSON_IsString(text)?cJSON_Parse(text->valuestring):NULL;
    cJSON *q=cJSON_GetObjectItemCaseSensitive(obj,"pergunta");
    cJSON *a=cJSON_GetObjectItemCaseSensitive(obj,"resposta");
    bool ok=cJSON_IsString(q) && q->valuestring[0];
    if (ok) {
        copy_text(out->question,sizeof(out->question),q->valuestring);
        if (cJSON_IsString(a) && a->valuestring[0])
            copy_text(out->answer,sizeof(out->answer),a->valuestring);
        else {
            lume_time_command_t cmd;
            ok=lume_timer_parse(out->question,&cmd)!=LUME_TIMER_NOT_REQUEST;
        }
    }
    cJSON_Delete(obj); cJSON_Delete(root); return ok;
}
// Normalização limitada ao português para reconhecer pedidos diretos.
static void fold_pt(char *s)
{
    char *out=s;
    for (unsigned char *p=(unsigned char *)s;*p;++p) {
        int c=*p;
        if (c==0xc3 && p[1]) {
            unsigned b=*++p;
            if (b>=0x80 && b<=0x9f) b+=0x20;
            if (b>=0xa0 && b<=0xa5) c='a';
            else if (b==0xa7) c='c';
            else if (b>=0xa8 && b<=0xab) c='e';
            else if (b>=0xac && b<=0xaf) c='i';
            else if (b>=0xb2 && b<=0xb6) c='o';
            else if (b>=0xb9 && b<=0xbc) c='u';
            else c=' ';
        } else if (c>=128) { if ((p[1]&0xc0)==0x80) ++p; c=' '; }
        *out++=(char)(c<128?tolower(c):' ');
    }
    *out=0;
}
static bool has(const char *s,const char *part) { return strstr(s,part)!=NULL; }
// Ações locais só são aceitas quando o texto também contém o assunto explícito.
static int field_int(cJSON *obj,const char *name,int fallback)
{
    cJSON *v=cJSON_GetObjectItemCaseSensitive(obj,name);
    if (!cJSON_IsNumber(v) || v->valuedouble!=v->valueint) return fallback;
    return v->valueint;
}
static void prepare_local(const char *response,lume_cloud_result_t *out)
{
    cJSON *root=cJSON_Parse(response);
    cJSON *part=first_part(root);
    cJSON *txt=cJSON_GetObjectItemCaseSensitive(part,"text");
    cJSON *obj=cJSON_IsString(txt)?cJSON_Parse(txt->valuestring):NULL;
    cJSON *a=cJSON_GetObjectItemCaseSensitive(obj,"acao");
    const char *action=cJSON_IsString(a)?a->valuestring:"nenhuma";
    int day=field_int(obj,"dia",-1);
    int hour=field_int(obj,"hora",-1), minute=field_int(obj,"minuto",-1);
    char q[sizeof(out->question)];
    copy_text(q,sizeof(q),out->question);
    fold_pt(q);
    bool timer=has(q,"temporizador") || has(q,"timer");
    bool alarm=has(q,"alarme") || has(q,"despertador") || has(q,"desperte") || has(q,"acorde");
    bool direct_clock=has(q,"que horas sao") || has(q,"que horas e") || has(q,"qual a hora") ||
                      has(q,"qual e a hora") || has(q,"hora atual") || has(q,"horas agora") ||
                      has(q,"me diga as horas");
    bool direct_weather=has(q,"previsao do tempo") || has(q,"como esta o tempo") ||
                        has(q,"vai chover") || has(q,"tempo hoje") || has(q,"tempo amanha") ||
                        has(q,"clima hoje") || has(q,"clima amanha") || has(q,"temperatura hoje");
    bool negated=has(q,"nao ") || has(q,"nunca ");
    bool create=has(q,"coloc") || has(q,"configur") || has(q,"program") || has(q,"defin") ||
                has(q,"inici") || has(q,"ativ") || has(q,"marc") || has(q,"cri") ||
                has(q,"ponha") || has(q,"poe ") || has(q,"ajust") || has(q,"desperte") ||
                has(q,"acorde") || has(q,"quero um") || has(q,"quero o");
    bool cancel=has(q,"cancel") || has(q,"remov") || has(q,"apag") || has(q,"parar") ||
                has(q,"deslig");
    if (strcmp(action,"clima_fora") && direct_weather) action="clima";
    else if (direct_clock && !timer && !alarm) action="hora";
    if (has(q,"amanha") && !strcmp(action,"clima")) day=1;
    // A duração vem da transcrição validada. O campo "acao" pode estar ausente.
    lume_time_command_t timer_command={0};
    lume_timer_intent_t ti=lume_timer_parse(out->question,&timer_command);
    if (ti==LUME_TIMER_READY || ti==LUME_TIMER_CANCEL_REQUEST || ti==LUME_TIMER_STATUS_REQUEST) {
        if (ti==LUME_TIMER_STATUS_REQUEST) timer_command.action=LUME_TIMER_STATUS;
        out->command=timer_command;
        out->timer_feedback=true;
        // A confirmação será produzida somente após a aplicação local.
        out->answer[0]=0;
        goto finished;
    }
    if (ti==LUME_TIMER_NEED_DURATION) {
        out->timer_feedback=true;
        copy_text(out->answer,sizeof(out->answer),"Informe uma duração em segundos, minutos ou horas.");
        goto finished;
    }
    if (ti==LUME_TIMER_NO_ACTION) {
        if (!strncmp(action,"timer_",6) || !strcmp(action,"perguntar_timer") || negated) {
            out->timer_feedback=true;
            copy_text(out->answer,sizeof(out->answer),"Não alterei o temporizador.");
        }
        goto finished;
    }
    if (!strncmp(action,"timer_",6) || !strcmp(action,"perguntar_timer")) {
        out->timer_feedback=true;
        copy_text(out->answer,sizeof(out->answer),"Não identifiquei uma duração válida para o temporizador.");
        goto finished;
    }
    if (!strcmp(action,"hora")) {
        char clock[16];
        if (lume_time_clock(clock,sizeof(clock)))
            snprintf(out->answer,sizeof(out->answer),"Agora são %s, no horário de Brasília.",clock);
        else copy_text(out->answer,sizeof(out->answer),"Ainda não consegui sincronizar o relógio pela internet.");
    } else if (!strcmp(action,"clima")) {
        if (day!=1) day=0;
        lume_weather_answer(day,out->answer,sizeof(out->answer));
    } else if (!strcmp(action,"clima_fora")) {
        copy_text(out->answer,sizeof(out->answer),"A previsão está configurada para São Vicente, em São Paulo.");
    } else if (!strcmp(action,"alarme_criar") && alarm && create && !negated && hour>=0 && hour<=23 &&
               minute>=0 && minute<=59 && (day==-1 || day==0 || day==1)) {
        if (lume_time_valid()) {
            out->command=(lume_time_command_t){.action=LUME_ALARM_SET,.hour=hour,.minute=minute,.day=day};
            snprintf(out->answer,sizeof(out->answer),"Alarme programado para %02d:%02d%s.",hour,minute,day==1?" amanhã":"");
        } else copy_text(out->answer,sizeof(out->answer),"Sincronize o relógio pela internet antes de programar o alarme.");
    } else if (!strcmp(action,"alarme_cancelar") && alarm && cancel && !negated) {
        out->command.action=LUME_ALARM_CANCEL;
        copy_text(out->answer,sizeof(out->answer),"Alarme cancelado.");
    } else if (!negated && create && alarm && (!strcmp(action,"perguntar_alarme") || !strcmp(action,"alarme_criar"))) {
        copy_text(out->answer,sizeof(out->answer),"Para que horas devo programar o alarme?");
    }
finished:
    cJSON_Delete(obj); cJSON_Delete(root);
}
static char *voice_body(const char *answer)
{
    cJSON *root=cJSON_CreateObject();
    if (!root) return NULL;
    cJSON *contents=cJSON_AddArrayToObject(root,"contents");
    cJSON *content=contents?add_object(contents):NULL;
    cJSON *parts=content?cJSON_AddArrayToObject(content,"parts"):NULL;
    cJSON *part=parts?add_object(parts):NULL;
    bool ok=part && cJSON_AddStringToObject(part,"text",answer);
    cJSON *cfg=ok?cJSON_AddObjectToObject(root,"generationConfig"):NULL;
    cJSON *mods=cfg?cJSON_AddArrayToObject(cfg,"responseModalities"):NULL;
    ok=mods && cJSON_AddItemToArray(mods,cJSON_CreateString("AUDIO"));
    cJSON *speech=ok?cJSON_AddObjectToObject(cfg,"speechConfig"):NULL;
    cJSON *voice=speech?cJSON_AddObjectToObject(speech,"voiceConfig"):NULL;
    cJSON *pre=voice?cJSON_AddObjectToObject(voice,"prebuiltVoiceConfig"):NULL;
    ok=pre && cJSON_AddStringToObject(pre,"voiceName","Kore");
    char *out=ok?cJSON_PrintUnformatted(root):NULL;
    cJSON_Delete(root); return out;
}
static lume_cloud_error_t parse_voice(const char *response,lume_cloud_result_t *out)
{
    cJSON *root=cJSON_Parse(response);
    cJSON *part=first_part(root);
    cJSON *inline_data=cJSON_GetObjectItemCaseSensitive(part,"inlineData");
    cJSON *data=cJSON_GetObjectItemCaseSensitive(inline_data,"data");
    cJSON *mime=cJSON_GetObjectItemCaseSensitive(inline_data,"mimeType");
    lume_cloud_error_t err=LUME_CLOUD_FORMAT;
    if (cJSON_IsString(data) && cJSON_IsString(mime) &&
        (!strncmp(mime->valuestring,"audio/wav",9) || !strncmp(mime->valuestring,"audio/x-wav",11))) {
        size_t n=0;
        mbedtls_base64_decode(NULL,0,&n,(unsigned char *)data->valuestring,strlen(data->valuestring));
        if (n && n<MAX_BODY) {
            uint8_t *wav=heap_caps_malloc(n,PSRAM);
            if (!wav) err=LUME_CLOUD_MEMORY;
            else if (mbedtls_base64_decode(wav,n,&n,(unsigned char *)data->valuestring,
                                          strlen(data->valuestring))==0) {
                out->wav=wav; out->wav_len=n; err=LUME_CLOUD_OK;
            } else heap_caps_free(wav);
        }
    }
    cJSON_Delete(root); return err;
}
// A tarefa principal é a única que altera o relógio e os temporizadores.
static bool commit_timer(lume_cloud_result_t *out)
{
    lume_time_command_t cmd=out->command;
    atomic_store(&timer_pending,true);
    if (xQueueSend(timer_requests,&cmd,0)!=pdTRUE) {
        atomic_store(&timer_pending,false); return false;
    }
    timer_ack_t ack={0};
    int64_t deadline=esp_timer_get_time()+10000000;
    while (!cancelled && esp_timer_get_time()<deadline) {
        if (xQueueReceive(timer_acks,&ack,pdMS_TO_TICKS(100))==pdTRUE) {
            out->command=(lume_time_command_t){0};
            if (ack.ok) lume_timer_message(&cmd,ack.remaining,out->answer,sizeof(out->answer));
            return ack.ok;
        }
    }
    atomic_store(&timer_pending,false);
    return false;
}
static void worker(void *arg)
{
    job_t *j=arg; lume_cloud_result_t out={0};
    char *body=NULL,*response=NULL;
    out.error=connect_locked(j);
    if (cancelled) out.error=LUME_CLOUD_CANCEL;
    if (out.error!=LUME_CLOUD_OK) goto done;
    body=question_body(j);
    if (!body) { out.error=LUME_CLOUD_MEMORY; goto done; }
    out.error=post("gemini-3.5-flash-lite",body,j->wav,j->length,j->key,&response);
    cJSON_free(body); body=NULL;
    if (out.error!=LUME_CLOUD_OK) goto done;
    if (!parse_question(response,&out)) { out.error=LUME_CLOUD_FORMAT; goto done; }
    prepare_local(response,&out);
    erase(response,strlen(response)); heap_caps_free(response); response=NULL;
    if (cancelled) { out.error=LUME_CLOUD_CANCEL; goto done; }
    if (out.command.action==LUME_TIMER_SET || out.command.action==LUME_TIMER_CANCEL ||
        out.command.action==LUME_TIMER_STATUS) {
        if (!commit_timer(&out)) {
            out.command=(lume_time_command_t){0};
            if (cancelled) { out.error=LUME_CLOUD_CANCEL; goto done; }
            copy_text(out.answer,sizeof(out.answer),"Não consegui alterar o temporizador.");
        }
    }
    // Avisos do temporizador usam tela e som locais, sem chamada TTS.
    if (out.timer_feedback) goto done;
    body=voice_body(out.answer);
    if (!body) { out.voice_error=LUME_CLOUD_MEMORY; goto done; }
    out.voice_error=post("gemini-3.8-flash-lite-tts",body,NULL,0,j->key,&response);
    if (out.voice_error==LUME_CLOUD_OK) out.voice_error=parse_voice(response,&out);
done:
    if (body) cJSON_free(body);
    if (response) { erase(response,strlen(response)); heap_caps_free(response); }
    if (j->wav) { erase(j->wav,j->length); heap_caps_free(j->wav); }
    erase(j,sizeof(*j)); heap_caps_free(j);
    if (cancelled) {
        if (out.wav) { erase(out.wav,out.wav_len); heap_caps_free(out.wav); }
        erase(&out,sizeof(out)); out.error=LUME_CLOUD_CANCEL;
    }
    xQueueSend(results,&out,portMAX_DELAY);
    vTaskDelete(NULL);
}
esp_err_t lume_cloud_init(void)
{
    results=xQueueCreate(1,sizeof(lume_cloud_result_t));
    timer_requests=xQueueCreate(1,sizeof(lume_time_command_t));
    timer_acks=xQueueCreate(1,sizeof(timer_ack_t));
    wifi_lock=xSemaphoreCreateMutex();
    return results && timer_requests && timer_acks && wifi_lock?ESP_OK:ESP_ERR_NO_MEM;
}
static bool load_config(job_t *j)
{
    return lume_settings_wifi(j->ssid,j->password) &&
           lume_settings_key(j->key,sizeof(j->key));
}
bool lume_cloud_configured(void)
{
    job_t j={0}; bool ok=load_config(&j); erase(&j,sizeof(j)); return ok;
}
esp_err_t lume_cloud_start(uint8_t *wav,size_t length)
{
    if (!results || !timer_requests || !timer_acks || busy || !wav || length<44) return ESP_ERR_INVALID_STATE;
    xQueueReset(timer_requests); xQueueReset(timer_acks); atomic_store(&timer_pending,false);
    job_t *j=heap_caps_calloc(1,sizeof(*j),PSRAM);
    if (!j) return ESP_ERR_NO_MEM;
    if (!load_config(j)) { erase(j,sizeof(*j)); heap_caps_free(j); return ESP_ERR_NOT_FOUND; }
    j->wav=wav; j->length=length; j->history_count=history_count;
    memcpy(j->history,history,sizeof(history));
    cancelled=false; wanted=busy=true;
    if (xTaskCreatePinnedToCore(worker,"lume_cloud",12288,j,5,NULL,1)!=pdPASS) {
        busy=wanted=false; erase(j,sizeof(*j)); heap_caps_free(j); return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}
bool lume_cloud_poll(lume_cloud_result_t *out)
{
    if (!results || !out) return false;
    lume_cloud_result_t r;
    if (xQueueReceive(results,&r,0)!=pdTRUE) return false;
    busy=false;
    if (!wanted) {
        if (r.wav) { erase(r.wav,r.wav_len); heap_caps_free(r.wav); }
        erase(&r,sizeof(r)); return false;
    }
    wanted=false;
    if (r.error==LUME_CLOUD_OK && r.question[0] && r.answer[0]) {
        if (history_count==3) {
            memmove(history,history+1,2*sizeof(history[0])); history_count=2;
        }
        copy_text(history[history_count].q,sizeof(history[0].q),r.question);
        copy_text(history[history_count].a,sizeof(history[0].a),r.answer);
        ++history_count;
    }
    *out=r; return true;
}
void lume_cloud_cancel(void) { if (busy) { cancelled=true; wanted=false; } }
void lume_cloud_reset_history(void) { erase(history,sizeof(history)); history_count=0; }

bool lume_cloud_timer_take(lume_time_command_t *command)
{
    if (!command || !timer_requests || xQueueReceive(timer_requests,command,0)!=pdTRUE) return false;
    if (!atomic_exchange(&timer_pending,false) || cancelled || !wanted) {
        lume_cloud_timer_ack(false,0); return false;
    }
    return true;
}
void lume_cloud_timer_ack(bool ok,int remaining)
{
    if (timer_acks) {
        timer_ack_t ack={ok,remaining};
        xQueueSend(timer_acks,&ack,0);
    }
}
