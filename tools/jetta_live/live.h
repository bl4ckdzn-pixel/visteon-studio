/* Read-only subset of PQ VMF events. Units are integers so the same sample
 * serves the needle, the label and the tests. Zero is a reading, not absence.
 * Local references: vehicle-data-bap-vgw.md, vmf-wire-protocol.md and
 * mute-and-pause.md (stock 5532 audio status, not requests). */
#ifndef JETTA_LIVE_H
#define JETTA_LIVE_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "vmf23.h"
#include "power23.h"
#include "extra23.h"

enum signal_id {
    KMH100, RPM4, TEMP10, VOLTS100, CLOCK_SECONDS, ODOMETER_KM,
    ACCESSORY, IGNITION, LIGHTS, NIGHT, PQ_162_2, REVERSE, POWER_MODE,
    DOOR_RL, DOOR_RR, DOOR_PASSENGER, DOOR_DRIVER, TRUNK, HOOD,
    OPS_1, OPS_3 = OPS_1+4, WHEEL = OPS_3+4, MUTE,
    VOLUME_RAW, MUTE_1, MUTE_2, MUTE_3,
    EX_RPM4, EX_TEMP_RAW, EX_REVERSE, EX_DIM, BAL_RIGHT, BAL_REAR,
    SPEED16_100,
    MFA1_RATE, MFA1_UNIT,
    // In selector order, 198/0 values CD..DB. Keep DD separate (DC unknown).
    MFA2_DISTANCE, MFA2_RATE, MFA2_RATE_UNIT, MFA2_TIME, MFA2_DISTANCE_UNIT,
    MFA2_SPEED_UNIT, MFA2_SPEED, MFA3_RATE, MFA3_RATE_UNIT, MFA3_TIME,
    MFA3_DISTANCE, MFA3_DISTANCE_UNIT, MFA3_SPEED, MFA3_SPEED_UNIT,
    OIL_RAW, OIL_ERROR,
    // Candidate BAP observations only. Never drive a page, grant or control
    // from these fields until the mapping has been checked on PQ LS.
    BAP_TEMP_L100, BAP_TEMP_R100, BAP_FLOW_L, BAP_FLOW_R, BAP_MASTER, BAP_SYNC,
    BAP_SEAT_4F, BAP_SEAT_50, BAP_SEAT_51, BAP_SEAT_52, SIGNAL_COUNT
};
struct sample { int value; uint64_t expires; };
enum { OPS_FRONT23=1u, OPS_REAR23=2u, OPS_8K23=OPS_FRONT23|OPS_REAR23 };
// VBAPProxy::HandleOpsPopupCmd accepts both selectors in VMF 112/1.
// Until both have been measured on this car a close on one selector must
// not dismiss a still active request on the other.
enum { OPS_POPUP23=0x4b, OPS_POPUP_ALT23=0x59 };
static inline int ops_selector23(uint8_t id) {
    return id==OPS_POPUP23 || id==OPS_POPUP_ALT23;
}
struct live {
    struct sample field[SIGNAL_COUNT];
    struct radio23 radio;
    uint64_t radio_until;
    struct media23 media;
    uint64_t media_until;
    // Distances expire independently. A stationary vehicle can leave the OEM
    // parking display active until both sensor groups have explicitly cleared.
    unsigned parking_banks, parking_popup, parking_popup_alt, parking_faults;
    unsigned parking_seen; // complete front/rear reports in this awake session
    int hmi_suspended;
};
// Dropping a stream or changing HMI wake state cannot clear parking.
static inline int parking_active23(const struct live *s) {
    return s->parking_banks || s->parking_popup || s->parking_popup_alt || s->parking_faults;
}

static inline void invalidate_readings23(struct live *s) {
    s->parking_seen=0;
    memset(s->field,0,sizeof s->field);
    s->radio=(struct radio23){0};
    s->radio_until=0;
    s->media=(struct media23){0};
    s->media_until=0;
}
static int available(const struct live *s, int id, uint64_t now) {
    return id>=0 && id<SIGNAL_COUNT && now<s->field[id].expires;
}
// Mode changes are edge-triggered. Silence never wakes a sleeping unit.
static int in_standby(const struct live *s,uint64_t now) {
    return available(s,POWER_MODE,now)&&!running_mode(s->field[POWER_MODE].value);
}
static int u16be(const uint8_t *d) { return d[0]*256+d[1]; }

static void accept(struct live *s, int id, int value, int min, int max,
                   uint64_t now, int lifetime_ms) {
    if (value < min || value > max) s->field[id]=(struct sample){0};
    else s->field[id]=(struct sample){value,now+lifetime_ms};
}

// Passive comparison with the R340 HMI's incoming BAP layouts. See
// TELEMETRIA-5532.md for the different seat labels in decoder and popup.
// Keep the four selectors independent, without guessing driver/passenger.
static inline int observe_climate23(struct live *s,const uint8_t *d,unsigned n,uint64_t now) {
    if(!n)return 0;
    int id, value=-1, min=0, max;
    switch(d[0]) {
    case 0x3b:case 0x3c:
        id=d[0]==0x3b?BAP_TEMP_L100:BAP_TEMP_R100;
        min=1000;max=3550;
        if(n==4 && d[3]==0)value=u16be(d+1); // only explicitly Celsius
        break;
    case 0x3d:case 0x3e:
        id=d[0]==0x3d?BAP_FLOW_L:BAP_FLOW_R;
        max=7;
        if(n==6 && d[1]<=1 && d[2]<=1 && d[3]<=1)
            value=d[1]*4+d[2]+d[3]*2; // glass, fascia, feet
        break;
    case 0x5c:case 0x9e:
        id=d[0]==0x5c?BAP_MASTER:BAP_SYNC;
        max=1;
        if(n==2)value=d[1]; // raw master polarity
        break;
    case 0x4f:case 0x50:case 0x51:case 0x52:
        id=BAP_SEAT_4F+(d[0]-0x4f);
        max=3;
        if(n==2)value=d[1];
        break;
    default:return 0;
    }
    accept(s,id,value,min,max,now,500);
    return 1;
}

static inline unsigned climate_candidates23(const struct live *s,uint64_t now) {
    unsigned mask=0;
    for(int i=BAP_TEMP_L100;i<=BAP_SEAT_52;i++)
        if(available(s,i,now))mask|=1u<<(i-BAP_TEMP_L100);
    return mask;
}

// Confirmed by varying the PQ virtual inputs independently on 5532 LS.
// These values are asynchronous. Never combine two different trip memories
// or guess the units of a field whose unit report is missing.
static inline int pq_measure23(struct live *s,const uint8_t *d,unsigned n,uint64_t now) {
    if(n<3 || d[1]!=2 || (d[0]!=1 && d[0]!=2))return 0;
    int id;
    if(d[2]==0xca)id=MFA1_RATE;
    else if(d[2]==0xcc)id=MFA1_UNIT;
    else if(d[2]>=0xcd && d[2]<=0xdb)id=MFA2_DISTANCE+d[2]-0xcd;
    else if(d[2]==0xdd)id=OIL_ERROR;
    else return 0;
    if(d[0]==2) {
        // 2 was observed on reception, 1 after the simulated sender stopped.
        // A status alone must never extend or resurrect a previous reading.
        if(n!=5 || d[3]!=2 || d[4]!=0)s->field[id]=(struct sample){0};
        return 1;
    }
    int raw=n==11 && !d[3] && !d[4] ? u16be(d+5) : -1;
    int min=0,max=0x3ffe;
    switch(id) {
        case MFA1_RATE:case MFA2_RATE:case MFA3_RATE:max=0xffd;break;
        case MFA1_UNIT:
            if(raw!=1 && raw!=2 && raw!=8)raw=-1;
            break;
        case MFA2_RATE_UNIT:case MFA3_RATE_UNIT:min=1;max=2;break;
        case MFA2_SPEED:case MFA3_SPEED:max=400;break;
        case MFA2_DISTANCE_UNIT:case MFA2_SPEED_UNIT:
        case MFA3_DISTANCE_UNIT:case MFA3_SPEED_UNIT:max=1;break;
        case OIL_RAW:min=2;max=254;break;
        case OIL_ERROR:max=1;break;
    }
    int ttl=id==MFA1_RATE || id==MFA1_UNIT?2500:id>=OIL_RAW?3000:10000;
    accept(s,id,raw,min,max,now,ttl);
    return 1;
}

struct pq_trip23 {
    int km,minutes,kmh,km_l10; // -1 for each individually unavailable field
};
static inline struct pq_trip23 pq_trip23(const struct live *s,int long_term,uint64_t now) {
    struct pq_trip23 t={-1,-1,-1,-1};
    int dist=long_term?MFA3_DISTANCE:MFA2_DISTANCE;
    int dist_unit=long_term?MFA3_DISTANCE_UNIT:MFA2_DISTANCE_UNIT;
    int speed=long_term?MFA3_SPEED:MFA2_SPEED;
    int speed_unit=long_term?MFA3_SPEED_UNIT:MFA2_SPEED_UNIT;
    int time=long_term?MFA3_TIME:MFA2_TIME;
    int rate=long_term?MFA3_RATE:MFA2_RATE;
    int unit=long_term?MFA3_RATE_UNIT:MFA2_RATE_UNIT;
    if(in_standby(s,now) || s->hmi_suspended)return t;
    if(available(s,dist,now) && available(s,dist_unit,now) && !s->field[dist_unit].value)
        t.km=s->field[dist].value;
    if(available(s,speed,now) && available(s,speed_unit,now) && !s->field[speed_unit].value)
        t.kmh=s->field[speed].value;
    if(available(s,time,now))t.minutes=s->field[time].value;
    if(available(s,rate,now) && available(s,unit,now)) {
        int v=s->field[rate].value;
        if(s->field[unit].value==2)t.km_l10=v;
        else if(s->field[unit].value==1 && v)t.km_l10=(10000+v/2)/v;
    }
    return t;
}
static int consume_vmf(struct live *s, const uint8_t *packet, size_t size, uint64_t now) {
    if (!packet || size<26 || size>4096 || packet[0]!=2) return 0;
    unsigned n=packet[24]+256u*packet[25];
    if (n>size-26) return 0;
    const uint8_t *d=packet+26;
    int group=packet[20], event=packet[21];
    if(group==VMF23_HMI_POWER && event==VMF23_WAKE) {
        invalidate_readings23(s);
        s->hmi_suspended=!n || d[0]!=2;
        return 1;
    }
    int standby=in_standby(s,now);
    if(group==112 && event==1) {
        // Late reports during sleep may assert parking, never confirm a
        // clear bank or dismiss an OEM popup, even if RUN precedes HMI wake.
        int hold=standby || s->hmi_suspended;
        if(!hold && observe_climate23(s,d,n,now))return 1;
        if(n>=3 && ops_selector23(d[0]) && d[1]<=2 && d[2]<=5) {
            // Give way on an update or request. Only a complete close
            // acknowledgement while awake can retire the popup.
            if(d[1]==2 && n<4)return 0;
            if(!d[2] && (hold || d[1]!=2))return 0;
            if(d[0]==OPS_POPUP_ALT23)s->parking_popup_alt=d[2];
            else s->parking_popup=d[2];
            return 1;
        }
        if(n==5 && (d[0]==5 || d[0]==7)) {
            unsigned bank=d[0]==5 ? OPS_FRONT23 : OPS_REAR23;
            if(d[1] || d[2] || d[3] || d[4])s->parking_faults |= bank;
            else if(!hold)s->parking_faults &= ~bank;
            return 1;
        }
        if(n<5 || (d[0]!=1 && d[0]!=3))return 0;
        unsigned bank=d[0]==1 ? OPS_FRONT23 : OPS_REAR23;
        int first=d[0]==1 ? OPS_1 : OPS_3;
        if(!hold) {
            s->parking_seen |= bank;
            s->parking_banks &= ~bank;
        }
        for(int i=0;i<4;i++) {
            if(d[1+i]!=255)s->parking_banks |= bank;
            if(!hold)accept(s,first+i,d[1+i],0,254,now,1200);
        }
        return 1;
    }
    if(standby && !(group==12 && event==1))return 0;
    if(group==42) {
        int result=media23_decode(&s->media,packet,size);
        if(!result)return 0;
        s->media_until=result>0?now+3000:0;
    } else if(group==111) {
        struct radio23 r={0};
        int result=radio23_decode(&r,packet,size);
        if(!result)return 0;
        s->radio=result>0?r:(struct radio23){0};
        s->radio_until=result>0?now+10000:0;
    } else if (group==198 && event==0 && pq_measure23(s,d,n,now)) {
        return 1;
    } else if (group==198 && event==0 && n>=7 && d[0]==1) {
        // Cross-checks only. Keep this channel separate from the primary PQ
        // signals even if only one source is currently available.
        int value=(d[3]||d[4]) ? -1 : u16be(d+5);
        switch(d[2]) {
            case 0xc0:accept(s,EX_RPM4,value,0,40000,now,2500);break;
            case 0xbd:accept(s,EX_TEMP_RAW,value,0,253,now,30000);break;
            case 0xae:accept(s,EX_REVERSE,value,0,1,now,2500);break;
            case 0xe4:accept(s,EX_DIM,value,0,100,now,8000);break;
            default:return 0;
        }
    } else if (group==162 && event==0 && n>=4) {
        accept(s,KMH100,u16be(d),0,32766,now,2500);
        accept(s,RPM4,u16be(d+2),0,40000,now,2500);
    } else if (group==162 && event==5 && n>=4) {
        accept(s,TEMP10,d[3] || d[1]>=254 ? -999 : d[1]*5-500,-500,765,now,30000);
        if (n>=6) accept(s,NIGHT,d[5],0,1,now,30000);
    } else if (group==162 && event==2 && n>=1) {
        // PQ LS follows Parkhilfe_01 bit 23 in the virtual VIP. The name
        // of the emulator command is not proof of a parking brake signal.
        accept(s,PQ_162_2,d[0],0,1,now,8000);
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
    } else if (group==12 && event==5 && n>=3) {
        accept(s,VOLTS100,u16be(d+1),500,2000,now,15000);
    } else if (group==12 && event==1 && n>=1) {
        if (!running_mode(d[0])) invalidate_readings23(s);
        s->field[POWER_MODE]=(struct sample){d[0],UINT64_MAX};
    } else if (group==16 && event==3 && n==4 && d[0]==6) {
        // Separate cross-check, never used to fill gaps in the primary speed.
        accept(s,SPEED16_100,u16be(d+1),0,32766,now,2500);
    } else if (group==16 && event==6 && n>=7) {
        int valid=d[3]<24 && d[4]<60 && d[5]<60;
        accept(s,CLOCK_SECONDS,valid ? d[3]*3600+d[4]*60+d[5] : -1,0,86399,now,65000);
    } else if (group==116 && event==1 && n>=2 && d[0]==0x83) {
        accept(s,WHEEL,d[1],0,254,now,600);
    } else if(group==63 && event==0 && n==2 && (d[0]==11 || d[0]==12)) {
        // Two individual replies, 0..18 with 9 at the centre. No setter.
        accept(s,d[0]==11?BAL_RIGHT:BAL_REAR,d[1]-9,-9,9,now,10000);
    } else if (group==63 && (event==0 || event==1) && n==6 && d[0]==0) {
        // Stock 5532 LS in QEMU produced event 0. The dual-QEMU fixture in
        // test_hmi_sound.py uses event 1 for the same six-byte volume report.
        // Only d[1] is identified here. Never infer mute or a percentage.
        accept(s,VOLUME_RAW,d[1],0,UINT8_MAX,now,10000);
    } else if (group==63 && event==0 && n==5 && d[0]==4) {
        // The three sink indices are documented. Their roles are not.
        accept(s,MUTE,d[1],0,1,now,10000);
        for (int i=0;i<3;i++) accept(s,MUTE_1+i,d[2+i],0,1,now,10000);
    } else return 0;
    return 1;
}
#endif
