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
    BAP_SEAT_4F, BAP_SEAT_50, BAP_SEAT_51, BAP_SEAT_52, BAP_DISPLAY_4C,
    DEV_ACC23, DEV_IGN23, PQ_RPM4_23, PQ_TEMP10_23, PQ_DIM23,
    // Climate unit frames from an adapted CAN processor (tools/vip_climate).
    AIR_KEYS23, AIR_LOAD23, AIR_FLAPS23, AIR_SEATS23,
    // The same unit on its BAP channel, one property per frame.
    BAIR_AC23, BAIR_REAR23, BAIR_RECIRC23, BAIR_DEFROST23, BAIR_SYNC23, BAIR_FAN23, BAIR_OUTLET23,
    BAIR_TEMP_L23, BAIR_TEMP_R23, BAIR_SEAT_L23, BAIR_SEAT_R23,
    BT_SIGNAL23, BT_BATTERY23, SIGNAL_COUNT
};
struct sample { int value; uint64_t expires; };
enum { OPS_FRONT23=1u, OPS_REAR23=2u, OPS_8K23=OPS_FRONT23|OPS_REAR23 };
enum ops_layout23 { OPS_LAYOUT_UNSEEN23, OPS_LAYOUT_8K23, OPS_LAYOUT_OTHER23 };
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
    enum ops_layout23 parking_layout;
    int hmi_suspended;
    // Edge-reported states. The unit sends them only on a change, so they
    // hold until the opposite report instead of expiring like a reading.
    struct { uint8_t id; uint16_t services; } bt_link[2];
    int bt_battery_known, bt_battery; // 0..5, only shown with a hands-free link
    int mute_known, mute_on;
    int level_known, level;           // active volume, factory scale 0..30
};
// Same rules as BtState::UpdateConnection in the HMI reconstruction (31/7
// connect, 31/8 disconnect). Bit 1 is the hands-free profile.
enum { BT_HFP23=2, BT_LINK_BYTES23=0x8c };
static inline int bt_connected23(const struct live *s) {
    for(int i=0;i<2;i++)if(s->bt_link[i].id && (s->bt_link[i].services&BT_HFP23))return s->bt_link[i].id;
    return 0;
}
static inline void observe_bt23(struct live *s,int event,const uint8_t *d,unsigned n) {
    int phone=bt_connected23(s);
    if(event==0x15) {
        memset(s->bt_link,0,sizeof s->bt_link);
        s->bt_battery_known=0;
    } else if(event==0x27) {
        s->bt_battery_known=n==1 && d[0]<=5;
        s->bt_battery=s->bt_battery_known?d[0]:0;
    } else if((event==7 || event==8) && n>=BT_LINK_BYTES23) {
        int up=event==7,slot=-1;
        unsigned id=d[up?8:10],services=d[up?6:8]|d[up?7:9]<<8;
        uint32_t result=d[0]|d[1]<<8|d[2]<<16|(uint32_t)d[3]<<24;
        if(!id || (result && !(up && result==0x80)))return;
        for(int i=0;i<2;i++) {
            if(s->bt_link[i].id==id){slot=i;break;}
            if(slot<0 && !s->bt_link[i].id)slot=i;
        }
        if(slot<0 || (!up && s->bt_link[slot].id!=id))return;
        if(up)s->bt_link[slot].id=id;
        else if(!services)s->bt_link[slot].id=0;
        if(services || !up)s->bt_link[slot].services=services;
        if(phone && bt_connected23(s)!=phone)s->bt_battery_known=0;
    }
}
// Dropping a stream or changing HMI wake state cannot clear parking.
static inline int parking_active23(const struct live *s) {
    return s->parking_banks || s->parking_popup || s->parking_popup_alt || s->parking_faults;
}

static inline void invalidate_readings23(struct live *s) {
    s->parking_seen=0;
    // Forget positive evidence on disconnect, but retain an explicit veto.
    if(s->parking_layout==OPS_LAYOUT_8K23)s->parking_layout=OPS_LAYOUT_UNSEEN23;
    memset(s->field,0,sizeof s->field);
    memset(s->bt_link,0,sizeof s->bt_link);
    s->bt_battery_known=s->mute_known=s->level_known=0;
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

// Only for rendering. Do not use secondary instruments for grants, reverse,
// sleep/wake or OPS. Each alternative has the same unit as its primary.
static inline int reading23(const struct live *s,int id,uint64_t now,int *out) {
    if(!s || s->hmi_suspended || in_standby(s,now))return 0;
    if(!available(s,id,now)) {
        switch(id) {
        case KMH100:id=SPEED16_100;break;
        case RPM4:id=PQ_RPM4_23;break;
        case TEMP10:id=PQ_TEMP10_23;break;
        case ACCESSORY:id=DEV_ACC23;break;
        case IGNITION:id=DEV_IGN23;break;
        default:return 0;
        }
        if(!available(s,id,now))return 0;
    }
    if(out)*out=s->field[id].value;
    return 1;
}

// Same half-degree scale as MIBridge PQ 0x527[5]. The HMI also treats a
// zero byte as unavailable. No direct CAN access or outgoing MQB frames.
static inline int outside10_23(int raw) {
    return raw>0 && raw<=250 ? raw*5-500 : -999;
}

// VMF 112/1, selector 0x4c. VBAPProxy::HandleClimateDisplayMode uses an
// acknowledgement in conjunction with a previous outbound command. This
// observer never sends commands and cannot infer an actual display state.
enum {
    BAP_REQUEST_CLIMATE=1, BAP_REQUEST_FL=2, BAP_REQUEST_FR=4,
    BAP_REQUEST_RL=8, BAP_REQUEST_RR=16, BAP_DISPLAY_ACK=32,
    BAP_CLIMATE_TTL_MS=500
};
static inline int bap_display_request23(const uint8_t *d,unsigned n) {
    if(n!=6)return -1;
    if(d[1]==2)return BAP_DISPLAY_ACK;
    if(d[1]!=1)return -1;
    if(d[2]==6)return BAP_REQUEST_CLIMATE;
    if(d[2]==15 && d[3]==15 && d[4]==15 && d[5]==15)return 0;
    int zones=0;
    for(unsigned i=0;i<4;i++) {
        if(d[i+2]==(i<2?2:3))zones|=BAP_REQUEST_FL<<i;
        else if(d[i+2]!=0 && d[i+2]!=15)return -1;
    }
    return zones?zones:-1;
}

// Indexed like the original ten candidate bits, with 0x4c appended.
// Selectors are local to VMF 112/1, not raw CAN or Klima1 function IDs.
static inline int bap_field23(unsigned selector) {
    switch(selector) {
    case 0x3b:return BAP_TEMP_L100;
    case 0x3c:return BAP_TEMP_R100;
    case 0x3d:return BAP_FLOW_L;
    case 0x3e:return BAP_FLOW_R;
    case 0x5c:return BAP_MASTER;
    case 0x9e:return BAP_SYNC;
    case 0x4f:case 0x50:case 0x51:case 0x52:return BAP_SEAT_4F+(selector-0x4f);
    case 0x4c:return BAP_DISPLAY_4C;
    default:return -1;
    }
}

// Passive comparison with the R340 HMI's incoming BAP layouts. See
// TELEMETRIA-5532.md for the different seat labels in decoder and popup.
// Keep the four selectors independent, without guessing driver/passenger.
static inline int observe_climate23(struct live *s,const uint8_t *d,unsigned n,uint64_t now) {
    if(!n)return 0;
    int id=bap_field23(d[0]),value=-1,min=0,max;
    if(id<0 || now>UINT64_MAX-BAP_CLIMATE_TTL_MS)return 0;
    // An older packet (even an invalid one) cannot replace a newer reading.
    if(s->field[id].expires>now+BAP_CLIMATE_TTL_MS)return 0;
    switch(id) {
    case BAP_TEMP_L100:case BAP_TEMP_R100:
        min=1000;max=3550;
        if(n==4 && d[3]==0)value=u16be(d+1); // only explicitly Celsius
        break;
    case BAP_FLOW_L:case BAP_FLOW_R:
        max=7;
        if(n==6 && d[1]<=1 && d[2]<=1 && d[3]<=1)
            value=d[1]*4+d[2]+d[3]*2; // glass, fascia, feet
        break;
    case BAP_MASTER:case BAP_SYNC:
        max=1;
        if(n==2)value=d[1]; // raw master polarity
        break;
    case BAP_SEAT_4F:case BAP_SEAT_50:case BAP_SEAT_51:case BAP_SEAT_52:
        max=3;
        if(n==2)value=d[1];
        break;
    case BAP_DISPLAY_4C:
        max=BAP_DISPLAY_ACK;
        value=bap_display_request23(d,n);
        break;
    default:return 0;
    }
    accept(s,id,value,min,max,now,BAP_CLIMATE_TTL_MS);
    return 1;
}

static inline int bap_current23(const struct live *s,int id,uint64_t now) {
    return available(s,id,now) && s->field[id].expires-now<=BAP_CLIMATE_TTL_MS;
}

// -1 is unavailable. A sampled zero is a valid value, including a 0x4c
// request with all four zones explicitly unset. No source fallback here.
static inline int bap_climate23(const struct live *s,unsigned selector,uint64_t now) {
    int id=bap_field23(selector);
    return bap_current23(s,id,now)?s->field[id].value:-1;
}

static inline unsigned climate_candidates23(const struct live *s,uint64_t now) {
    unsigned mask=0;
    for(int i=BAP_TEMP_L100;i<=BAP_DISPLAY_4C;i++)
        if(bap_current23(s,i,now))mask|=1u<<(i-BAP_TEMP_L100);
    return mask;
}

// Confirmed by varying the PQ virtual inputs independently on 5532 LS.
// These values are asynchronous. Never combine two different trip memories
// or guess the units of a field whose unit report is missing.
// mClima_1..4 as the car sends them: 43, frame number, length, eight bytes.
// Bit positions from the public PQ infotainment database, not yet checked on
// this car. The bytes after the length are leftovers of the CAN processor.
// BAP repeats each property only every half minute, and at once on a change.
enum { AIR_MESSAGE23=0x43, AIR_HOLD23=3000, BAIR_HOLD23=70000 };
enum { AIR_KEY_AC=1, AIR_KEY_REAR=2 };
enum { AIR_FLAP_RECIRC=1, AIR_FLAP_DEFROST=2, AIR_FLAP_AUTO=4, AIR_FLAP_OUTLET=8 }; // outlets: dash, feet, glass
// Property reports of Climatronic (0x6DB, logical unit 1), single frames only.
// Names from the public Klima1 DF 3.3 catalogue. A temperature is kept as the
// code on the bus: its scale is not published. 0 is a code like any other.
static inline void air_property23(struct live *s,const uint8_t *p,unsigned n,uint64_t now) {
    if(n<3 || (p[0]!=0x30 && p[0]!=0x40) || (p[1]&0xc0)!=0x40)return;
    const uint8_t *v=p+2;
    const int one=n==3;
#define BAIR(id,ok,value,max) accept(s,id,(ok)?(value):-1,0,max,now,BAIR_HOLD23)
    switch(p[1]&63) {
    case 0x10:BAIR(BAIR_RECIRC23,one,v[0],1);break;
    case 0x15:BAIR(BAIR_SYNC23,n==4,v[0],1);break;
    case 0x18:BAIR(BAIR_REAR23,one,v[0],1);break;
    case 0x1b:BAIR(BAIR_TEMP_L23,n==4,v[0],255);break;
    case 0x21:BAIR(BAIR_TEMP_R23,n==4,v[0],255);break;
    case 0x1c:BAIR(BAIR_FAN23,one,v[0],7);break;
    // Windscreen, dash, feet, mode: same order as the factory climate page.
    case 0x1e:BAIR(BAIR_OUTLET23,n==6,!!v[1]|!!v[2]<<1|!!v[0]<<2|(v[3]==3)<<3,15);break;
    case 0x1f:BAIR(BAIR_SEAT_L23,one,v[0],3);break;
    case 0x25:BAIR(BAIR_SEAT_R23,one,v[0],3);break;
    case 0x2e:BAIR(BAIR_DEFROST23,one,v[0],1);break;
    case 0x31:BAIR(BAIR_AC23,one,v[0],1);break;
    }
#undef BAIR
}
static inline int air_frame23(struct live *s,const uint8_t *d,unsigned n,uint64_t now) {
    if(n!=11 || d[0]!=AIR_MESSAGE23)return 0;
    const uint8_t *b=d+3;
    const unsigned size=d[2];
    if(d[1]==0 && size==8) {
        accept(s,AIR_KEYS23,(b[6]>>1&1?AIR_KEY_AC:0)|(b[0]>>2&1?AIR_KEY_REAR:0),0,3,now,AIR_HOLD23);
        accept(s,AIR_LOAD23,b[4]>250?-1:b[4]*2/5,0,100,now,AIR_HOLD23);   // 0.4 % each
    } else if(d[1]==1 && size==8) {
        const int left=b[3]&7,right=b[3]>>3&7;                            // off and three levels
        accept(s,AIR_SEATS23,left>3 || right>3?-1:left|right<<2,0,15,now,AIR_HOLD23);
    } else if(d[1]==2 && size>=7) {
        const int head=b[3]&1,body=b[3]>>1&1,feet=b[3]>>2&1;              // driver's outlets
        const int defrost=b[0]>>4&1;
        accept(s,AIR_FLAPS23,(b[0]&1?AIR_FLAP_RECIRC:0)|(defrost?AIR_FLAP_DEFROST:0)|
               (b[3]>>3&1?AIR_FLAP_AUTO:0)|(body|feet<<1|(head|defrost)<<2)*AIR_FLAP_OUTLET,0,63,now,AIR_HOLD23);
    } else if(d[1]==4 && size<=8)air_property23(s,b,size,now);
    return 1;
}
static inline int pq_measure23(struct live *s,const uint8_t *d,unsigned n,uint64_t now) {
    if(n<3 || d[1]!=2 || (d[0]!=1 && d[0]!=2))return 0;
    int id;
    if(d[2]==0xc0)id=PQ_RPM4_23;
    else if(d[2]==0xbd)id=PQ_TEMP10_23;
    else if(d[2]==0xe4)id=PQ_DIM23;
    else if(d[2]==0xca)id=MFA1_RATE;
    else if(d[2]==0xcc)id=MFA1_UNIT;
    else if(d[2]>=0xcd && d[2]<=0xdb)id=MFA2_DISTANCE+d[2]-0xcd;
    else if(d[2]==0xdd)id=OIL_ERROR;
    else return 0;
    if(d[0]==2) {
        // 2 was observed on reception, 1 after the simulated sender stopped.
        // A status alone must never extend or resurrect a previous reading.
        if(n!=5 || d[3]!=2 || d[4]!=0) {
            s->field[id]=(struct sample){0};
            if(id==PQ_RPM4_23)s->field[EX_RPM4]=(struct sample){0};
            if(id==PQ_TEMP10_23)s->field[EX_TEMP_RAW]=(struct sample){0};
            if(id==PQ_DIM23)s->field[EX_DIM]=(struct sample){0};
        }
        return 1;
    }
    int raw=n==11 && !d[3] && !d[4] ? u16be(d+5) : -1;
    if(id==PQ_RPM4_23 || id==PQ_TEMP10_23 || id==PQ_DIM23) {
        if(id==PQ_TEMP10_23) {
            accept(s,EX_TEMP_RAW,raw,0,253,now,5000);
            accept(s,id,outside10_23(raw),-500,750,now,5000);
        } else {
            accept(s,id,raw,0,id==PQ_DIM23?100:40000,now,id==PQ_DIM23?8000:2500);
            s->field[id==PQ_DIM23?EX_DIM:EX_RPM4]=s->field[id];
        }
        return 1;
    }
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
        if(n && d[0]==0x0c) {
            // VBAP sensor counts: front, rear, right, left. An explicit
            // unsupported or incomplete layout always yields to the OEM.
            // The CAN processor pads a real reply to 14 bytes.
            int match=n>=5 && d[1]==4 && d[2]==4 && !d[3] && !d[4];
            if(hold && match)return 0;
            enum ops_layout23 layout=match ? OPS_LAYOUT_8K23 : OPS_LAYOUT_OTHER23;
            if(layout!=s->parking_layout) {
                // A declaration is not a clearance. Require fresh distances
                // from both banks and preserve any active parking request.
                s->parking_seen=0;
                memset(&s->field[OPS_1],0,8*sizeof(struct sample));
                s->parking_layout=layout;
            }
            return 1;
        }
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
        hold |= s->parking_layout==OPS_LAYOUT_OTHER23;
        if(n>=5 && (d[0]==5 || d[0]==7)) {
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
    // A phone can leave while the display sleeps.
    if(group==0x1f || group==0x20)observe_bt23(s,event,d,n);
    if(standby && !(group==12 && event==1))return 0;
    if(group==0x1f || group==0x20) {
        // BtState::Apply and RefreshHeadlineBluetooth in the HMI reconstruction.
        // A level is not evidence of an active call or a connected profile.
        if(event==7 || event==8 || event==0x15 || event==0x16) {
            s->field[BT_SIGNAL23]=s->field[BT_BATTERY23]=(struct sample){0};
        } else if(event==0x25 || event==0x27) {
            accept(s,event==0x25?BT_SIGNAL23:BT_BATTERY23,
                   !s->hmi_suspended && n==1?d[0]:-1,0,5,now,10000);
        } else return 0;
    } else if(group==42) {
        int result=media23_decode(&s->media,packet,size);
        if(!result)return 0;
        s->media_until=result>0?now+3000:0;
    } else if(group==111) {
        struct radio23 r={0};
        int result=radio23_decode(&r,packet,size);
        if(!result)return 0;
        s->radio=result>0?r:(struct radio23){0};
        s->radio_until=result>0?now+10000:0;
    } else if (group==198 && event==0 && air_frame23(s,d,n,now)) {
        return 1;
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
        if(!available(s,KMH100,now))s->field[SPEED16_100]=(struct sample){0};
        if(!available(s,RPM4,now))s->field[PQ_RPM4_23]=(struct sample){0};
    } else if (group==162 && event==5 && n>=4) {
        accept(s,TEMP10,d[3] ? -999 : outside10_23(d[1]),-500,750,now,30000);
        if(!available(s,TEMP10,now))s->field[PQ_TEMP10_23]=(struct sample){0};
        accept(s,NIGHT,n>=6?d[5]:-1,0,1,now,30000);
    } else if (group==162 && event==2 && n>=1) {
        // PQ LS follows Parkhilfe_01 bit 23 in the virtual VIP. The name
        // of the emulator command is not proof of a parking brake signal.
        accept(s,PQ_162_2,d[0],0,1,now,8000);
    } else if (group==162 && event==3 && n>=3) {
        for (int i=0;i<3;i++) accept(s,ACCESSORY+i,d[i],0,1,now,8000);
        if(d[0]>1)s->field[DEV_ACC23]=(struct sample){0};
        if(d[1]>1)s->field[DEV_IGN23]=(struct sample){0};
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
    } else if (group==12 && event==4) {
        accept(s,DEV_ACC23,n==4 ? d[0]&3 : -1,0,1,now,8000);
        accept(s,DEV_IGN23,n==4 ? (d[0]>>2)&3 : -1,0,1,now,8000);
    } else if (group==12 && event==5 && n>=3) {
        accept(s,VOLTS100,u16be(d+1),500,2000,now,15000);
    } else if (group==12 && event==1 && n>=1) {
        if (!running_mode(d[0])) invalidate_readings23(s);
        s->field[POWER_MODE]=(struct sample){d[0],UINT64_MAX};
    } else if (group==16 && event==3 && n && d[0]==6) {
        accept(s,SPEED16_100,n==4?u16be(d+1):-1,0,32766,now,2500);
    } else if (group==16 && event==6 && n>=7) {
        int valid=d[3]<24 && d[4]<60 && d[5]<60;
        accept(s,CLOCK_SECONDS,valid ? d[3]*3600+d[4]*60+d[5] : -1,0,86399,now,65000);
    } else if (group==116 && event==1 && n>=2 && d[0]==0x83) {
        accept(s,WHEEL,d[1],0,254,now,600);
    } else if(group==63 && vmf23_audio_status(d,n)) {
        if(d[0]==0) {
            // Active level only. A value of zero does not imply mute.
            accept(s,VOLUME_RAW,d[1],0,UINT8_MAX,now,10000);
            s->level_known=1;
            s->level=d[1];
        } else if(d[0]==4) {
            // The three sink indices are documented. Their roles are not.
            accept(s,MUTE,d[1],0,1,now,10000);
            s->mute_known=d[1]<=1;
            s->mute_on=d[1]==1;
            for(int i=0;i<3;i++)accept(s,MUTE_1+i,d[2+i],0,1,now,10000);
        } else {
            // Independent balance and fader replies, 0..18 with 9 at centre.
            accept(s,d[0]==11?BAL_RIGHT:BAL_REAR,d[1]-9,-9,9,now,10000);
        }
    } else return 0;
    return 1;
}
#endif
