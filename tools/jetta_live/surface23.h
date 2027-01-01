#ifndef JETTA_SURFACE23_H
#define JETTA_SURFACE23_H
#include <stdint.h>
#include <stddef.h>
#include "climate23_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Project-local contract, not an OEM API. One instance on one event loop.
 * Callbacks must be synchronous and non-reentrant. The host is authoritative:
 * it must revoke the layer AND input atomically on lock, parking, loss of
 * focus or expiry, including when the renderer is stalled or has exited. */
struct ui23_host {
    void *ctx;
    uint64_t (*milliseconds)(void *ctx); // monotonic
    // Zero unless authenticated and granted BOTH video and touch. A new
    // grant must have a strictly larger serial across every stop/start
    // in this process. Retire all grants on host exit or library unload.
    // A grant is never inferred from VMF.
    uint64_t (*authorized)(void *ctx);
    // Recheck serial and expiry inside the host's commit. Copy RGB888
    // (800x480, stride 2400) before returning. True only once visible.
    int (*present)(void *ctx,uint64_t serial,const uint8_t *rgb,uint64_t until_ms);
    void (*release)(void *ctx,uint64_t serial); // idempotent, only this grant
};
enum ui23_contact { UI23_DOWN, UI23_MOVE, UI23_UP, UI23_CANCEL };
// Optional startup phase for the embedded build. No host, VMF or display
// is acquired. Call on the same event loop, before ui23_start.
int ui23_preload(void);
// Startup policy for a cooperating HMI. Select once on its startup thread,
// before ui23_start. Outlives VMF restarts and never authorizes a frame.
void ui23_use_primary_menu(void);
// In the VST_EMBEDDED23 build both paths must be NULL. Assets are built in.
int ui23_start(const struct ui23_host *host,const char *font_path,const char *atlas_path);
void ui23_stop(void);
// Something is moving on screen: the host should tick faster than usual.
int ui23_animating(void);
void ui23_disconnect(void); // on lost VMF connection or dropped messages
// Complete type-2 VMF reports. If the host observes an HMI wake request
// (110/200), forward it in order. It invalidates active and pending grants.
// After wake, supply fresh vehicle reports before offering a new grant.
void ui23_receive(const uint8_t *packet,size_t length);
// Same monotonic timebase as the host. Never extend a signal's lifetime
// because a VMF notification spent time waiting for the render thread.
void ui23_receive_at(const uint8_t *packet,size_t length,uint64_t received_ms);
// Diagnostic only. Even CLEAR says nothing about authentication or focus.
enum ui23_vehicle_state { UI23_WAITING, UI23_PARKING, UI23_CLEAR };
enum ui23_vehicle_state ui23_vehicle_status(void);
// Read-only diagnostics. A zero mask does not grant display or touch.
enum ui23_vehicle_gap {
    UI23_NO_CLOCK=1, UI23_SUSPENDED=2, UI23_NO_POWER=4, UI23_STANDBY=8,
    UI23_NO_FRONT=16, UI23_NO_REAR=32, UI23_NO_REVERSE=64, UI23_NO_EX_REVERSE=128
};
unsigned ui23_vehicle_gaps(void);
// Pictures for factory pages that stay in charge of touch and commands. Call
// on the renderer thread while no UI23 page is on screen. NULL keeps the
// factory picture. The result is 480 rows of RGB, valid until the next call.
enum { UI23_PARK_HIDDEN, UI23_PARK_OFF, UI23_PARK_ON };
struct ui23_parking {
    uint8_t dist[8],stat[8];    // VBAPProxy order: front 0-3, rear 4-7
    uint8_t trailer,mute,muted;
};
const uint8_t *ui23_parking_frame(const struct ui23_parking *p);
// The volume strip fills the first *rows rows.
const uint8_t *ui23_volume_strip(int *rows);
unsigned ui23_volume_state(void);   // changes with the strip, zero when unknown
// From any thread: the volume knob moved and UI23 shows the strip itself.
void ui23_volume_key(void);
int ui23_projection_strip(void);    // rows shown over a phone projection
// Read-only presence of decoded signals on the renderer thread. See signals23.h.
uint32_t ui23_signal_mask(void);
// Presence and parking veto flags only, never an authorization.
uint32_t ui23_service_mask(void);
// Deliver a fresh foreground event explicitly. No automatic resumption.
int ui23_foreground(uint64_t serial);
void ui23_background(void);
int ui23_draw(void); // refresh before the host deadline, zero when inactive
// Host event-loop alternative to separate foreground and draw calls.
// Only a fresh, explicit grant from authorized() can activate the layer.
int ui23_draw_granted(void);
// Coordinates are already local to the layer. Send CANCEL on multi-touch.
void ui23_touch(uint64_t serial,enum ui23_contact phase,int x,int y);
// Changes on each new input target, including a change within one grant.
// Zero if the target is hidden, read-only or no longer eligible for touch.
uint64_t ui23_touch_generation(uint64_t serial);

// An OEM host may forward already attributed events instead of local XY.
// calibration = six affine coefficients, divisor, viewport width and height.
// Configure on each grant. Never open or intercept a device in the renderer.
int ui23_calibrate(uint64_t serial,const int calibration[9]);
void ui23_input(uint64_t serial,uint16_t type,uint16_t code,int32_t value);
// A complete evdev report attributed to the current surface. One SYN_REPORT
// at the end. The host stamps the report on arrival in its monotonic clock.
struct ui23_event { uint16_t type,code; int32_t value; };
struct ui23_touch_report {
    uint64_t serial,sampled_ms;
    const struct ui23_event *events;
    size_t count;
};
void ui23_input_report(const struct ui23_touch_report *report);
// Convert the RGB frame in present() to the host's private back buffer.
// It is still the host's job to validate and commit the buffer atomically.
int ui23_copy_bgrx(const uint8_t *rgb,uint8_t *out,size_t capacity,size_t stride);

// These normalized events are NOT raw VMF identifiers or control requests.
// Only publish complete, confirmed observations using this grant's clock.
int ui23_indicate(uint64_t serial,const struct ui23_climate *sample);
// 1 while both seat heaters are being reported, so a change shows the UI23 popup.
int ui23_seats_known(void);
// Neither "cycle" nor the seat codes establish a mapping for a given car.
// The source must confirm these independently. Never reuse BAP code tables.
struct ui23_exlap_profile {
    int cycle_since_refuel;
    const struct ui23_heat_codes *heat; // verified zone 1 = front left
};
// Read a single complete EXLAP Dat element from an authorized data source.
// 1 = accepted update (including "unavailable"), 0 = ignored/rejected.
// NULL profile disables seat and refuelling indications.
int ui23_exlap_rx(uint64_t serial,uint64_t sampled_ms,const char *xml,size_t size,
                  const struct ui23_exlap_profile *profile);
// Optional passive input from a cooperating host, independent of VMF.
// Requires a complete, ordered stream of replies from an identified PQ
// Klima1 DF3.3 source. No outgoing requests. Pass NULL for unknown seat
// codes. Returns 1 only for a new popup. Notify disconnect on a data gap.
int ui23_klima33_rx(uint64_t serial,uint64_t sampled_ms,unsigned can_id,
                    const uint8_t *data,size_t size,const struct ui23_heat_codes *heat);
enum ui23_journey { UI23_START, UI23_FUEL, UI23_LONG };
struct ui23_trip {
    uint64_t sampled_ms;
    unsigned period,km10,minutes,average_kmh,km_per_l10,range_km;
};
int ui23_journey_report(uint64_t serial,const struct ui23_trip *sample);
// Optional raw mMFA_1 from the PQ infotainment bus, received by the host.
// Range and current consumption have independent validity on all three pages.
// Returns 1 for an accepted frame, including an explicit invalidation.
int ui23_pq_mfa1_rx(uint64_t serial,uint64_t sampled_ms,unsigned can_id,
                     const uint8_t *data,size_t size);
enum ui23_mode { UI23_ECO, UI23_COMFORT, UI23_NORMAL, UI23_SPORT, UI23_INDIVIDUAL };
int ui23_mode_report(uint64_t serial,uint64_t sampled_ms,enum ui23_mode mode);

// Optional routing for OEM-owned functions. Invoked only after relinquishing
// our layer, so the original application can enforce its own priority rules.
enum ui23_destination { UI23_RADIO,UI23_MEDIA,UI23_ONLINE,UI23_CONNECT,
    UI23_PHONE,UI23_NAV,UI23_TRAFFIC,UI23_TV,UI23_SOUND,UI23_SYSTEM,
    UI23_RETURN, // User chose the underlying OEM page, no navigation.
    UI23_BALANCE, // Local destinations only. Preserve existing enum values.
    UI23_CAR, UI23_CABIN };
typedef void (*ui23_request)(void *ctx,enum ui23_destination destination);
// Source notifications from a cooperating HMI with a current layer and
// touch target. No audio switching, focus request or synthetic touch.
int ui23_select_source(uint64_t serial,uint64_t target,enum ui23_destination source);
// Same choice for a dashboard key pressed while no UI23 frame is on screen, for
// example over a call or during a page change. The next frame already shows it.
int ui23_prepare_source(enum ui23_destination source);
void ui23_set_request_handler(ui23_request request);
#ifdef __cplusplus
}
#endif
#endif
