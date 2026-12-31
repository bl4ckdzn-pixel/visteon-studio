#ifndef JETTA_NATIVE23_H
#define JETTA_NATIVE23_H
#include "surface23.h"

#ifdef __cplusplus
extern "C" {
#endif

// Contract for a page built into the native display owner. All calls on its
// event loop with its GLES2 context current. These are not VMF messages.
struct ui23_page_port {
    void *ctx;
    uint64_t (*milliseconds)(void *);
    // Monotonic page epoch, zero unless the session is unlocked, the page
    // is frontmost AND input belongs to it. Change on every resume. The
    // owner must preempt both immediately for ParkPilot, lock or timeout.
    uint64_t (*foreground)(void *);
    // A PRIVATE, nonvisible GL_TEXTURE_2D, level 0, RGB 800x480.
    unsigned (*back_texture)(void *,uint64_t epoch);
    // Recheck ownership + deadline and publish in one transaction. First
    // row at v=0. On success also report a contact currently held down.
    int (*publish)(void *,uint64_t epoch,unsigned texture,uint64_t until_ms,int *held);
    // Discard this epoch's staging data and revoke touch and video together.
    void (*retire)(void *,uint64_t epoch);
    // Optional. Enqueue a VW destination, never replay coordinates.
    ui23_request navigate;
};

struct ui23_page_contact {
    uint64_t target,sampled_ms;
    enum ui23_contact phase;
    int x,y;
};
enum ui23_page_result { UI23_OFFLINE=-1, UI23_HIDDEN, UI23_PENDING, UI23_VISIBLE };
// VMF-only poll for a dormant page, serialized with rendering under IGDT.
// Never acquires focus, draws, or processes a contact.
int ui23_native_prime(void);
// Optional early startup on the host's event loop, before there is a page.
// Only the monotonic clock is available. The renderer cannot submit or
// acquire input until the same host attaches a port AND grants focus.
int ui23_native_prepare(void *ctx,uint64_t (*milliseconds)(void *));
int ui23_native_start(const struct ui23_page_port *port);
void ui23_native_stop(void);
// Synchronous notification from the display owner on pause or priority change.
// It must not wait for the next VMF packet or render callback to hide the page.
void ui23_native_pause(void);
int ui23_native_contact(const struct ui23_page_contact *event);
// Sample this stamp at event creation, not delivery. Coordinates are already
// mapped by the owner. Zero means no touch is attributable to this page.
uint64_t ui23_native_target(void);
// Tick even when hidden. On PENDING, keep the same event and tick again.
// No callback may re-enter the adapter. Pass NULL when no input is pending.
enum ui23_page_result ui23_native_tick(const struct ui23_page_contact *event);
#ifdef __cplusplus
}
#endif
#endif
