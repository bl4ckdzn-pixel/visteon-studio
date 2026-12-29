/* Read-only Climatronic indications. No simulated button handlers, vehicle
 * commands, or navigation. Include after the UI23 renderer in panel.h. */
#ifndef JETTA_CLIMATE23_H
#define JETTA_CLIMATE23_H
#include "climate23_types.h"

enum { CLIMATE23_MAX_AGE_MS=500, CLIMATE23_HOLD_MS=4000 };
struct climate23 {
    struct ui23_climate current, previous;
    double phase, drawn_at;
    int from_pq,from_exlap;
};
static struct climate23 panel_climate23;

static int climate_visible23(const struct climate23 *c,uint64_t now) {
    return c->current.event && now>=c->current.sampled_ms &&
           now-c->current.sampled_ms<CLIMATE23_HOLD_MS;
}

static int seat_event23(unsigned event) {
    return event==UI23_SEAT_L || event==UI23_SEAT_R;
}

static int update_climate23(struct climate23 *c,const struct ui23_climate *s,uint64_t now) {
    if(!s || s->sampled_ms>now || now-s->sampled_ms>CLIMATE23_MAX_AGE_MS ||
       (c->current.event && s->sampled_ms<=c->current.sampled_ms) ||
       s->event<UI23_AIR || s->event>UI23_SEAT_R || s->heat[0]>3 || s->heat[1]>3)
        return 0;
    if(!seat_event23(s->event) &&
       (s->temp2[0]<33 || s->temp2[0]>53 || s->temp2[1]<33 || s->temp2[1]>53 ||
        s->fan>7 || s->flow>7 || s->ac>1 || s->sync>1 || s->automatic>1 ||
        s->recirc>1 || s->rear>1))
        return 0;

    // Interpolate only between two observed air states in the same session.
    // A seat-only report carries no temperature or distribution information.
    int animate=!c->from_pq && climate_visible23(c,now) && !seat_event23(c->current.event) &&
                !seat_event23(s->event);
    c->from_pq=c->from_exlap=0;
    c->previous=animate?c->current:*s;
    c->current=*s;
    if(!animate)c->phase=0;
    c->drawn_at=0;
    return 1;
}

#ifdef VST_PANEL23
_Static_assert(DP_FACE==1 && DP_FEET==2 && DP_GLASS==4,"outlet masks must match");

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

static void render_climate23(struct climate23 *c,uint64_t now) {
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
        box(0,434,800,2,dpAccent());
        // Show only the property that changed. No invented cabin state.
        int on=s->ac || s->flow || s->rear || s->fan;
        dpChangeAt=0;
        dpPropertyNotice(434,last,16*s->fan,on);
        if(on) {
            if(s->event==UI23_AC)vc(400,442,"A/C",0,0xffc342);
            if(s->event==UI23_GLASS)dpIndicator(dpArtFrontGlass,400,457,19,17,0xffc342);
            if(s->event==UI23_REAR)dpIndicator(dpArtRearGlass,400,457,19,20,0xffc342);
            if(s->event==UI23_FAN)dpIndicator(dpArtFan,400,457,19,19,0xffffff);
        }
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
        dpClimate();
        c->phase=dpAirPhase;c->drawn_at=dpAirAt;
    }
    last=page_time;
}
#endif
#endif
