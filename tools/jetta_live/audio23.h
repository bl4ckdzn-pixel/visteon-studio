/* Passive audio notice for the private UI23 surface. No audio controls. */
#ifndef JETTA_AUDIO23_H
#define JETTA_AUDIO23_H
#include "live.h"
#include <stdio.h>

enum { AUDIO23_VOLUME=1, AUDIO23_MUTE=2, AUDIO23_HOLD_MS=2500 };
struct audio23 {
    int volume, mute;             // -1 when unavailable, zero is a reading.
    unsigned seen, visible;
    uint64_t changed_at;
    double from;                  // rail position when the change arrived
    int level, muted;             // last reported state, -1 when never seen
};

// VSoundNormalVolumePopupPage draws min(30, active) / 30 of its bar.
enum { AUDIO23_FULL=30, AUDIO23_MOVE_MS=160 };
static double audio_level23(const struct audio23 *a) {
    if(a->muted==1 || a->level<0)return 0;
    return a->level>=AUDIO23_FULL?1.:a->level/(double)AUDIO23_FULL;
}
static double audio_rail23(const struct audio23 *a,uint64_t now) {
    double end=audio_level23(a);
    if(!a->visible || now-a->changed_at>=AUDIO23_MOVE_MS)return end;
    return a->from+(end-a->from)*(now-a->changed_at)/AUDIO23_MOVE_MS;
}

// Zero-initialize once, then call on each snapshot, even with no new data.
// The return value belongs in the render key so the clock is restored on time.
static int update_audio23(struct audio23 *a,const struct live *s,int connected,uint64_t now) {
    if(!connected || !s || in_standby(s,now)) {
        *a=(struct audio23){.volume=-1,.mute=-1,.level=-1,.muted=-1};
        return 0;
    }
    int volume=available(s,VOLUME_RAW,now)?s->field[VOLUME_RAW].value:-1;
    int mute=available(s,MUTE,now)?s->field[MUTE].value:-1;
    if((unsigned)volume>UINT8_MAX)volume=-1;
    if((unsigned)mute>1)mute=-1;
    unsigned known=(volume>=0?AUDIO23_VOLUME:0)|(mute>=0?AUDIO23_MUTE:0);
    unsigned changed=(volume!=a->volume?AUDIO23_VOLUME:0)|(mute!=a->mute?AUDIO23_MUTE:0);
    // The first report per signal after connecting establishes a quiet baseline.
    // A fresh reading after expiry is visible again, even for sparse events.
    changed&=known&a->seen;
    // Except silence itself, which is always worth announcing.
    if(mute==1 && !(a->seen&AUDIO23_MUTE))changed|=AUDIO23_MUTE;
    if(changed)a->from=audio_rail23(a,now);
    a->volume=volume;
    a->mute=mute;
    a->level=s->level_known?s->level:-1;
    a->muted=s->mute_known?s->mute_on:-1;
    a->seen|=known;
    a->visible&=known;
    if(now-a->changed_at>=AUDIO23_HOLD_MS)a->visible=0;
    if(changed) {
        a->visible|=changed;
        a->changed_at=now;
    }
    return a->visible!=0;
}

#endif
