/* Read-only Climatronic indications. No simulated button handlers, vehicle
 * commands, or navigation. Include after the UI23 renderer in panel.h. */
#ifndef JETTA_CLIMATE23_H
#define JETTA_CLIMATE23_H
#include "klima33.h"

enum { CLIMATE23_MAX_AGE_MS=500, CLIMATE23_HOLD_MS=4000 };
struct climate23 {
    struct ui23_climate current, previous;
    double phase, drawn_at;
    int from_pq,from_exlap,from_state;
};
static struct climate23 panel_climate23;

static int climate_visible23(const struct climate23 *c,uint64_t now) {
    return c->current.event && now>=c->current.sampled_ms &&
           now-c->current.sampled_ms<CLIMATE23_HOLD_MS;
}

static int seat_event23(unsigned event) {
    return event==UI23_SEAT_L || event==UI23_SEAT_R;
}

// Active indicators survive a change to another control. Keep their
// states independent of the last physical button's confirmation.
static inline int pq_change_on23(const struct ui23_climate *s) {
    switch(s->event) {
    case UI23_AC:return s->ac==1;
    case UI23_GLASS:return !!(s->flow&4);
    case UI23_REAR:return s->rear==1;
    case UI23_FAN:return s->fan>0;
    default:return 0;
    }
}

static int temps_valid23(const uint8_t t[2]) {
    return (t[0]>=33 && t[0]<=53 && t[1]>=33 && t[1]<=53) ||
           ((t[0]==1 || t[0]==2) && (t[1]==1 || t[1]==2));
}

static int update_climate23(struct climate23 *c,const struct ui23_climate *s,uint64_t now) {
    if(!s || s->sampled_ms>now || now-s->sampled_ms>CLIMATE23_MAX_AGE_MS ||
       (c->current.event && s->sampled_ms<=c->current.sampled_ms) ||
       s->event<UI23_AIR || s->event>UI23_SEAT_R || s->heat[0]>3 || s->heat[1]>3)
        return 0;
    if(!seat_event23(s->event) &&
       (!temps_valid23(s->temp2) || s->fan>7 || s->flow>7 || s->ac>1 || s->sync>1 || s->automatic>1 ||
        s->recirc>1 || s->rear>1))
        return 0;

    // Interpolate only between two observed air states in the same session.
    // A seat-only report carries no temperature or distribution information.
    int animate=!c->from_pq && climate_visible23(c,now) && !seat_event23(c->current.event) &&
                !seat_event23(s->event);
    c->from_pq=c->from_exlap=c->from_state=0;
    c->previous=animate?c->current:*s;
    c->current=*s;
    if(!animate)c->phase=0;
    c->drawn_at=0;
    return 1;
}

#ifdef VST_PANEL23
// Last complete cabin report, for the persistent page only. A seat or single
// property event carries no temperatures and must never overwrite it.
static struct ui23_climate cabin23;
static uint8_t cabin_heat23[2];
static void remember_cabin23(const struct ui23_climate *s) {
    memcpy(cabin_heat23,s->heat,sizeof cabin_heat23);
    if(!seat_event23(s->event))cabin23=*s;
}

// What only the bridge can read: A/C, blower stage, recirculation and rear
// window. Returns 1 while the blower is unknown, fan is then a stand-in.
static int bridge_air23(struct ui23_climate *c,int on,uint64_t now) {
    const struct car_climate l=link_climate23(now);
    const int fan=l.has&CAR_AIR_FAN;
    c->ac=on && l.on&CAR_AIR_AC;
    c->recirc=!!(l.on&CAR_AIR_RECIRC);
    c->rear=!!(l.on&CAR_AIR_REAR);
    c->fan=(uint8_t)(!on?0:fan?link23.stage:3);
    return !fan;
}

_Static_assert(DP_FACE==1 && DP_FEET==2 && DP_GLASS==4,"outlet masks must match");

static void pq_air_status23(const struct ui23_climate *s) {
    const unsigned amber=0xffc342,white=0xf3f5fa;
    const int cy=457;
    int width=60*s->ac+(s->fan?51+12*s->fan:0)+56*!!(s->flow&DP_GLASS)+54*s->rear;
    int x=400-width/2;
    box(0,434,800,2,dpAccent());
    if(s->ac) {
        vc(x+30,cy-14,"A/C",0,white);
        box(x+6,436,48,3,amber);
        x+=60;
    }
    if(s->fan) {
        dpIndicator(dpArtFan,x+21,cy,19,19,white);
        for(int i=0;i<s->fan;i++)box(x+43+12*i,cy+7-3*i,9,5+3*i,white);
        x+=51+12*s->fan;
    }
    if(s->flow&DP_GLASS) {
        dpIndicator(dpArtFrontGlass,x+28,cy,19,17,amber);
        x+=56;
    }
    if(s->rear)dpIndicator(dpArtRearGlass,x+27,cy,19,20,amber);
}

// These are the visual labels consumed by DiscoverNotice.h. Never pass
// them to dpPhysicalKey(), which would synthesize changes in the preview.
static int climate_label23(const struct ui23_climate *s,const struct ui23_climate *old) {
    switch(s->event) {
    case UI23_FACE:return 60;
    case UI23_FEET:return 80;
    case UI23_GLASS:return 100;
    case UI23_RECIRC:return 140;
    case UI23_AUTO:return 160;
    case UI23_AC:return 180;
    case UI23_POWER:return 220;
    case UI23_REAR:return 240;
    case UI23_SEAT_L:return 255;
    case UI23_SEAT_R:return 305;
    case UI23_FAN:return 330;
    case UI23_SYNC:return 380;
    case UI23_TEMP_L:case UI23_TEMP_R:{
        int side=s->event==UI23_TEMP_R;
        int change=s->temp2[side]-old->temp2[side];
        if(!change)return 0; // no known direction. Show the two setpoints
        return side?(change>0?540:500):(change>0?465:405);
    }
    default:return 0;
    }
}

static void render_climate23(struct climate23 *c,uint64_t now,const struct klima33 *pq) {
    if(!art || !climate_visible23(c,now))return;
    const struct ui23_climate *s=&c->current,*old=&c->previous;
    double page_time=last;
    last=(now-s->sampled_ms)/1000.;
    dpNoticeKey=climate_label23(s,old);
    dpHeat[0]=s->heat[0];dpHeat[1]=s->heat[1];
    if(seat_event23(s->event)) {
        dpSeats();
    } else if(c->from_pq) {
        box(0,0,800,480,0);
        vc(400,7,"Climatização",1,0xffffff);
        dpClimateCabin();
        dpChangeAt=0;
        dpPropertyNotice(434,last,16*s->fan,pq_change_on23(s));
        // A periodic refresh may change an icon without retriggering the
        // popup, changing the original confirmation or extending its life.
        struct ui23_climate flags=klima33_active(pq,now);
        pq_air_status23(&flags);
    } else {
        for(int i=0;i<2;i++) {
            dpOldTemp[i]=old->temp2[i];
            jTemp[i]=s->temp2[i];
        }
        dpOldFan=old->fan;dpOldAC=old->ac;dpOldSync=old->sync;
        jFan=s->fan;jAC=s->ac;jSync=s->sync;jAuto=s->automatic;
        dpFlow=s->flow;dpRecirc=s->recirc;
        // Keep rear glass independent of blower power. No predicted shutoff.
        dpRearUntil=s->rear?last+1.:0.;
        dpChangeAt=0;dpAirAt=c->drawn_at;dpAirPhase=c->phase;
        dpFanUnknown=c->from_state;   // the service reports on/off, not the blower stage
        dpClimate();
        dpFanUnknown=0;
        c->phase=dpAirPhase;c->drawn_at=dpAirAt;
    }
    last=page_time;
}
#endif
#endif
