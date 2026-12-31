/* Passive, single-frame and StatusAll reader for the observed PQ Klima1
 * DF 3.3 layout. See fixtures/LICENSE.txt and docs/TELEMETRIA-5532.md.
 * No transport, CAN writes, polling or HMI permissions here. */
#ifndef JETTA_KLIMA33_H
#define JETTA_KLIMA33_H
#include "climate23_types.h"
#include <stddef.h>
#include <string.h>

enum { K33_AC, K33_FRONT, K33_REAR, K33_FAN1, K33_FAN2,
       K33_SEAT1, K33_SEAT2, K33_SUPPRESS, K33_FIELDS };
enum { K33_WAIT_DF, K33_WAIT_LIST, K33_PERIODIC };
struct klima33 {
    uint64_t last_ms, segment_ms, cycle_ms;
    uint8_t block[57], used, sequence, ready, list_pending, stage;
    uint8_t status[K33_FIELDS];
};

// DF, list length and function bitmap shared by StatusAll and the
// standalone announcements in the PQ recording.
static const uint8_t klima33_header[]={3,0,1,0,3,3, 8,0, 0x38,7,0x43,0xbf,0x7d,3,0x44,0};

static inline void klima33_reset(struct klima33 *r) {
    *r=(struct klima33){.last_ms=r->last_ms};
}

static inline int klima33_snapshot(struct klima33 *r) {
    // Only this exact DF, advertised function bitmap and resulting field
    // offsets are known. A different equipment list changes the layout.
    static const uint8_t position[K33_FIELDS]={55,53,32,36,45,42,51,54};
    if(memcmp(r->block,klima33_header,sizeof klima33_header)){klima33_reset(r);return 0;}
    for(unsigned i=0;i<K33_FIELDS;i++)r->status[i]=r->block[position[i]];
    r->ready=1;
    return 1;
}

static inline int klima33_level(const uint8_t codes[4],uint8_t raw) {
    int found=-1;
    for(int i=0;i<4;i++) {
        if(codes[i]==255)return -1;
        for(int j=0;j<i;j++)if(codes[j]==codes[i])return -1;
        if(raw==codes[i])found=i;
    }
    return found;
}

// The footer is a snapshot of active properties on this DF 3.3 session.
// Missing/invalid fields have no icon. Only the changed property, checked
// separately below, is allowed to produce an explicit OFF confirmation.
static inline struct ui23_climate klima33_active(const struct klima33 *r,uint64_t now) {
    struct ui23_climate flags={0};
    if(!r->ready || r->status[K33_SUPPRESS] || now<r->last_ms || now-r->last_ms>2500)return flags;
    flags.ac=r->status[K33_AC]==1;
    flags.flow=r->status[K33_FRONT]==1 ? 4 : 0;
    flags.rear=r->status[K33_REAR]==1;
    uint8_t fan=r->status[K33_FAN1];
    flags.fan=fan<=7 && fan==r->status[K33_FAN2] ? fan : 0;
    return flags;
}

// Return an indication only on an actual change. No guessed role for
// uncalibrated seat codes, no temperature conversion from cabin sensors.
static inline int klima33_rx(struct klima33 *r, uint64_t ms, unsigned id,
                             const uint8_t *p,size_t n,
                             const struct ui23_heat_codes *heat,
                             struct ui23_climate *out) {
    if(id!=0x6db || ms<r->last_ms)return 0;
    // The public capture repeats the periodic DF every 26 s. Do not
    // assemble a baseline across an interrupted or missing cycle.
    if(ms-r->last_ms>2500 || (r->stage && ms-r->cycle_ms>26000))klima33_reset(r);
    r->last_ms=ms;
    if(!p || n<2 || n>8){klima33_reset(r);return 0;}
    if(r->list_pending) {
        // A changed or incomplete FunctionList retires the previous layout.
        // Unrelated single-frame traffic can occur between both segments.
        if(ms-r->segment_ms>250 || (p[0]&0xc0)==0x80) {
            klima33_reset(r);
        } else if((p[0]&0xc0)==0xc0) {
            r->list_pending=0;
            if(p[0]!=0xc0 || n!=5 || memcmp(p+1,klima33_header+12,4))klima33_reset(r);
            else if(r->stage==K33_WAIT_LIST)r->stage=K33_PERIODIC;
            return 0;
        }
    }
    if(r->used && ms-r->segment_ms>250)r->used=0;
    if((p[0]&0xc0)==0x80) {
        // Channel 0 StatusAll or FunctionList.
        if(n>=4 && (p[3]==0x41 || p[3]==0x43)) {
            r->used=0;
            if(p[3]==0x43) {
                if(p[0]!=0x80 || n!=8 || p[1]!=8 || (p[2]!=0x30 && p[2]!=0x40) ||
                   memcmp(p+4,klima33_header+8,4) ||
                   (!r->ready && (r->stage!=K33_WAIT_LIST || p[2]!=0x30))) {
                    klima33_reset(r);
                    return 0;
                }
                r->list_pending=1;r->segment_ms=ms;
                return 0;
            }
            klima33_reset(r);
            if(p[0]==0x80 && n==8 && p[1]==57 && p[2]==0x40) {
                memcpy(r->block,p+4,4);
                r->used=4;r->sequence=0;r->segment_ms=ms;
            }
        }
        return 0;
    }
    if((p[0]&0xc0)==0xc0) {
        if(!r->used)return 0;
        size_t left=sizeof r->block-r->used;
        if(p[0]!=0xc0+r->sequence || n-1!=(left<7?left:7)) {
            r->used=0;return 0;
        }
        memcpy(r->block+r->used,p+1,n-1);
        r->used+=n-1;r->sequence++;r->segment_ms=ms;
        if(r->used==sizeof r->block) {
            r->used=0;
            klima33_snapshot(r);
        }
        return 0;
    }
    if((p[0]!=0x40 && p[0]!=0x30) || (p[1]&0xc0)!=0x40)return 0;
    if(p[1]==0x43){klima33_reset(r);return 0;}
    if(p[1]==0x42) {
        if(n!=8 || memcmp(p+2,klima33_header,6)){klima33_reset(r);return 0;}
        if(!r->ready) {
            klima33_reset(r);
            if(p[0]==0x30){r->stage=K33_WAIT_LIST;r->cycle_ms=ms;}
        }
        return 0;
    }
    static const uint8_t fct[K33_FIELDS]={0x31,0x2e,0x18,0x1c,0x22,0x1f,0x25,0x2f};
    unsigned field=0;
    while(field<K33_FIELDS && fct[field]!=(p[1]&63))field++;
    if(field==K33_FIELDS)return 0;
    // Do not commit an older snapshot over a change interposed in it.
    if(r->list_pending || r->used || n!=3){klima33_reset(r);return 0;}
    if(!r->ready) {
        // A host may first get focus after StatusAll. Require the full
        // ordered set of all consumed properties from one verified cycle.
        // An interleaved change must never become a guessed initial value.
        static const uint8_t order[K33_FIELDS]={K33_REAR,K33_FAN1,K33_SEAT1,K33_FAN2,
                                                K33_SEAT2,K33_FRONT,K33_SUPPRESS,K33_AC};
        if(p[0]!=0x30 || r->stage<K33_PERIODIC || field!=order[r->stage-K33_PERIODIC]){
            klima33_reset(r);return 0;
        }
        r->status[field]=p[2];
        if(++r->stage==K33_PERIODIC+K33_FIELDS){r->ready=1;r->stage=K33_WAIT_DF;}
        return 0;
    }
    unsigned old=r->status[field],v=p[2];
    r->status[field]=v;
    if(p[0]!=0x40 || old==v || r->status[K33_SUPPRESS])return 0;
    *out=(struct ui23_climate){.sampled_ms=ms};
    switch(field) {
    case K33_AC:case K33_FRONT:case K33_REAR:
        if(old>1 || v>1)return 0;
        if(field==K33_AC){out->event=UI23_AC;out->ac=v;}
        if(field==K33_FRONT){out->event=UI23_GLASS;out->flow=v?4:0;}
        if(field==K33_REAR){out->event=UI23_REAR;out->rear=v;}
        break;
    case K33_FAN1:case K33_FAN2:
        // One shared animation only once both reported values agree.
        if(old>7 || v>7 || r->status[K33_FAN1]!=r->status[K33_FAN2])return 0;
        out->event=UI23_FAN;out->fan=v;
        break;
    case K33_SEAT1:case K33_SEAT2:
        if(!heat || heat->driver_zone<1 || heat->driver_zone>2)return 0;
        for(unsigned side=0;side<2;side++) {
            unsigned zone=(heat->driver_zone-1)^side;
            int level=klima33_level(heat->code[side],r->status[K33_SEAT1+zone]);
            if(level<0)return 0;
            out->heat[side]=level;
            if(field==K33_SEAT1+zone) {
                if(klima33_level(heat->code[side],old)<0)return 0;
                out->event=side?UI23_SEAT_R:UI23_SEAT_L;
            }
        }
        break;
    default:return 0;
    }
    return 1;
}
#endif
