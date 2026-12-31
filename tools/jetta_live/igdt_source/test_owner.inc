// Real ui23_owner.cpp, VDisplayTask's source tick, IGDT queue, runtime,
// renderer and swap. Host-only doubles for service observations, page
// lifecycle, VMF transport, Qt scheduling and a flat-color OEM skin.
#include "ui23_display.h"
#include "host_vmf23.h"
#include "control_logic/subsystem/bap/vbap_com_if.h"
#include <unistd.h>

namespace {
void parkingCases() {
    CarStatus car = {};
    memset(car.opsDist, 0xff, sizeof car.opsDist);
    memset(car.opsStat, 0xff, sizeof car.opsStat);
    assert(Ui23ParkingClear(car));
    car.opsSensorCount[0] = car.opsSensorCount[1] = 4;
    assert(Ui23ParkingClear(car));
    for (unsigned i = 0; i < 4; ++i) {
        const uint8_t saved = car.opsSensorCount[i];
        car.opsSensorCount[i] = 1;
        assert(!Ui23ParkingClear(car));
        car.opsSensorCount[i] = saved;
    }
    for (unsigned i = 0; i < 8; ++i) {
        car.opsDist[i] = 0;
        assert(!Ui23ParkingClear(car));
        car.opsDist[i] = 254;
        assert(!Ui23ParkingClear(car));
        car.opsDist[i] = 255;
        car.opsStat[i] = 0x0d;
        assert(!Ui23ParkingClear(car));
        car.opsStat[i] = 0x0f;
        assert(!Ui23ParkingClear(car));
        car.opsStat[i] = 0;
        assert(Ui23ParkingClear(car));
    }
    car.opsPopupActive = true;
    assert(!Ui23ParkingClear(car));
    car.opsPopupActive = false;
    for (unsigned mode = 1; mode <= 5; ++mode) {
        car.opsPopupMode = mode;
        assert(!Ui23ParkingClear(car));
    }
    puts("OK: BAP parking veto covers both four-sensor banks and popup transitions");
}
struct Page {
    bool active;
    bool IsActive() const { return active; }
};
struct Services {
    bool run;
    CarStatus car;
    unsigned untilProximity;
    uint8_t powerState;
    unsigned untilStandby;
    uint8_t startup;
    uint8_t GetStartupState() const { return startup; }
    int GetHmiRunFlag() const { return run; }
    uint8_t GetPowerState() {
        if (untilStandby && --untilStandby == 0) powerState = 2;
        return powerState;
    }
    CarStatus GetCarStatus() {
        if (untilProximity && --untilProximity == 0) car.opsDist[7] = 10;
        return car;
    }
};
struct Pages {
    Page base, other;
    bool ops, wrong;
    unsigned untilReplacement;
    unsigned requests;
    int screen;
    int GetBaseScreen() const { return screen; }
    int GetCurrentScreen() const { return ops ? UI23_OPS_SCREEN : screen; }
    bool IsScreenCovered(uint8_t) const { return ops; }
    bool IsPopupAboveTop() const { return ops; }
    uint8_t closing;
    bool IsScreenShown(uint8_t sid) const { return (sid == UI23_OPS_SCREEN && ops) || sid == closing; }
    Page* FindPage(uint8_t sid) {
        if (untilReplacement && --untilReplacement == 0) wrong = true;
        return sid == screen ? (wrong ? &other : &base) : 0;
    }
    void ShowPage(uint8_t sid) {
        assert(!ops && (((!requests || requests==3 || requests==4 || requests==5) && sid==UI23_VEHICLE_SCREEN) ||
                        ((requests==1 || requests==2) && sid==0xf9)));
        if (sid == 0xf9) Ui23VehiclePage(&base,false);
        ++requests;
        screen = sid;
        hmi_wrapper_igdt_show_screen(sid);
    }
};
Services service;
Pages pages;
unsigned callbacks[3];
unsigned cancelledLifts;
void Receive(uint32_t tag, const IgdtTouchEvent& ev, void*) {
    if (ev.type & IGDT_TOUCH_CANCEL_PAGE) {
        assert((ev.type & 0xff)==IGDT_TOUCH_RELEASE && ev.x==-1 && ev.y==-1);
        ++cancelledLifts;
    }
#ifdef UI23_TEST_LS_SCENE
    assert(tag == 0x40100af6);
    ++callbacks[2];
#else
    assert(tag==1 || tag==2);
    ++callbacks[tag];
#endif
}
void tick() {
#ifdef UI23_TEST_SOURCE_VMF
    // In this fixture the gear stays in drive throughout. Refresh the
    // two periodic samples independently of the latched OPS reports.
    // Their real expiry is exercised separately in test_surface23.c.
    if (sendingGear) reverseClearReports();
#endif
    Ui23DisplayTick(&pages,VDisplayProxy::Instance(),&service,&service);
    hmi_wrapper_igdt_show();
}
void touch(int raw) { hmi_wrapper_igdt_touch_event(310,300,raw); }
void standby() {
    tick();
    assert(!ui23_native_target() && pages.requests==0);
}
void ops(bool show) {
    pages.ops=service.car.opsPopupActive=show;
    pages.base.active=!show;
    if (show) Ui23VehiclePause(&pages.base);
    else Ui23VehicleResume(&pages.base,pages.base.active);
    if (show) hmi_wrapper_igdt_show_screen(UI23_OPS_SCREEN);
    else hmi_wrapper_igdt_remove_page(UI23_OPS_SCREEN,0);
}
}
#ifdef UI23_TEST_LS_SCENE
#include "test_ls_scene.inc"
#else
static int OwnerCases() {
#ifdef UI23_TEST_SOURCE_VMF
    attachHostBus();
#endif
    parkingCases();
    service.car.opsSensorCount[0]=service.car.opsSensorCount[1]=4;
    memset(service.car.opsDist,0xff,sizeof service.car.opsDist);
    gl_fb_shim_test_reset();
    hmi_wrapper_igdt_init();
    startTestInput();
    hmi_wrapper_igdt_set_touch_callback(Receive,0);
    pages.screen=0xf9;
    pages.base.active=pages.other.active=service.run=true;
    service.powerState=3;
    service.startup=2;
    VDisplayProxy* display = VDisplayProxy::Instance();
    hmi_wrapper_igdt_show_screen(0xf9);
    vehicle();
    standby(); standby(); // unknown
    display->lock=1; standby();
    display->lock=0;
    service.car.opsPopupMode=1; standby();
    service.car.opsPopupMode=0; service.car.opsPopupActive=true; standby();
    service.car.opsPopupActive=false;
    service.car.opsDist[0]=1; standby();
    service.car.opsDist[0]=255; service.car.opsStat[4]=0x0d; standby();
    service.car.opsStat[4]=0; display->off=true; standby();
    display->off=false; service.run=false; standby();
    service.run=true; display->popup=0; standby();
    display->popup=VDisplayProxy::kPopPageCount;
    hmi_wrapper_igdt_set_touch_permit(false); standby();
    hmi_wrapper_igdt_set_touch_permit(true);
    const Ui23InputPart parts[] = {UI23_DEVICE, UI23_ROUTE, UI23_READER};
    for (unsigned i=0; i<3; ++i) {
        Ui23InputStatus(parts[i],false);
        standby(); standby();
        assert(!Ui23InputReady());
        Ui23InputStatus(parts[i],true);
        assert(Ui23InputReady());
    }
    puts("OK: launch waited for the configured device, Qt route and running touch reader");
    hmi_wrapper_igdt_show(); // provide a clear vehicle sample before polling
    assert(Ui23RecentVehicle(Ui23OriginalOwner().milliseconds(Ui23OriginalOwner().ctx)));
    service.startup=0; standby();
    service.startup=1; standby();
    service.startup=2;
    const uint8_t protectedWindows[] = {0xe8,0xd9,0xda,0xdb};
    for (unsigned i=0; i<sizeof protectedWindows; ++i) {
        pages.closing=protectedWindows[i];
        standby();
    }
    pages.closing=0;
    puts("OK: persisted clear status did not open UI23 before startup and window removal");
    // The proxy can retain its old run flag in standby. A rejected screen
    // insertion must never consume the once-per-session startup attempt.
    for(unsigned mode=0;mode<256;++mode)
        assert(Ui23RunMode(uint8_t(mode)) == (mode==3 || mode==6 || mode==12));
    service.powerState=7; standby();
    service.powerState=6; service.untilStandby=2; standby();
    assert(service.powerState==2 && !service.untilStandby);
    service.powerState=12;
    report(12,1,&service.powerState,1);
    hmi_wrapper_igdt_show();
    assert(ui23_vehicle_status()==UI23_CLEAR && !ui23_native_target());
    puts("OK: stale HMI run flag and standby during startup preserved the pending request");
    // An alert arriving between the poll and dispatch must delay startup,
    // not consume its only chance. It takes a fresh complete poll to retry.
    service.untilProximity=2; standby();
    assert(!service.untilProximity);
    service.car.opsDist[7]=255;
    tick(); tick();
    assert(pages.requests==1 && !ui23_native_target());
    Ui23VehiclePage(&pages.base,true);
    pages.wrong=true; tick();
    assert(!ui23_native_target());
    pages.wrong=false;
    const Ui23Owner& owner=Ui23OriginalOwner();
    const uint64_t started=owner.milliseconds(owner.ctx);
    tick();
    // A cold software-rendered frame can outlive the 100 ms grant. In
    // that case require revocation and a fresh poll on the same page.
    if (!ui23_native_target() && owner.milliseconds(owner.ctx)-started>=100) {
        assert(!owner.jointGrant(owner.ctx) && pages.requests==1);
        assert(ui23_host_vmf_idle() && ui23_vehicle_status()==UI23_CLEAR);
        tick();
        assert(ui23_native_target() && pages.requests==1);
        puts("OK: expired cold frame rejected, first touch armed on fresh poll");
    }
    const uint64_t old = ui23_native_target();
    assert(old && pages.requests==1);
    puts("OK: source owner required confirmed unlock, clear telemetry, focus and explicit page assignment");
    touch(3); tick();
    assert(!callbacks[1]);
    // The rear bank detects an obstacle between the two samples, before
    // either the popup or the independent vehicle stream has changed.
    service.untilProximity=2; tick();
    assert(!service.untilProximity && !ui23_native_target() && !callbacks[1]);
    service.car.opsDist[7]=255;
    ops(true); tick();
    assert(!ui23_native_target() && gl_fb_shim_test_backbuf()[240*800+400]==0xff00ff00u);
    touch(5); tick();
    assert(!callbacks[2]);
    touch(3); touch(5); tick();
    assert(callbacks[2]==2 && !callbacks[1]);
    ops(false); tick(); tick();
    assert(ui23_native_target() && ui23_native_target()!=old && pages.requests==1);
    puts("OK: OPS received only its own press and release, resume issued a new target");
    const uint64_t beforeReadError=ui23_native_target();
    Ui23InputStatus(UI23_READER,false);
    assert(!owner.jointGrant(owner.ctx));
    hmi_wrapper_igdt_show();
    assert(!ui23_native_target());
    Ui23InputStatus(UI23_READER,true);
    assert(!owner.jointGrant(owner.ctx));
    for (int i=0; i<5 && !ui23_native_target(); ++i) tick();
    assert(ui23_native_target() && ui23_native_target()!=beforeReadError && pages.requests==1);
    puts("OK: reader failure retired the display and touch target until a fresh poll");
    for (unsigned i=0; i<3; ++i) {
        const uint64_t target=ui23_native_target();
        const uint32_t session=Ui23InputSession();
        const Ui23InputStamp delayed=Ui23StampInput();
        Ui23InputStatus(parts[i],true);
        assert(session && session==Ui23InputSession() && target && target==ui23_native_target());
        // A complete Radio tap is already in IGDT's FIFO. Another one is
        // queued in Qt. No poll or repaint observes the failed interval.
        hmi_wrapper_igdt_touch_event(100,125,3);
        hmi_wrapper_igdt_touch_event(100,125,5);
        Ui23InputStatus(parts[i],false);
        Ui23InputStatus(parts[i],true);
        assert(Ui23InputReady() && session!=Ui23InputSession());
        assert(!owner.jointGrant(owner.ctx) && !Ui23RecentVehicle(owner.milliseconds(owner.ctx)));
        assert(!Ui23CommitNavigation(UI23_VEHICLE_SCREEN,0xf9));
        assert(!ui23_native_target());
        reverseClearReports();
        for (int j=0; j<5 && !ui23_native_target(); ++j) tick();
        assert(ui23_native_target() && ui23_native_target()!=target);
        Ui23DispatchTouch(100,125,3,delayed);
        Ui23DispatchTouch(100,125,5,delayed);
        tick(); tick(); tick();
        assert(ui23_native_target() && pages.requests==1 && !callbacks[1]);
    }
    puts("OK: transient device, route and reader losses retired the grant and both queued taps");
    // The owner can suspend presentation between the Qt sample and its
    // dispatch, before either display loop observes the transition. Never
    // reinterpret that press as one targeting the underlying native page.
    const Ui23InputStamp beforeSleep=Ui23StampInput();
    const uint64_t retiringTarget=Ui23RoutedTarget();
    assert(retiringTarget);
    display->off=true;
    Ui23DispatchTouch(310,300,3,beforeSleep);
    hmi_wrapper_igdt_show();
    assert(!Ui23RoutedTarget() && !callbacks[1]);
    display->off=false;
    touch(4); touch(5);
    for(int i=0; i<5 && !ui23_native_target(); ++i) tick();
    assert(ui23_native_target() && ui23_native_target()!=retiringTarget);
    assert(pages.requests==1 && !callbacks[1]);
    puts("OK: a press losing focus during Qt dispatch never reached the underlying page");
    const uint64_t beforeWindow=ui23_native_target();
    Page dialogA={true}, dialogB={true};
    for (unsigned i=0; i<sizeof protectedWindows; ++i) {
        const uint8_t sid=protectedWindows[i];
        Ui23ProtectedWindow(sid,0);
        assert(!ui23_native_target());
        Ui23ProtectedRemoved(sid,0);
        Ui23ProtectedRemoved(sid,&dialogA);
        tick(); tick();
        assert(!ui23_native_target() && !Ui23CommitNavigation(UI23_VEHICLE_SCREEN,0xf9));
        Ui23ProtectedWindow(sid,&dialogA);
        Ui23ProtectedWindow(sid,&dialogB);
        Ui23ProtectedRemoved(sid,&dialogA);
        tick(); tick();
        assert(!ui23_native_target());
    }
    for (unsigned i=0; i<sizeof protectedWindows; ++i) {
        assert(!ui23_native_target());
        Ui23ProtectedRemoved(protectedWindows[i],&dialogB);
        assert(!ui23_native_target());
        tick(); tick();
    }
    for (int i=0; i<5 && !ui23_native_target(); ++i) tick();
    assert(ui23_native_target() && ui23_native_target()!=beforeWindow && pages.requests==1);
    puts("OK: protected window requests wait for matching removals and fresh polls");
#ifdef UI23_TEST_SOURCE_VMF
    // Even a duplicate clear is a pending OPS event until the VMF consumer
    // decodes it. Exercise both arrival windows on the same Vehicle page.
    const uint64_t beforeRefresh=ui23_native_target();
    const uint8_t frontClear[]={1,255,255,255,255};
    const uint8_t rearClear[]={3,255,255,255,255};
    Ui23DisplayTick(&pages,display,&service,&service);
    assert(owner.jointGrant(owner.ctx) && Ui23RoutedTarget()==beforeRefresh);
    report(112,1,frontClear,sizeof frontClear);
    report(112,1,rearClear,sizeof rearClear);
    assert(!ui23_host_vmf_idle() && !owner.jointGrant(owner.ctx));
    hmi_wrapper_igdt_show();
    assert(ui23_host_vmf_idle() && ui23_vehicle_status()==UI23_CLEAR);
    assert(!Ui23RoutedTarget() && !ui23_native_target());
    for (int i=0; i<3; ++i) {
        report(112,1,frontClear,sizeof frontClear);
        report(112,1,rearClear,sizeof rearClear);
        assert(!ui23_host_vmf_idle());
        tick();
        assert(ui23_host_vmf_idle() && ui23_vehicle_status()==UI23_CLEAR);
        assert(!Ui23RoutedTarget() && !ui23_native_target());
    }
    tick();
    assert(ui23_native_target() && ui23_native_target()!=beforeRefresh);
    assert(Ui23RoutedTarget()==ui23_native_target() && pages.requests==1 && !callbacks[1]);
    puts("OK: duplicate clear OPS reports held focus until a fresh poll after drain");

    // A priority report may already be waiting in the application router
    // while the current page and the visual parking overlay are unchanged.
    const uint64_t live=ui23_native_target();
    hmi_wrapper_igdt_touch_event(100,125,3); tick();
    const uint8_t obstacle[]={3,255,255,20,255};
    const uint8_t depart[]={3,255,255,255,255};
    report(112,1,obstacle,sizeof obstacle);
    assert(!ui23_host_vmf_idle() && !ui23_native_target());
    hmi_wrapper_igdt_touch_event(100,125,5); tick();
    assert(ui23_vehicle_status()==UI23_PARKING && !ui23_native_target());
    assert(pages.requests==1 && !callbacks[1]);
    report(112,1,depart,sizeof depart);
    const uint64_t clearedAt=owner.milliseconds(owner.ctx);
    tick();
    assert(ui23_host_vmf_idle() && ui23_vehicle_status()==UI23_CLEAR);
    assert(!ui23_native_target() && !Ui23RoutedTarget());
    tick(); tick();
    if (!ui23_native_target()) {
        fprintf(stderr,"OPS return at %llu ms: grant=%llu route=%llu status=%d idle=%d\n",
                (unsigned long long)(owner.milliseconds(owner.ctx)-clearedAt),
                (unsigned long long)owner.jointGrant(owner.ctx),
                (unsigned long long)Ui23RoutedTarget(),int(ui23_vehicle_status()),ui23_host_vmf_idle());
    }
    assert(ui23_host_vmf_idle() && ui23_native_target() && ui23_native_target()!=live);
    assert(pages.requests==1 && !callbacks[1]);
    puts("OK: an undrained rear sensor event vetoed touch before the popup");

    // A slow repaint just after clearance can miss the entire grant. Make
    // that pause explicit rather than depending on the speed of the host.
    const uint64_t prior=ui23_native_target();
    const uint64_t priorGrant=owner.jointGrant(owner.ctx);
    report(112,1,obstacle,sizeof obstacle);
    tick();
    assert(ui23_vehicle_status()==UI23_PARKING && !ui23_native_target());
    report(112,1,depart,sizeof depart);
    tick();
    assert(ui23_host_vmf_idle() && ui23_vehicle_status()==UI23_CLEAR && !ui23_native_target());
    Ui23DisplayTick(&pages,display,&service,&service);
    const uint64_t missed=owner.jointGrant(owner.ctx);
    assert(priorGrant && missed>priorGrant && !Ui23RoutedTarget());
    assert(!usleep(120000));
    assert(!owner.jointGrant(owner.ctx));
    hmi_wrapper_igdt_show();
    assert(!Ui23RoutedTarget() && !ui23_native_target());
    tick(); tick();
    const uint64_t resumed=ui23_native_target();
    assert(owner.jointGrant(owner.ctx)>missed);
    assert(resumed && resumed!=prior && Ui23RoutedTarget()==resumed);
    assert(pages.requests==1 && !callbacks[1]);
    puts("OK: delayed OPS return discarded the expired grant and resumed on a fresh poll");
#endif
    hmi_wrapper_igdt_touch_event(100,125,3); tick();
    hmi_wrapper_igdt_touch_event(100,125,5); tick();
    tick(); tick(); tick();
    assert(pages.requests==2 && pages.screen==0xf9 && !ui23_native_target());
    assert(!callbacks[1]);
    puts("OK: menu handed radio back to the manager once without repeating startup");
    pages.screen=UI23_VEHICLE_SCREEN;
    hmi_wrapper_igdt_show_screen(UI23_VEHICLE_SCREEN);
    Ui23VehiclePage(&pages.base,true);
    tick(); tick();
    assert(ui23_native_target());
    // A page can be replaced under the same screen id during a renewal.
    pages.untilReplacement=3; tick();
    assert(pages.wrong && !ui23_native_target());
    pages.wrong=false;
    tick(); tick();
    assert(ui23_native_target());
    service.untilStandby=2; tick();
    assert(service.powerState==2 && !ui23_native_target());
    service.powerState=3; tick(); tick();
    assert(ui23_native_target() && pages.requests==2);
    const uint64_t beforeSuspend = ui23_native_target();
    hmi_wrapper_igdt_set_touch_permit(false);
    hmi_wrapper_igdt_show(); // renderer retires the grant before the timer
    assert(!ui23_native_target());
    tick();
    assert(!ui23_native_target());
    hmi_wrapper_igdt_set_touch_permit(true);
    tick(); tick();
    const uint64_t afterSuspend = ui23_native_target();
    assert(afterSuspend && afterSuspend!=beforeSuspend && pages.requests==2);
    display->lock=1;
    hmi_wrapper_igdt_show(); // no display timer tick before the render
    assert(!ui23_native_target() && gl_fb_shim_test_backbuf()[240*800+400]==0xff404040u);
    hmi_wrapper_igdt_set_touch_permit(false);
    display->lock=0;
    tick(); tick();
    assert(!ui23_native_target());
    hmi_wrapper_igdt_set_touch_permit(true);
    tick(); tick();
    assert(ui23_native_target() && ui23_native_target()!=afterSuspend && pages.requests==2);
    puts("OK: touch and lock suspension renewed the same page only after both permissions returned");
    // The upper-right return is intentional. Do not reopen the layer
    // just because the backing page and telemetry are still available.
    hmi_wrapper_igdt_touch_event(750,20,3); tick();
    hmi_wrapper_igdt_touch_event(750,20,5); tick();
    assert(!ui23_native_target());
    vehicle();
    tick(); tick(); tick();
    assert(!ui23_native_target() && pages.requests==2 && !callbacks[1]);
    // Closing ParkPilot resumes the same native page. Back must survive it.
    ops(true); tick();
    assert(!ui23_native_target());
    ops(false); tick(); tick(); tick();
    assert(!ui23_native_target() && pages.requests==2 && !callbacks[1]);
    // A real Stop ends even a paused instance. A delayed Resume must not
    // reactivate it, nor may a Start under a cover offer the screen early.
    Ui23VehiclePause(&pages.base);
    Ui23VehiclePage(&pages.base,false);
    Ui23VehicleResume(&pages.base,true);
    tick(); tick();
    assert(!ui23_native_target());
    Ui23VehicleStart(&pages.base,false);
    Ui23VehicleResume(&pages.other,true);
    Ui23VehicleResume(&pages.base,false);
    tick(); tick();
    assert(!ui23_native_target());
    Ui23VehicleResume(&pages.base,true);
    tick(); tick();
    assert(ui23_native_target() && pages.requests==2);
    puts("OK: manual return survived OPS, only a new active instance resumed UI23");

    // A contact on the native page can start after the foreground poll,
    // before the GL thread has published its first frame. Do not draw over
    // an OEM gesture even on the same, already assigned Vehicle instance.
    const uint64_t beforeContact=ui23_native_target();
    display->off=true;
    hmi_wrapper_igdt_show();
    assert(!ui23_native_target());
    display->off=false;
    Ui23DisplayTick(&pages,display,&service,&service);
    touch(3);
    hmi_wrapper_igdt_show();
    tick();
    assert(callbacks[1]==1 && !ui23_native_target());
    assert(gl_fb_shim_test_backbuf()[240*800+400]==0xff404040u);
    touch(5);
    Ui23DisplayTick(&pages,display,&service,&service);
    assert(callbacks[1]==1 && !ui23_native_target());
    hmi_wrapper_igdt_show();
    tick(); tick();
    assert(callbacks[1]==2 && ui23_native_target() && ui23_native_target()!=beforeContact);
    puts("OK: OEM press between poll and repaint held the original vehicle page through lift");

    // The suspension may split a captured contact or precede its first
    // dispatch. Only an existing capture gets a coordinate-free cancel.
    for (unsigned captured=0; captured<2; ++captured) {
        const unsigned previous=callbacks[1];
        display->off=true;
        hmi_wrapper_igdt_show();
        touch(3);
        if (captured) hmi_wrapper_igdt_show();
        assert(!ui23_native_target() && callbacks[1]==previous+captured);
        hmi_wrapper_igdt_set_touch_permit(false);
        touch(5);
        hmi_wrapper_igdt_show();
        assert(!ui23_native_target() && cancelledLifts==captured);
        assert(callbacks[1]==previous+2*captured);
        display->off=false;
        hmi_wrapper_igdt_set_touch_permit(true);
        tick(); tick();
        assert(ui23_native_target() && pages.requests==2);
    }
    puts("OK: suspended OEM lift cancelled the capture once without delivering a queued press");

    // First new gesture must reach UI23, with no second tap to rearm it.
    hmi_wrapper_igdt_touch_event(750,20,3); tick();
    hmi_wrapper_igdt_touch_event(750,20,5); tick();
    assert(!ui23_native_target() && callbacks[1]==4);
    display->lock=0xff;
    hmi_wrapper_igdt_show();
    display->lock=0;
    tick(); tick();
    assert(!ui23_native_target()); // unknown is not a new lock cycle
    display->lock=1;
    hmi_wrapper_igdt_show(); // only the renderer sees this host transition
    touch(3);
    hmi_wrapper_igdt_show();
    display->lock=0;
    tick(); tick();
    assert(!ui23_native_target() && callbacks[1]==5);
    touch(5); tick(); tick();
    assert(ui23_native_target() && callbacks[1]==6 && pages.requests==2);
    puts("OK: render-only host lock rearmed Vehicle after the original contact ended");

    hmi_wrapper_igdt_touch_event(100,125,3); tick();
    hmi_wrapper_igdt_touch_event(100,125,5); tick();
    // Simulate the long native scene redraw measured on the ARM guest.
    // The old observation has expired. Only a new drain permits navigation.
    assert(!usleep(120000));
    tick();
    assert(pages.requests==2 && !ui23_native_target());
    tick();
    assert(pages.requests==3 && pages.screen==0xf9 && !ui23_native_target());
    display->lock=0xff;
    hmi_wrapper_igdt_show();
    display->lock=0;
    tick(); tick();
    assert(pages.requests==3 && pages.screen==0xf9 && !ui23_native_target());
    display->lock=1;
    hmi_wrapper_igdt_show(); // no timer tick, no UI23 page to retire
    assert(pages.requests==3 && !ui23_native_target());
    display->lock=0;
    vehicle();
    tick(); tick();
    assert(pages.requests==4 && pages.screen==UI23_VEHICLE_SCREEN && !ui23_native_target());
    Ui23VehiclePage(&pages.base,true);
    tick(); tick();
    assert(pages.requests==4 && ui23_native_target());
    puts("OK: render-only host lock rearmed exactly one request from the native radio");
    hmi_wrapper_igdt_touch_event(100,125,3); tick();
    hmi_wrapper_igdt_touch_event(100,125,5); tick();
    assert(!usleep(120000));
    tick();
    service.car.opsPopupActive=true;
    tick();
    service.car.opsPopupActive=false;
    tick(); tick();
    assert(!ui23_native_target() && pages.requests==4 && pages.screen==UI23_VEHICLE_SCREEN);
    puts("OK: slow handoff waits for a new poll and cancels navigation on parking");
    Ui23VehiclePage(&pages.base,false);
    tick();
    assert(!ui23_native_target());

    // A new authorized cycle starts in Radio. The native host replaces
    // Vehicle after assigning focus, before the first swap. The first
    // interruption still permits one new request, the second stops here.
    display->lock=1;
    hmi_wrapper_igdt_show();
    pages.screen=0xf9;
    hmi_wrapper_igdt_show_screen(0xf9);
    display->lock=0;
    vehicle();
    hmi_wrapper_igdt_show();
    for (unsigned attempt=1; attempt<=2; ++attempt) {
        tick();
        assert(pages.requests==4+attempt && pages.screen==UI23_VEHICLE_SCREEN);
        Ui23VehiclePage(&pages.base,true);
        hmi_wrapper_igdt_show();
        Ui23DisplayTick(&pages,display,&service,&service);
        assert(owner.jointGrant(owner.ctx) && !Ui23RoutedTarget());
        Ui23VehiclePage(&pages.base,false);
        pages.screen=0xf9;
        hmi_wrapper_igdt_show_screen(0xf9);
        hmi_wrapper_igdt_show();
        assert(!owner.jointGrant(owner.ctx) && !Ui23RoutedTarget());
    }
    tick(); tick();
    assert(pages.requests==6 && pages.screen==0xf9 && !ui23_native_target());
    puts("OK: pre-swap page replacement allowed exactly one retry without routing touch");
    IgdtGlTerm();
    assert(!test.online);
    puts("OK: lock veto restored the source page without waiting for the display timer");
    return 0;
}

#endif
#ifdef __arm__
#include <sys/wait.h>
extern int checkLsParkTouch();
static int runOwnerAndTouch() {
    const int status = OwnerCases();
    return status ? status : checkLsParkTouch();
}
int main() {
    setvbuf(stdout, 0, _IONBF, 0);
    if (getpid() != 1) return runOwnerAndTouch();
    const pid_t child = fork();
    if (!child) _exit(runOwnerAndTouch());
    int status = 0;
    bool ok = child > 0 && waitpid(child, &status, 0) == child &&
              WIFEXITED(status) && WEXITSTATUS(status) == 0;
    const char* ids[] = {"f9", "52", "0a", "direct", "primary", "authorized"};
    for (unsigned i=0; ok && i<sizeof(ids)/sizeof(ids[0]); ++i) {
        const pid_t scenario = fork();
        if (!scenario) {
            if (chdir("/opt") != 0) _exit(126);
            execl("/stack", "stack", ids[i], (char*)0);
            _exit(127);
        }
        ok = scenario > 0 && waitpid(scenario, &status, 0) == scenario &&
             WIFEXITED(status) && WEXITSTATUS(status) == 0;
    }
    puts(ok ? "PASS IGDT ARM" : "FAIL IGDT ARM");
    for (;;) pause();
}
#else
int main() { return OwnerCases(); }
#endif
