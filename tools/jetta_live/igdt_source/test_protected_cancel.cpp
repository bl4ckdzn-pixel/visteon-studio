// Host-only test of the protected window veto in ui23_owner.cpp. Four of the
// protected screens have no page factory in the public source, so the only
// end of such a request is the host's own explicit close.
#include "ui23_display.h"
#include "ui23_scene.h"
#include "host_vmf23.h"
#include <assert.h>
#include <stdio.h>

static bool allowed=true;
bool Ui23LockDisplay() { return true; }
void Ui23UnlockDisplay() {}
bool Ui23DisplayAllowed() { return allowed; }
bool Ui23InputIdle() { return true; }
bool Ui23SingleLayer(uint8_t) { return true; }
bool Ui23RecentVehicle(uint64_t) { return true; }
void Ui23SceneInvalidate() {}
extern "C" int ui23_host_vmf_idle(void) { return 1; }
ui23_vehicle_state ui23_vehicle_status() { return UI23_CLEAR; }

// The startup request is offered only while no protected window holds a veto.
static bool offered() {
    return Ui23DisplayPoll(&allowed, 0xf9, true) == UI23_VEHICLE_SCREEN;
}

int main() {
    const uint8_t screens[]={0xe8,0xd9,0xda,0xdb};
    char page;
    for (unsigned i=0; i<sizeof screens; ++i) {
        const uint8_t sid=screens[i];
        Ui23HostLocked();
        assert(offered());

        // Requested, never built, then explicitly closed by the host.
        Ui23ProtectedWindow(sid,0);
        assert(!offered());
        Ui23ProtectedCancelled(sid);
        assert(offered());

        // A built window needs the removal of that same instance.
        Ui23ProtectedWindow(sid,0);
        Ui23ProtectedWindow(sid,&page);
        Ui23ProtectedCancelled(sid);
        assert(!offered());
        Ui23ProtectedRemoved(sid,&page);
        assert(offered());
    }
    // One close never releases a different protected window.
    Ui23ProtectedWindow(0xe8,0);
    Ui23ProtectedWindow(0xd9,0);
    Ui23ProtectedCancelled(0xd9);
    Ui23ProtectedCancelled(0x0a);
    assert(!offered());
    // Closing the window is not an unlock: the host state still decides.
    allowed=false;
    Ui23ProtectedCancelled(0xe8);
    assert(!offered());
    allowed=true;
    assert(offered());
    puts("OK: explicit close ends the veto of a protected window that was never built");
    return 0;
}
