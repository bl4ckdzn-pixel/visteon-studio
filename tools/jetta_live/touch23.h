#ifndef UI23_TOUCH_H
#define UI23_TOUCH_H
#include <stdint.h>
#ifdef __linux__
#include <linux/input.h>
#else
// Linux evdev values for offline tests on macOS.
enum { EV_SYN=0, EV_KEY=1, EV_ABS=3, SYN_REPORT=0, SYN_MT_REPORT=2, SYN_DROPPED=3,
       ABS_X=0, ABS_Y=1, ABS_MT_SLOT=47, ABS_MT_POSITION_X=53, ABS_MT_POSITION_Y=54,
       ABS_MT_TRACKING_ID=57, BTN_TOUCH=330 };
#endif

// The 5532 ARM kernel has the 32-bit evdev timestamp ABI.
struct sample32 { int32_t sec,usec; uint16_t type,code; int32_t value; };
_Static_assert(sizeof(struct sample32)==16,"32-bit evdev sample");

struct Touch23 {
    int raw[2], start[2], slot, id;
    unsigned known, moved, packets, slots;
    int tracked, button, down, held, cancelled, dropped;
};

static int calibrated23(const struct Touch23 *t,const int a[7],int out[2]) {
    if(!a[6] || t->known!=3 || (unsigned)t->raw[0]>65535 || (unsigned)t->raw[1]>65535)
        return 0;
    for(int axis=0;axis<2;axis++){
        const int *p=a+3*axis;
        int64_t n=(int64_t)p[0]*t->raw[0]+(int64_t)p[1]*t->raw[1]+p[2];
        int64_t v=n/a[6];
        if(v<0 || v>=(axis?480:800))return 0;
        out[axis]=(int)v;
    }
    return 1;
}

// A tap is committed once, on lift. Movement, a second finger, missing axes
// on first contact, or a loss of synchronisation cancels the gesture.
static int tap23(struct Touch23 *t,struct sample32 e,const int cal[7],int *x,int *y) {
    if(e.type==EV_SYN && e.code==SYN_DROPPED){
        *t=(struct Touch23){.dropped=1};
        return 0;
    }
    if(t->dropped){
        if(e.type==EV_SYN && e.code==SYN_REPORT)t->dropped=0;
        return 0;
    }
    if(e.type==EV_KEY && e.code==BTN_TOUCH){
        t->button=1;
        if(!t->tracked)t->down=e.value!=0;
        return 0;
    }
    if(e.type==EV_ABS){
        if(e.code==ABS_MT_SLOT){
            t->slot=e.value;
            if((unsigned)t->slot>=32)t->cancelled=1;
        }else if(e.code==ABS_MT_TRACKING_ID){
            t->tracked=1;
            if(!t->slot){
                if(t->down && e.value>=0 && t->id!=e.value)t->cancelled=1;
                t->down=e.value>=0;
                t->id=e.value;
            }else if((unsigned)t->slot<32){
                unsigned bit=1u<<t->slot;
                if(e.value>=0){t->slots|=bit;t->cancelled=1;}
                else t->slots&=~bit;
            }
        }else if(e.code==ABS_MT_POSITION_X || e.code==ABS_MT_POSITION_Y ||
                 e.code==ABS_X || e.code==ABS_Y){
            if(t->slot || t->packets){t->cancelled=1;return 0;}
            int axis=e.code==ABS_MT_POSITION_Y || e.code==ABS_Y;
            t->raw[axis]=e.value;
            t->moved|=1u<<axis;
        }
        return 0;
    }
    if(e.type!=EV_SYN)return 0;
    if(e.code==SYN_MT_REPORT){
        if(++t->packets>1)t->cancelled=1;
        return 0;
    }
    if(e.code!=SYN_REPORT)return 0;
    if(!t->button && !t->tracked){
        // The legacy Atmel protocol A stream omits unchanged axes. A tap
        // at the last position can therefore be two empty MT reports.
        if(!t->packets)return 0;
        t->down=t->moved || !t->held;
    }
    t->known|=t->moved;
    t->moved=t->packets=0;
    if(t->slots)t->cancelled=1;
    // The last position and the lift may be in a single report.
    if(t->down || t->held){
        int at[2];
        if(!calibrated23(t,cal,at))t->cancelled=1;
        else if(!t->held){t->start[0]=at[0];t->start[1]=at[1];}
        else for(int i=0;i<2;i++){
            int d=at[i]-t->start[i];
            if(d>12 || d< -12)t->cancelled=1;
        }
    }
    if(t->down){
        t->held=1;
        return 0;
    }
    int accepted=t->held && !t->cancelled;
    if(accepted){*x=t->start[0];*y=t->start[1];}
    if(t->cancelled)t->known=0;
    t->held=0;
    t->cancelled=t->slots!=0;
    return accepted;
}
#endif
