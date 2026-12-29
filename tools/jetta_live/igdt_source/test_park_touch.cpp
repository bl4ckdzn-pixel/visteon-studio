// Exercise the actual 5532 LS touch tables against the public IGDT dispatcher.
// No stock app, touch device or vehicle. The reference has only OPS visible.
#include "ui23_park_touch.h"
#include <cassert>
#include <cstdio>

namespace {
const IgdtSkinTables& skin = g_igdtTablesVw;
IgdtRuntime vehicle, park, both, empty;
IgdtTouchState touch;
unsigned events, cancelled, clicks;

void received(uint32_t, const IgdtTouchEvent& e, void*) {
    ++events;
    if (e.type & IGDT_TOUCH_CANCEL_PAGE) ++cancelled;
    if (e.type == IGDT_TOUCH_RELEASE) ++clicks;
}
void queue(int x, int y, unsigned type) {
    const IgdtTouchEvent e = {x, y, type};
    assert(IgdtTouchEnqueue(touch,e));
}
void process(const IgdtRuntime& rt) {
    IgdtTouchProcessQueue(touch,skin,rt,received,0);
}
const IgdtNode* press(const IgdtRuntime& rt, int x, int y) {
    IgdtTouchInit(touch);
    queue(x,y,IGDT_TOUCH_PRESS);
    process(rt);
    return touch.captured;
}
void pendingTap(const IgdtRuntime& from, const IgdtRuntime& to, bool show) {
    // Press and lift both sampled on the old layer, not yet dispatched.
    events = 0;
    queue(748,32,IGDT_TOUCH_PRESS);
    queue(748,32,IGDT_TOUCH_RELEASE);
    Ui23ParkTransition(touch,from,UI23_OPS_SCREEN,show);
    process(to);
    assert(!touch.captured && !events);
}
void transition(const IgdtRuntime& from, const IgdtRuntime& to, bool show) {
    // A physical lift just before the layer changes, still in IGDT's FIFO.
    assert(press(from,748,32));
    events = clicks = cancelled = 0;
    queue(748,32,IGDT_TOUCH_RELEASE);
    Ui23ParkTransition(touch,from,UI23_OPS_SCREEN,show);
    process(to);
    assert(!touch.captured && events==1 && cancelled==1 && !clicks);
    pendingTap(from,to,show);
    // A finger still down when the layer changes. The lift cannot click.
    assert(press(from,748,32));
    events = clicks = cancelled = 0;
    Ui23ParkTransition(touch,from,UI23_OPS_SCREEN,show);
    queue(748,32,IGDT_TOUCH_RELEASE);
    process(to);
    assert(!touch.captured && events==1 && cancelled==1 && !clicks);
    assert(press(to,748,32));
    assert(touch.captured_screen==(show ? UI23_OPS_SCREEN : UI23_VEHICLE_SCREEN));
    queue(748,32,IGDT_TOUCH_RELEASE);
    process(to);
    assert(!touch.captured && clicks==1);
}

void thirdWindow(IgdtRuntime& from, IgdtRuntime& to, bool show) {
    // Synthetic upper window. Reuse a known hit path for its active state.
    const uint8_t other = 1, layer = UI23_OPS_LAYER + 1;
    IgdtScreen screens[UI23_OPS_SCREEN+1] = {};
    screens[UI23_VEHICLE_SCREEN] = skin.screens[UI23_VEHICLE_SCREEN];
    screens[UI23_OPS_SCREEN] = skin.screens[UI23_OPS_SCREEN];
    screens[other] = screens[UI23_VEHICLE_SCREEN];
    screens[other].id = other;
    screens[other].layer_group = layer;
    IgdtSkinTables tables = skin;
    tables.screens = screens;
    tables.screen_count = UI23_OPS_SCREEN+1;
    from.layers[layer] = to.layers[layer] = other;

    // A captured contact crosses the FIFO boundary. Its release must survive
    // unchanged while a second, unassigned tap behind it must disappear.
    IgdtTouchInit(touch);
    touch.head = touch.tail = IGDT_TOUCH_QUEUE_LEN-2;
    queue(748,32,IGDT_TOUCH_PRESS);
    IgdtTouchProcessQueue(touch,tables,from,received,0);
    assert(touch.captured && touch.captured_screen==other);
    events = clicks = cancelled = 0;
    queue(748,32,IGDT_TOUCH_MOVE);
    queue(748,32,IGDT_TOUCH_RELEASE);
    queue(748,32,IGDT_TOUCH_PRESS);
    queue(748,32,IGDT_TOUCH_RELEASE);
    Ui23ParkTransition(touch,from,UI23_OPS_SCREEN,show);
    assert(touch.count==2 && touch.tail==1);
    IgdtTouchProcessQueue(touch,tables,to,received,0);
    assert(!touch.captured && events==2 && clicks==1 && !cancelled);

    // No lift queued yet. Another window must still finish its own gesture.
    queue(748,32,IGDT_TOUCH_PRESS);
    IgdtTouchProcessQueue(touch,tables,from,received,0);
    assert(touch.captured_screen==other);
    events = clicks = cancelled = 0;
    queue(748,32,IGDT_TOUCH_MOVE);
    Ui23ParkTransition(touch,from,UI23_OPS_SCREEN,show);
    queue(748,32,IGDT_TOUCH_RELEASE);
    IgdtTouchProcessQueue(touch,tables,to,received,0);
    assert(!touch.captured && events==2 && clicks==1 && !cancelled);

    // A visible overlay with no hit must not let an old tap reach the new base.
    screens[other].touch_count = 0;
    events = 0;
    queue(748,32,IGDT_TOUCH_PRESS);
    queue(748,32,IGDT_TOUCH_RELEASE);
    Ui23ParkTransition(touch,from,UI23_OPS_SCREEN,show);
    IgdtTouchProcessQueue(touch,tables,to,received,0);
    assert(!touch.captured && !events);
    from.layers[layer] = to.layers[layer] = IGDT_SCREEN_NONE;
}
}

int checkLsParkTouch() {
    assert(IgdtScreenLayer(skin,UI23_VEHICLE_SCREEN)==0);
    assert(IgdtScreenLayer(skin,UI23_OPS_SCREEN)==UI23_OPS_LAYER);
    assert(skin.screens[UI23_OPS_SCREEN].touch_count==4);
    IgdtRuntimeInit(vehicle,skin);
    IgdtRuntimeInit(park,skin);
    IgdtRuntimeInit(empty,skin);
    IgdtLayerShowScreen(vehicle,skin,UI23_VEHICLE_SCREEN);
    IgdtLayerShowScreen(park,skin,UI23_OPS_SCREEN);
    both=vehicle;
    IgdtLayerShowScreen(both,skin,UI23_OPS_SCREEN);
    unsigned hits=0, conflicts=0, leaks=0;
    for (int y=0; y<480; ++y) for (int x=0; x<800; ++x) {
        const IgdtNode* under=press(vehicle,x,y);
        const IgdtNode* expected=press(park,x,y);
        const IgdtNode* actual=press(both,x,y);
        if (expected) ++hits;
        if (!expected && under) ++conflicts;
        if (actual!=expected || (actual && touch.captured_screen!=UI23_OPS_SCREEN)) ++leaks;
    }
    std::printf("5532 LS: 384000 points, %u OPS hits, %u underlying hits outside OPS, %u mismatches\n",
                hits,conflicts,leaks);
    assert(hits==13693 && conflicts==370307 && !leaks);
    transition(vehicle,both,true);
    transition(both,vehicle,false);
    thirdWindow(vehicle,both,true);
    thirdWindow(both,vehicle,false);
    // At startup OPS can open and close before the first base page exists.
    // The next drain may already see the newly inserted vehicle screen.
    assert(park.layers[0]==IGDT_SCREEN_NONE && empty.layers[0]==IGDT_SCREEN_NONE);
    IgdtTouchInit(touch);
    pendingTap(empty,park,true);
    transition(park,vehicle,false);
    thirdWindow(empty,park,true);
    thirdWindow(park,vehicle,false);
    std::puts("OK: OPS before first base, queued taps, held lifts and other window captures");
    std::puts("OK: 5532 LS OPS touch map, both transitions and first subsequent tap");
    return 0;
}

#ifndef UI23_LS_TOUCH_PROBE
int main() { return checkLsParkTouch(); }
#endif
