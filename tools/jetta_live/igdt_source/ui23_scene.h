#ifndef JETTA_UI23_SCENE_H
#define JETTA_UI23_SCENE_H

#include "igdt23.h"
#include "ui23_sample.h"

// The integrator must supply these from the display owner, in-process.
// They run under the existing IGDT lock and must not acquire page locks.
// The grant must be revoked independently of the refresh task on loss
// of authorization, screen sleep, priority overlays or touch ownership.
// No grant can be inferred from a window ID, reports or time since boot.
// How long the main menu tolerates a late poll before it lets go.
const uint64_t kUi23PrimaryPatienceMs = 2000;
struct Ui23Owner {
    void* ctx;
    uint64_t (*milliseconds)(void*);
    uint64_t (*jointGrant)(void*);
    // Under the owner's focus lock, recheck the epoch and expiry, arm its
    // independent timeout, then call the supplied swap synchronously once.
    bool (*commit)(void*,uint64_t,uint64_t,bool (*swap)());
    void (*retire)(void*,uint64_t);
    ui23_request navigate;
    // Permission to attach the host's callbacks, not a grant to present.
    bool (*canAttach)();
    // Optional notification for an explicit host lock observed at repaint.
    // The wrapper already holds the IGDT lock, even on a native page.
    void (*hostLocked)();
    // Optional acknowledgement after a successful swap and touch routing
    // for the same live grant. It must never create or renew a grant.
    void (*presented)(void*,uint64_t);
    // Optional. False keeps the factory picture, for example while the unit
    // is locked. Fills the ParkPilot readings when asked for them.
    bool (*overlay)(void*,ui23_parking*);
};
const Ui23Owner& Ui23OriginalOwner();
// Select the main menu once, before the control and display tasks start.
// This sets navigation policy only. The display owner still grants focus.
void Ui23SelectPrimary();

// The original vehicle page is never drawn under UI23 as the main menu.
// The anti-theft pages keep their original drawing, text and input.
void Ui23CoverVehiclePage();

// Atomic snapshot of the device, Qt route and reader. Zero means unavailable.
// A recovered input path never reuses the previous display grant.
uint32_t Ui23InputSession();

// All calls serialized by the IGDT runtime lock. Input, Invalidate and
// the dormant VMF poll need no GL context. Runtime and tables outlive the scene.
bool Ui23PrimeVehicle(uint64_t now);
bool Ui23SceneOpen(const Ui23Owner&,const IgdtSkinTables&,IgdtRuntime&);
bool Ui23ScenePrepared();
// Snapshot under the display lock, for observation only. Never a grant.
uint64_t Ui23RoutedTarget();
int Ui23FrameInterval(int original);
void Ui23SceneClose();
bool Ui23SceneFrame(bool originalContact);
bool Ui23RecentVehicle(uint64_t now);
bool Ui23SceneInput(const IgdtTouchEvent&, uint64_t sampledMs);
bool Ui23DiscardQueuedInput(const IgdtTouchEvent&, const Ui23InputStamp&, IgdtTouchState&);
void Ui23CancelOriginalLift(IgdtTouchState&);
void Ui23SceneInvalidate();

// Called only inside the corresponding layer pass.
bool Ui23DrawAssignedPage();
// Factory ParkPilot and volume pages with a UI23 picture. Their touch areas,
// commands and lifetime do not change. False draws the factory nodes.
bool Ui23DrawOverlay(uint8_t screen);
bool Ui23DrawPageTexture(unsigned texture);
bool Ui23SwapChecked();
#endif
