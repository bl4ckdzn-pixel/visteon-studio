/* Display task -> GLES task for events already attributed to the UI page.
 * Never read a device, borrow the foreground from another page or pass a
 * pointer to event memory which the display task may recycle. */
#include "igdt23.h"
#include <stdatomic.h>

_Static_assert(ATOMIC_INT_LOCK_FREE==2,"Need lock-free word atomics");
enum { SLOTS=61 }; // 60 contacts, plus one empty slot.
static struct ui23_page_contact fifo[SLOTS];
static atomic_uint head,tail,lost;

static unsigned next_slot(unsigned i) {return i+1==SLOTS?0:i+1;}

int ui23_igdt_uncovered(const uint8_t *layers,size_t count,uint8_t page) {
    if(!layers || count!=UI23_LAYER_COUNT || page==UI23_LAYER_EMPTY ||
       page==UI23_OPS_SCREEN || layers[0]!=page)return 0;
    // Also suspend for translucent dialogs: a visible underlying screen
    // is not necessarily the owner of the next touch.
    for(size_t i=1;i<count;++i)if(layers[i]!=UI23_LAYER_EMPTY)return 0;
    return 1;
}

int ui23_igdt_post(uint64_t target,uint64_t sampled_ms,int32_t x,int32_t y,uint32_t type) {
    // Only a host notification of an actual lift may clear a held finger
    // on the transition out of an OEM page. Never forward its coordinates.
    int release=(type&0x3fffffffu)==3;
    if(!target && !release)return 0;
    if(atomic_load_explicit(&lost,memory_order_acquire))return 0;
    unsigned pos=atomic_load_explicit(&tail,memory_order_relaxed);
    unsigned next=next_slot(pos);
    // A slow frame must not fill the queue with movement. Only the press and
    // the lift decide a tap, so intermediate positions can be thinned out.
    if(type==0) {
        unsigned first=atomic_load_explicit(&head,memory_order_acquire);
        if((pos+SLOTS-first)%SLOTS>=SLOTS/2)return 1;
    }
    if(next==atomic_load_explicit(&head,memory_order_acquire)) {
        atomic_store_explicit(&lost,1,memory_order_release);
        return 0;
    }
    // IGDT actions differ from both evdev and the underlying touch handler.
    // A canceled RELEASE is still a physical lift. Out-of-bounds coordinates
    // make the owner cancel the gesture and rearm without ever clicking.
    enum ui23_contact phase=UI23_CANCEL;
    if(type==1)phase=UI23_DOWN;
    else if(type==0)phase=UI23_MOVE;
    else if(release) {
        phase=UI23_UP;
        if(type!=3 || !target)x=y=-1;
    }
    fifo[pos]=(struct ui23_page_contact){target,sampled_ms,phase,x,y};
    atomic_store_explicit(&tail,next,memory_order_release);
    return 1;
}

enum ui23_page_result ui23_igdt_pump(void) {
    if(atomic_load_explicit(&lost,memory_order_acquire)) {
        // A partial gesture is unsafe even if its queued release looks valid.
        ui23_native_pause();
        unsigned end=atomic_load_explicit(&tail,memory_order_acquire);
        atomic_store_explicit(&head,end,memory_order_release);
        atomic_store_explicit(&lost,0,memory_order_release);
        return ui23_native_tick(NULL);
    }
    unsigned pos=atomic_load_explicit(&head,memory_order_relaxed);
    unsigned end=atomic_load_explicit(&tail,memory_order_acquire);
    if(pos==end)return ui23_native_tick(NULL);
    // Skip stale input before rendering. A new target never inherits a
    // backlog from ParkPilot, an earlier page or a previous session.
    uint64_t current=ui23_native_target();
    while(pos!=end && fifo[pos].target!=current) {
        // On revocation the just-cancelled contact may already have lifted.
        // Preserve its stamp for native validation, never its coordinates.
        if(!current && fifo[pos].phase==UI23_UP) {
            fifo[pos].x=fifo[pos].y=-1;
            break;
        }
        pos=next_slot(pos);
    }
    enum ui23_page_result r=ui23_native_tick(pos==end?NULL:&fifo[pos]);
    if(pos!=end && r!=UI23_PENDING)pos=next_slot(pos);
    // Finish the gesture now instead of one sample per painted frame. Stop as
    // soon as a tap opens another page: that page has to be shown first.
    while(r==UI23_VISIBLE && pos!=end && ui23_native_contact(&fifo[pos]))
        pos=next_slot(pos);
    atomic_store_explicit(&head,pos,memory_order_release);
    return r;
}
