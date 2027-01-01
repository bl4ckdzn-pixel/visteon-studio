// Host and ARM test of the prepared source's actual display timer, page
// insert/remove/dispatch and lifecycle methods. No stock HMI is executed.
// Qt scheduling, services, the page factory and widgets are test doubles.
#include <unistd.h>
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
static int g_lastMainPage;
struct VDisplayProxy : Ui23TestService<VDisplayProxy> {
    enum { kPopPageCount = ::VDisplayProxy::kPopPageCount };
    int m_lock, m_main_page, m_cur_display_page, m_prev_main_page;
    unsigned m_safecode_lock_state, m_screen_off, m_pop_stack;
    unsigned PopStackTop(unsigned top) const { return top; }
    void Ui23ConfirmNavigation(uint8_t from, uint8_t to);
    void Ui23KeepVehicle();
    unsigned GetSafeCodeLockState() const { return ::VDisplayProxy::Instance()->lock; }
    unsigned GetTopPopPage() const { return ::VDisplayProxy::Instance()->popup; }
    bool ScreenOffEnabled() const { return ::VDisplayProxy::Instance()->off; }
    bool IsPopupScreen(int id) const { return id==kScrCarOps; }
    int GetCarViewType() const { return 0; }
    void UpdateBacklight() {}
    void ClearBacklightTimer() {}
};
struct VAudioProxy : Ui23TestService<VAudioProxy> {
    void onSetClickCmd() {}
};
struct VPowerProxy : Ui23TestService<VPowerProxy> {
    void RestoreBacklight() {}
    uint8_t powerMode;
    uint8_t startup;
    VPowerProxy() : powerMode(3), startup(2) {}
    uint8_t GetStartupState() const { return startup; }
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
    bool climateOpen;
    VBAPProxy() : climateOpen(false) {}
    void SetClimatePopupShown(bool shown) { climateOpen=shown; }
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
    unsigned requests,protectedRequests;
    bool reject;
    VPageManager() : m_top(0),m_mutex(0),m_inserting(0),m_deferred_delete(0),requests(0),protectedRequests(0),reject(false) {
        const Entry empty={0,kNoScreen,false};
        for (int i=0;i<kLayerCount;i++) m_layers[i]=empty;
        m_saved=empty;
    }
    ~VPageManager() { delete m_deferred_delete; }
    void ShowTestWindow(uint8_t id);
    void ShowPage(uint8_t id) {
        if (Ui23ProtectedIndex(id)>=0) {
            ++protectedRequests;
            Ui23PageContacts().transition();
            Ui23ProtectedWindow(id,FindPage(id));
            ShowTestWindow(id);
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
    // The real one also drops the pages above. The layers come from Start.
    void ForceShowPage(uint8_t id) { ShowPage(id); }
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
typedef unsigned int uint;
struct GFX_MGR02_TOUCH_QDATA {
    int32_t x, y;
    uint32_t type, reserved[4];
};
struct VDisplayTask {
    static void IgdtTouchCallback(uint32_t,const IgdtTouchEvent&,void*);
    void OnIgdtTouchEvent(uint,GFX_MGR02_TOUCH_QDATA);
    uint tags[2], queued;
    GFX_MGR02_TOUCH_QDATA events[2];
    void SigIgdtTouchEvent(uint tag,GFX_MGR02_TOUCH_QDATA data) {
        assert(queued<2);
        tags[queued]=tag;
        events[queued++]=data;
    }
    void deliverWidget() {
        assert(queued);
        OnIgdtTouchEvent(tags[0],events[0]);
        if (--queued) { tags[0]=tags[1]; events[0]=events[1]; }
    }
    int m_backlight_ticks;
    bool m_wake_touch;
    void OnDisplayTimeOut();
    void OnShowPage(unsigned char);
    void OnForceShowPage(unsigned char);
    void OnTouchEvent(VMULTITOUCH_DATA data);
    void ScheduleBacklight(int) {}
};
// Methods copied verbatim at test time from the prepared, pinned source.
#define emit
static void Ui23CommandTick() {} // exercised by test_commands.cpp
#include "stack.inc"
#undef emit

void VPageManager::ShowTestWindow(uint8_t id) {
#ifdef UI23_TEST_POPUP_FACTORY
    // Only the factory is a test double. Use the prepared base page
    // lifecycle and dispatchers, without the older artwork-only adapter.
    if (!FindPage(id)) (new VBasePage(id))->Start();
#else
    Ui23PassiveShow<VBasePage>(this,id);
#endif
}

static VDisplayTask task;
static VPageManager* mgr=VPageManager::Instance();
static bool insert(uint8_t sid,int mode,uint8_t layer,::VBasePage* page) {
    return mgr->InsertPage(sid,mode,layer,static_cast<VBasePage*>(page));
}
static bool remove(uint8_t sid) { return mgr->RemovePage(sid); }
static void raw(int32_t x,int32_t y,int type) { mgr->OnTouchEvent(x,y,type); }
static bool delayWidgetRelease;
static void hit(uint32_t tag,const IgdtTouchEvent& ev,void*) {
    VDisplayTask::IgdtTouchCallback(tag,ev,&task);
    if (delayWidgetRelease && ev.type==IGDT_TOUCH_RELEASE) return;
    task.deliverWidget();
}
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
// The page slides in. Compare pictures only once it stands still.
static void rest() {
    for (int i=0;i<20000 && (i<2 || ui23_animating());++i) frame();
    assert(!ui23_animating());
}
static void primaryMenuCase(unsigned requests) {
    // The fixture sends vehicle reports only. Radio must still open inside
    // UI23, and Back must restore the menu tiles below the live status bar.
    const uint64_t menuTarget=ui23_native_target();
    static uint32_t menu[800*(480-42)];
    memcpy(menu,gl_fb_shim_test_backbuf()+800*42,sizeof menu);
    contact(1,100,125); frame();
    contact(2,100,125); frame();
    rest();
    const uint64_t radio=ui23_native_target();
    assert(radio && radio!=menuTarget && Ui23RoutedTarget()==radio);
    assert(mgr->GetCurrentScreen()==UI23_VEHICLE_SCREEN && mgr->requests==requests);
    assert(memcmp(menu,gl_fb_shim_test_backbuf()+800*42,sizeof menu));
    contact(1,748,32); frame();
    contact(2,748,32); frame();
    rest();
    const uint64_t back=ui23_native_target();
    assert(back && back!=radio && Ui23RoutedTarget()==back);
    assert(mgr->GetCurrentScreen()==UI23_VEHICLE_SCREEN && mgr->requests==requests);
    assert(!memcmp(menu,gl_fb_shim_test_backbuf()+800*42,sizeof menu));
    puts("OK: UI23 Radio without tuning data and Back stayed inside the primary menu");

#ifdef UI23_TEST_POPUP_FACTORY
    // Simulate ordinary source and setup notifications sent by VDisplayProxy.
    // The real page manager stays on Vehicle and the proxy tracks that fact.
    VDisplayProxy* source=VDisplayProxy::Instance();
    VPowerProxy* power=VPowerProxy::Instance();
    VBAPProxy* car=VBAPProxy::Instance();
    assert(!Ui23RouteSource(mgr,source,power,car,UI23_OPS_SCREEN,&VDisplayProxy::Ui23ConfirmNavigation));
    assert(!Ui23RouteSource(mgr,source,power,car,0xde,&VDisplayProxy::Ui23ConfirmNavigation));
    assert(!Ui23RouteSource(mgr,source,power,car,0xfe,&VDisplayProxy::Ui23ConfirmNavigation));
    assert(ui23_native_target()==back);
    const uint8_t sources[]={0xf9,0x52,0xee,0xe6,0xf6,0x63,0x02,0x0a,UI23_CLIMATE_SCREEN};
    // With the radio asleep the factory page keeps its own light and timeout.
    car->climateOpen=true;
    const uint8_t awake=power->powerMode;
    power->powerMode=7;
    assert(!Ui23Route(mgr,source,power,car,UI23_CLIMATE_SCREEN,&VDisplayProxy::Ui23ConfirmNavigation,true));
    power->powerMode=awake;
    ::VDisplayProxy::Instance()->off=true;
    assert(!Ui23Route(mgr,source,power,car,UI23_CLIMATE_SCREEN,&VDisplayProxy::Ui23ConfirmNavigation,true));
    ::VDisplayProxy::Instance()->off=false;
    assert(car->climateOpen && ui23_native_target()==back);
    for (unsigned index=0;index<sizeof sources;++index) {
        source->m_main_page=index<2 ? index+1 : sources[index]==0x63 ? 4 : 3;
        source->m_cur_display_page=sources[index]==0xee ? 11 : sources[index]==0x02 ? 8 : source->m_main_page;
        const uint64_t before=ui23_native_target();
        assert(before);
        // Hardware keys use the forced slot, notifications the other one.
        if (index&1) task.OnForceShowPage(sources[index]);
        else task.OnShowPage(sources[index]);
        assert(car->climateOpen==(sources[index]!=UI23_CLIMATE_SCREEN));   // the request ends here
        assert(!ui23_native_target());
        frame();
        assert(source->m_main_page==3 && source->m_cur_display_page==3 && g_lastMainPage==3);
        assert(ui23_native_target() && ui23_native_target()!=before);
        assert(mgr->GetCurrentScreen()==UI23_VEHICLE_SCREEN && mgr->requests==requests);
        assert(memcmp(menu,gl_fb_shim_test_backbuf()+800*42,sizeof menu));
    }
    for (unsigned i=0;i<sizeof sources;++i) {
        contact(1,748,32); frame();
        contact(2,748,32); frame(); frame();
    }
    assert(!memcmp(menu,gl_fb_shim_test_backbuf()+800*42,sizeof menu));
    puts("OK: live Radio and Media notifications stayed local, unrelated windows kept their routes");
    puts("OK: local System, Sound and Balance/Fader notifications plus Back on the same layer");
#endif

    // Only the host now changes the base. It must take another foreground
    // poll and a fresh grant to reclaim UI23 without a lock or power cycle.
    mgr->ShowPage(kScrTuner);
    assert(mgr->GetCurrentScreen()==kScrTuner && !ui23_native_target());
#ifdef UI23_TEST_POPUP_FACTORY
    VDisplayProxy* proxy=VDisplayProxy::Instance();
    proxy->Ui23ConfirmNavigation(UI23_VEHICLE_SCREEN,kScrTuner);
    assert(proxy->m_main_page==1 && proxy->m_cur_display_page==1);
#endif
    assert(!Ui23RoutedTarget());
    frame();
    assert(mgr->GetCurrentScreen()==UI23_VEHICLE_SCREEN && mgr->requests==requests+1);
    assert(ui23_native_target() && ui23_native_target()!=back && Ui23RoutedTarget()==ui23_native_target());
    assert(!memcmp(menu,gl_fb_shim_test_backbuf()+800*42,sizeof menu));
    puts("OK: first eligible redraw after tuner return already contains UI23 with live touch");
#ifdef UI23_TEST_POPUP_FACTORY
    assert(proxy->m_main_page==3 && proxy->m_cur_display_page==3 && g_lastMainPage==3);
    // This is a host lifecycle fixture only. No credentials or keypad input.
    ::VDisplayProxy* display=::VDisplayProxy::Instance();
    const uint64_t former=Ui23RoutedTarget();
    display->lock=1;
    mgr->ShowPage(0xe8);
    frame();
    assert(!Ui23RoutedTarget() && !ui23_native_target());
    assert(mgr->IsScreenShown(0xe8));
    display->lock=0;
    frame();
    assert(mgr->IsScreenShown(0xe8) && !Ui23RoutedTarget() && !ui23_native_target());
    mgr->ClosePage(0xe8);
    assert(!Ui23RoutedTarget() && !ui23_native_target());
    task.OnDisplayTimeOut();
    assert(!Ui23RoutedTarget() && !ui23_native_target());
    hmi_wrapper_igdt_show();
    assert(Ui23RoutedTarget() && Ui23RoutedTarget()!=former &&
           Ui23RoutedTarget()==ui23_native_target());
    assert(!memcmp(menu,gl_fb_shim_test_backbuf()+800*42,sizeof menu));
    contact(1,100,125); frame();
    contact(2,100,125); frame(); frame();
    assert(Ui23RoutedTarget() && mgr->GetCurrentScreen()==UI23_VEHICLE_SCREEN);
    assert(memcmp(menu,gl_fb_shim_test_backbuf()+800*42,sizeof menu));
    puts("OK: mock authorization plus protected page removal, UI23 pixels on first redraw and first tap");
#endif
}
// The report from the car: parking opened over UI23 and the old interface
// stayed afterwards, with rear sensors still reporting an obstacle.
static void parkedOverPrimary(unsigned requests) {
    static uint32_t before[800*480], behind[800*480];
    CarStatus& car=VBAPProxy::Instance()->car;
    memcpy(before,gl_fb_shim_test_backbuf(),sizeof before);
    car.opsPopupActive=true;
    car.opsPopupMode=1;
    car.opsSensorCount[0]=0;      // rear bank only
    car.opsDist[5]=40;
    mgr->ShowPage(kScrCarOps);
    frame(); frame();
    assert(mgr->GetCurrentScreen()==kScrCarOps && !ui23_native_target());
    mgr->ClosePage(kScrCarOps);
    // Popup and distances still set. Only the parking page itself counts.
    frame(); frame();
    assert(mgr->GetCurrentScreen()==UI23_VEHICLE_SCREEN && ui23_native_target());
    assert(Ui23RoutedTarget()==ui23_native_target() && mgr->requests==requests);
    memcpy(behind,gl_fb_shim_test_backbuf(),sizeof behind);
    // Same UI23 page as before, apart from the clock in its status bar.
    assert(!memcmp(before+800*42,behind+800*42,sizeof before-800*42*4));
    // A key pressed while parking is on top opens its page afterwards.
    mgr->ShowPage(kScrCarOps);
    frame();
    const uint64_t held=ui23_native_target();
    assert(!held);
    task.OnShowPage(0x52);
    mgr->ClosePage(kScrCarOps);
    // Its very first frame is the requested page, never the menu before it.
    for (int i=0;i<20 && !ui23_native_target();++i) frame();
    assert(ui23_native_target() && mgr->GetCurrentScreen()==UI23_VEHICLE_SCREEN);
    memcpy(behind,gl_fb_shim_test_backbuf(),sizeof behind);
    rest();
    assert(!memcmp(behind+800*42,gl_fb_shim_test_backbuf()+800*42,sizeof behind-800*42*4));
    assert(memcmp(before+800*42,gl_fb_shim_test_backbuf()+800*42,sizeof before-800*42*4));
    // A late display tick used to bring the old interface back.
    usleep(400*1000);
    hmi_wrapper_igdt_show();
    assert(ui23_native_target() && Ui23RoutedTarget());
    car.opsPopupActive=false;
    car.opsPopupMode=0;
    car.opsDist[5]=0xff;
    puts("\nOK: UI23 came back after parking with sensors still active, kept a key press and a late tick");
}
static int run(int initial, bool direct, bool primary) {
#ifdef UI23_TEST_SOURCE_VMF
    attachHostBus();
#endif
    ::VPageManager* bridge=::VPageManager::Instance();
    bridge->insert=insert;
    bridge->remove=remove;
    bridge->raw=raw;
    ::VDisplayProxy* display=::VDisplayProxy::Instance();
    VDisplayProxy* proxy=VDisplayProxy::Instance();
    proxy->m_pop_stack=VDisplayProxy::kPopPageCount;
    const int initialPage=initial==kScrTuner ? 1 : initial==0x52 ? 2 : 3;
    proxy->m_cur_display_page=proxy->m_main_page=g_lastMainPage=initialPage;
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
    if (direct && primary) {
        // Fresh process, original host already reports authorization. The
        // normal primary menu must not synthesize its own second prompt.
        assert(display->lock==0);
        task.OnShowPage(initial);
        frame(); frame();
        // The startup request already goes to the UI23 screen. The original
        // radio page is never built. The menu does not wait for car data.
        assert(ui23_native_target() && mgr->requests==1 && !mgr->protectedRequests);
        assert(mgr->GetBaseScreen()==UI23_VEHICLE_SCREEN);
        vehicle(VPowerProxy::Instance()->powerMode);
        for (int i=0;i<5 && !ui23_native_target();++i) frame();
        const uint64_t menu=ui23_native_target();
        assert(menu && Ui23RoutedTarget()==menu && mgr->requests==1);
        assert(mgr->GetCurrentScreen()==UI23_VEHICLE_SCREEN);
        contact(1,100,125); frame(); contact(2,100,125); frame(); frame();
        assert(ui23_native_target() && ui23_native_target()!=menu);
        assert(mgr->GetCurrentScreen()==UI23_VEHICLE_SCREEN);
        assert(display->lock==0 && !mgr->protectedRequests && mgr->requests==1);
        parkedOverPrimary(mgr->requests);
        mgr->RemoveAllPage();
        IgdtGlTerm();
        puts("\nOK: initial screen authorized, primary UI23 and first tap without a second prompt");
        return 0;
    }
    if (direct) {
        VPowerProxy::Instance()->powerMode=12;
        // No prompt or intervening popup. A clear status alone must not
        // skip the checks for vehicle priority or the first valid frame.
        mgr->ShowPage(initial);
        frame(); frame();
        assert(!ui23_native_target() && !mgr->requests);
        const VMULTITOUCH_DATA beforePress=sample(1,100,125);
        const VMULTITOUCH_DATA beforeLift=sample(2,100,125);
        // The renderer has emptied its raw queue, but Qt has not yet
        // delivered either widget callback from the tuner to the page.
        const IgdtTouchEvent radioDown={748,32,IGDT_TOUCH_PRESS};
        const IgdtTouchEvent radioUp={748,32,IGDT_TOUCH_RELEASE};
        VDisplayTask::IgdtTouchCallback(1,radioDown,&task);
        VDisplayTask::IgdtTouchCallback(1,radioUp,&task);
        vehicle(VPowerProxy::Instance()->powerMode);
        frame(); frame();
        assert(!ui23_native_target() && !mgr->requests && task.queued==2);
        task.deliverWidget(); frame();
        assert(!ui23_native_target() && !mgr->requests && task.queued==1);
        task.deliverWidget();
        assert(mgr->GetCurrentScreen()==initial && mgr->FindPage(initial)->hits==2);
        for (int i=0;i<5 && !ui23_native_target();++i) frame();
        assert(mgr->GetCurrentScreen()==UI23_VEHICLE_SCREEN);
        assert(ui23_native_target() && mgr->requests==1);
#ifdef UI23_TEST_POPUP_FACTORY
        assert(proxy->m_main_page==3 && proxy->m_cur_display_page==3 && g_lastMainPage==3);
        assert(proxy->m_prev_main_page==initialPage);
        // A late acknowledgment may not undo a newer page or consume
        // the return page while a parking window or lock is in front.
        VDisplayProxy copy=*proxy;
        copy.Ui23ConfirmNavigation(kScrTuner,0x52);
        copy.m_pop_stack=0x0b;
        copy.Ui23ConfirmNavigation(UI23_VEHICLE_SCREEN,kScrTuner);
        copy.m_pop_stack=VDisplayProxy::kPopPageCount;
        copy.m_safecode_lock_state=1;
        copy.Ui23ConfirmNavigation(UI23_VEHICLE_SCREEN,kScrTuner);
        copy.m_safecode_lock_state=0;
        copy.Ui23ConfirmNavigation(UI23_VEHICLE_SCREEN,0xe6);
        assert(copy.m_main_page==3 && copy.m_cur_display_page==3 && g_lastMainPage==3);
        copy.Ui23ConfirmNavigation(UI23_VEHICLE_SCREEN,0xee);
        assert(copy.m_cur_display_page==11 && copy.m_main_page==3 && g_lastMainPage==3);
        assert(ScreenForPage(copy.m_main_page)==UI23_VEHICLE_SCREEN);
        puts("OK: System keeps Vehicle as Back destination across stale requests and priority windows");
#endif
        puts("OK: launch waited for both queued Qt widget events on the tuner");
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
        // In this build the host process can survive a complete power
        // cycle. A repeated RUN or just returning from parking is not one.
        VPowerProxy* power=VPowerProxy::Instance();
        const uint8_t idle[]={1};
        Ui23LauncherWake(2,true);
        vehicle(power->powerMode);
        frame(); frame(); frame();
        assert(!ui23_native_target() && mgr->requests==1 && mgr->GetBaseScreen()==kScrTuner);
        Ui23LauncherWake(1,true);
        report(110,200,idle,sizeof idle);
        power->startup=1;
        frame();
        Ui23LauncherWake(2,false);
        vehicle(power->powerMode);
        frame(); frame();
        assert(!ui23_native_target() && mgr->requests==1);
        power->startup=2;
        car.opsPopupActive=true;
        mgr->ShowPage(kScrCarOps);
        frame(); frame();
        assert(!ui23_native_target() && mgr->requests==1 && mgr->GetCurrentScreen()==kScrCarOps);
        car.opsPopupActive=false;
        mgr->ClosePage(kScrCarOps);
        for (int i=0; i<6 && !ui23_native_target(); ++i) frame();
        assert(ui23_native_target() && ui23_native_target()!=target && mgr->requests==2);
        assert(mgr->GetBaseScreen()==UI23_VEHICLE_SCREEN);
        contact(1,100,125); frame(); contact(2,100,125); frame();
        frame(); frame();
        assert(mgr->GetBaseScreen()==kScrTuner && mgr->requests==2);
        Ui23LauncherWake(2,true);
        vehicle(power->powerMode);
        frame(); frame(); frame();
        assert(!ui23_native_target() && mgr->requests==2);
        puts("OK: warm startup after idle reopened UI23 once, after OPS and without a second prompt");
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
#ifdef UI23_TEST_POPUP_FACTORY
        // The timer no longer manages passive artwork. Model only the
        // page manager notifications from the upstream popup controller.
        if (initial==kScrTuner) mgr->ShowPage(0xe8);
#endif
        if (initial==kScrTuner) assert(mgr->GetCurrentScreen()==0xe8);
        frame();
        assert(!ui23_native_target() && mgr->GetBaseScreen()==initial);
        const unsigned requestsAtLock=mgr->requests;
        display->lock=1;
#ifdef UI23_TEST_POPUP_FACTORY
        if (!mgr->IsScreenShown(0xe8)) mgr->ShowPage(0xe8);
#endif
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
#ifdef UI23_TEST_POPUP_FACTORY
            assert(notice->raw==2 && !locked->raw && !locked->hits);
#else
            assert(!notice->raw && !notice->hits && !locked->raw && !locked->hits);
#endif
            assert(covered->raw==rawBefore && covered->hits==hitsBefore);
            mgr->ClosePage(sid);
            frame();
            assert(mgr->FindPage(0xe8)==locked && mgr->GetLayerScreen(26)==kNoScreen);
        }
        display->lock=0xff;
        frame();
        assert(mgr->FindPage(0xe8)==locked && !ui23_native_target());
#ifdef UI23_TEST_POPUP_FACTORY
        puts("OK: four protected layers retained input in the mock page factory");
#else
        puts("OK: four passive LS layers isolate the covered page");
#endif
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
#ifdef UI23_TEST_POPUP_FACTORY
    if (!readyAtBoot) {
        frame();
        assert(mgr->IsScreenShown(0xe8) && !ui23_native_target());
        mgr->ClosePage(0xe8);
    }
#endif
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
        assert(proxy->m_main_page==initialPage && proxy->m_cur_display_page==initialPage);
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
    if (primary) {
        assert(!ui23_native_target() && !Ui23RoutedTarget());
        frame();
        assert(ui23_native_target() && Ui23RoutedTarget()==ui23_native_target());
        puts("OK: first accepted foreground redraw after protected pages and OPS belongs to UI23");
    } else for (int i=0;i<5 && !ui23_native_target();i++) frame();
    VBasePage* assigned=mgr->FindPage(UI23_VEHICLE_SCREEN);
    uint64_t first=ui23_native_target();
    assert(first && assigned && assigned->IsActive());
#ifdef UI23_TEST_POPUP_FACTORY
    assert(proxy->m_main_page==3 && proxy->m_cur_display_page==3 && g_lastMainPage==3);
    if (initialPage!=3) assert(proxy->m_prev_main_page==initialPage);
#endif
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
    delayWidgetRelease=true;
    contact(1,748,32); contact(2,748,32); frame();
    assert(ops->hits==3 && task.queued==1);
    delayWidgetRelease=false;
    const VMULTITOUCH_DATA parkPress=sample(1,100,125);
    mgr->ClosePage(kScrCarOps);
    car.opsPopupActive=false;
    frame(); frame();
    assert(!ui23_native_target() && assigned->IsActive());
    task.deliverWidget();
    assert(!task.queued && assigned->hits==hitsBefore);
    if (primary) {
        assert(!Ui23RoutedTarget());
        frame();
        assert(ui23_native_target() && Ui23RoutedTarget()==ui23_native_target());
    } else for (int i=0;i<5 && !ui23_native_target();i++) frame();
    assert(assigned->IsActive() && first!=ui23_native_target() && ui23_native_target());
    puts("OK: UI23 resumed only after the delayed OPS widget release");
    assert(mgr->requests==requests);
    task.OnTouchEvent(parkPress); frame();
    contact(2,100,125); frame(); frame();
    assert(mgr->GetCurrentScreen()==UI23_VEHICLE_SCREEN && ui23_native_target());
    assert(assigned->raw==rawBefore && assigned->hits==hitsBefore);
    puts("OK: delayed touch blocked in both directions across the OPS transition");
    if (primary) {
        primaryMenuCase(requests);
        mgr->RemoveAllPage();
        IgdtGlTerm();
        puts("\nOK: initial screen primary, locked radio, OPS, local Radio and automatic return to UI23");
        return 0;
    }
    contact(1,100,125); frame();
    contact(2,100,125); frame();
    frame(); frame();
    assert(mgr->GetBaseScreen()==kScrTuner && !ui23_native_target() && mgr->requests==requests);
#ifdef UI23_TEST_POPUP_FACTORY
    assert(proxy->m_main_page==1 && proxy->m_cur_display_page==1 && g_lastMainPage==1);
    assert(proxy->m_prev_main_page==3);
    puts("OK: display proxy and page stack agree after Vehicle, parking and Radio");
#endif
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
    const bool authorized=!strcmp(argv[1],"authorized");
    const bool direct=authorized || !strcmp(argv[1],"direct");
    const bool primary=authorized || !strcmp(argv[1],"primary");
    if (primary) Ui23SelectPrimary();
    const int initial=direct || primary ? StackProbe::kScrTuner : int(strtol(argv[1],0,16));
    return StackProbe::run(initial,direct,primary);
}
