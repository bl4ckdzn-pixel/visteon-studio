/* Read-only subset of PQ VMF events. Units are integers so the same sample
 * serves the needle, the label and the tests. Zero is a reading, not absence.
 * Local references: vehicle-data-bap-vgw.md and vmf-wire-protocol.md. */
#ifndef JETTA_LIVE_H
#define JETTA_LIVE_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>

enum signal_id {
    KMH100, RPM4, TEMP10, VOLTS100, CLOCK_SECONDS, ODOMETER_KM,
    ACCESSORY, IGNITION, LIGHTS, NIGHT, HANDBRAKE, REVERSE, POWER_MODE,
    DOOR_RL, DOOR_RR, DOOR_PASSENGER, DOOR_DRIVER, TRUNK, HOOD,
    OPS_1, OPS_3 = OPS_1+4, WHEEL = OPS_3+4, MUTE, SIGNAL_COUNT
};
struct sample { int value; uint64_t expires; };
struct live { struct sample field[SIGNAL_COUNT]; };
static int available(const struct live *s, int id, uint64_t now) {
    return id>=0 && id<SIGNAL_COUNT && now<s->field[id].expires;
}
static int u16be(const uint8_t *d) { return d[0]*256+d[1]; }

static void accept(struct live *s, int id, int value, int min, int max,
                   uint64_t now, int lifetime_ms) {
    if (value < min || value > max) s->field[id]=(struct sample){0};
    else s->field[id]=(struct sample){value,now+lifetime_ms};
}
static int consume_vmf(struct live *s, const uint8_t *packet, size_t size, uint64_t now) {
    if (!packet || size<26 || size>4096 || packet[0]!=2) return 0;
    unsigned n=packet[24]+256u*packet[25];
    if (n>size-26) return 0;
    const uint8_t *d=packet+26;
    int group=packet[20], event=packet[21];
    if (group==162 && event==0 && n>=4) {
        accept(s,KMH100,u16be(d),0,32766,now,2500);
        accept(s,RPM4,u16be(d+2),0,40000,now,2500);
    } else if (group==162 && event==5 && n>=4) {
        accept(s,TEMP10,d[3] || d[1]>=254 ? -999 : d[1]*5-500,-500,765,now,30000);
        if (n>=6) accept(s,NIGHT,d[5],0,1,now,30000);
    } else if (group==162 && event==2 && n>=1) {
        accept(s,HANDBRAKE,d[0],0,1,now,8000);
    } else if (group==162 && event==3 && n>=3) {
        for (int i=0;i<3;i++) accept(s,ACCESSORY+i,d[i],0,1,now,8000);
    } else if (group==162 && event==6 && n>=7) {
        accept(s,TRUNK,d[5],0,1,now,8000);
        accept(s,REVERSE,d[6],0,1,now,2500);
    } else if (group==162 && event==9 && n>=4 && d[0]==3) {
        accept(s,ODOMETER_KM,(d[1]<<16)+u16be(d+2),0,0xfffffe,now,60000);
    } else if (group==162 && event==9 && n>=7 && d[0]==4) {
        for (int i=0;i<4;i++) accept(s,DOOR_RL+i,d[i+1],0,1,now,8000);
        // On PQ the trunk has a separate event, unavailable bytes are FF.
        if (d[5]!=255) accept(s,TRUNK,d[5],0,1,now,8000);
        accept(s,HOOD,d[6],0,1,now,8000);
    } else if (group==112 && event==1 && n>=5 && (d[0]==1 || d[0]==3)) {
        // Keep raw sensor codes. No conversion to metres, lanes or alerts.
        int first=d[0]==1 ? OPS_1 : OPS_3;
        for(int i=0;i<4;i++) accept(s,first+i,d[1+i],0,254,now,1200);
    } else if (group==12 && event==5 && n>=3) {
        accept(s,VOLTS100,u16be(d+1),500,2000,now,15000);
    } else if (group==12 && event==1 && n>=1) {
        if (d[0]!=3) memset(s,0,sizeof *s);
        accept(s,POWER_MODE,d[0],0,9,now,30000);
    } else if (group==16 && event==6 && n>=7) {
        int valid=d[3]<24 && d[4]<60 && d[5]<60;
        accept(s,CLOCK_SECONDS,valid ? d[3]*3600+d[4]*60+d[5] : -1,0,86399,now,65000);
    } else if (group==116 && event==1 && n>=2 && d[0]==0x83) {
        accept(s,WHEEL,d[1],0,254,now,600);
    } else if (group==63 && event==4 && n>=5 && d[0]==4) {
        accept(s,MUTE,d[1],0,1,now,10000);
    } else return 0;
    return 1;
}
#endif
