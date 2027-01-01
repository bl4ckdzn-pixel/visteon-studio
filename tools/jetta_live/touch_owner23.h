#ifndef JETTA_TOUCH_OWNER23_H
#define JETTA_TOUCH_OWNER23_H
#include "surface23.h"

// One owner per cooperating host. Coordinates and timestamps are supplied
// by that host. This filter neither opens a device nor grants focus.
struct ui23_touch_event {
    uint64_t serial;
    enum ui23_contact phase;
    int x,y;
};

enum ui23_touch_state { UI23_IDLE, UI23_PRESSED, UI23_WAIT_UP };
struct ui23_touch_owner {
    uint64_t serial, newest, visible_ms, last_ms, down_ms;
    enum ui23_touch_state state;
};

// Call on a target change, including showing/hiding an indication. Never
// reset the owner on a routine repaint. Serial zero means the VW app owns
// input. Retire the previous target's gesture along with the target itself.
static inline void ui23_touch_target(struct ui23_touch_owner *t,uint64_t serial,
                                     uint64_t visible_ms,int held) {
    if(!t)return;
    if(serial && (visible_ms<t->last_ms || (serial!=t->serial && serial<=t->newest)))
        return;
    if(serial)t->newest=serial;
    t->serial=serial;
    t->visible_ms=visible_ms;
    if(t->last_ms<visible_ms)t->last_ms=visible_ms;
    t->state=held || t->state!=UI23_IDLE ? UI23_WAIT_UP : UI23_IDLE;
}

// Longest contact. A drag through a list takes a while. The page itself still
// ignores a tap held for more than 1.5 s.
enum { UI23_CONTACT_MS=15000 };

// Return 1 only for an event to deliver immediately to ui23_touch(). The
// owner must still check that its combined display/touch grant is current.
// An UP while VW owns input may release the hold but is never forwarded.
static inline int ui23_touch_filter(struct ui23_touch_owner *t,uint64_t serial,
                                   uint64_t sampled_ms,uint64_t now_ms,
                                   enum ui23_contact phase,int x,int y,
                                   struct ui23_touch_event *out) {
    if(!t || !out || serial!=t->serial)return 0;
    int pressed=t->state==UI23_PRESSED;
    // A previous page's event cannot start a contact or release a hold.
    // During a contact it indicates reordering, so cancel and await a real UP.
    if(sampled_ms<t->visible_ms && !pressed)return 0;
    int valid_time=sampled_ms>=t->visible_ms && sampled_ms>=t->last_ms && sampled_ms<=now_ms &&
                   now_ms-sampled_ms<=1500;
    if(valid_time)t->last_ms=sampled_ms;
    int lifted=valid_time && phase==UI23_UP;
    if(!serial || t->state==UI23_WAIT_UP) {
        t->state=lifted ? UI23_IDLE : UI23_WAIT_UP;
        return 0;
    }

    int sequence=pressed ? (phase==UI23_MOVE || phase==UI23_UP)
                         : phase==UI23_DOWN;
    if(!valid_time || !sequence || (unsigned)x>=800 || (unsigned)y>=480 ||
       (pressed && sampled_ms-t->down_ms>=UI23_CONTACT_MS)) {
        t->state=lifted ? UI23_IDLE : UI23_WAIT_UP;
        if(!pressed)return 0;
        const struct ui23_touch_event cancel={serial,UI23_CANCEL,0,0};
        *out=cancel;
        return 1;
    }
    if(phase==UI23_DOWN)t->down_ms=sampled_ms;
    t->state=lifted ? UI23_IDLE : UI23_PRESSED;
    const struct ui23_touch_event accepted={serial,phase,x,y};
    *out=accepted;
    return 1;
}
#endif
