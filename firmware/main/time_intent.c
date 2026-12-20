#include "time_intent.h"
#include <ctype.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>

// Mantém apenas palavras e números, com acentos portugueses normalizados.
static size_t words(const char *src,char buf[384],char *out[64])
{
    size_t n=0;
    for (size_t i=0;src[i] && n<382;++i) {
        unsigned c=(unsigned char)src[i];
        if (c==0xc3 && src[i+1]) {
            unsigned b=(unsigned char)src[++i];
            if (b>=0x80 && b<=0x9f) b+=0x20;
            if (b>=0xa0 && b<=0xa5) c='a';
            else if (b==0xa7) c='c';
            else if (b>=0xa8 && b<=0xab) c='e';
            else if (b>=0xac && b<=0xaf) c='i';
            else if (b>=0xb2 && b<=0xb6) c='o';
            else if (b>=0xb9 && b<=0xbc) c='u';
            else c=' ';
        } else if (c>=128) {
            if (((unsigned char)src[i+1]&0xc0)==0x80) ++i;
            c=' ';
        }
        if (c<128 && isalpha((int)c) && n && isdigit((unsigned char)buf[n-1])) buf[n++]=' ';
        buf[n++]=(char)(c<128 && isalnum((int)c)?tolower((int)c):' ');
    }
    buf[n]=0;
    size_t count=0;
    char *p=buf;
    while (*p && count<64) {
        while (*p==' ') ++p;
        if (!*p) break;
        out[count++]=p;
        while (*p && *p!=' ') ++p;
        if (*p) *p++=0;
    }
    return count;
}
static bool eq(const char *a,const char *b) { return !strcmp(a,b); }
static int number(const char *s)
{
    static const char *names[]={"zero","um","dois","tres","quatro","cinco","seis","sete","oito","nove",
        "dez","onze","doze","treze","quatorze","quinze","dezesseis","dezessete","dezoito","dezenove",
        "vinte","trinta","quarenta","cinquenta","sessenta","setenta","oitenta","noventa"};
    for (int i=0;i<28;++i) if (eq(s,names[i])) return i<20?i:(i-18)*10;
    if (eq(s,"uma")) return 1;
    if (eq(s,"duas")) return 2;
    if (eq(s,"catorze")) return 14;
    if (eq(s,"dezasseis")) return 16;
    if (!*s) return -1;
    int v=0;
    for (;*s;++s) {
        if (*s<'0' || *s>'9' || v>86400) return -1;
        v=v*10+*s-'0';
    }
    return v<=86400?v:-1;
}
static int unit(const char *s)
{
    if (eq(s,"segundo") || eq(s,"segundos") || eq(s,"seg") || eq(s,"s")) return 1;
    if (eq(s,"minuto") || eq(s,"minutos") || eq(s,"min")) return 60;
    if (eq(s,"hora") || eq(s,"horas") || eq(s,"h")) return 3600;
    return 0;
}
lume_timer_intent_t lume_timer_parse(const char *text,lume_time_command_t *command)
{
    if (command) *command=(lume_time_command_t){0};
    if (!text || !command) return LUME_TIMER_NOT_REQUEST;
    char buf[384],*w[64]; size_t n=words(text,buf,w);
    bool timer=false,cancel=false,negative=false,question=false,status=false,create=false;
    for (size_t i=0;i<n;++i) {
        timer|=eq(w[i],"temporizador") || eq(w[i],"timer");
        cancel|=eq(w[i],"cancele") || eq(w[i],"cancela") || eq(w[i],"cancelar") ||
                eq(w[i],"pare") || eq(w[i],"apague") || eq(w[i],"desligue") || eq(w[i],"encerre");
        negative|=eq(w[i],"nao") || eq(w[i],"nunca");
        question|=eq(w[i],"como") || eq(w[i],"qual") || eq(w[i],"porque") ||
                  eq(w[i],"quanto") || eq(w[i],"quantos") || eq(w[i],"quantas") ||
                  eq(w[i],"significa") || eq(w[i],"funciona") ||
                  (eq(w[i],"por") && i+1<n && eq(w[i+1],"que")) ||
                  (eq(w[i],"o") && i+1<n && eq(w[i+1],"que"));
        status|=eq(w[i],"falta") || eq(w[i],"faltam") || eq(w[i],"resta") ||
                eq(w[i],"restam") || eq(w[i],"restante");
        create|=eq(w[i],"crie") || eq(w[i],"criar") || eq(w[i],"coloque") || eq(w[i],"coloca") ||
                eq(w[i],"programe") || eq(w[i],"programar") || eq(w[i],"configure") ||
                eq(w[i],"configurar") || eq(w[i],"inicie") || eq(w[i],"iniciar") ||
                eq(w[i],"ajuste") || eq(w[i],"ative") || eq(w[i],"ponha") ||
                eq(w[i],"bote") || eq(w[i],"quero") || eq(w[i],"marque");
    }
    if (!timer) return LUME_TIMER_NOT_REQUEST;
    if (negative) return LUME_TIMER_NO_ACTION;
    if (status) return LUME_TIMER_STATUS_REQUEST;
    if (question) return LUME_TIMER_NO_ACTION;
    if (cancel) { command->action=LUME_TIMER_CANCEL; return LUME_TIMER_CANCEL_REQUEST; }
    bool short_form=n && (eq(w[0],"temporizador") || eq(w[0],"timer") ||
                      (n>1 && (eq(w[0],"um") || eq(w[0],"uma")) &&
                       (eq(w[1],"temporizador") || eq(w[1],"timer"))));
    if (!create && !short_form) return LUME_TIMER_NO_ACTION;
    // Frações e números fora do vocabulário não devem virar uma duração menor.
    for (size_t i=0;text[i];++i) {
        if ((text[i]=='-' || text[i]=='+') && isdigit((unsigned char)text[i+1]))
            return LUME_TIMER_NEED_DURATION;
        if ((text[i]=='.' || text[i]==',') && i && isdigit((unsigned char)text[i-1]) &&
            isdigit((unsigned char)text[i+1])) return LUME_TIMER_NEED_DURATION;
    }
    for (size_t i=0;i<n;++i) {
        if (eq(w[i],"meio") || eq(w[i],"meia") || eq(w[i],"metade") ||
            eq(w[i],"cem") || eq(w[i],"cento") || eq(w[i],"duzentos") ||
            eq(w[i],"trezentos") || eq(w[i],"mil") || eq(w[i],"menos"))
            return LUME_TIMER_NEED_DURATION;
    }
    int64_t total=0; unsigned seen=0;
    for (size_t i=0;i<n;++i) {
        int v=number(w[i]);
        if (v<0) continue;
        size_t j=i+1;
        if (j+1<n && eq(w[j],"e") && v>=20 && v<=90 && v%10==0) {
            int tail=number(w[j+1]);
            if (tail>0 && tail<10) { v+=tail; j+=2; }
        }
        if (j>=n) {
            if (seen) return LUME_TIMER_NEED_DURATION;
            continue;
        }
        int multiplier=unit(w[j]);
        if (!multiplier) {
            if (seen) return LUME_TIMER_NEED_DURATION;
            continue;
        }
        unsigned bit=multiplier==1?1:multiplier==60?2:4;
        if ((seen&bit) || v<=0 || (int64_t)v*multiplier>86400-total)
            return LUME_TIMER_NEED_DURATION;
        seen|=bit; total+=(int64_t)v*multiplier; i=j;
    }
    if (!total) return LUME_TIMER_NEED_DURATION;
    command->action=LUME_TIMER_SET; command->seconds=(int)total;
    return LUME_TIMER_READY;
}

void lume_timer_message(const lume_time_command_t *c,int remaining,char *out,size_t size)
{
    if (!out || !size) return;
    out[0]=0;
    if (!c) return;
    if (c->action==LUME_TIMER_SET)
        snprintf(out,size,"Temporizador de %d segundos iniciado.",c->seconds);
    else if (c->action==LUME_TIMER_CANCEL)
        snprintf(out,size,"Temporizador cancelado.");
    else if (c->action==LUME_TIMER_STATUS) {
        if (remaining>0) snprintf(out,size,"Faltam %d segundos no temporizador.",remaining);
        else snprintf(out,size,"Nenhum temporizador está ativo.");
    }
}
