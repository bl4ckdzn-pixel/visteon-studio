// Source integration for the reconstructed IGDT renderer, never an overlay
// process. The OEM owner serializes scene and display transitions with us.
#include <string.h>
#include "ui23_scene.h"
#include "ui23_display.h"
#include "texture23.h"
#include "command23.h"
#include "display/igdt/igdt_scene.h"
#include "display/igdt/igdt_gl.h"

extern "C" {
unsigned glGetError();
void glGetIntegerv(unsigned, int*);
void glGenTextures(int, unsigned*);
void glBindTexture(unsigned, unsigned);
void glTexParameteri(unsigned, unsigned, int);
void glTexImage2D(unsigned, int, int, int, int, int, unsigned, unsigned, const void*);
void glTexSubImage2D(unsigned, int, int, int, int, int, unsigned, unsigned, const void*);
void glDeleteTextures(int, const unsigned*);
}

namespace {
struct SceneState {
    Ui23Owner owner;
    const IgdtSkinTables* tables;
    IgdtRuntime* rt;
    unsigned texture, candidate;
    uint64_t active, deadline, target, contactTarget, clearAt;
    uint32_t clearInput;
    bool submitted, hostHeld, ours, original, revoked, swapped, warming;
};
SceneState s;
bool coverVehicle;
uint64_t coveredSince;
const uint64_t kFirstFrameMs = 20000;
// Qt stamps also change on page transitions. Keep the hardware session
// independent, so publishing a new target doesn't invalidate its own grant.
uint32_t inputGeneration;
const uint32_t kInputParts = UI23_DEVICE | UI23_ROUTE | UI23_READER;
const uint32_t kSessionStep = kInputParts + 1;
uint32_t inputState;
uint32_t pendingWidgets;
bool discardUntilLift;

void SetTarget(uint64_t target) {
    if (s.target == target) return;
    s.target = target;
    Ui23InputChanged();
}

// Read by the control thread when the volume knob moves.
unsigned onScreen;
// Read by the factory ParkPilot page when one of its buttons is pressed.
unsigned parkingDrawn;
struct Overlay {
    unsigned texture;
    uint8_t screen;         // 0xff for none
    int rows;
    ui23_parking parking;
    unsigned volume;
} overlay = {0, UI23_LAYER_EMPTY, 0, ui23_parking(), 0};

// Outside the scene pass, like every other upload.
bool UploadOverlay(const uint8_t* rgb, int rows) {
    const unsigned tex2D = 0x0de1, binding = 0x8069, rgbFormat = 0x1907, u8 = 0x1401;
    int previous = 0;
    if (!rgb || glGetError()) return false;
    glGetIntegerv(binding, &previous);
    const bool fresh = !overlay.texture;
    if (fresh) glGenTextures(1, &overlay.texture);
    if (glGetError() || !overlay.texture) return false;
    glBindTexture(tex2D, overlay.texture);
    if (fresh) {
        glTexParameteri(tex2D, 0x2801, 0x2601);
        glTexParameteri(tex2D, 0x2800, 0x2601);
        glTexParameteri(tex2D, 0x2802, 0x812f);
        glTexParameteri(tex2D, 0x2803, 0x812f);
        glTexImage2D(tex2D, 0, rgbFormat, 800, 480, 0, rgbFormat, u8, 0);
    }
    glTexSubImage2D(tex2D, 0, 0, 0, 800, rows, rgbFormat, u8, rgb);
    const bool ok = !glGetError();
    glBindTexture(tex2D, unsigned(previous));
    return !glGetError() && ok;
}

void DropOverlay() {
    __atomic_store_n(&parkingDrawn, 0u, __ATOMIC_RELEASE);
    overlay.screen = UI23_LAYER_EMPTY;
    overlay.rows = 0;
}

// Runs on the render thread while no UI23 page is on screen.
void PrepareOverlay() {
    const uint8_t* layers = s.rt->layers;
    const bool parking = layers[UI23_OPS_LAYER] == UI23_OPS_SCREEN;
    const bool volume = !parking && layers[UI23_VOLUME_LAYER] == UI23_VOLUME_SCREEN;
    ui23_parking sample = ui23_parking();
    if ((!parking && !volume) || !s.owner.overlay ||
        !s.owner.overlay(s.owner.ctx, parking ? &sample : 0)) {
        if (overlay.screen != UI23_LAYER_EMPTY) s.rt->dirty = true;
        DropOverlay();
        return;
    }
    if (parking) {
        if (overlay.screen == UI23_OPS_SCREEN && !memcmp(&overlay.parking, &sample, sizeof sample)) return;
        DropOverlay();
        if (UploadOverlay(ui23_parking_frame(&sample), 480)) {
            overlay.parking = sample;
            overlay.screen = UI23_OPS_SCREEN;
            __atomic_store_n(&parkingDrawn, 1u, __ATOMIC_RELEASE);
            overlay.rows = 480;
        }
    } else {
        const unsigned now = ui23_volume_state();
        if (overlay.screen == UI23_VOLUME_SCREEN && overlay.volume == now) return;
        DropOverlay();
        int rows = 0;
        const uint8_t* strip = ui23_volume_strip(&rows);
        if (strip && rows > 0 && rows <= 480 && UploadOverlay(strip, rows)) {
            overlay.volume = now;
            overlay.screen = UI23_VOLUME_SCREEN;
            overlay.rows = rows;
        }
    }
    s.rt->dirty = true;
}

bool DrawRows(unsigned texture, int rows) {
    IgdtDrawState& state = IgdtCurrentState();
    const IgdtDrawState saved = state;
    if (state.clip_y1 > rows) state.clip_y1 = rows;
    const bool ok = Ui23DrawPageTexture(texture);
    IgdtCurrentState() = saved;
    return ok;
}

bool Uncovered() {
    return s.rt && ui23_igdt_uncovered(s.rt->layers, sizeof s.rt->layers, UI23_VEHICLE_SCREEN);
}

uint64_t Focus(void* ctx) {
    // A native press may arrive between the foreground poll and first
    // swap. Keep its page visible until the native queue drains its lift.
    if (s.revoked || (!s.active && s.hostHeld)) return 0;
    return s.owner.jointGrant(ctx);
}

bool Valid(uint64_t id, uint64_t until) {
    return id && Uncovered() && Focus(s.owner.ctx) == id &&
           s.owner.milliseconds(s.owner.ctx) < until;
}

unsigned Staging(void*, uint64_t id) {
    if (!id || !Uncovered() || Focus(s.owner.ctx) != id) return 0;
    if (s.texture) return s.texture;
    const unsigned tex2D = 0x0de1, binding = 0x8069, rgb = 0x1907, u8 = 0x1401;
    const int linear = 0x2601, edge = 0x812f;
    int previous = 0;
    if (glGetError()) return 0;
    glGetIntegerv(binding, &previous);
    if (glGetError()) return 0;
    unsigned name = 0;
    glGenTextures(1, &name);
    if (glGetError() || !name) return 0;
    glBindTexture(tex2D, name);
    bool ok = !glGetError();
    if (ok) {
        glTexParameteri(tex2D, 0x2801, linear);
        glTexParameteri(tex2D, 0x2800, linear);
        glTexParameteri(tex2D, 0x2802, edge);
        glTexParameteri(tex2D, 0x2803, edge);
        glTexImage2D(tex2D, 0, rgb, 800, 480, 0, rgb, u8, 0);
        ok = !glGetError();
    }
    glBindTexture(tex2D, unsigned(previous));
    if (glGetError() || !ok) {
        glDeleteTextures(1, &name);
        return 0;
    }
    s.texture = name;
    ui23_texture_reset();
    return name;
}

// The private texture is copied into IGDT's own FBO, never into the
// window directly. No published surface depends on the staging texture.
bool CommitFrame() {
    if (!s.submitted || s.swapped || !Valid(s.active, s.deadline)) return false;
    s.swapped = Ui23SwapChecked();
    return s.swapped;
}

int Publish(void* ctx, uint64_t id, unsigned name, uint64_t until, int* held) {
    if (!name || name != s.texture || !Valid(id, until)) return 0;
    s.candidate = name;
    s.submitted = s.swapped = false;
    const bool scene = IgdtSceneDrawLayers(*s.tables, *s.rt);
    s.candidate = 0;
    s.active = id;
    s.deadline = until;
    const bool shown = scene && s.submitted && Valid(id, until) &&
                       s.owner.commit(ctx, id, until, CommitFrame) && s.swapped;
    s.submitted = false;
    s.rt->dirty = !shown;
    if (!shown) return 0;
    // A retired UI23 contact only prevents a click until its own lift.
    *held = s.hostHeld || s.ours;
    return 1;
}

void Retire(void* ctx, uint64_t id) {
    SetTarget(0);
    s.active = s.deadline = 0;
    s.rt->dirty = true;
    s.owner.retire(ctx, id);
}
} // namespace

void Ui23InputChanged() {
    __atomic_add_fetch(&inputGeneration, 1u, __ATOMIC_RELEASE);
}

uint32_t Ui23InputSession() {
    const uint32_t state = __atomic_load_n(&inputState, __ATOMIC_ACQUIRE);
    return (state & kInputParts) == kInputParts ? state : 0;
}

bool Ui23InputReady() { return Ui23InputSession() != 0; }

bool Ui23WidgetsIdle() {
    return __atomic_load_n(&pendingWidgets, __ATOMIC_ACQUIRE)==0;
}
void Ui23WidgetQueued() {
    __atomic_add_fetch(&pendingWidgets, 1u, __ATOMIC_RELEASE);
}
Ui23WidgetDelivery::~Ui23WidgetDelivery() {
    __atomic_sub_fetch(&pendingWidgets, 1u, __ATOMIC_RELEASE);
}

void Ui23InputStatus(Ui23InputPart part, bool ready) {
    if (part != UI23_DEVICE && part != UI23_ROUTE && part != UI23_READER) return;
    const uint32_t bit = part;
    // Publish loss and generation together on ARM32, without taking IGDT's
    // mutex on the reader thread. Repeated healthy reports are idempotent.
    uint32_t previous = __atomic_load_n(&inputState, __ATOMIC_ACQUIRE);
    while (bool(previous & bit) != ready) {
        if ((previous & ~kInputParts) == ~kInputParts) return; // exhausted
        const uint32_t next = ready ? previous | bit : (previous & ~bit) + kSessionStep;
        if (__atomic_compare_exchange_n(&inputState, &previous, next, false,
                                        __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
            Ui23InputChanged();
            return;
        }
    }
}

Ui23InputStamp Ui23StampInput() {
    const Ui23Owner& owner = Ui23OriginalOwner();
    const Ui23InputStamp stamp = {
        __atomic_load_n(&inputGeneration, __ATOMIC_ACQUIRE),
        owner.milliseconds(owner.ctx)
    };
    return stamp;
}

bool Ui23SceneOpen(const Ui23Owner& owner, const IgdtSkinTables& t, IgdtRuntime& rt) {
    if (s.rt) return s.rt == &rt && s.tables == &t && s.owner.ctx == owner.ctx;
    if (!owner.canAttach || !owner.milliseconds || !owner.jointGrant || !owner.commit || !owner.retire ||
        !t.screens || t.screen_count <= UI23_OPS_SCREEN ||
        t.screens[UI23_VEHICLE_SCREEN].id != UI23_VEHICLE_SCREEN ||
        t.screens[UI23_OPS_SCREEN].id != UI23_OPS_SCREEN) return false;
    // During startup keep the original task responsible for every pixel
    // and contact. Don't even give the page adapter presentation callbacks
    // until the host confirms readiness. Drain the read-only bus meanwhile.
    if (!owner.canAttach()) {
        if (!s.warming) s.warming = ui23_native_prepare(owner.ctx, owner.milliseconds);
        if (s.warming) (void)ui23_igdt_pump();
        return false;
    }
    const ui23_page_port port = {owner.ctx, owner.milliseconds, Focus, Staging, Publish,
                                 Retire, owner.navigate};
    if (!ui23_igdt_bind(port, t, rt, UI23_VEHICLE_SCREEN)) return false;
    s.warming = false;
    s.owner = owner;
    s.rt = &rt;
    s.tables = &t;
    return true;
}

bool Ui23ScenePrepared() {
    return s.warming || s.rt;
}

uint64_t Ui23RoutedTarget() { return s.target; }

void Ui23SceneClose() {
    if (!s.rt && !s.warming) return;
    ui23_native_stop();
    __atomic_store_n(&onScreen, 0u, __ATOMIC_RELEASE);
    if (s.texture) glDeleteTextures(1, &s.texture);
    if (overlay.texture) glDeleteTextures(1, &overlay.texture);
    overlay.texture = 0;
    DropOverlay();
    ui23_texture_reset();
    s = SceneState();
    Ui23InputChanged();
}

// Milliseconds to the next display tick. The original pages keep theirs.
int Ui23FrameInterval(int original) {
    if (!s.rt || !s.active) return original;
    return ui23_animating() ? 10 : 16;
}

void Ui23CoverVehiclePage() { coverVehicle = true; }

// A popup, a call or parking is on top, or a frame is late. Keep the last
// UI23 image below it. The old page would flash and take time to draw.
static bool CoverVehiclePage() {
    if (!coverVehicle) return false;
    if (s.texture && !ui23_projecting() && Ui23DrawPageTexture(s.texture)) return true;
    const Ui23Owner& owner = Ui23OriginalOwner();
    const uint64_t now = owner.milliseconds(owner.ctx);
    if (!coveredSince) coveredSince = now;
    // Without a first frame there may be no working input either. Give the
    // original page back rather than leave the screen black for good.
    if (!s.texture && now - coveredSince >= kFirstFrameMs) return false;
    IgdtDrawState& state = IgdtCurrentState();
    const IgdtDrawState saved = state;
    state.x = state.y = 0;
    IgdtDrawRect(800, 480, 0xff000000);
    IgdtCurrentState() = saved;
    return true;
}

bool Ui23DrawAssignedPage() {
    if (!s.candidate || !Uncovered() || s.revoked) return CoverVehiclePage();
    coveredSince = 0;
    // CarPlay plays on the plane below. The cleared frame lets it through.
    // Anything the original draws later (reversing, popups) stays on top.
    // The UI23 volume strip is the one thing drawn over the phone.
    if (ui23_projecting()) {
        const int rows = ui23_projection_strip();
        s.submitted = !rows || DrawRows(s.candidate, rows);
    } else s.submitted = Ui23DrawPageTexture(s.candidate);
    return s.submitted;
}

bool Ui23DrawOverlay(uint8_t screen) {
    return coverVehicle && s.rt && overlay.texture && overlay.screen == screen && overlay.rows &&
           DrawRows(overlay.texture, overlay.rows);
}

bool Ui23DrawsParking() { return __atomic_load_n(&parkingDrawn, __ATOMIC_ACQUIRE) != 0; }

bool Ui23TakesVolume() {
    if (!__atomic_load_n(&onScreen, __ATOMIC_ACQUIRE)) return false;
    ui23_volume_key();
    return true;
}

bool Ui23TakesSeats() {
    return __atomic_load_n(&onScreen, __ATOMIC_ACQUIRE) && !ui23_projecting() && ui23_seats_known();
}

void Ui23SceneInvalidate() {
    if (!s.rt) return;
    SetTarget(0);
    s.clearAt = 0;
    s.revoked = true;
    s.rt->dirty = true;
}

bool Ui23RecentVehicle(uint64_t now) {
    return s.clearAt && s.clearInput && s.clearInput == Ui23InputSession() &&
           now >= s.clearAt &&
           now - s.clearAt < (coverVehicle ? kUi23PrimaryPatienceMs : 100);
}

bool Ui23PrimeVehicle(uint64_t now) {
    // Only the display owner calls this with the IGDT lock held and no
    // current offer. Discard an invalidated epoch before reading any data.
    // The render thread still has to drain again and validate at swap.
    if (!now || (!s.warming && !s.rt) || s.ours || s.original || s.target) return false;
    if (s.revoked && s.active) ui23_native_pause();
    if (s.active) return false;
    s.clearInput = Ui23InputSession();
    s.clearAt = s.clearInput && ui23_native_prime() ? now : 0;
    return Ui23RecentVehicle(now);
}

bool Ui23SceneFrame(bool originalContact) {
    if (!s.rt) return false;
    if (s.revoked) {
        ui23_native_pause();
        s.revoked = false;
    }
    s.hostHeld = s.original || originalContact;
    // A drain that straddles reader loss cannot qualify a recovered path.
    s.clearInput = Ui23InputSession();
    // Bus traffic is drained in small batches. Finish it now, within reason,
    // instead of losing a whole display tick for each batch.
    ui23_page_result result = ui23_igdt_pump();
    for (int i = 0; i < 4 && result == UI23_PENDING; ++i) result = ui23_igdt_pump();
    s.clearAt = !s.hostHeld && (result == UI23_HIDDEN || result == UI23_VISIBLE) &&
                ui23_vehicle_status() == UI23_CLEAR ? s.owner.milliseconds(s.owner.ctx) : 0;
    SetTarget(ui23_native_target());
    // During a bounded batch the existing front buffer can stay only if
    // the same page is still authorized, with an unexpired deadline.
    if ((result == UI23_VISIBLE || result == UI23_PENDING) && Valid(s.active, s.deadline)) {
        // An old front buffer kept while draining VMF is not a new launch.
        if (result == UI23_VISIBLE && s.target && s.owner.presented)
            s.owner.presented(s.owner.ctx, s.active);
        // Without a known level the factory strip is the only feedback.
        __atomic_store_n(&onScreen, unsigned(coverVehicle && ui23_volume_state()), __ATOMIC_RELEASE);
        return true;
    }
    if (s.active) ui23_native_pause();
    __atomic_store_n(&onScreen, 0u, __ATOMIC_RELEASE);
    if (coverVehicle) PrepareOverlay();
    return false;
}

// Qt can deliver a complete tap after a different page has taken over.
// Reject it before both the raw and widget paths. A delayed lift may only
// cancel an existing capture. Never apply its coordinates to the new page.
bool Ui23DiscardQueuedInput(const IgdtTouchEvent& ev, const Ui23InputStamp& stamp,
                            IgdtTouchState& ts) {
    const bool stale = stamp.generation != __atomic_load_n(&inputGeneration, __ATOMIC_ACQUIRE);
    if (ev.type == IGDT_TOUCH_PRESS) discardUntilLift = stale;
    if (!stale && !discardUntilLift) return false;
    if (ev.type == IGDT_TOUCH_RELEASE) {
        const IgdtTouchEvent cancel = {-1, -1, IGDT_TOUCH_RELEASE | IGDT_TOUCH_CANCEL_PAGE};
        if (!Ui23SceneInput(cancel, stamp.milliseconds)) Ui23CancelOriginalLift(ts);
        discardUntilLift = false;
    } else {
        discardUntilLift = true;
    }
    return true;
}

bool Ui23SceneInput(const IgdtTouchEvent& ev, uint64_t sampledMs) {
    if (!s.rt) return false;
    const bool up = (ev.type & 0x3fffffffu) == IGDT_TOUCH_RELEASE;
    // A queued press can be the first observer of revoked focus. Keep its
    // original routing decision across Invalidate(), which clears s.target.
    const bool routed = s.target != 0;
    const bool visible = Valid(s.active, s.deadline);
    if (s.active && !visible) Ui23SceneInvalidate();
    if (ev.type == IGDT_TOUCH_PRESS && !s.ours && !s.original) {
        // Retain a cancelled press only through its lift. No coordinates
        // may leak to the native page or a later UI23 grant.
        s.ours = visible || routed;
        s.original = !s.ours;
        s.contactTarget = visible ? s.target : 0;
    }
    const bool consumed = s.ours;
    if (consumed && visible && s.contactTarget && s.contactTarget == s.target) {
        ui23_igdt_post(s.contactTarget, sampledMs, ev.x, ev.y, ev.type);
    } else if (up) {
        // An interrupted capture may only rearm, never click a new page.
        ui23_igdt_post(visible ? s.target : 0, sampledMs, -1, -1, IGDT_TOUCH_RELEASE);
    }
    if (up) {
        s.ours = s.original = false;
        s.contactTarget = 0;
    }
    return consumed;
}

void Ui23CancelOriginalLift(IgdtTouchState& ts) {
    // The host suspended dispatch before the finger lifted. Leave earlier
    // complete gestures alone and discard only the unfinished queue tail.
    // An established capture gets one cancel on its normal dispatch path.
    unsigned keep = 0;
    for (unsigned i = 0; i < ts.count; ++i) {
        const IgdtTouchEvent& ev = ts.queue[(ts.head+i) % IGDT_TOUCH_QUEUE_LEN];
        if ((ev.type & 0xff) == IGDT_TOUCH_RELEASE) keep = i+1;
    }
    ts.count = keep;
    ts.tail = (ts.head+keep) % IGDT_TOUCH_QUEUE_LEN;
    if (!keep && ts.captured) {
        IgdtTouchInvalidateForScreen(ts, IGDT_SCREEN_NONE);
        const IgdtTouchEvent cancel = {-1, -1, IGDT_TOUCH_RELEASE | IGDT_TOUCH_CANCEL_PAGE};
        IgdtTouchEnqueue(ts, cancel);
    }
}
