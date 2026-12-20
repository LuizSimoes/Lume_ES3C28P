#include "calculator.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
#include <ctype.h>
static bool factor(const char **p,double *v)
{
    const char *s=*p;
    if (!isdigit((unsigned char)*s) && *s!='.' && *s!='-') return false;
    char *end=NULL; *v=strtod(s,&end);
    if (end==s || !isfinite(*v)) return false;
    *p=end; return true;
}
static bool term(const char **p,double *v)
{
    if (!factor(p,v)) return false;
    while (**p=='*' || **p=='/') {
        char op=*(*p)++; double b;
        if (!factor(p,&b) || (op=='/' && b==0)) return false;
        *v=op=='*'?*v*b:*v/b;
        if (!isfinite(*v)) return false;
    }
    return true;
}
static bool evaluate(const char *s,double *v)
{
    if (!term(&s,v)) return false;
    while (*s=='+' || *s=='-') {
        char op=*s++; double b;
        if (!term(&s,&b)) return false;
        *v=op=='+'?*v+b:*v-b;
        if (!isfinite(*v)) return false;
    }
    return !*s;
}
void lume_calc_clear(lume_calc_t *c) { if (c) *c=(lume_calc_t){0}; }
void lume_calc_key(lume_calc_t *c,char key)
{
    if (!c) return;
    if (key=='C') { lume_calc_clear(c); return; }
    if (c->error) lume_calc_clear(c);
    if (key=='=') {
        double value;
        if (!evaluate(c->text,&value)) { c->error=true; return; }
        snprintf(c->text,sizeof(c->text),"%.12g",value==0?0:value);
        c->finished=true; return;
    }
    bool digit=key>='0' && key<='9';
    bool op=key=='+' || key=='-' || key=='*' || key=='/';
    if (!digit && !op && key!='.') return;
    if (c->finished && !op) lume_calc_clear(c);
    c->finished=false;
    size_t n=strlen(c->text);
    if (n>=sizeof(c->text)-1) { c->error=true; return; }
    if (op) {
        if (!n && key!='-') return;
        if (n && strchr("+-*/",c->text[n-1]) && c->text[n-1]!='e') {
            if (n==1) return;
            c->text[n-1]=key; return;
        }
    }
    if (key=='.') {
        for (size_t i=n;i>0 && !strchr("+-*/",c->text[i-1]);--i)
            if (c->text[i-1]=='.') return;
        if (!n || strchr("+-*/",c->text[n-1])) {
            if (n>=sizeof(c->text)-2) return;
            c->text[n++]='0';
        }
    }
    c->text[n++]=key; c->text[n]=0;
}
