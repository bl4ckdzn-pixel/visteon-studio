// Standalone regression for the two independent VPageManager input streams.
// No page factory, renderer, vehicle or device state is needed.
#include "ui23_park_touch.h"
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

int main() {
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
