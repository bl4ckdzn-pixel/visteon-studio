// Owner for a page compiled INTO the public source reconstruction.
// The serial is only an in-process generation for canceling stale input.
// Nothing here authenticates the radio, changes its status or sends a
// credential, a parking command or a control message.
#include "ui23_display.h"
#include "ui23_scene.h"
#include "host_vmf23.h"
#include <time.h>
#if defined(__linux__) && defined(__arm__)
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace {
struct Session {
    const void* assigned;
    uint64_t serial, current, checked, deadline;
    bool launchConsumed, returned;
    unsigned launchAttempts;
    int destination;
    uint64_t requested;
    bool awaitingPoll;
};
Session state;
// Page manager notifications are serialized. Publish the veto even if
// the display mutex is not yet available during cold startup.
unsigned protectedMask;
const void* protectedInstance[4];
bool ProtectedBusy() { return __sync_fetch_and_or(&protectedMask, 0u) != 0; }
const unsigned kMaxLaunchAttempts = 2;
class Guard {
public:
    const bool held;
    Guard() : held(Ui23LockDisplay()) {}
    ~Guard() { if (held) Ui23UnlockDisplay(); }
private:
    Guard(const Guard&);
    Guard& operator=(const Guard&);
};

uint64_t Clock(void*) {
#if defined(__linux__) && defined(__arm__)
    // The 5532 base uses the ARM EABI time32 kernel layout. A modern
    // cross-toolchain's timespec can be time64, even for a 32-bit target.
    struct { int32_t sec, nsec; } t = {0, 0};
    if (syscall(SYS_clock_gettime, CLOCK_MONOTONIC, &t) ||
        t.sec < 0 || t.nsec < 0 || t.nsec >= 1000000000) return 0;
    return uint64_t(t.sec)*1000 + unsigned(t.nsec)/1000000;
#else
    timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) || ts.tv_sec < 0) return 0;
    return uint64_t(ts.tv_sec)*1000 + unsigned(ts.tv_nsec)/1000000;
#endif
}

void Withdraw() {
    if (state.current) Ui23SceneInvalidate();
    state.current = state.checked = state.deadline = 0;
    state.destination = 0;
    state.requested = 0;
    state.awaitingPoll = false;
}

// The display timer and the renderer may observe different intervals.
// Re-arm only on an explicit host lock, never on a transient interruption.
void HostLockedUnderGuard() {
    Withdraw();
    state.launchConsumed = state.returned = false;
    state.launchAttempts = 0;
}

// Owner callbacks run under the same lock as layer updates. Never acquire
// the page mutex or call back into control tasks while holding it.
uint64_t Current(void*) {
    const uint64_t now = Clock(0);
    if (!now || ProtectedBusy() || !state.current || !state.assigned || !state.checked || !ui23_host_vmf_idle() ||
        now < state.checked || now - state.checked >= 100 ||
        (state.deadline && now >= state.deadline) ||
        !Ui23DisplayAllowed() || !Ui23SingleLayer(UI23_VEHICLE_SCREEN)) return 0;
    return state.current;
}

bool Commit(void*, uint64_t id, uint64_t until, bool (*swap)()) {
    if (!id || Current(0) != id || Clock(0) >= until) return false;
    state.deadline = until;
    return swap();
}

void Retire(void*, uint64_t id) {
    if (state.current != id) return;
    // Focus can be revoked by the renderer or VMF before the next display
    // tick. End this epoch only. A new grant needs a full foreground poll
    // and a fresh vehicle sample, even when the page instance is unchanged.
    state.current = state.checked = state.deadline = 0;
}

void Navigate(void*, ui23_destination to) {
    if (!state.assigned) return;
    // Only an explicit user handoff keeps the native page in front until
    // the next lifecycle transition. handoff23 releases the grant first.
    state.returned = true;
    state.requested = Clock(0);
    state.awaitingPoll = false;
    switch (to) {
    case UI23_RETURN: state.destination = 0; break;
    case UI23_RADIO: state.destination = 0xf9; break;
    case UI23_MEDIA: state.destination = 0x52; break;
    case UI23_PHONE: state.destination = 0x63; break;
    case UI23_SOUND: state.destination = 0xe6; break;
    case UI23_SYSTEM: state.destination = 0xee; break;
    default: state.destination = 0; break; // no connected App-Connect view in this revision
    }
}
}

const Ui23Owner& Ui23OriginalOwner() {
    static const Ui23Owner owner = {&state, Clock, Current, Commit, Retire, Navigate,
                                    Ui23DisplayAllowed, HostLockedUnderGuard};
    return owner;
}

void Ui23HostLocked() {
    Guard guard;
    if (guard.held) HostLockedUnderGuard();
}

void Ui23ProtectedWindow(uint8_t screen, const void* instance) {
    const int i = Ui23ProtectedIndex(screen);
    if (i < 0) return;
    __sync_fetch_and_or(&protectedMask, 1u << i);
    protectedInstance[i] = instance;
    Guard guard;
    if (!guard.held) return;
    Withdraw();
    Ui23SceneInvalidate();
}

void Ui23ProtectedRemoved(uint8_t screen, const void* instance) {
    const int i = Ui23ProtectedIndex(screen);
    if (i < 0 || !instance || instance != protectedInstance[i]) return;
    Guard guard;
    if (!guard.held) return;
    Withdraw();
    Ui23SceneInvalidate();
    protectedInstance[i] = 0;
    // Removal only ends this veto. It cannot change the OEM lock state
    // or grant the display without a new foreground and vehicle check.
    __sync_fetch_and_and(&protectedMask, ~(1u << i));
}

void Ui23ProtectedCancelled(uint8_t screen) {
    const int i = Ui23ProtectedIndex(screen);
    if (i < 0) return;
    Guard guard;
    // A recorded instance means the window exists. Only its removal counts.
    if (!guard.held || protectedInstance[i]) return;
    Withdraw();
    Ui23SceneInvalidate();
    __sync_fetch_and_and(&protectedMask, ~(1u << i));
}

void Ui23VehiclePage(const void* page, bool active) {
    Guard guard;
    if (!guard.held || !page || (!active && state.assigned != page)) return;
    Withdraw();
    state.assigned = active ? page : 0;
    state.returned = false;
}

bool Ui23CommitNavigation(int screen, int dest) {
    Guard guard;
    if (!guard.held || ProtectedBusy() || !ui23_host_vmf_idle() || !Ui23DisplayAllowed() || !Ui23RecentVehicle(Clock(0)) ||
        screen < 0 || screen >= 255 || !Ui23SingleLayer(uint8_t(screen))) return false;
    if (dest == UI23_VEHICLE_SCREEN) {
        if (state.launchConsumed || state.launchAttempts >= kMaxLaunchAttempts || !Ui23InputIdle() ||
            (screen != 0xf9 && screen != 0x52)) return false;
        // ShowPage has no return value. A request is not a confirmed
        // assignment. Consume startup only when the actual page is active.
        ++state.launchAttempts;
    }
    return true;
}

int Ui23DisplayPoll(const void* page, int screen, bool permitted) {
    Guard guard;
    if (!guard.held) return -1;
    const uint64_t now = Clock(0);
    if (!now || ProtectedBusy() || !page || !permitted || !ui23_host_vmf_idle() || !Ui23DisplayAllowed() ||
        screen < 0 || screen >= 255 || !Ui23SingleLayer(uint8_t(screen))) {
        state.launchAttempts = 0;
        Withdraw();
        return -1;
    }
    if (state.current && !Current(0)) {
        Withdraw();
        return -1;
    }
    if (screen != UI23_VEHICLE_SCREEN) {
        Withdraw();
        // Allow one retry if the page factory drops a request. Stop
        // until eligibility changes, even if the timer continues to run.
        if (!state.launchConsumed && state.launchAttempts < kMaxLaunchAttempts &&
            Ui23InputIdle() && (screen == 0xf9 || screen == 0x52) &&
            Ui23RecentVehicle(now)) {
            return UI23_VEHICLE_SCREEN;
        }
        return -1;
    }
    if (state.assigned != page) {
        Withdraw();
        return -1;
    }
    if (!state.launchConsumed) {
        if (!Ui23InputIdle()) return -1;
        state.launchConsumed = true;
    }
    if (state.destination) {
        // The first native repaint after handoff may take longer than the
        // local 100 ms poll lifetime. Allow one more drain on the exact same
        // page, without reusing the old reading or replaying the gesture.
        if (!state.requested || now < state.requested || now - state.requested >= 500 ||
            !Ui23InputIdle() || ui23_vehicle_status()!=UI23_CLEAR) {
            Withdraw();
            return -1;
        }
        if (!Ui23RecentVehicle(now)) {
            if (state.awaitingPoll) Withdraw();
            else state.awaitingPoll = true;
            return -1;
        }
        const int dest = state.destination;
        state.destination = 0;
        return dest;
    }
    if (state.returned) return -1;
    if (!state.current) {
        if (!Ui23RecentVehicle(now) || state.serial == ~uint64_t(0)) return -1;
        state.current = ++state.serial;
    }
    state.checked = now;
    return -1;
}
