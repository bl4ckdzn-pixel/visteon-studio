// Owner for a page compiled INTO the public source reconstruction.
// The serial is only an in-process generation for canceling stale input.
// Nothing here authenticates the radio, changes its status or sends a
// credential, a parking command or a control message.
#include "ui23_display.h"
#include "ui23_scene.h"
#include "ui23_commands.h"
#include "host_vmf23.h"
#include <time.h>
#if defined(__linux__) && defined(__arm__)
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace {
struct Session {
    const void* assigned;
    const void* paused;
    uint64_t serial, current, checked, deadline;
    uint32_t inputSession;
    bool launchConsumed, returned;
    bool everShown;         // a frame reached the driver since the last lock or wake
    unsigned launchAttempts;
    int destination;
    uint64_t requested;
    bool awaitingPoll;
    uint8_t wanted;         // screen requested by a key, 0 for none
    uint64_t wantedAt, launchAt;
};
Session state;
bool primaryMenu;
// The power proxy may deliver both notifications between display ticks.
// This one-word mailbox is the only data it shares with the display owner.
enum WakePhase { NoRestart, WaitingForWake, RestartPending };
unsigned wakePhase;
bool Restarting() { return __atomic_load_n(&wakePhase, __ATOMIC_ACQUIRE) != NoRestart; }
// Page manager notifications are serialized. Publish the veto even if
// the display mutex is not yet available during cold startup.
unsigned protectedMask;
const void* protectedInstance[4];
bool ProtectedBusy() { return __sync_fetch_and_or(&protectedMask, 0u) != 0; }
const unsigned kMaxLaunchAttempts = 2;
// The display timer shares its thread with every original page. As the main
// menu, a late tick or bus traffic must not bring the old interface back.
const uint64_t kWantedMs = 5000, kLaunchRetryMs = 1000;
uint64_t PollLimit() { return primaryMenu ? kUi23PrimaryPatienceMs : 100; }
bool HostQuiet() { return primaryMenu || ui23_host_vmf_idle(); }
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
    state.launchConsumed = state.returned = state.everShown = false;
    state.launchAttempts = 0;
}

// Owner callbacks run under the same lock as layer updates. Never acquire
// the page mutex or call back into control tasks while holding it.
uint64_t Current(void*) {
    const uint64_t now = Clock(0);
    if (!now || Restarting() || ProtectedBusy() || !state.current || !state.assigned || !state.checked || !HostQuiet() ||
        !state.inputSession || state.inputSession != Ui23InputSession() ||
        now < state.checked || now - state.checked >= PollLimit() ||
        (state.deadline && now >= state.deadline) ||
        !Ui23DisplayAllowed() || !Ui23SingleLayer(UI23_VEHICLE_SCREEN)) return 0;
    return state.current;
}

bool Commit(void*, uint64_t id, uint64_t until, bool (*swap)()) {
    if (!id || Current(0) != id || Clock(0) >= until) return false;
    state.deadline = until;
    return swap();
}

void Presented(void*, uint64_t id) {
    // A page assignment or an offered epoch alone does not mean that the
    // driver saw the first frame and had a target for the first touch.
    if (id && state.current == id && state.deadline) state.launchConsumed = state.everShown = true;
}

void Retire(void*, uint64_t id) {
    if (state.current != id) return;
    // Focus can be revoked by the renderer or VMF before the next display
    // tick. End this epoch only. A new grant needs a full foreground poll
    // and a fresh vehicle sample, even when the page instance is unchanged.
    state.current = state.checked = state.deadline = 0;
}

void Navigate(void*, ui23_destination to) {
    if (primaryMenu || !state.assigned) return;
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

uint64_t Ui23Clock() { return Clock(0); }

void Ui23SelectPrimary() {
    ui23_use_primary_menu();
    Ui23CoverVehiclePage();
    primaryMenu = true;
}

bool Ui23PrimaryDestination(int screen) {
    return primaryMenu && screen==UI23_VEHICLE_SCREEN;
}

bool Ui23SelectLiveSource(const void* page, uint8_t screen) {
    const ui23_destination dest=Ui23LocalDestination(screen);
    if (!primaryMenu || dest==UI23_RETURN) return false;
    Guard guard;
    if (!guard.held || !page || page!=state.assigned || !state.launchConsumed ||
        !state.deadline || !Ui23InputIdle() || !Ui23RecentVehicle(Clock(0))) return false;
    const uint64_t grant=Current(0), target=Ui23RoutedTarget();
    if (!grant || !target || target!=ui23_native_target() ||
        !ui23_select_source(grant,target,dest)) return false;
    // Never deliver a queued touch to a newly selected source before it paints.
    if (!ui23_native_target()) Ui23InputChanged();
    return true;
}

bool Ui23RequestSource(uint8_t screen) {
    if (!primaryMenu || Ui23LocalDestination(screen)==UI23_RETURN) return false;
    Guard guard;
    if (!guard.held) return false;
    // The page requested by the startup sequence is not a key press.
    // launchConsumed is not enough here: it is cleared whenever an original
    // page passes by, also the one that this very key opened.
    if (!state.everShown) return true;
    state.wanted = screen;
    state.wantedAt = Clock(0);
    return true;
}

const Ui23Owner& Ui23OriginalOwner() {
    static const Ui23Owner owner = {&state, Clock, Current, Commit, Retire, Navigate,
                                    Ui23DisplayAllowed, HostLockedUnderGuard, Presented,
                                    Ui23ReadOverlay};
    return owner;
}

void Ui23HostLocked() {
    Guard guard;
    if (guard.held) HostLockedUnderGuard();
}

void Ui23LauncherWake(uint8_t wake, bool wasRunning) {
    // VPowerProxy handles group 110 / event 200 on the control thread.
    // Do not call into the scene, page manager or touch handler from it.
    if (wake == 1 && wasRunning) {
        __atomic_store_n(&wakePhase, WaitingForWake, __ATOMIC_RELEASE);
        Ui23InputChanged();
    } else if (wake == 2) {
        unsigned idle = WaitingForWake;
        __atomic_compare_exchange_n(&wakePhase, &idle, RestartPending, false,
                                    __ATOMIC_RELEASE, __ATOMIC_RELAXED);
    }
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

void Ui23VehicleStart(const void* page, bool active) {
    Guard guard;
    if (!guard.held || !page) return;
    Withdraw();
    // An existing parking layer can cover the very first Start.
    state.assigned = active ? page : 0;
    state.paused = active ? 0 : page;
    state.returned = false;
}

void Ui23VehiclePause(const void* page) {
    Guard guard;
    if (!guard.held || !page || state.assigned != page) return;
    Withdraw();
    state.assigned = 0;
    state.paused = page;
}

void Ui23VehicleResume(const void* page, bool active) {
    Guard guard;
    if (!guard.held || !active || !page || state.paused != page) return;
    // Re-check foreground and drain VMF after the cover is gone. The old
    // gesture, destination and grant are gone, but Back is still in effect.
    Withdraw();
    Ui23SceneInvalidate();
    state.paused = 0;
    state.assigned = page;
}

void Ui23VehiclePage(const void* page, bool active) {
    if (active) {
        Ui23VehicleStart(page, true);
        return;
    }
    Guard guard;
    if (!guard.held || !page || (state.assigned != page && state.paused != page)) return;
    Withdraw();
    state.assigned = state.paused = 0;
    state.returned = false;
}

namespace {
bool LaunchBase(int screen) {
    if (screen == 0xf9 || screen == 0x52) return true;
    return primaryMenu && screen != UI23_VEHICLE_SCREEN && screen >= 0 && screen < 255 &&
           Ui23LocalDestination(uint8_t(screen)) != UI23_RETURN;
}
// Bounded attempts. The main menu then keeps trying once per second.
bool CanLaunch(uint64_t now) {
    return state.launchAttempts < kMaxLaunchAttempts ||
           (primaryMenu && now - state.launchAt >= kLaunchRetryMs);
}
void DeliverWanted(uint64_t now) {
    if (!state.wanted) return;
    if (now - state.wantedAt >= kWantedMs) { state.wanted = 0; return; }
    // Nothing of UI23 is on screen yet: choose the page before its first
    // frame, so that the menu or the last page does not appear in between.
    if (!ui23_native_target()) {
        if (ui23_prepare_source(Ui23LocalDestination(state.wanted))) state.wanted = 0;
        return;
    }
    const uint64_t grant = Current(0), target = Ui23RoutedTarget();
    if (!grant || !target || !Ui23InputIdle() || target != ui23_native_target() ||
        !ui23_select_source(grant, target, Ui23LocalDestination(state.wanted))) return;
    state.wanted = 0;
    if (!ui23_native_target()) Ui23InputChanged();
}
}

bool Ui23CommitNavigation(int screen, int dest) {
    Guard guard;
    if (!guard.held || Restarting() || !Ui23WidgetsIdle() || !state.inputSession || state.inputSession != Ui23InputSession() ||
        ProtectedBusy() || !HostQuiet() || !Ui23DisplayAllowed() || !Ui23RecentVehicle(Clock(0)) ||
        screen < 0 || screen >= 255 || !Ui23SingleLayer(uint8_t(screen))) return false;
    if (dest == UI23_VEHICLE_SCREEN) {
        if (state.launchConsumed || !CanLaunch(Clock(0)) || !Ui23InputIdle() ||
            !LaunchBase(screen)) return false;
        state.launchAt = Clock(0);
        // The request and the first frame can fail independently. Only
        // Presented consumes startup. Keep both attempts bounded.
        ++state.launchAttempts;
    }
    return true;
}

int Ui23DisplayPoll(const void* page, int screen, bool permitted) {
    Guard guard;
    if (!guard.held) return -1;
    const uint64_t now = Clock(0);
    const uint32_t input = Ui23InputSession();
    if (!now || !input || ProtectedBusy() || !page || !permitted || !HostQuiet() || !Ui23DisplayAllowed() ||
        screen < 0 || screen >= 255 || !Ui23SingleLayer(uint8_t(screen))) {
        state.launchAttempts = 0;
        Withdraw();
        return -1;
    }
    if (Restarting()) {
        Withdraw();
        unsigned pending = RestartPending;
        if (Ui23InputIdle() && __atomic_compare_exchange_n(&wakePhase, &pending, NoRestart,
                                                            false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
            // The foreground checks above have passed after the wake.
            // Retire the pre-sleep evidence. The next presentation still
            // needs a new vehicle drain, grant and independent input check.
            Ui23SceneInvalidate();
            state.returned = state.launchConsumed = state.everShown = false;
            state.launchAttempts = 0;
        }
        return -1;
    }
    if ((state.current && !Current(0)) || (state.destination && state.inputSession != input)) {
        Withdraw();
        return -1;
    }
    state.inputSession = input;
    if (screen != UI23_VEHICLE_SCREEN) {
        Withdraw();
        if (!LaunchBase(screen)) return -1;
        if (primaryMenu && Ui23InputIdle() && !Ui23RecentVehicle(now) &&
            !Ui23PrimeVehicle(now)) return -1;
        // Returning to Radio or Media after a successful presentation
        // starts one new attempt cycle. A rejected request cannot reset it.
        if (primaryMenu && state.launchConsumed) {
            state.launchConsumed = false;
            state.launchAttempts = 0;
            state.launchAt = 0;
        }
        // Allow one retry if the page factory drops a request. Stop
        // until eligibility changes, even if the timer continues to run.
        if (!state.launchConsumed && CanLaunch(now) &&
            Ui23InputIdle() && Ui23RecentVehicle(now)) {
            return UI23_VEHICLE_SCREEN;
        }
        return -1;
    }
    if (state.assigned != page) {
        Withdraw();
        return -1;
    }
    if (!state.current && !Ui23WidgetsIdle()) return -1;
    if (!state.launchConsumed && !Ui23InputIdle()) return -1;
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
        if (primaryMenu && Ui23InputIdle() && !Ui23RecentVehicle(now)) {
            if (!Ui23PrimeVehicle(now) || !HostQuiet() ||
                state.inputSession != Ui23InputSession() || ProtectedBusy() || Restarting() ||
                !Ui23DisplayAllowed() || !Ui23SingleLayer(UI23_VEHICLE_SCREEN)) return -1;
        }
        if (!Ui23RecentVehicle(now) || state.serial == ~uint64_t(0)) return -1;
        state.current = ++state.serial;
    }
    state.checked = now;
    DeliverWanted(now);
    return -1;
}
