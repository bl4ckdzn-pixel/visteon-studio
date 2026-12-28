#include "live.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
static struct live s;
static void feed(int g,int e,const uint8_t *d,int n) {
    uint8_t buf[4096]={2};
    buf[20]=g;buf[21]=e;buf[24]=n;
    memcpy(buf+26,d,n);
    struct live old=s;
    for(int size=0;size<26+n;size++) assert(!consume_vmf(&s,buf,size,100));
    assert(!memcmp(&old,&s,sizeof s));
    assert(consume_vmf(&s,buf,26+n,100));
}
#define FEED(g,e,...) do {uint8_t data[]={__VA_ARGS__};feed(g,e,data,sizeof data);} while(0)
#define EQ(id,n) assert(available(&s,id,100) && s.field[id].value==(n))
#define MISSING(id) assert(!available(&s,id,100))
int main(void) {
    MISSING(KMH100);
    FEED(162,0,0,0,0,0); EQ(KMH100,0); EQ(RPM4,0);
    FEED(162,0,0x13,0x88,0x27,0x10); EQ(KMH100,5000); EQ(RPM4,10000);
    assert(available(&s,RPM4,2599) && !available(&s,RPM4,2600));
    FEED(162,0,255,255,255,255); MISSING(KMH100); MISSING(RPM4);
    FEED(162,5,0,156,0,0,0,1); EQ(TEMP10,280); EQ(NIGHT,1);
    FEED(162,5,0,80,0,0); EQ(TEMP10,-100);
    FEED(162,5,0,80,0,1); MISSING(TEMP10);
    FEED(162,3,0,1,0); EQ(IGNITION,1); EQ(ACCESSORY,0); EQ(LIGHTS,0);
    FEED(162,6,0,0,0,0,0,1,1); EQ(TRUNK,1); EQ(REVERSE,1);
    FEED(162,9,4,1,0,1,0,255,255); EQ(TRUNK,1); MISSING(HOOD); EQ(DOOR_PASSENGER,1);
    FEED(162,9,3,0,1,2); EQ(ODOMETER_KM,258);
    FEED(162,2,1); EQ(HANDBRAKE,1);
    FEED(112,1,1,30,255,10,20); FEED(112,1,3,5,6,7,8);
    EQ(OPS_1,30); MISSING(OPS_1+1); EQ(OPS_3+3,8);
    FEED(63,4,4,1,0,0,0); EQ(MUTE,1);
    FEED(63,4,4,0,0,0,0); EQ(MUTE,0);
    FEED(63,4,4,2,0,0,0); MISSING(MUTE);
    FEED(116,1,0x83,4); EQ(WHEEL,4);
    FEED(12,5,0,4,236); EQ(VOLTS100,1260);
    FEED(16,6,22,4,6,12,30,2,0); EQ(CLOCK_SECONDS,45002);
    FEED(16,6,22,4,6,30,30,2,0); MISSING(CLOCK_SECONDS);
    FEED(12,1,2); EQ(POWER_MODE,2); MISSING(VOLTS100); MISSING(REVERSE);
    uint8_t bad[4097]={2};
    assert(!consume_vmf(&s,bad,sizeof bad,100));
    bad[20]=198;bad[21]=0;bad[24]=7;
    assert(!consume_vmf(&s,bad,33,100));
    uint8_t gr[]={12,16,112,116,162,63};
    for (int i=0;i<250000;i++) {
        for (int k=20;k<46;k++) bad[k]=(uint8_t)rand();
        bad[20]=gr[i%6];bad[21]%=10;bad[25]=0;bad[24]%=20;
        consume_vmf(&s,bad,rand()%47,i);
    }
    puts("PASS invalid frames, ranges, expiry, ignition, parking, clock, mute, power, 250000 variations");
}
