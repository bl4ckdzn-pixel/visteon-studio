// Offline VMF fixtures and an in-memory status row. No guest or device I/O.
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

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
}
int main(void) {
    uint8_t bt[28]={2,[20]=31,[21]=0x25,[24]=1,[26]=0};
    assert(consume_vmf(&s,bt,27,1));
    bt[20]=32;bt[21]=0x27;bt[26]=5;
    assert(consume_vmf(&s,bt,27,2));
    int value;
    assert(reading23(&s,BT_SIGNAL23,10000,&value) && value==0);
    assert(!reading23(&s,BT_SIGNAL23,10001,&value));
    assert(reading23(&s,BT_BATTERY23,10001,&value) && value==5);
    bt[26]=6;
    assert(consume_vmf(&s,bt,27,10001) && !reading23(&s,BT_BATTERY23,10001,&value));
    bt[24]=2;bt[26]=3;
    assert(consume_vmf(&s,bt,28,10002) && !reading23(&s,BT_BATTERY23,10002,&value));
    s=(struct live){0};
    check(0,0,-1,-1);
    report(10,0,0,10,0);
    check(10,0,10,-1);
    report(20,0,0,0,1);
    check(20,1,0,-1);
    report(30,0,4,0,1);
    check(30,1,0,0);
    // Repeated reports and sink changes never extend the primary notice.
    report(2450,1,0,0,0);
    report(2450,0,4,0,0);
    check(2519,1,0,0);
    check(2520,0,0,0);
    report(3000,1,0,255,0);
    check(3000,1,255,0);
    report(4500,0,4,1,0);
    check(4500,1,255,1);
    check(5500,1,255,1);
    check(7000,0,255,1);
    report(12900,0,4,0,1);
    check(12900,1,255,0);
    check(13000,1,-1,0);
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
    // Reported states hold between sparse events, on the factory 0..30 scale.
    s=(struct live){0};a=(struct audio23){0};
    update_audio23(&a,&s,1,20000);
    assert(a.level==-1 && a.muted==-1 && audio_level23(&a)==0);
    report(20010,0,0,15,0);update_audio23(&a,&s,1,20010);
    assert(audio_level23(&a)==.5 && !a.visible);
    report(20100,0,0,30,0);update_audio23(&a,&s,1,20100);
    assert(audio_rail23(&a,20100)==.5 && audio_rail23(&a,20180)==.75 && audio_rail23(&a,20260)==1);
    report(20300,0,4,1,0);
    assert(update_audio23(&a,&s,1,20300) && audio_level23(&a)==0); // first mute is announced
    assert(!update_audio23(&a,&s,1,60000) && a.muted==1 && a.level==30);
    report(60010,0,0,255,0);report(60010,0,4,0,0);update_audio23(&a,&s,1,60010);
    assert(a.muted==0 && audio_level23(&a)==1);
    report(60020,0,4,7,0);assert(!s.mute_known);

    // A battery level alone is not a phone. Hands-free link, second device,
    // failed result, partial and full disconnect, radio off.
    uint8_t link[26+BT_LINK_BYTES23]={2,[20]=31,[21]=0x27,[24]=1,[26]=4};
    assert(consume_vmf(&s,link,27,60100) && s.bt_battery_known && !bt_connected23(&s));
    memset(link+20,0,sizeof link-20);
    link[20]=32;link[21]=7;link[24]=BT_LINK_BYTES23;link[26]=1;link[26+6]=0x0e;link[26+8]=3;
    consume_vmf(&s,link,sizeof link,60110);assert(!bt_connected23(&s)); // result 1 is an error
    link[26]=0;consume_vmf(&s,link,sizeof link,60120);
    assert(bt_connected23(&s)==3 && s.bt_battery_known && s.bt_battery==4);
    link[26+6]=8;link[26+8]=5;consume_vmf(&s,link,sizeof link,60130);
    assert(bt_connected23(&s)==3); // audio only
    link[21]=8;link[26+6]=0;link[26+8]=8;link[26+10]=3;consume_vmf(&s,link,sizeof link,60140);
    assert(!bt_connected23(&s) && !s.bt_battery_known); // only audio left
    link[26+8]=0;consume_vmf(&s,link,sizeof link,60150);
    assert(!s.bt_link[0].id && s.bt_link[1].id==5);
    link[21]=0x15;link[24]=1;consume_vmf(&s,link,27,60160);
    assert(!s.bt_link[1].id);
    puts("PASS audio UI23: raw level, mute, missing values, redraw timeout, held state, Bluetooth link, standby and disconnect");
}
