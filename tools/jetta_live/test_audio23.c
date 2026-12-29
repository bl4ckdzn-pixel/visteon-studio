// Offline VMF fixtures and an in-memory status row. No guest or device I/O.
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

static uint32_t row[42][800];
static char labels[2][32];
static void box(int x,int y,int w,int h,uint32_t color) {
    assert(x>=195 && x+w<=605 && y>=0 && y+h<=42);
    for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)row[j][i]=color;
}
static void vc(int x,int y,const char *text,int font,uint32_t color) {
    assert(y>=0 && y+28<=42 && font==0 && color);
    assert(x>195 && x<605 && strlen(text)<sizeof labels[0]);
    strcpy(labels[x>420],text);
}
#define VST_PANEL23
#include "audio23.h"

static struct audio23 a;
static struct live s;
static void report(uint64_t now,int event,int selector,int value,int sink) {
    uint8_t data[32]={2};
    data[20]=63;data[21]=event;data[24]=selector?5:6;
    data[26]=selector;data[27]=value;data[28]=sink;
    assert(consume_vmf(&s,data,26+data[24],now));
}
static void check(uint64_t now,int visible,int volume,int mute) {
    struct live old=s;
    assert(update_audio23(&a,&s,1,now)==visible);
    assert(!memcmp(&old,&s,sizeof s));
    assert(a.volume==volume && a.mute==mute);
    memset(row,0,sizeof row);
    memset(labels,0,sizeof labels);
    draw_audio_notice23(&a);
    assert((row[41][400]==0x489bff)==visible && (row[20][210]==0xffffff)==visible);
    assert((row[15][222]==0xffffff)==(visible && mute==1));
    if(!visible)assert(!*labels[0] && !*labels[1]);
}
int main(void) {
    check(0,0,-1,-1);
    report(10,0,0,10,0);
    check(10,0,10,-1);
    report(20,0,0,0,1);
    check(20,1,0,-1);
    assert(!strcmp(labels[0],"Volume bruto 0") && !strcmp(labels[1],"Mudo --"));
    report(30,0,4,0,1);
    check(30,1,0,0);
    assert(!strcmp(labels[1],"Mudo desligado"));
    // Repeated reports and sink changes never extend the primary notice.
    report(2450,1,0,0,0);
    report(2450,0,4,0,0);
    check(2519,1,0,0);
    check(2520,0,0,0);
    report(3000,1,0,255,0);
    check(3000,1,255,0);
    assert(!strcmp(labels[0],"Volume bruto 255"));
    report(4500,0,4,1,0);
    check(4500,1,255,1);
    check(5500,1,255,1);
    assert(!strcmp(labels[1],"Mudo ligado"));
    check(7000,0,255,1);
    report(12900,0,4,0,1);
    check(12900,1,255,0);
    check(13000,1,-1,0);
    assert(!strcmp(labels[0],"Volume bruto --"));
    report(13100,0,4,2,1);
    check(13100,0,-1,-1);
    report(15000,0,0,3,1);
    check(15000,1,3,-1);
    assert(!update_audio23(&a,&s,0,15010));
    assert(a.volume==-1 && a.mute==-1 && !a.visible);
    check(15100,0,3,-1);
    report(15120,0,0,5,0);
    check(15120,1,5,-1);
    s.field[POWER_MODE]=(struct sample){2,UINT64_MAX};
    check(15130,0,-1,-1);
    assert(!update_audio23(&a,NULL,1,15140));
    puts("PASS audio UI23: raw level, mute, missing values, redraw timeout, standby and disconnect");
}
