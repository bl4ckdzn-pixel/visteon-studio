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
};

// Zero-initialize once, then call on each snapshot, even with no new data.
// The return value belongs in the render key so the clock is restored on time.
static int update_audio23(struct audio23 *a,const struct live *s,int connected,uint64_t now) {
    if(!connected || !s || in_standby(s,now)) {
        *a=(struct audio23){.volume=-1,.mute=-1};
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
    a->volume=volume;
    a->mute=mute;
    a->seen|=known;
    a->visible&=known;
    if(now-a->changed_at>=AUDIO23_HOLD_MS)a->visible=0;
    if(changed) {
        a->visible|=changed;
        a->changed_at=now;
    }
    return a->visible!=0;
}

#ifdef VST_PANEL23
// Cover only the clock in the 42 px status row. The primary byte has no
// confirmed physical scale. Do not derive a percentage, a rail or mute from it.
static void draw_audio_notice23(const struct audio23 *a) {
    if(!a->visible)return;
    char volume[24]="Volume bruto --";
    if(a->volume>=0)snprintf(volume,sizeof volume,"Volume bruto %d",a->volume);
    const char *mute=a->mute<0?"Mudo --":a->mute?"Mudo ligado":"Mudo desligado";
    box(195,0,410,41,0x101113);
    box(195,41,410,1,0x489bff);
    box(420,8,1,25,0x454548);
    vc(327,8,volume,0,a->volume<0?0x999999:0xffffff);
    vc(513,8,mute,0,a->mute<0?0x999999:0xffffff);
    // Speaker and explicit mute cross. No atlas or demo audio state required.
    box(206,16,6,9,0xffffff);
    for(int i=0;i<7;i++)box(212+i,16-i,1,9+2*i,0xffffff);
    if(a->mute==1)for(int i=0;i<9;i++) {
        box(222+i,15+i,2,2,0xffffff);
        box(222+i,23-i,2,2,0xffffff);
    }
}
#endif
#endif
