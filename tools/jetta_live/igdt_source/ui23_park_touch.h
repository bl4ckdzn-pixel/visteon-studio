// Source integration only. Keep normal parking button dispatch and any
// higher-priority OEM windows. A miss must not click the covered base.
#ifndef JETTA_UI23_PARK_TOUCH_H
#define JETTA_UI23_PARK_TOUCH_H
#include "igdt23.h"

inline bool Ui23LaunchBase(uint8_t screen) {
    return screen == UI23_VEHICLE_SCREEN || screen == 0xf9 || screen == 0x52;
}

inline bool Ui23ParkCovers(int layer, uint8_t screen, uint8_t parkingLayer) {
    return layer == 0 && parkingLayer == UI23_OPS_SCREEN && Ui23LaunchBase(screen);
}

// Raw contacts and IGDT widget events have independent queues. The page
// manager serializes each stream. A page can close and return between
// two samples, so comparing screen IDs alone cannot identify a gesture.
struct Ui23ParkContact {
    uint8_t origin;
    bool interrupted;
    Ui23ParkContact() : origin(IGDT_SCREEN_NONE), interrupted(false) {}
    void transition() {
        if (origin != IGDT_SCREEN_NONE) interrupted = true;
    }
    bool crossed(uint8_t base, uint8_t parking, bool press, bool release) {
        const uint8_t page = parking == UI23_OPS_SCREEN ? parking : base;
        if (press) {
            origin = page;
            interrupted = false;
        }
        if (origin != page && (origin == UI23_OPS_SCREEN || page == UI23_OPS_SCREEN))
            interrupted = true;
        const bool changed = interrupted;
        if (release) {
            origin = IGDT_SCREEN_NONE;
            interrupted = false;
        }
        return changed;
    }
};

// The singleton page manager holds its own mutex across the insertion,
// removal and dispatch calls. Keep raw and widget events independent.
struct Ui23ParkStreams {
    Ui23ParkContact raw, widget;
    void transition() {
        raw.transition();
        widget.transition();
    }
};
inline Ui23ParkStreams& Ui23PageContacts() {
    static Ui23ParkStreams streams;
    return streams;
}

// Called under the wrapper's IGDT lock, just before showing or hiding OPS.
// Press coordinates queued for one layer must never target its successor.
inline void Ui23ParkTransition(IgdtTouchState& ts, const IgdtRuntime& rt,
                              uint8_t screen, bool showing) {
    // At startup OPS may be the only layer. Its queued taps must not reach
    // the first base installed before IGDT next drains the queue, or vice versa.
    if (screen != UI23_OPS_SCREEN ||
        (rt.layers[0] != IGDT_SCREEN_NONE && !Ui23LaunchBase(rt.layers[0])) ||
        (rt.layers[UI23_OPS_LAYER] == UI23_OPS_SCREEN) == showing) return;
    const uint8_t previous = showing ? rt.layers[0] : uint8_t(UI23_OPS_SCREEN);
    // Only an established capture has a known owner. Preserve a different
    // window's gesture through its lift, never the next queued press.
    if (ts.captured && ts.captured_screen != previous) {
        for (unsigned i = 0; i < ts.count; ++i) {
            const unsigned slot = (ts.head + i) % IGDT_TOUCH_QUEUE_LEN;
            if ((ts.queue[slot].type & 0xff) == IGDT_TOUCH_RELEASE) {
                ts.count = i + 1;
                ts.tail = (slot + 1) % IGDT_TOUCH_QUEUE_LEN;
                break;
            }
        }
        return;
    }
    IgdtTouchInvalidateForScreen(ts, previous);
    // Retain the lift for an in-progress capture, marked cancelled by
    // IgdtTouchInvalidateForScreen. Drop unprocessed presses completely.
    bool lifted = false;
    for (unsigned i = 0; i < ts.count; ++i) {
        const IgdtTouchEvent& e = ts.queue[(ts.head + i) % IGDT_TOUCH_QUEUE_LEN];
        if ((e.type & 0xff) == IGDT_TOUCH_RELEASE) lifted = true;
    }
    ts.head = ts.tail = ts.count = 0;
    if (ts.captured && lifted) {
        const IgdtTouchEvent cancel = {-1, -1, IGDT_TOUCH_RELEASE | IGDT_TOUCH_CANCEL_PAGE};
        IgdtTouchEnqueue(ts, cancel);
    }
}
#endif
