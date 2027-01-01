// In-memory integration of the reconstructed HMI and our real renderer.
// Only the test has an artificial focus provider and vehicle traffic.
#ifndef UI23_SCENE_PROBE
#error "Test only"
#endif
#include "ui23_scene.h"
#include "igdt_probe_wrapper.h"
#include "display/igdt/igdt_gl.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

extern "C" {
#include "vmf23.h"
const uint32_t* gl_fb_shim_test_backbuf();
void gl_fb_shim_test_reset();
}

static struct {
    uint64_t now, grant, last, validUntil;
    unsigned commits, retired;
    bool online, fail, reject, expire, priority;
} test;
#if defined(UI23_TEST_PAGE_STACK) || defined(UI23_TEST_SOURCE_OWNER)
static void startTestInput() {
    assert(!Ui23InputReady());
    Ui23InputStatus(UI23_DEVICE, true);
    Ui23InputStatus(UI23_ROUTE, true);
    assert(!Ui23InputReady());
    Ui23InputStatus(UI23_READER, true);
    assert(Ui23InputReady());
}
#endif
#ifdef UI23_TEST_SOURCE_VMF
#include "ui23_vmf_listener.h"
static VmfRouter router;
static bool sendingGear;
static void attachHostBus() {
    const Ui23Owner& owner=Ui23OriginalOwner();
    assert(Ui23VmfListener::Attach(router,owner.milliseconds,owner.ctx));
}
#else
static unsigned head, tail;
static uint8_t events[64][40];
#endif

static void report(uint8_t group, uint8_t event, const uint8_t* bytes, unsigned len) {
#ifdef UI23_TEST_SOURCE_VMF
    assert(len<=14);
    uint8_t b[VMF_RX_BUF_SIZE]={0};
#else
    assert(tail < 64 && len <= 14);
    uint8_t* b = events[tail++];
#endif
    b[0] = 2;
    b[20] = group;
    b[21] = event;
    b[24] = len;
    memcpy(b + 26, bytes, len);
#ifdef UI23_TEST_SOURCE_VMF
    router.Dispatch(b);
    memset(b,0,sizeof b);
#endif
}

static void reverseClearReports() {
    const uint8_t data[7] = {0};
    const uint8_t extra[] = {1, 0, 0xae, 0, 0, 0, 0};
    report(162,6,data,sizeof data);
    report(198,0,extra,sizeof extra);
}
static void vehicle(uint8_t mode=3) {
#ifdef UI23_TEST_SOURCE_VMF
    sendingGear=true;
#endif
    const uint8_t awake[] = {2}, power[] = {mode};
    const uint8_t front[] = {1,255,255,255,255}, rear[] = {3,255,255,255,255};
    report(110,200,awake,sizeof awake);
    report(12,1,power,sizeof power);
    reverseClearReports();
    report(112,1,front,sizeof front);
    report(112,1,rear,sizeof rear);
}

extern "C" int nw_vmf_connect(const char* name, int a, int b, int count, int size) {
#ifdef UI23_TEST_SOURCE_VMF
    assert(false && "The page attempted to open a second VMF client");
#endif
    assert(!test.online && !strcmp(name,"ui23_live") && !a && !b && count==100 && size==4096);
    test.online = true;
    return 5;
}
extern "C" int nw_vmf_register_msg_group(int h, uint16_t n, uint8_t* groups) {
    assert(h==5 && memchr(groups,112,n));
    return 0;
}
extern "C" int nw_vmf_timed_receive(int h, void* buf, int size, int ms) {
#ifdef UI23_TEST_SOURCE_VMF
    assert(false && "The render loop attempted socket input");
    return -1;
#else
    assert(h==5 && test.online && size>=40 && ms>0);
    if (test.fail) return -1;
    if (head == tail) { head=tail=0; return 0; }
    const uint8_t* p = events[head++];
    memcpy(buf,p,26+p[24]);
    return 26+p[24];
#endif
}
extern "C" int nw_vmf_disconnect(int h) {
    assert(test.online && h==5);
    test.online = false;
    return 0;
}

#if defined(UI23_TEST_PAGE_STACK)
#include "test_page_stack.inc"
#elif defined(UI23_TEST_SOURCE_OWNER)
#include "test_owner.inc"
#else
#ifdef UI23_TEST_OVERLAY
static bool TestOverlay(void*, ui23_parking*);
#else
#define TestOverlay 0
#endif
static uint64_t Millis(void*) { return test.now; }
static uint64_t Grant(void*) { return test.grant; }
static void Retire(void*, uint64_t id) {
    assert(id > test.last);
    test.last = id;
    ++test.retired;
}
static bool Commit(void*, uint64_t id, uint64_t until, bool (*swap)()) {
    assert(id == test.grant && until > test.now);
    if (test.reject) return false;
    if (test.expire) test.now = until;
    if (test.priority) hmi_wrapper_igdt_show_screen(UI23_OPS_SCREEN);
    if (!swap()) return false;
    ++test.commits;
    test.validUntil = until;
    return true;
}
static bool testHostReady() { return test.grant != 0; }
const Ui23Owner& Ui23OriginalOwner() {
    static const Ui23Owner testOwner = {&test, Millis, Grant, Commit, Retire, 0, testHostReady, 0, 0, TestOverlay};
    return testOwner;
}

static void draw() {
    hmi_wrapper_igdt_show();
    assert(hmi_wrapper_igdt_gl_ready());
}
static void event(int raw) { hmi_wrapper_igdt_touch_event(310,300,raw); }
static unsigned opsEvents;
static void opsContact(uint32_t tag, const IgdtTouchEvent& ev, void*) {
    assert(tag==2 && opsEvents<2);
    assert(ev.type==(opsEvents ? IGDT_TOUCH_RELEASE : IGDT_TOUCH_PRESS));
    ++opsEvents;
}
static unsigned checksum() {
    const uint32_t* p = gl_fb_shim_test_backbuf();
    assert(p);
    unsigned sum=1;
    for (int i=0; i<800*480; ++i) sum=sum*33u+p[i];
    return sum;
}
static void original(unsigned expected) {
    assert(ui23_native_target()==0);
    const uint32_t* p = gl_fb_shim_test_backbuf();
    if ((p[240*800+400]&0xffffffu) != expected)
        fprintf(stderr,"original at %u ms: %08x vs %06x\n",unsigned(test.now),p[240*800+400],expected);
    assert((p[240*800+400]&0xffffffu) == expected);
}

#ifdef UI23_TEST_OVERLAY
#include "command23.h"
#include "test_overlay.inc"
#else
int main() {
    const unsigned gray=0x404040, green=0x00ff00;
    gl_fb_shim_test_reset();
    test.now=100;
    hmi_wrapper_igdt_init();
    hmi_wrapper_igdt_show_screen(UI23_VEHICLE_SCREEN);
    vehicle();
    draw();
    original(gray);
    assert(test.online && !test.commits);
    // Authorization is distinct from wake, page identity and proximity.
    test.grant=1;
    draw();
    assert(test.commits == 1 && ui23_native_target());
    const unsigned menu = checksum();
    const uint64_t first = ui23_native_target();
    event(3); draw();
    event(5); draw();
    assert(!ui23_native_target());
    draw();
    assert(ui23_native_target() && ui23_native_target()!=first && checksum()!=menu);
    const unsigned vehicleView = checksum();
    puts("OK: automatic frame after explicit test grant, real wrapper tap changed displayed page");

    // Preempt a live gesture, retire, then close the priority page.
    event(3); draw();
    const unsigned before = test.commits;
    hmi_wrapper_igdt_show_screen(UI23_OPS_SCREEN);
    draw();
    original(green);
    assert(test.retired==1 && test.commits==before);
    hmi_wrapper_igdt_remove_page(UI23_OPS_SCREEN,0);
    draw();
    original(gray);
    assert(test.commits==before);
    test.grant=2; draw();
    assert(ui23_native_target() && checksum()==vehicleView);
    event(5); draw(); draw();
    assert(checksum()==vehicleView);
    // Losing permission must revoke both services even on the same page.
    hmi_wrapper_igdt_set_touch_callback(opsContact,0);
    event(3); draw();
    hmi_wrapper_igdt_set_touch_permit(false);
    event(5); // lifted while blocked, before the render task retires us
    test.now+=16;
    draw();
    original(gray);
    assert(!opsEvents);
    hmi_wrapper_igdt_set_touch_permit(true);
    draw();
    original(gray);
    assert(test.last==2);
    puts("OK: OPS layer interrupted a gesture, no click on resume, stale grant refused");

    // Reject or preempt the private frame right before the swap.
    const unsigned shown = test.commits;
    test.grant=3; test.reject=true; draw();
    original(gray);
    test.reject=false; test.priority=true; test.grant=4; draw();
    original(green);
    event(3); event(5); draw();
    assert(opsEvents==2 && !ui23_native_target());
    hmi_wrapper_igdt_set_touch_callback(0,0);
    puts("OK: lift during touch suspension did not consume the next OPS tap");
    assert(test.commits==shown && test.last==4);
    hmi_wrapper_igdt_remove_page(UI23_OPS_SCREEN,0);
    test.priority=false; test.grant=5; test.expire=true; draw();
    original(gray);
    assert(test.commits==shown && test.last==5);
    test.expire=false; test.grant=6; vehicle(); draw(); draw();
    assert(ui23_native_target());
    test.fail=true; draw();
    original(gray);
    assert(!test.online && test.last==6);
    IgdtGlTerm();
    assert(!test.online);
    puts("OK: no swap on rejected, covered or expired frame, original scene after VMF loss");
    return 0;
}
#endif
#endif
