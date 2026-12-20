#include "display.h"
#include "canvas.h"
#include <stddef.h>
#include <stdbool.h>

enum { WIDTH=240, ROWS=16 };
static uint8_t *buffer;
void lume_canvas_target(uint8_t *target) { buffer=target; }

// Fonte de 5 por 7 pixels para as mensagens do diagnóstico.
static const uint8_t letters[26][7] = {
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30},
    {14,17,16,16,16,17,14}, {30,17,17,17,17,17,30},
    {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17},
    {31,4,4,4,4,4,31}, {7,2,2,2,18,18,12},
    {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17},
    {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
    {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4},
    {17,17,17,17,17,17,14}, {17,17,17,17,17,10,4},
    {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
};

static void pixel(int x,int y,int top,uint16_t color)
{
    if (!buffer || x<0 || x>=WIDTH || y<top || y>=top+ROWS) return;
    int pos=((y-top)*WIDTH+x)*2;
    buffer[pos]=color>>8;
    buffer[pos+1]=color&255;
}

void lume_canvas_rect(int x, int y, int w, int h, int top, uint16_t color)
{
    int x0 = x < 0 ? 0 : x, x1 = x + w > WIDTH ? WIDTH : x + w;
    int y0 = y < top ? top : y, y1 = y + h > top + ROWS ? top + ROWS : y + h;
    for (int yy = y0; yy < y1; ++yy)
        for (int xx = x0; xx < x1; ++xx) pixel(xx, yy, top, color);
}

void lume_canvas_line(int x0, int y0, int x1, int y1, int top, uint16_t color)
{
    int dx = x1 > x0 ? x1-x0 : x0-x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0-y1 : y1-y0, sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        pixel(x0, y0, top, color);
        if (x0 == x1 && y0 == y1) break;
        int e = 2 * err;
        if (e >= dy) { err += dy; x0 += sx; }
        if (e <= dx) { err += dx; y0 += sy; }
    }
}

void lume_canvas_circle(int x, int y, int r, int top, uint16_t color)
{
    int y0 = y-r < top ? top : y-r;
    int y1 = y+r >= top+ROWS ? top+ROWS-1 : y+r;
    for (int yy = y0; yy <= y1; ++yy) {
        int dy = yy-y;
        for (int xx = -r; xx <= r; ++xx)
            if (xx*xx + dy*dy <= r*r) pixel(x+xx, yy, top, color);
    }
}

static const uint8_t digits[10][7] = {
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14}
};
static const uint8_t dot[7] = {0,0,0,0,0,6,6};
static const uint8_t dash[7] = {0,0,0,31,0,0,0};
static const uint8_t percent[7] = {17,2,4,8,16,17,0};
static const uint8_t equal[7] = {0,0,31,0,31,0,0};
static const uint8_t question[7] = {14,17,1,2,4,0,4};

int lume_canvas_text_width(const char *text,int scale)
{
    int glyphs=0;
    for (const unsigned char *p=(const unsigned char *)text;*p;++p)
        if ((*p & 0xc0)!=0x80) ++glyphs;
    return glyphs>0?(glyphs*6-1)*scale:0;
}

void lume_canvas_text(int x, int y, int scale, const char *text, int top, uint16_t color)
{
    for (; *text; ++text, x+=6*scale) {
        const uint8_t *g=NULL;
        int c=(unsigned char)*text, accent=0;
        if (c==0xc3 && text[1]) {
            int b=(unsigned char)text[1]; ++text;
            switch (b) {
            case 0x80: case 0xa0: c='A'; accent=2; break;
            case 0x81: case 0xa1: c='A'; accent=1; break;
            case 0x82: case 0xa2: c='A'; accent=3; break;
            case 0x83: case 0xa3: c='A'; accent=4; break;
            case 0x87: case 0xa7: c='C'; accent=5; break;
            case 0x89: case 0xa9: c='E'; accent=1; break;
            case 0x8a: case 0xaa: c='E'; accent=3; break;
            case 0x8d: case 0xad: c='I'; accent=1; break;
            case 0x93: case 0xb3: c='O'; accent=1; break;
            case 0x94: case 0xb4: c='O'; accent=3; break;
            case 0x95: case 0xb5: c='O'; accent=4; break;
            case 0x9a: case 0xba: c='U'; accent=1; break;
            default: c='?'; break;
            }
        }
        if (c>='a' && c<='z') c-=32;
        if (c>='A' && c<='Z') g=letters[c-'A'];
        else if (c>='0' && c<='9') g=digits[c-'0'];
        else if (c=='.') g=dot;
        else if (c=='-') g=dash;
        else if (c=='%') g=percent;
        else if (c=='=') g=equal;
        else if (c=='?') g=question;
        else if (c=='+') { lume_canvas_rect(x+2*scale,y+scale,scale,5*scale,top,color);
                           lume_canvas_rect(x,y+3*scale,5*scale,scale,top,color); continue; }
        else if (c=='*') { lume_canvas_line(x,y+scale,x+4*scale,y+5*scale,top,color);
                           lume_canvas_line(x+4*scale,y+scale,x,y+5*scale,top,color);
                           lume_canvas_rect(x,y+3*scale,5*scale,scale,top,color); continue; }
        else if (c=='/') { lume_canvas_line(x+4*scale,y,x,y+6*scale,top,color); continue; }
        else if (c==':') { lume_canvas_rect(x+2*scale,y+2*scale,scale,scale,top,color);
                           lume_canvas_rect(x+2*scale,y+5*scale,scale,scale,top,color); continue; }
        else if (c==',') { lume_canvas_rect(x+2*scale,y+6*scale,scale,2*scale,top,color); continue; }
        else if (c=='!') { lume_canvas_rect(x+2*scale,y,scale,5*scale,top,color);
                           lume_canvas_rect(x+2*scale,y+6*scale,scale,scale,top,color); continue; }
        if (!g) continue;
        if (accent==1 || accent==2) {
            lume_canvas_rect(x+2*scale,y-2*scale,scale,scale,top,color);
            lume_canvas_rect(x+(accent==1?1:3)*scale,y-scale,scale,scale,top,color);
        } else if (accent==3 || accent==4) {
            lume_canvas_rect(x+scale,y-2*scale,scale,scale,top,color);
            lume_canvas_rect(x+3*scale,y-2*scale,scale,scale,top,color);
            lume_canvas_rect(x+2*scale,y-scale,scale,scale,top,color);
        } else if (accent==5) {
            lume_canvas_rect(x+2*scale,y+7*scale,scale,2*scale,top,color);
        }
        for (int row=0;row<7;++row)
            for (int col=0;col<5;++col)
                if (g[row] & (1<<(4-col))) lume_canvas_rect(x+col*scale,y+row*scale,scale,scale,top,color);
    }
}

static uint16_t mix565(uint16_t a,uint16_t b,int n,int d)
{
    if (d<=0) return a;
    int r=((a>>11)*(d-n)+(b>>11)*n)/d;
    int g=(((a>>5)&63)*(d-n)+((b>>5)&63)*n)/d;
    int blue=((a&31)*(d-n)+(b&31)*n)/d;
    return (uint16_t)((r<<11)|(g<<5)|blue);
}

void lume_canvas_gradient(int x,int y,int w,int h,int radius,int top,uint16_t start,uint16_t end)
{
    if (w<=0 || h<=0) return;
    if (radius<0) radius=0;
    if (radius>w/2) radius=w/2;
    if (radius>h/2) radius=h/2;
    int first=y>top?y:top, last=y+h<top+ROWS?y+h:top+ROWS;
    for (int yy=first;yy<last;++yy) {
        int row=yy-y, edge=row<h-1-row?row:h-1-row, inset=0;
        if (edge<radius) {
            int dy=radius-1-edge, span=0;
            while ((span+1)*(span+1)+dy*dy<=radius*radius) ++span;
            inset=radius-span;
        }
        uint16_t c=mix565(start,end,row,h-1);
        int left=x+inset>0?x+inset:0, right=x+w-inset<WIDTH?x+w-inset:WIDTH;
        for (int xx=left;xx<right;++xx) pixel(xx,yy,top,c);
    }
}

void lume_canvas_round_rect(int x,int y,int w,int h,int radius,int top,uint16_t color)
{
    lume_canvas_gradient(x,y,w,h,radius,top,color,color);
}

void lume_canvas_soft_circle(int x,int y,int radius,int top,uint16_t color)
{
    if (!buffer || radius<2) return;
    int outer=radius+1, inner=radius-1;
    int first=y-outer>top?y-outer:top, last=y+outer<top+ROWS?y+outer:top+ROWS-1;
    for (int yy=first;yy<=last;++yy) {
        int dy=yy-y;
        for (int xx=x-outer;xx<=x+outer;++xx) {
            if (xx<0 || xx>=WIDTH) continue;
            int dx=xx-x, distance=dx*dx+dy*dy;
            if (distance>outer*outer) continue;
            if (distance<=inner*inner) pixel(xx,yy,top,color);
            else {
                int pos=((yy-top)*WIDTH+xx)*2;
                uint16_t old=(uint16_t)((buffer[pos]<<8)|buffer[pos+1]);
                int n=outer*outer-distance, d=outer*outer-inner*inner;
                pixel(xx,yy,top,mix565(old,color,n,d));
            }
        }
    }
}
