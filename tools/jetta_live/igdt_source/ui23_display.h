// In-process interface of the public source build only.
#ifndef JETTA_UI23_DISPLAY_H
#define JETTA_UI23_DISPLAY_H
#include <stdint.h>
#include "power23.h"
#include "igdt23.h"
#include "../surface23.h"

// Lifecycle notifications originate solely from VCarEntryMain. An opaque
// identity prevents a late Stop or Resume from touching its successor.
// A temporary cover preserves the user's choice of the native page.
void Ui23VehicleStart(const void* page, bool active);
void Ui23VehiclePause(const void* page);
void Ui23VehicleResume(const void* page, bool active);
void Ui23VehiclePage(const void* page, bool active);
void Ui23HostLocked();
// Notification from the host's power proxy. A full sleep/wake sequence
// can rearm launch intent but can never grant display or input.
void Ui23LauncherWake(uint8_t wake, bool wasRunning);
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
bool Ui23LockDisplay();
void Ui23UnlockDisplay();
bool Ui23DisplayAllowed(); // called only with the IGDT lock held
// Any thread. True when UI23 is on screen and shows the volume itself.
bool Ui23TakesVolume();
// The same for the seat heater, while the car reports both seats.
bool Ui23TakesSeats();
// Any thread. True while the ParkPilot page shows the UI23 picture.
bool Ui23DrawsParking();
// Same lock. False while locked, switched off or in diagnosis.
bool Ui23ReadOverlay(void*, ui23_parking* parking);
bool Ui23InputIdle(); // first assignment only, under the same lock
bool Ui23SingleLayer(uint8_t screen);
int Ui23DisplayPoll(const void* page, int screen, bool permitted);
bool Ui23CommitNavigation(int screen, int dest);
bool Ui23PrimaryDestination(int screen);
bool Ui23SelectLiveSource(const void* page, uint8_t screen);
// Keep a key press until the UI23 page can show its destination. Primary
// menu only. A later request replaces it and an old one expires.
bool Ui23RequestSource(uint8_t screen);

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
    // As the main menu, UI23 yields to the parking page itself, checked
    // above. A sensor that still reports an obstacle, or a layout with
    // rear sensors only, must not strand the driver on the old interface.
    if (Ui23PrimaryDestination(UI23_VEHICLE_SCREEN)) return true;
    return Ui23ParkingClear(bap->GetCarStatus());
}

template<class Page> bool Ui23ActivePage(Page* page, const void* identity) {
    return page && page == identity && page->IsActive();
}

// ShowPage and ForceShowPage requests with a matching UI23 view. Hardware
// keys use the second one. None of
// these screen IDs occurs in VDisplayProxy's kPopPageScreen. UI23_RETURN
// here means leave the original dispatch untouched, including calls.
inline ui23_destination Ui23LocalDestination(uint8_t screen) {
    switch (screen) {
    case 0xf9: return UI23_RADIO;
    case 0x52: return UI23_MEDIA;
    case 0xee: return UI23_SYSTEM;
    case 0xe6: return UI23_SOUND;
    case 0xf6: return UI23_BALANCE;
    case 0x0a: return UI23_CAR;
    case 0x63: return UI23_PHONE;
    case UI23_CLIMATE_SCREEN: return UI23_CABIN;
    case 0x02: // App-Connect menu
    case 0x04: // App-Connect without a device
        return UI23_CONNECT;
    default: return UI23_RETURN;
    }
}

template<class Manager, class Display, class Power, class Bap>
bool Ui23RouteSource(Manager* pages, Display* display, Power* power, Bap* bap,
                     uint8_t requested, void (Display::*confirm)(uint8_t,uint8_t),
                     bool force=false) {
    const uint8_t sid=UI23_VEHICLE_SCREEN;
    if (!confirm || Ui23LocalDestination(requested)==UI23_RETURN ||
        !Ui23PrimaryDestination(sid)) return false;
    // While locked, or with a lock window still up, the original pages and
    // their order are untouched. Only an explicit unlocked state counts.
    if (display->GetSafeCodeLockState()!=0) return false;
    for (unsigned id=0xd9; id<=0xdb; ++id) if (pages->IsScreenShown(uint8_t(id))) return false;
    if (pages->IsScreenShown(0xe8)) return false;
    const int base=pages->GetBaseScreen();
    if (base==sid && Ui23Foreground(pages,display,power,bap,base)) {
        const void* identity=pages->FindPage(sid);
        if (Ui23ActivePage(pages->FindPage(sid),identity) &&
            Ui23SelectLiveSource(identity,requested)) {
            // Reconcile the logical source only if its notification still
            // matches. A competing transition keeps ownership of the display.
            if (Ui23Foreground(pages,display,power,bap,base) &&
                Ui23ActivePage(pages->FindPage(sid),identity))
                (display->*confirm)(requested,sid);
            return true;
        }
    }
    if (!Ui23RequestSource(requested)) return false;
    // Same request the original page would have made, for the UI23 screen.
    // It removes the pages above and keeps popups, calls and parking on top.
    if (force ? pages->GetCurrentScreen()!=sid || base!=sid : base!=sid) {
        if (force) pages->ForceShowPage(sid);
        else pages->ShowPage(sid);
    }
    (display->*confirm)(requested,sid);
    return true;
}

// Ui23RouteSource for every request. The climate page also carries a request of
// the climate unit: with the radio asleep or the screen off the factory page
// wakes the light and closes by itself, so there it keeps the job. Once UI23
// has it the request is over, or the next one would be taken for a repeat.
template<class Manager, class Display, class Power, class Bap>
bool Ui23Route(Manager* pages, Display* display, Power* power, Bap* bap,
               uint8_t requested, void (Display::*confirm)(uint8_t,uint8_t), bool force=false) {
    const bool climate = requested == UI23_CLIMATE_SCREEN;
    if (climate && (power->GetPowerState() == 7 || display->ScreenOffEnabled())) return false;
    if (!Ui23RouteSource(pages, display, power, bap, requested, confirm, force)) return false;
    if (climate) bap->SetClimatePopupShown(false);
    return true;
}

template<class Manager, class Display, class Power, class Bap>
void Ui23DisplayTick(Manager* pages, Display* display, Power* power, Bap* bap,
                     void (Display::*confirm)(uint8_t,uint8_t) = 0) {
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
    if (dest < 0) return;
    const uint8_t requested = uint8_t(dest);
    pages->ShowPage(requested);
    // ShowPage can reject, defer or immediately cover the request. Only
    // acknowledge an actual switch to the exact foreground screen.
    if (!confirm || !Ui23Foreground(pages, display, power, bap, dest)) return;
    const void* shown = pages->FindPage(requested);
    if (!Ui23ActivePage(pages->FindPage(requested), shown)) return;
    (display->*confirm)(sid, requested);
    // Complete the ordinary foreground checks on the new, active page
    // before IGDT paints its factory widgets. Never reuse the old sample.
    if (Ui23PrimaryDestination(requested) &&
        Ui23Foreground(pages, display, power, bap, dest) &&
        Ui23ActivePage(pages->FindPage(requested), shown)) {
        Ui23DisplayPoll(shown, dest, true);
        if (!Ui23ActivePage(pages->FindPage(requested), shown) ||
            !Ui23Foreground(pages, display, power, bap, dest))
            Ui23DisplayPoll(0, -1, false);
    }
}
#endif
