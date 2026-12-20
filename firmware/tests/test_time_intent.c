#include "time_intent.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void set(const char *s,int seconds)
{
    lume_time_command_t c;
    assert(lume_timer_parse(s,&c)==LUME_TIMER_READY);
    assert(c.action==LUME_TIMER_SET && c.seconds==seconds);
}
int main(void)
{
    lume_time_command_t c; char msg[100];
    set("Coloque um temporizador de três segundos.",3);
    set("Temporizador de 3 segundos",3);
    set("um timer de 3s",3);
    set("Crie um temporizador de vinte e três segundos",23);
    set("Programe um temporizador de uma hora e trinta minutos",5400);
    set("Inicie um timer de dois minutos e cinco segundos",125);
    set("Configure o temporizador de 86400 segundos",86400);
    assert(lume_timer_parse("cancele o temporizador",&c)==LUME_TIMER_CANCEL_REQUEST);
    assert(c.action==LUME_TIMER_CANCEL);
    assert(lume_timer_parse("quanto tempo falta no temporizador",&c)==LUME_TIMER_STATUS_REQUEST);
    assert(lume_timer_parse("não coloque um temporizador de três segundos",&c)==LUME_TIMER_NO_ACTION);
    assert(lume_timer_parse("como funciona o temporizador de três segundos",&c)==LUME_TIMER_NO_ACTION);
    assert(lume_timer_parse("coloque um temporizador",&c)==LUME_TIMER_NEED_DURATION);
    assert(lume_timer_parse("temporizador de 3,5 segundos",&c)==LUME_TIMER_NEED_DURATION);
    assert(lume_timer_parse("temporizador de -3 segundos",&c)==LUME_TIMER_NEED_DURATION);
    assert(lume_timer_parse("temporizador de um minuto e meio",&c)==LUME_TIMER_NEED_DURATION);
    assert(lume_timer_parse("temporizador de duzentos e cinco segundos",&c)==LUME_TIMER_NEED_DURATION);
    assert(lume_timer_parse("temporizador de um minuto e 30",&c)==LUME_TIMER_NEED_DURATION);
    assert(lume_timer_parse("temporizador de 90000 segundos",&c)==LUME_TIMER_NEED_DURATION);
    assert(lume_timer_parse("que horas são",&c)==LUME_TIMER_NOT_REQUEST);
    c=(lume_time_command_t){.action=LUME_TIMER_SET,.seconds=3};
    lume_timer_message(&c,3,msg,sizeof(msg)); assert(strstr(msg,"3 segundos iniciado"));
    c.action=LUME_TIMER_STATUS; lume_timer_message(&c,0,msg,sizeof(msg)); assert(strstr(msg,"Nenhum"));
    puts("Comandos do temporizador OK"); return 0;
}
