#include <string.h>
#include "touch_owner23.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#ifdef NDEBUG
#error "Run these tests with assertions enabled"
#endif

static struct ui23_touch_owner t;

static void check(uint64_t serial,uint64_t sampled,uint64_t now,
                  enum ui23_contact p,int x,int y,int expected) {
    struct ui23_touch_event out={0,UI23_CANCEL,0,0};
    int send=ui23_touch_filter(&t,serial,sampled,now,p,x,y,&out);
    assert(send==(expected>=0));
    if(!send)return;
    assert(serial && out.serial==serial && (int)out.phase==expected);
    if(out.phase!=UI23_CANCEL)assert(out.x==x && out.y==y);
}
#define EVENT(s,time,p,want) check(s,time,time,p,311,203,want)

int main(void) {
    EVENT(0,1,UI23_DOWN,-1);
    ui23_touch_target(&t,1,10,1);
    EVENT(1,11,UI23_DOWN,-1);
    EVENT(1,12,UI23_MOVE,-1);
    EVENT(0,13,UI23_UP,-1);       // a different target cannot rearm us
    EVENT(1,14,UI23_DOWN,-1);
    EVENT(1,15,UI23_UP,-1);
    EVENT(1,16,UI23_DOWN,UI23_DOWN);
    EVENT(1,17,UI23_MOVE,UI23_MOVE);
    EVENT(1,18,UI23_UP,UI23_UP);
    EVENT(1,19,UI23_UP,-1);       // never deliver a second lift

    // A new page within one grant invalidates input queued before commit.
    ui23_touch_target(&t,1,50,0);
    check(1,46,52,UI23_DOWN,0,0,-1);
    check(1,48,53,UI23_UP,0,0,-1);
    check(1,51,54,UI23_DOWN,799,479,UI23_DOWN);
    check(1,53,55,UI23_UP,799,479,UI23_UP);
    EVENT(1,56,UI23_DOWN,UI23_DOWN);
    ui23_touch_target(&t,1,57,0);
    EVENT(1,58,UI23_DOWN,-1);
    EVENT(1,59,UI23_UP,-1);

    // ParkPilot preempts a tap. No input crosses either handoff.
    EVENT(1,60,UI23_DOWN,UI23_DOWN);
    ui23_touch_target(&t,0,61,1);
    ui23_touch_target(&t,1,62,0); // retired grant
    EVENT(1,63,UI23_UP,-1);
    ui23_touch_target(&t,2,64,0);
    EVENT(2,65,UI23_DOWN,-1);
    EVENT(2,66,UI23_UP,-1);
    EVENT(2,67,UI23_DOWN,UI23_DOWN);
    EVENT(1,68,UI23_UP,-1);       // old lift cannot end this new tap
    EVENT(2,69,UI23_UP,UI23_UP);
    EVENT(2,70,UI23_DOWN,UI23_DOWN);
    ui23_touch_target(&t,0,71,1);
    EVENT(0,72,UI23_UP,-1);
    ui23_touch_target(&t,3,73,0);

    // Zero and edge coordinates are valid. Never clamp bad coordinates.
    check(3,74,74,UI23_DOWN,0,0,UI23_DOWN);
    check(3,75,75,UI23_MOVE,-1,0,UI23_CANCEL);
    EVENT(3,76,UI23_UP,-1);
    check(3,77,77,UI23_DOWN,800,20,-1);
    EVENT(3,78,UI23_UP,-1);
    check(3,79,79,UI23_DOWN,10,480,-1);
    EVENT(3,80,UI23_UP,-1);
    EVENT(3,81,UI23_DOWN,UI23_DOWN);
    check(3,82,82,UI23_UP,INT_MAX,INT_MIN,UI23_CANCEL);
    EVENT(3,83,UI23_DOWN,UI23_DOWN);
    EVENT(3,84,UI23_CANCEL,UI23_CANCEL);
    EVENT(3,85,UI23_UP,-1);
    EVENT(3,86,UI23_DOWN,UI23_DOWN);
    EVENT(3,87,UI23_DOWN,UI23_CANCEL);
    EVENT(3,88,UI23_UP,-1);

    // Stale, reordered or future events never become taps or rearm a hold.
    EVENT(3,100,UI23_DOWN,UI23_DOWN);
    check(3,99,101,UI23_UP,0,0,UI23_CANCEL);
    EVENT(3,102,UI23_DOWN,-1);
    EVENT(3,103,UI23_UP,-1);
    check(3,105,104,UI23_DOWN,0,0,-1);
    EVENT(3,106,UI23_UP,-1);
    check(3,120,1621,UI23_DOWN,0,0,-1);
    EVENT(3,1622,UI23_UP,-1);
    check(3,1623,3123,UI23_DOWN,0,0,UI23_DOWN);
    EVENT(3,3123,UI23_UP,UI23_UP);          // held for 1.5 s: the page decides
    EVENT(3,3124,UI23_DOWN,UI23_DOWN);
    EVENT(3,3125,UI23_UP,UI23_UP);

    // An older page can leave events in the same grant's delivery queue.
    // Once a press has started, inconsistent ordering cancels the gesture.
    ui23_touch_target(&t,3,3200,0);
    EVENT(3,3201,UI23_DOWN,UI23_DOWN);
    check(3,3199,3202,UI23_MOVE,0,0,UI23_CANCEL);
    check(3,3199,3203,UI23_UP,0,0,-1);
    EVENT(3,3204,UI23_DOWN,-1);
    EVENT(3,3205,UI23_UP,-1);
    EVENT(3,3206,UI23_DOWN,UI23_DOWN);
    EVENT(3,3207,UI23_UP,UI23_UP);

    // A future lift neither completes the tap nor poisons the clock.
    EVENT(3,3210,UI23_DOWN,UI23_DOWN);
    check(3,UINT64_MAX,3211,UI23_UP,0,0,UI23_CANCEL);
    check(3,UINT64_MAX,3212,UI23_UP,0,0,-1);
    EVENT(3,3213,UI23_DOWN,-1);
    EVENT(3,3214,UI23_UP,-1);
    EVENT(3,3215,UI23_DOWN,UI23_DOWN);
    EVENT(3,3216,UI23_UP,UI23_UP);
    // A long drag through a list is one contact, up to a limit.
    memset(&t,0,sizeof t);
    ui23_touch_target(&t,1,10,0);
    EVENT(1,20,UI23_DOWN,UI23_DOWN);
    EVENT(1,19+UI23_CONTACT_MS,UI23_MOVE,UI23_MOVE);
    EVENT(1,20+UI23_CONTACT_MS,UI23_UP,UI23_CANCEL);
    puts("PASS cooperative touch: owner changes, ParkPilot, held contacts, stale events, bounds");
}
