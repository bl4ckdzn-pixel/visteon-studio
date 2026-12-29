// Source integration for the reconstructed IGDT renderer, never an overlay
// process. The OEM owner serializes scene and display transitions with us.
#include "ui23_scene.h"
#include "display/igdt/igdt_scene.h"

extern "C" {
unsigned glGetError();
void glGetIntegerv(unsigned, int*);
void glGenTextures(int, unsigned*);
void glBindTexture(unsigned, unsigned);
void glTexParameteri(unsigned, unsigned, int);
void glTexImage2D(unsigned, int, int, int, int, int, unsigned, unsigned, const void*);
void glDeleteTextures(int, const unsigned*);
}

namespace {
struct SceneState {
    Ui23Owner owner;
    const IgdtSkinTables* tables;
    IgdtRuntime* rt;
    unsigned texture, candidate;
    uint64_t active, deadline, target, contactTarget, clearAt;
    bool submitted, hostHeld, ours, original, revoked, swapped, warming;
};
SceneState s;
// One writer under the display lock. The touch thread only reads this
// generation, never GL, the current page or a 64-bit target on ARM32.
uint32_t inputGeneration;
uint32_t inputParts;
bool discardUntilLift;

void SetTarget(uint64_t target) {
    if (s.target == target) return;
    s.target = target;
    Ui23InputChanged();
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

bool Ui23InputReady() {
    return __atomic_load_n(&inputParts, __ATOMIC_ACQUIRE) ==
           (UI23_DEVICE | UI23_ROUTE | UI23_READER);
}

void Ui23InputStatus(Ui23InputPart part, bool ready) {
    const uint32_t bit = part;
    const uint32_t previous = ready
        ? __atomic_fetch_or(&inputParts, bit, __ATOMIC_ACQ_REL)
        : __atomic_fetch_and(&inputParts, ~bit, __ATOMIC_ACQ_REL);
    if (bool(previous & bit) != ready) Ui23InputChanged();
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

void Ui23SceneClose() {
    if (!s.rt && !s.warming) return;
    ui23_native_stop();
    if (s.texture) glDeleteTextures(1, &s.texture);
    s = SceneState();
    Ui23InputChanged();
}

bool Ui23DrawAssignedPage() {
    if (!s.candidate || !Uncovered() || s.revoked) return false;
    s.submitted = Ui23DrawPageTexture(s.candidate);
    return s.submitted;
}

void Ui23SceneInvalidate() {
    if (!s.rt) return;
    SetTarget(0);
    s.clearAt = 0;
    s.revoked = true;
    s.rt->dirty = true;
}

bool Ui23RecentVehicle(uint64_t now) {
    return s.clearAt && now >= s.clearAt && now - s.clearAt < 100;
}

bool Ui23SceneFrame(bool originalContact) {
    if (!s.rt) return false;
    if (s.revoked) {
        ui23_native_pause();
        s.revoked = false;
    }
    s.hostHeld = s.original || originalContact;
    const ui23_page_result result = ui23_igdt_pump();
    s.clearAt = !s.hostHeld && (result == UI23_HIDDEN || result == UI23_VISIBLE) &&
                ui23_vehicle_status() == UI23_CLEAR ? s.owner.milliseconds(s.owner.ctx) : 0;
    SetTarget(ui23_native_target());
    // During a bounded batch the existing front buffer can stay only if
    // the same page is still authorized, with an unexpired deadline.
    if ((result == UI23_VISIBLE || result == UI23_PENDING) && Valid(s.active, s.deadline))
        return true;
    if (s.active) ui23_native_pause();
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
    const bool visible = Valid(s.active, s.deadline);
    if (s.active && !visible) Ui23SceneInvalidate();
    if (ev.type == IGDT_TOUCH_PRESS && !s.ours && !s.original) {
        s.ours = visible;
        s.original = !visible;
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
