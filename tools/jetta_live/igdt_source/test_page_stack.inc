// Host and ARM test of the prepared source's actual display timer, page
// insert/remove/dispatch and lifecycle methods. No stock HMI is executed.
// Qt scheduling, services, the page factory and widgets are test doubles.
#include "ui23_display.h"
#include "ui23_park_touch.h"
#include "ui23_passive.h"
#include "control_logic/input/input_decoders.h"
#include "control_logic/subsystem/bap/vbap_com_if.h"
#include "service/osal/osal_api.h"

namespace StackProbe {
enum { kScrCarOps=UI23_OPS_SCREEN, kScrTuner=0xf9, kNoScreen=255,
       kScrUnsupportedPopup=0x26, kLayerCount=IGDT_LAYER_COUNT, kHeadlineTicks=20 };
struct QMutexLocker { explicit QMutexLocker(const int*) {} };
struct VDisplayProxy : Ui23TestService<VDisplayProxy> {
    enum { kPopPageCount = ::VDisplayProxy::kPopPageCount };
    unsigned GetSafeCodeLockState() const { return ::VDisplayProxy::Instance()->lock; }
    unsigned GetTopPopPage() const { return ::VDisplayProxy::Instance()->popup; }
    bool ScreenOffEnabled() const { return ::VDisplayProxy::Instance()->off; }
    bool IsPopupScreen(int id) const { return id==kScrCarOps; }
    int GetCarViewType() const { return 0; }
    void UpdateBacklight() {}
    void ClearBacklightTimer() {}
};
struct VPowerProxy : Ui23TestService<VPowerProxy> {
    uint8_t powerMode;
    VPowerProxy() : powerMode(3) {}
    uint8_t GetStartupState() const { return 2; }
    int GetPowerState() const { return powerMode; }
    bool GetHmiRunFlag() const { return true; }
    bool GetRemoteWakeFlag() const { return false; }
    bool GetPhoneWakeFlag() const { return false; }
    bool IsHMIOn() const { return true; }
};
struct VBAPProxy : Ui23TestService<VBAPProxy> {
    CarStatus car;
    CarStatus GetCarStatus() const { return car; }
    void SetSavedTrip(int) {}
};
struct ComplexControl {
    void OnStop() {}
    void OnPause() {}
};
struct VBasePage : ::VBasePage, ComplexControl {
    unsigned raw, hits;
    int id;
    bool m_active;
    explicit VBasePage(int sid) : raw(0),hits(0),id(sid),m_active(false) {}
    bool IsActive() const { return m_active; }
    void SetActive(bool active) { m_active=active; }
    int GetScreenId() const { return id; }
    void SetScreenId(int sid) { id=sid; }
    void UpdateHeadlineDisplay() {}
    void TouchScreenHandler(int,int,int) { ++raw; }
    bool DispatchIgdtTouch(uint32_t,const IgdtTouchEvent&) { ++hits; return false; }
    virtual void Start();
    virtual void Stop();
    virtual void Pause();
    virtual void Resume();
};
struct VCarOpsPage : VBasePage {
    VCarOpsPage() : VBasePage(kScrCarOps) {}
    void InitData() {}
    void Start();
    void Stop();
};
struct VCarEntryMain : VBasePage {
    struct Timer { void stop() {} } m_refresh_timer;
    struct DropDown { bool IsVisible() const { return false; } void ShowDropDown(bool,int,bool) {} };
    DropDown* m_dropdown_vsuser;
    int m_trip;
    VCarEntryMain() : VBasePage(UI23_VEHICLE_SCREEN),m_dropdown_vsuser(0),m_trip(0) {}
    void init_screen() {}
    void updatekmeorclimatronic() {}
    void updatekmestate() {}
    void hideMiniPlayer() {}
    void updateVsButtons() {}
    void Start();
    void Stop();
    void Pause();
    void Resume();
};
struct VPageManager : Ui23TestService<VPageManager> {
    struct Entry { VBasePage* page; uint8_t scr_id; bool active; };
    Entry m_layers[kLayerCount],m_saved;
    int m_top,m_mutex,m_inserting;
    VBasePage* m_deferred_delete;
    unsigned requests;
    bool reject;
    VPageManager() : m_top(0),m_mutex(0),m_inserting(0),m_deferred_delete(0),requests(0),reject(false) {
        const Entry empty={0,kNoScreen,false};
        for (int i=0;i<kLayerCount;i++) m_layers[i]=empty;
        m_saved=empty;
    }
    ~VPageManager() { delete m_deferred_delete; }
    void ShowPage(uint8_t id) {
        if (Ui23ProtectedIndex(id)>=0) {
            Ui23PageContacts().transition();
            Ui23ProtectedWindow(id,FindPage(id));
            Ui23PassiveShow<VBasePage>(this,id);
            return;
        }
        if (id==UI23_VEHICLE_SCREEN) {
            ++requests;
            if (reject) return;
            (new VCarEntryMain())->Start();
        } else if (id==kScrCarOps) {
            (new VCarOpsPage())->Start();
        } else {
            assert(id==kScrTuner || id==0x52);
            (new VBasePage(id))->Start();
        }
    }
    VBasePage* FindPage(uint8_t) const;
    int FindEntry(uint8_t) const;
    uint8_t GetLayerScreen(uint32_t) const;
    int GetBaseScreen() const;
    int GetCurrentScreen() const;
    bool IsScreenShown(uint8_t) const;
    bool IsPopupAboveTop() const;
    bool IsScreenInStack(uint8_t) const;
    bool IsScreenCovered(uint8_t) const;
    void ShowIgdtScreen(uint8_t);
    bool InsertPage(uint8_t,int,uint8_t,VBasePage*);
    bool RemovePage(uint8_t);
    void ClosePage(uint8_t);
    void RemoveAllPage();
    void OnTouchEvent(int32_t,int32_t,int);
    void OnIgdtTouchEvent(uint32_t,const IgdtTouchEvent&);
    void UpdateHeadline(int);
};
struct VDisplayTask {
    int m_backlight_ticks;
    bool m_wake_touch;
    void OnDisplayTimeOut();
    void OnTouchEvent(VMULTITOUCH_DATA data);
    void ScheduleBacklight(int) {}
};
// Methods copied verbatim at test time from the prepared, pinned source.
#include "stack.inc"

static VDisplayTask task;
static VPageManager* mgr=VPageManager::Instance();
static bool insert(uint8_t sid,int mode,uint8_t layer,::VBasePage* page) {
    return mgr->InsertPage(sid,mode,layer,static_cast<VBasePage*>(page));
}
static bool remove(uint8_t sid) { return mgr->RemovePage(sid); }
static void raw(int32_t x,int32_t y,int type) { mgr->OnTouchEvent(x,y,type); }
static void hit(uint32_t tag,const IgdtTouchEvent& ev,void*) { mgr->OnIgdtTouchEvent(tag,ev); }
static VMULTITOUCH_DATA sample(int state,int x,int y) {
    VMULTITOUCH_DATA data={};
    data.count=1;
    data.x[0]=x;
    data.y[0]=y;
    data.state[0]=state;
    data.ui23Stamp=Ui23StampInput();
    return data;
}
static void contact(int state,int x,int y) {
    task.OnTouchEvent(sample(state,x,y));
}
static void frame() {
#ifdef UI23_TEST_SOURCE_VMF
    // These scenarios park by proximity or button while out of reverse.
    // Once powered, keep sending the periodic gear data on slow ARM hosts.
    if (sendingGear) reverseClearReports();
#endif
    task.OnDisplayTimeOut();
    hmi_wrapper_igdt_show();
}
static void fullQueueBeforeOpsChange(VBasePage* page) {
    const unsigned raw=page->raw, hits=page->hits;
    contact(1,748,32);
    frame();
    assert(page->hits==hits+1);
    // No render between the moves and the physical lift. The OEM widget
    // queue was full at release, but the raw stream must still finish.
    for (unsigned i=0;i<IGDT_TOUCH_QUEUE_LEN;++i) contact(3,748,32);
    contact(2,748,32);
    assert(page->raw==raw+IGDT_TOUCH_QUEUE_LEN+2);
}
static void firstTapAfterOpsChange(VBasePage* page) {
    const unsigned raw=page->raw, hits=page->hits;
    frame();
    assert(Ui23LockDisplay());
    const bool idle=Ui23InputIdle();
    Ui23UnlockDisplay();
    assert(idle && page->raw==raw && page->hits==hits);
    contact(1,748,32); contact(2,748,32); frame();
    assert(page->raw==raw+2 && page->hits==hits+2);
}
static int run(int initial, bool direct) {
#ifdef UI23_TEST_SOURCE_VMF
    attachHostBus();
#endif
    ::VPageManager* bridge=::VPageManager::Instance();
    bridge->insert=insert;
    bridge->remove=remove;
    bridge->raw=raw;
    ::VDisplayProxy* display=::VDisplayProxy::Instance();
    CarStatus& car=VBAPProxy::Instance()->car;
    // Each base screen runs in a fresh process. For Media the first
    // simulated status is already clear, with no intervening keypad.
    const bool readyAtBoot=initial==0x52;
    if (readyAtBoot || direct) display->lock=0;
    memset(car.opsDist,0xff,sizeof car.opsDist);
    car.opsSensorCount[0]=car.opsSensorCount[1]=4;
    gl_fb_shim_test_reset();
    hmi_wrapper_igdt_init();
    startTestInput();
    hmi_wrapper_igdt_set_touch_callback(hit,0);
    if (direct) {
        VPowerProxy::Instance()->powerMode=12;
        // No prompt or intervening popup. A clear status alone must not
        // skip the checks for vehicle priority or the first valid frame.
        mgr->ShowPage(initial);
        frame(); frame();
        assert(!ui23_native_target() && !mgr->requests);
        const VMULTITOUCH_DATA beforePress=sample(1,100,125);
        const VMULTITOUCH_DATA beforeLift=sample(2,100,125);
        vehicle(VPowerProxy::Instance()->powerMode);
        for (int i=0;i<5 && !ui23_native_target();++i) frame();
        assert(mgr->GetCurrentScreen()==UI23_VEHICLE_SCREEN);
        assert(ui23_native_target() && mgr->requests==1);
        const uint64_t target=ui23_native_target();
        task.OnTouchEvent(beforePress); frame();
        task.OnTouchEvent(beforeLift); frame(); frame();
        assert(mgr->GetCurrentScreen()==UI23_VEHICLE_SCREEN && ui23_native_target()==target);
        puts("OK: a queued radio tap did not click the newly published UI23 page");
        contact(1,100,125); frame();
        contact(2,100,125); frame();
        frame(); frame();
        assert(mgr->GetBaseScreen()==kScrTuner && !ui23_native_target() && mgr->requests==1);
        const IgdtTouchEvent down={100,125,IGDT_TOUCH_PRESS};
        const IgdtTouchEvent up={100,125,IGDT_TOUCH_RELEASE};
        VBasePage* radio=mgr->FindPage(kScrTuner);
        mgr->OnTouchEvent(100,125,3);
        mgr->OnIgdtTouchEvent(1,down);
        const unsigned held=radio->raw, captured=radio->hits;
        mgr->ShowPage(kScrCarOps);
        mgr->ClosePage(kScrCarOps);
        mgr->OnTouchEvent(100,125,5);
        mgr->OnIgdtTouchEvent(1,up);
        assert(radio->raw==held && radio->hits==captured);
        mgr->ShowPage(kScrCarOps);
        mgr->OnTouchEvent(100,125,3);
        mgr->OnIgdtTouchEvent(1,down);
        mgr->ClosePage(kScrCarOps);
        mgr->ShowPage(kScrCarOps);
        mgr->OnTouchEvent(100,125,5);
        mgr->OnIgdtTouchEvent(1,up);
        VBasePage* replacement=mgr->FindPage(kScrCarOps);
        assert(!replacement->raw && !replacement->hits);
        mgr->OnTouchEvent(100,125,3);
        mgr->OnIgdtTouchEvent(1,down);
        mgr->OnTouchEvent(100,125,5);
        mgr->OnIgdtTouchEvent(1,up);
        assert(replacement->raw==2 && replacement->hits==2);
        assert(radio->raw==held && radio->hits==captured);
        mgr->ClosePage(kScrCarOps);
        puts("OK: OPS round trip discarded stale lifts on both streams");
        mgr->RemoveAllPage();
        IgdtGlTerm();
        printf("\nOK: initial screen direct, radio already clear, no keypad or parking overlay\n");
        return 0;
    }
    if (readyAtBoot) VPowerProxy::Instance()->powerMode=6;
    vehicle(VPowerProxy::Instance()->powerMode);
    if (readyAtBoot) {
        // An OPS acknowledgement precedes even the first base page.
        // Check both delivery paths before UI23 can consume a contact.
        const uint8_t open[]={0x4b,2,1,0};
        report(112,1,open,sizeof open);
        car.opsPopupActive=true;
        car.opsPopupMode=1;
        display->popup=0x0b;
        frame();
        assert(mgr->GetBaseScreen()==kNoScreen && !mgr->requests && !ui23_native_target());
        assert(ui23_vehicle_status()==UI23_PARKING);
        mgr->ShowPage(kScrCarOps);
        frame();
        VBasePage* early=mgr->FindPage(kScrCarOps);
        assert(early && early->IsActive() && !mgr->requests && !ui23_native_target());
        contact(1,748,32); contact(2,748,32);
        frame();
        assert(early->raw==2 && early->hits==2 && !mgr->requests && !ui23_native_target());
        mgr->ShowPage(initial);
        assert(mgr->FindPage(kScrCarOps)==early && early->IsActive());
    } else {
        assert(display->lock==0xff);
        if (initial==kScrTuner) display->lock=1;
        mgr->ShowPage(initial);
        if (initial==kScrTuner) assert(mgr->GetCurrentScreen()==0xe8);
        frame();
        assert(!ui23_native_target() && mgr->GetBaseScreen()==initial);
        const unsigned requestsAtLock=mgr->requests;
        display->lock=1;
        frame();
        assert(!ui23_native_target());
        VBasePage* locked=mgr->FindPage(0xe8);
        assert(locked && mgr->GetLayerScreen(15)==0xe8 && mgr->requests==requestsAtLock);
        VBasePage* covered=mgr->FindPage(initial);
        const unsigned rawBefore=covered->raw, hitsBefore=covered->hits;
        for (unsigned sid=0xd9;sid<=0xdb;++sid) {
            mgr->ShowPage(sid);
            frame();
            VBasePage* notice=mgr->FindPage(sid);
            assert(notice && mgr->GetLayerScreen(26)==sid && !ui23_native_target());
            // A non-widget contact must never reach the underlying page.
            contact(1,1,1); contact(2,1,1);
            frame();
            assert(!notice->raw && !notice->hits && !locked->raw && !locked->hits);
            assert(covered->raw==rawBefore && covered->hits==hitsBefore);
            mgr->ClosePage(sid);
            frame();
            assert(mgr->FindPage(0xe8)==locked && mgr->GetLayerScreen(26)==kNoScreen);
        }
        display->lock=0xff;
        frame();
        assert(mgr->FindPage(0xe8)==locked && !ui23_native_target());
        puts("OK: four passive LS layers isolate the covered page");
        // Normal host status change while OPS still owns display and touch.
        car.opsPopupActive=true;
        mgr->ShowPage(kScrCarOps);
        display->lock=0;
    }
    frame(); frame();
    assert(mgr->GetCurrentScreen()==kScrCarOps && !ui23_native_target());
    assert(mgr->GetBaseScreen()==initial);
    VBasePage* base=mgr->FindPage(initial);
    VBasePage* parking=mgr->FindPage(kScrCarOps);
    const unsigned baseRaw=base->raw, baseHits=base->hits;
    const unsigned parkRaw=parking->raw, parkHits=parking->hits;
    contact(1,748,32); contact(2,748,32);
    frame();
    assert(parking->raw==parkRaw+2 && parking->hits==parkHits+2);
    assert(base->raw==baseRaw && base->hits==baseHits);
    if (readyAtBoot) {
        // Exercise a real OEM capture in each direction, before UI23 owns
        // any page. Neither the raw lift nor its cancelled widget event
        // may be delivered to the page that just appeared.
        contact(1,748,32); frame();
        mgr->ClosePage(kScrCarOps);
        contact(2,748,32); frame();
        assert(base->raw==baseRaw && base->hits==baseHits);
        contact(1,748,32); frame();
        mgr->ShowPage(kScrCarOps);
        parking=mgr->FindPage(kScrCarOps);
        contact(2,748,32); frame();
        assert(!parking->raw && !parking->hits);
        contact(1,748,32); contact(2,748,32); frame();
        assert(parking->raw==2 && parking->hits==2);
        puts("OK: held OEM contacts across both OPS transitions stayed on their original page");
        fullQueueBeforeOpsChange(parking);
        mgr->ClosePage(kScrCarOps);
        firstTapAfterOpsChange(base);
        fullQueueBeforeOpsChange(base);
        mgr->ShowPage(kScrCarOps);
        parking=mgr->FindPage(kScrCarOps);
        firstTapAfterOpsChange(parking);
        puts("OK: saturated IGDT lift cancelled across OPS close and open, first fresh taps delivered");
    }
    const unsigned rawAtClose=base->raw, hitsAtClose=base->hits;
    // Refresh the two periodic gear samples while OPS is still active.
    // Do not fake an ignition cycle or clear the actual popup/bank state.
    reverseClearReports();
    frame();
    assert(!ui23_native_target() && mgr->GetCurrentScreen()==kScrCarOps);
    // A tap already sampled on OPS must not be routed to the underlying
    // page when the parking overlay closes before the next IGDT render.
    contact(1,748,32); contact(2,748,32);
    hmi_wrapper_igdt_set_touch_permit(false);
    mgr->ClosePage(kScrCarOps);
    car.opsPopupActive=false;
    if (readyAtBoot) {
        const uint8_t closed[]={0x4b,2,0,0};
        car.opsPopupMode=0;
        display->popup=VDisplayProxy::kPopPageCount;
        report(112,1,closed,sizeof closed);
        assert(!mgr->requests && mgr->GetCurrentScreen()==initial);
    }
    frame();
    assert(!ui23_native_target());
    assert(base->raw==rawAtClose && base->hits==hitsAtClose);
    if (readyAtBoot) {
        assert(ui23_vehicle_status()==UI23_CLEAR && !mgr->requests);
        puts("OK: Media ready on first status, OPS before base, both touch paths preserved");
    }
    hmi_wrapper_igdt_set_touch_permit(true);
    contact(1,748,32);
    frame(); frame();
    assert(mgr->GetBaseScreen()==initial && !ui23_native_target());
    contact(2,748,32);
    task.OnDisplayTimeOut(); // old release not yet drained from IGDT
    assert(mgr->GetBaseScreen()==initial && !ui23_native_target());
    hmi_wrapper_igdt_show();
    if (initial!=UI23_VEHICLE_SCREEN) {
        mgr->reject=true;
        frame();
        assert(mgr->requests==1 && mgr->GetCurrentScreen()==initial && !ui23_native_target());
        if (initial==0x52) {
            for (int i=0;i<5;i++) frame();
            assert(mgr->requests==2 && !ui23_native_target());
            hmi_wrapper_igdt_set_touch_permit(false);
            frame();
            assert(mgr->requests==2 && !ui23_native_target());
            hmi_wrapper_igdt_set_touch_permit(true);
        }
        mgr->reject=false;
    }
    for (int i=0;i<5 && !ui23_native_target();i++) frame();
    VBasePage* assigned=mgr->FindPage(UI23_VEHICLE_SCREEN);
    uint64_t first=ui23_native_target();
    assert(first && assigned && assigned->IsActive());
    const unsigned requests=mgr->requests, rawBefore=assigned->raw, hitsBefore=assigned->hits;
    const VMULTITOUCH_DATA oldPress=sample(1,748,32);
    const VMULTITOUCH_DATA oldLift=sample(2,748,32);
    contact(1,100,125);
    frame();
    car.opsPopupActive=true;
    mgr->ShowPage(kScrCarOps);
    frame();
    assert(!assigned->IsActive() && !ui23_native_target());
    VBasePage* ops=mgr->FindPage(kScrCarOps);
    assert(ops && ops->IsActive());
    contact(2,100,125);
    frame();
    assert(!ops->raw && !ops->hits);
    task.OnTouchEvent(oldPress); task.OnTouchEvent(oldLift); frame();
    assert(!ops->raw && !ops->hits);
    contact(1,748,32);
    contact(2,748,32);
    reverseClearReports();
    frame();
    assert(ops->raw==2 && ops->hits==2);
    assert(assigned->raw==rawBefore && assigned->hits==hitsBefore);
    const VMULTITOUCH_DATA parkPress=sample(1,100,125);
    mgr->ClosePage(kScrCarOps);
    car.opsPopupActive=false;
    for (int i=0;i<5 && !ui23_native_target();i++) frame();
    assert(assigned->IsActive() && first!=ui23_native_target() && ui23_native_target());
    assert(mgr->requests==requests);
    task.OnTouchEvent(parkPress); frame();
    contact(2,100,125); frame(); frame();
    assert(mgr->GetCurrentScreen()==UI23_VEHICLE_SCREEN && ui23_native_target());
    assert(assigned->raw==rawBefore && assigned->hits==hitsBefore);
    puts("OK: delayed touch blocked in both directions across the OPS transition");
    contact(1,100,125); frame();
    contact(2,100,125); frame();
    frame(); frame();
    assert(mgr->GetBaseScreen()==kScrTuner && !ui23_native_target() && mgr->requests==requests);
    // The radio stays in front across an unknown status, but a new
    // explicit lock cycle rearms exactly one independent launch.
    display->lock=0xff; frame();
    display->lock=0; frame(); frame();
    assert(!ui23_native_target() && mgr->requests==requests);
    display->lock=1;
    if (readyAtBoot) hmi_wrapper_igdt_show(); // relock between display ticks
    else { frame(); frame(); }
    assert(!ui23_native_target() && mgr->requests==requests);
    display->popup=0xa8;
    display->lock=0;
    frame(); frame();
    assert(!ui23_native_target() && mgr->requests==requests);
    vehicle(VPowerProxy::Instance()->powerMode);
    display->popup=VDisplayProxy::kPopPageCount;
    for (int i=0;i<5 && !ui23_native_target();i++) frame();
    assert(ui23_native_target() && ui23_native_target()!=first && mgr->requests==requests+1);
    puts("OK: relock and confirmed release after leaving UI23 for the native radio");
    mgr->RemoveAllPage();
    IgdtGlTerm();
    printf("\nOK: initial screen %02x, timer, page lifecycle, OPS interruption and first tap\n",initial);
    return 0;
}
}
int main(int argc,char** argv) {
    setvbuf(stdout,0,_IONBF,0);
    assert(argc==2);
    const bool direct=!strcmp(argv[1],"direct");
    return StackProbe::run(direct ? StackProbe::kScrTuner : int(strtol(argv[1],0,16)),direct);
}
