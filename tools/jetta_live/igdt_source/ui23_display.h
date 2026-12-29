// In-process interface of the public source build only.
#ifndef JETTA_UI23_DISPLAY_H
#define JETTA_UI23_DISPLAY_H
#include <stdint.h>
#include "power23.h"

// Lifecycle notifications originate solely from VCarEntryMain. An opaque
// identity prevents a late Stop of a replaced page from retiring its successor.
void Ui23VehiclePage(const void* page, bool active);
void Ui23HostLocked();
// A native request can precede both creation of a page and a lock update.
// The absence of a factory is never a reason to return ownership to UI23.
inline int Ui23ProtectedIndex(uint8_t screen) {
    switch (screen) {
    case 0xe8: return 0;
    case 0xd9: return 1;
    case 0xda: return 2;
    case 0xdb: return 3;
    default: return -1;
    }
}
void Ui23ProtectedWindow(uint8_t screen, const void* instance);
void Ui23ProtectedRemoved(uint8_t screen, const void* instance);
// The host explicitly closed a protected window that was never built. It
// ends only that veto: a built window still needs its matching removal.
void Ui23ProtectedCancelled(uint8_t screen);
bool Ui23LockDisplay();
void Ui23UnlockDisplay();
bool Ui23DisplayAllowed(); // called only with the IGDT lock held
bool Ui23InputIdle(); // first assignment only, under the same lock
bool Ui23SingleLayer(uint8_t screen);
int Ui23DisplayPoll(const void* page, int screen, bool permitted);
bool Ui23CommitNavigation(int screen, int dest);

// VBAPProxy::GetCarStatus takes a single snapshot under its status lock.
// A distance or sensor warning can precede the popup acknowledgement.
// This is an independent veto only. VMF still has to observe both banks.
template<class Status> bool Ui23ParkingClear(const Status& car) {
    if (car.opsPopupActive || car.opsPopupMode != 0) return false;
    const uint8_t* count = car.opsSensorCount;
    // Zeroes are the proxy's initial layout. Reject any advertised layout
    // other than the front and rear four-sensor banks handled by UI23.
    if (count[2] || count[3] ||
        ((count[0] || count[1]) && (count[0] != 4 || count[1] != 4))) return false;
    for (unsigned i = 0; i < 8; ++i) {
        if (car.opsDist[i] != 0xff) return false;
        // The initial unreported status in VBAPProxy is 0xff.
        if (car.opsStat[i] != 0 && car.opsStat[i] != 0xff) return false;
    }
    return true;
}

// Runs on VDisplayTask, never on the GL thread. The checks against the
// display and page manager are independent of the VMF priority veto.
// IsPopupStackClear() is a placeholder in b9f86a66, so do not rely on it.
inline bool Ui23RunMode(uint8_t powerState) {
    // VPowerProxy::HandleModeChange can leave m_hmi_run set when switching
    // to standby or user-off. Only its three IsRunMode states can start a
    // session. A one-minute or phone wake alone is not a normal startup.
    return running_mode(powerState);
}

template<class Manager, class Display, class Power, class Bap>
bool Ui23Foreground(Manager* pages, Display* display, Power* power, Bap* bap, int screen) {
    // A persisted status can arrive before startup finishes. It cannot
    // establish readiness, and the last protected window can still be
    // in the stack while the service is reporting an unlocked state.
    if (screen < 0 || screen >= 255 || power->GetStartupState() != 2 || !power->GetHmiRunFlag() ||
        !Ui23RunMode(power->GetPowerState()) ||
        display->GetSafeCodeLockState() != 0 || display->ScreenOffEnabled() ||
        display->GetTopPopPage() != Display::kPopPageCount ||
        pages->GetBaseScreen() != screen || pages->GetCurrentScreen() != screen ||
        pages->IsPopupAboveTop() || pages->IsScreenCovered(uint8_t(screen)) ||
        pages->IsScreenShown(0x1a) || pages->IsScreenShown(0xe8) ||
        pages->IsScreenShown(0xd9) || pages->IsScreenShown(0xda) ||
        pages->IsScreenShown(0xdb)) return false;
    return Ui23ParkingClear(bap->GetCarStatus());
}

template<class Page> bool Ui23ActivePage(Page* page, const void* identity) {
    return page && page == identity && page->IsActive();
}

template<class Manager, class Display, class Power, class Bap>
void Ui23DisplayTick(Manager* pages, Display* display, Power* power, Bap* bap) {
    // An explicit relock ends this launch cycle. A temporary loss of
    // telemetry, standby or the parking overlay never restarts the app.
    if (display->GetSafeCodeLockState() == 1) {
        Ui23HostLocked();
        return;
    }
    const int screen = pages->GetBaseScreen();
    if (!Ui23Foreground(pages, display, power, bap, screen)) {
        Ui23DisplayPoll(0, -1, false);
        return;
    }
    const uint8_t sid = uint8_t(screen);
    const void* identity = pages->FindPage(sid);
    const int dest = Ui23DisplayPoll(identity, screen, Ui23ActivePage(pages->FindPage(sid), identity));
    // Revalidate at dispatch. Never force a page, close another layer or
    // keep a delayed request across an incoming call or parking session.
    // A poll can renew focus even without a navigation request. Recheck
    // the same page identity, foreground and parking state in both paths.
    if (!Ui23ActivePage(pages->FindPage(sid), identity) ||
        !Ui23Foreground(pages, display, power, bap, screen) ||
        (dest >= 0 && !Ui23CommitNavigation(screen, dest))) {
        Ui23DisplayPoll(0, -1, false);
        return;
    }
    if (dest >= 0) pages->ShowPage(uint8_t(dest));
}
#endif
