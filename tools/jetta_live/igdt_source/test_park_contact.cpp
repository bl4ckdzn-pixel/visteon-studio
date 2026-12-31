// Standalone regression for the two independent VPageManager input streams.
// No page factory, renderer, vehicle or device state is needed.
#include "ui23_park_touch.h"
#include "ui23_pending_ops.h"
#include <assert.h>
#include <stdio.h>

#ifdef NDEBUG
#error "This test requires assertions"
#endif

static bool raw(Ui23ParkContact& contact, uint8_t base, uint8_t ops, int type) {
    return contact.crossed(base,ops,type==3,type==5);
}

static bool widget(Ui23ParkContact& contact, uint8_t base, uint8_t ops, uint32_t type) {
    return contact.crossed(base,ops,(type&0xff)==IGDT_TOUCH_PRESS,
                           (type&0xff)==IGDT_TOUCH_RELEASE);
}

static unsigned roundTrip(uint8_t base, bool initiallyParked, bool move) {
    const uint8_t park=UI23_OPS_SCREEN, empty=IGDT_SCREEN_NONE;
    const uint8_t first=initiallyParked?park:empty, other=initiallyParked?empty:park;
    Ui23ParkStreams& streams=Ui23PageContacts();
    Ui23ParkContact& finger=streams.raw;
    Ui23ParkContact& button=streams.widget;
    assert(!raw(finger,base,first,3));
    assert(!widget(button,base,first,IGDT_TOUCH_PRESS));

    // Both windows can change between samples, even without a drag.
    streams.transition();
    if (move) {
        assert(raw(finger,base,other,4));
        assert(widget(button,base,other,IGDT_TOUCH_MOVE));
    }
    streams.transition();
    // The visible ID is the same as at press, the contact is not valid.
    const bool leakedRaw=!raw(finger,base,first,5);
    // Raw dispatch can start the next gesture before IGDT drains its UP.
    assert(!raw(finger,base,first,3));
    const bool leakedWidget=!widget(button,base,first,IGDT_TOUCH_RELEASE|IGDT_TOUCH_CANCEL_PAGE);
    if (leakedRaw || leakedWidget)
        fprintf(stderr,"Stale lift on base %u, OPS %d, move %d, raw %d, widget %d\n",
                unsigned(base),initiallyParked,move,leakedRaw,leakedWidget);

    // Neither latch may suppress a new gesture once the finger lifts.
    assert(!widget(button,base,first,IGDT_TOUCH_PRESS));
    assert(!raw(finger,base,first,4));
    assert(!widget(button,base,first,IGDT_TOUCH_MOVE));
    assert(!raw(finger,base,first,5));
    assert(!widget(button,base,first,IGDT_TOUCH_RELEASE));
    return unsigned(leakedRaw)+unsigned(leakedWidget);
}

static void earlyOps(int mode, bool cancel) {
    Ui23PendingOps ops;
    int other = 0xb4;
    ops.defer(Ui23OpsSlot, other);
    const unsigned first = ops.ticket();
    ops.defer(0x70,other);
    assert(first && first == ops.ticket() && other == 0x70);
    assert(!ops.eligible(first,false,0,true));
    assert(!ops.eligible(first,true,0xff,true));
    assert(!ops.eligible(first,true,1,true));
    assert(!ops.eligible(first,true,0,false));
    ops.clear(0x0e);
    if (cancel) ops.clear(Ui23OpsSlot);
    unsigned shows = 0;
    for (int tick=0; tick<3; ++tick) {
        const unsigned id = ops.ticket();
        if (!ops.active(id,true,mode) || !ops.eligible(id,true,0,true)) continue;
        // First attempt rejected by the native popup arbiter.
        if (tick==0) continue;
        ++shows;
        ops.clear(Ui23OpsSlot);
    }
    assert(shows == (cancel ? 0u : 1u) && !ops.ticket() && other == 0x70);
    // A superseded BAP snapshot cannot veto a fresh activation. A close
    // between eligibility and popup insertion must invalidate the ticket.
    ops.defer(Ui23OpsSlot,other);
    const unsigned next = ops.ticket();
    assert(!ops.active(first,false,0) && ops.ticket() == next);
    assert(ops.active(next,true,mode) && ops.eligible(next,true,0,true));
    ops.clear(Ui23OpsSlot);
    assert(!ops.eligible(next,true,0,true));
    ops.defer(Ui23OpsSlot,other);
    assert(!ops.active(ops.ticket(),false,mode) && !ops.ticket());
    ops.defer(Ui23OpsSlot,other);
    assert(!ops.active(ops.ticket(),true,3) && !ops.ticket() && other == 0x70);
}

int main() {
    for (int mode=1; mode<=2; ++mode) {
        earlyOps(mode,false);
        earlyOps(mode,true);
    }
    puts("OK: early OPS waits for normal startup, cancels stale requests and dispatches once");
    const uint8_t pages[]={0xf9,0x52,UI23_VEHICLE_SCREEN};
    unsigned leaks=0;
    for (unsigned i=0;i<sizeof pages/sizeof pages[0];++i) {
        assert(Ui23LaunchBase(pages[i]));
        for (int parked=0;parked<2;++parked)
            for (int move=0;move<2;++move)
                leaks+=roundTrip(pages[i],parked,move);
    }
    if (leaks) return 1;
    puts("PASS OPS round trips on Radio, Media and Vehicle with held and moving contacts");
    return 0;
}
