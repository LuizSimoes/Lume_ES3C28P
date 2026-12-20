#include "weather.h"
#include <stdio.h>
#include <math.h>
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "cJSON.h"

// Centro aproximado de São Vicente, SP. Altere a URL para outra localidade.
static const char *url=
    "https://api.open-meteo.com/v1/forecast?latitude=-23.96&longitude=-46.39"
    "&current=temperature_2m&daily=weather_code,temperature_2m_max,temperature_2m_min,"
    "precipitation_probability_max&timezone=America%2FSao_Paulo&forecast_days=2";
static const char *condition(int code)
{
    if (code==0) return "céu limpo";
    if (code<=2 && code>0) return "parcialmente nublado";
    if (code==3) return "nublado";
    if (code==45 || code==48) return "neblina";
    if (code>=51 && code<=57) return "garoa";
    if (code>=61 && code<=67) return "chuva";
    if (code>=71 && code<=77) return "neve";
    if (code>=80 && code<=82) return "pancadas de chuva";
    if (code>=85 && code<=86) return "pancadas de neve";
    if (code>=95 && code<=99) return "trovoadas";
    return "condições variáveis";
}
static bool number(cJSON *obj,const char *key,int index,double *value)
{
    cJSON *v=cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(obj,key),index);
    if (!cJSON_IsNumber(v)) return false;
    *value=v->valuedouble; return true;
}
bool lume_weather_answer(int day,char *answer,size_t size)
{
    if (!answer || !size || day<0 || day>1) return false;
    snprintf(answer,size,"Não consegui consultar a previsão de São Vicente agora.");
    esp_http_client_config_t cfg={.url=url,.timeout_ms=12000,.crt_bundle_attach=esp_crt_bundle_attach,
                                  .disable_auto_redirect=true,.buffer_size=2048};
    esp_http_client_handle_t c=esp_http_client_init(&cfg);
    if (!c) return false;
    char body[4096]; size_t used=0; bool ok=false;
    if (esp_http_client_open(c,0)!=ESP_OK) goto done;
    int64_t len=esp_http_client_fetch_headers(c);
    if (esp_http_client_get_status_code(c)!=200 || len>=(int64_t)sizeof(body)) goto done;
    while (used<sizeof(body)-1) {
        int n=esp_http_client_read(c,body+used,sizeof(body)-1-used);
        if (n<0) goto done;
        if (!n) break;
        used+=(size_t)n;
    }
    if (!used || used==sizeof(body)-1 || (len>0 && (int64_t)used!=len)) goto done;
    body[used]=0;
    cJSON *root=cJSON_Parse(body);
    cJSON *daily=cJSON_GetObjectItemCaseSensitive(root,"daily");
    double code,hi,lo,rain;
    if (number(daily,"weather_code",day,&code) &&
        number(daily,"temperature_2m_max",day,&hi) &&
        number(daily,"temperature_2m_min",day,&lo) &&
        number(daily,"precipitation_probability_max",day,&rain)) {
        snprintf(answer,size,"Em São Vicente, %s: %s, mínima de %.0f e máxima de %.0f graus. Chance de chuva de %.0f por cento.",
                 day?"amanhã":"hoje",condition((int)code),round(lo),round(hi),round(rain));
        ok=true;
    }
    cJSON_Delete(root);
done:
    esp_http_client_close(c); esp_http_client_cleanup(c);
    ESP_LOGI("lume_clima","Consulta Open-Meteo: %s",ok?"OK":"indisponível");
    return ok;
}
