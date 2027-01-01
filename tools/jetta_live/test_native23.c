/* Integration test in its own process. Traffic, OEM focus and the GLES
 * driver are test doubles. Exercise the real page, loader and renderer. */
#include "native23.h"
#include "texture23.h"
#include "igdt23.h"
#include "vmf23.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>

static struct {
    uint64_t now,epoch,candidate,visible,checksum,previous;
    unsigned committed,retired,navigated,uploads;
    int unlocked,front,input,held,interrupt,reject,fail_rx,online,lose_after_offer;
    int offer_on_disconnect;
} app;
static uint8_t queue[64][40];
static uint8_t screens[UI23_LAYER_COUNT];
static int head,tail;
static void push(uint8_t group,uint8_t op,const uint8_t *p,unsigned n) {
    assert(tail<64 && n<=14);
    uint8_t *q=queue[tail++];
    q[0]=2;q[20]=group;q[21]=op;q[24]=n;
    memcpy(q+26,p,n);
}
#define EVENT(g,e,...) do {const uint8_t p[]={__VA_ARGS__};push(g,e,p,sizeof p);}while(0)
static void vehicle(void) {
    EVENT(12,1,3);
    EVENT(162,6,0,0,0,0,0,0,0);
    EVENT(198,0,1,0,0xae,0,0,0,0);
    EVENT(112,1,1,255,255,255,255);
    EVENT(112,1,3,255,255,255,255);
}
int nw_vmf_connect(const char *name,int a,int b,int count,int size) {
    assert(!app.online && !strcmp(name,"ui23_live") && !a && !b && count==100 && size==4096);
    app.online=1;
    return 5;
}
int nw_vmf_register_msg_group(int h,uint16_t n,uint8_t *groups) {
    assert(h==5 && memchr(groups,112,n));
    return 0;
}
int nw_vmf_timed_receive(int h,void *buf,int size,int ms) {
    assert(h==5 && size>=40 && ms>0);
    if(app.fail_rx)return -1;
    if(head==tail){head=tail=0;return 0;}
    uint8_t *p=queue[head++];
    memcpy(buf,p,26+p[24]);
    return 26+p[24];
}
int nw_vmf_disconnect(int h) {
    assert(app.online && h==5);
    app.online=0;
    if(app.offer_on_disconnect)app.epoch++;
    return 0;
}
static uint64_t clock_ms(void *ctx) {assert(ctx==&app);return app.now;}
static uint64_t focused(void *ctx) {
    assert(ctx==&app);
    uint64_t id=app.unlocked && app.front && app.input ? app.epoch : 0;
    if(id && app.lose_after_offer) {
        // Another batch arrives and input is revoked just after the offer.
        app.lose_after_offer=app.input=0;
        for(int i=0;i<32;i++)EVENT(12,1,3);
    }
    return id;
}
static unsigned back_texture(void *ctx,uint64_t id) {
    assert(id && id==focused(ctx) && !tail);
    return 17;
}
static unsigned bound=22;
static int alignment=4;
#include "test_gles23.h"
unsigned char glIsTexture(unsigned id) {return id==17 || id==22;}
unsigned glGetError(void) {return 0;}
void glGetIntegerv(unsigned p,int *v) {
    if(viv_integer(p,v))return;
    assert(p==0x8069 || p==0x0cf5);
    *v=p==0x8069?(int)bound:alignment;
}
void glBindTexture(unsigned target,unsigned id) {
    assert(target==0x0de1 && glIsTexture(id));
    bound=id;
}
void glPixelStorei(unsigned p,int v) {assert(p==0x0cf5);alignment=v;}
void glTexSubImage2D(unsigned t,int l,int x,int y,int w,int h,unsigned f,unsigned ty,const void *pixels) {
    assert(t==0x0de1 && !l && !x && y>=0 && w==800 && h>0 && y+h<=480 && f==0x1907 && ty==0x1401);
    assert(bound==17 && alignment==1 && pixels && focused(&app));
    static uint8_t rgb[800*480*3];           // only the changed rows arrive
    memcpy(rgb+y*2400,pixels,(size_t)h*2400);
    app.candidate=0;
    for(int i=0;i<800*480*3;i+=17)app.candidate=app.candidate*31+rgb[i];
    assert(app.candidate);
    app.uploads++;
    if(app.interrupt==1)app.front=0;
    if(app.interrupt==2)screens[UI23_OPS_LAYER]=UI23_OPS_SCREEN;
}
static int publish(void *ctx,uint64_t id,unsigned tex,uint64_t deadline,int *held) {
    assert(id==focused(ctx) && tex==17 && app.now<deadline && bound==22 && alignment==4);
    if(app.reject)return 0;
    app.visible=id;
    app.committed++;
    app.checksum=app.candidate;
    *held=app.held;
    return 1;
}
static void retire(void *ctx,uint64_t id) {
    assert(ctx==&app && id>app.previous && (!app.visible || app.visible==id));
    app.visible=0;
    app.previous=id;
    app.retired++;
}
static void navigate(void *ctx,enum ui23_destination d) {
    assert(ctx==&app && d==UI23_CONNECT && !app.visible && app.previous==app.epoch);
    app.navigated++;
}
static enum ui23_page_result send_touch(uint64_t target,enum ui23_contact p,int x,int y) {
    struct ui23_page_contact e={target,app.now,p,x,y};
    return ui23_native_tick(&e);
}
#define TICK(result) assert(ui23_native_tick(NULL)==(result))
static void resume(void) {
    app.epoch++;
    app.front=app.input=1;
    TICK(UI23_VISIBLE);
    assert(app.visible==app.epoch && ui23_native_target());
}
static void interrupted_lift(int covered,int wrong_target,int future) {
    // Press App-Connect. The lift is already in the display FIFO when
    // either the layer stack or a VMF popup revokes this generation.
    uint64_t tag=ui23_native_target();
    app.held=1;
    assert(ui23_igdt_post(tag,app.now,650,100,1));
    assert(ui23_igdt_pump()==UI23_VISIBLE);
    app.held=0;
    ++app.now;
    assert(ui23_igdt_post(tag+wrong_target,app.now+future,650,100,3));
    if(covered)screens[UI23_OPS_LAYER]=UI23_OPS_SCREEN;
    EVENT(112,1,0x4b,1,1,0);
    assert(ui23_igdt_pump()==UI23_HIDDEN);
    assert(!app.visible && !app.navigated && !ui23_native_target());
    screens[UI23_OPS_LAYER]=UI23_LAYER_EMPTY;
    EVENT(112,1,0x4b,2,0,0);
    TICK(UI23_HIDDEN);
    resume();
    tag=ui23_native_target();
    if(wrong_target || future) {
        // An unrelated or invalid lift cannot clear the retired hold.
        assert(send_touch(tag,UI23_DOWN,650,100)==UI23_VISIBLE);
        assert(send_touch(tag,UI23_UP,650,100)==UI23_VISIBLE);
        assert(!app.navigated);
    }
    assert(send_touch(tag,UI23_DOWN,650,100)==UI23_VISIBLE);
    assert(send_touch(tag,UI23_UP,650,100)==UI23_HIDDEN && app.navigated==1);
    app.navigated=0;
    resume();
}
int native23_cases(void) {
    const struct ui23_page_port port={&app,clock_ms,focused,back_texture,publish,retire,navigate};
    app.now=100;
    app.epoch=1;
    memset(screens,UI23_LAYER_EMPTY,sizeof screens);
    screens[0]=UI23_VEHICLE_SCREEN;
    assert(!ui23_igdt_start(&port,screens,sizeof screens-1,UI23_VEHICLE_SCREEN));
    assert(!ui23_igdt_start(&port,screens,sizeof screens,UI23_OPS_SCREEN));
    assert(!ui23_native_prepare(&app,NULL));
    assert(ui23_native_prepare(&app,clock_ms));
    assert(!ui23_native_prepare(&app,clock_ms));
    TICK(UI23_HIDDEN);
    assert(app.online);
    app.fail_rx=1;
    TICK(UI23_OFFLINE); // No display callbacks during preparation.
    assert(!app.online && !app.retired && !ui23_native_target());
    app.fail_rx=0;
    app.now+=110;
    TICK(UI23_HIDDEN);
    ui23_native_stop();
    assert(!app.online);
    TICK(UI23_OFFLINE);
    assert(ui23_native_prepare(&app,clock_ms));
    EVENT(110,200,2);
    vehicle();
    TICK(UI23_HIDDEN);
    assert(app.online && !app.uploads && !ui23_native_target());
    assert(send_touch(4,UI23_DOWN,310,300)==UI23_HIDDEN);
    struct ui23_page_port foreign=port;
    foreign.ctx=0;
    assert(!ui23_native_start(&foreign));
    assert(ui23_igdt_start(&port,screens,sizeof screens,UI23_VEHICLE_SCREEN));
    assert(!ui23_native_start(&port));
    assert(ui23_vehicle_status()==UI23_CLEAR && app.online);
    app.input=app.front=1;
    TICK(UI23_HIDDEN); // Wake and fresh readings during the OEM lock screen.
    app.unlocked=1;app.input=0;
    TICK(UI23_HIDDEN);
    app.front=0;app.input=1;
    TICK(UI23_HIDDEN);
    assert(!app.uploads && !ui23_native_target());
    // A stale foreground notification must not survive a covering screen.
    app.front=1;
    screens[UI23_OPS_LAYER]=UI23_OPS_SCREEN;
    for(int i=0;i<32;i++)EVENT(12,1,3);
    TICK(UI23_PENDING);
    screens[UI23_OPS_LAYER]=UI23_LAYER_EMPTY;
    TICK(UI23_HIDDEN);
    assert(!app.uploads);
    // An OPS pulse can arrive between the host offer and our first draw.
    // A clean final snapshot cannot revive that offer, even next tick.
    app.epoch++;
    EVENT(112,1,0x4b,1,1,0);
    EVENT(112,1,0x4b,2,0,0);
    TICK(UI23_HIDDEN);
    assert(app.previous==app.epoch && ui23_vehicle_status()==UI23_CLEAR);
    TICK(UI23_HIDDEN);
    assert(!app.uploads && !ui23_native_target());
    // The same veto applies to a front bank signal spanning two batches.
    app.epoch++;
    EVENT(112,1,1,255,16,255,255);
    for(int i=0;i<31;i++)EVENT(12,1,3);
    EVENT(112,1,1,255,255,255,255);
    TICK(UI23_PENDING);
    assert(app.previous==app.epoch && ui23_vehicle_status()==UI23_PARKING);
    TICK(UI23_HIDDEN);
    assert(!app.uploads && !ui23_native_target());
    // Focus is offered while the queue is still draining. A lost link
    // before the first frame must invalidate that serial too.
    unsigned before_loss=app.retired;
    app.epoch++;
    for(int i=0;i<32;i++)EVENT(12,1,3);
    TICK(UI23_PENDING);
    app.fail_rx=1;
    TICK(UI23_OFFLINE);
    assert(!app.online && !ui23_native_target());
    app.fail_rx=0;
    app.now+=110;
    vehicle();
    TICK(UI23_HIDDEN);
    assert(app.online && ui23_vehicle_status()==UI23_CLEAR);
    assert(send_touch(0,UI23_DOWN,650,100)==UI23_HIDDEN);
    assert(send_touch(0,UI23_UP,650,100)==UI23_HIDDEN);
    assert(!app.uploads && !app.committed && !app.visible && !ui23_native_target());
    assert(app.previous==app.epoch && app.retired==before_loss+1 && !app.navigated);
    resume();
    // The display stack can change before VMF reports parking. Recheck
    // after the texture upload even when the host grant is unchanged.
    unsigned before=app.committed;
    ui23_texture_reset();        // an unchanged picture is not uploaded again
    app.interrupt=2;
    TICK(UI23_HIDDEN);
    assert(!app.visible && !ui23_native_target() && app.committed==before);
    app.interrupt=0;
    screens[UI23_OPS_LAYER]=UI23_LAYER_EMPTY;
    TICK(UI23_HIDDEN);
    resume();
    uint64_t stale=ui23_native_target();
    app.held=1;
    assert(ui23_igdt_post(stale,app.now,310,300,1));
    assert(ui23_igdt_pump()==UI23_VISIBLE);
    screens[UI23_OPS_LAYER]=UI23_OPS_SCREEN;
    // The display callback reports the physical lift while OPS is on top.
    // The render thread only sees the interruption on the next frame.
    app.held=0;
    app.now+=4;
    assert(ui23_igdt_post(0,app.now,310,300,0x40000003u));
    app.now+=16;
    assert(!ui23_native_target());
    assert(ui23_igdt_pump()==UI23_HIDDEN && !app.visible);
    screens[UI23_OPS_LAYER]=UI23_LAYER_EMPTY;
    assert(ui23_igdt_pump()==UI23_HIDDEN);
    resume();
    // The first real tap works without a second synthetic release.
    uint64_t next=ui23_native_target();
    assert(ui23_igdt_post(next,app.now,650,100,1));
    assert(ui23_igdt_post(next,app.now,650,100,3));
    assert(ui23_igdt_pump()==UI23_VISIBLE);
    assert(ui23_igdt_pump()==UI23_HIDDEN && app.navigated==1);
    app.navigated=0;
    resume();
    interrupted_lift(0,0,0);
    interrupted_lift(1,0,0);
    interrupted_lift(1,1,0);
    interrupted_lift(0,0,1);
    uint64_t menu=app.checksum,tag=ui23_native_target();
    assert(ui23_igdt_post(tag,app.now,310,300,1));
    assert(ui23_igdt_pump()==UI23_VISIBLE);
    assert(ui23_igdt_post(tag,app.now,310,300,3));
    // A ParkPilot request is behind a full batch of other messages.
    for(int i=0;i<32;i++)EVENT(12,1,3);
    EVENT(112,1,0x4b,1,1);
    unsigned count=app.committed;
    assert(ui23_igdt_pump()==UI23_PENDING);
    assert(ui23_igdt_pump()==UI23_HIDDEN);
    assert(!app.visible && app.committed==count && !ui23_native_target());
    EVENT(112,1,0x4b,1,0);
    TICK(UI23_HIDDEN);
    EVENT(112,1,0x4b,2,0,0);
    TICK(UI23_HIDDEN); // Retired epoch cannot show again.
    app.held=1;
    resume();
    assert(app.checksum==menu && tag!=ui23_native_target());
    assert(send_touch(tag,UI23_UP,310,300)==UI23_VISIBLE);
    tag=ui23_native_target();
    app.held=0;
    assert(send_touch(tag,UI23_UP,310,300)==UI23_VISIBLE);
    assert(send_touch(tag,UI23_DOWN,310,300)==UI23_VISIBLE);
    assert(send_touch(tag,UI23_UP,310,300)==UI23_VISIBLE);
    assert(!ui23_native_target()); // Destination not yet displayed.
    TICK(UI23_VISIBLE);
    assert(app.checksum!=menu && tag!=ui23_native_target());
    uint64_t vehicle_view=app.checksum;
    // Same clock tick, earlier page. No part of the gesture is delivered.
    assert(send_touch(tag,UI23_DOWN,100,10)==UI23_VISIBLE);
    assert(send_touch(tag,UI23_UP,100,10)==UI23_VISIBLE);
    TICK(UI23_VISIBLE);
    assert(app.checksum==vehicle_view);
    // Pause must work immediately, independently of the VMF reader.
    app.front=0;
    ui23_native_pause();
    assert(!app.visible && !ui23_native_target());
    resume();
    EVENT(162,6,0,0,0,0,0,0,1);
    EVENT(112,1,3,255,10,255,255);
    TICK(UI23_HIDDEN);
    EVENT(162,6,0,0,0,0,0,0,0);
    TICK(UI23_HIDDEN);
    EVENT(112,1,3,255,255,255,255);
    resume();
    EVENT(112,1,1,9,255,255,255);
    TICK(UI23_HIDDEN);
    EVENT(112,1,1,255,255,255,255);
    resume();
    // The page disappears between staging and committing.
    count=app.committed;
    ui23_texture_reset();        // an unchanged picture is not uploaded again
    app.interrupt=1;
    TICK(UI23_HIDDEN);
    assert(!app.visible && app.committed==count && bound==22 && alignment==4);
    app.interrupt=0;
    app.front=1;
    TICK(UI23_HIDDEN);
    app.epoch++;
    app.reject=1;
    TICK(UI23_HIDDEN);
    assert(!ui23_native_target() && app.committed==count);
    app.reject=0;
    resume();
    app.input=0;
    TICK(UI23_HIDDEN);
    assert(!app.visible);
    resume();
    app.unlocked=0;
    TICK(UI23_HIDDEN);
    assert(!app.visible);
    app.unlocked=1;
    TICK(UI23_HIDDEN);
    resume();
    // Expiry during a long gap must revoke even if the owner still
    // reports the old epoch. Fresh traffic cannot revive that epoch.
    app.now+=1400;
    vehicle();
    TICK(UI23_HIDDEN);
    assert(!ui23_native_target() && !app.visible);
    TICK(UI23_HIDDEN);
    resume();
    // Closing the old page may leave a different grant on the owner.
    // Revoke only the serial that was active when the poll began.
    uint64_t closing=app.epoch;
    app.offer_on_disconnect=app.fail_rx=1;
    TICK(UI23_OFFLINE);
    assert(!app.online && !app.visible && app.previous==closing && app.epoch>closing);
    app.offer_on_disconnect=app.fail_rx=0;
    app.now+=110;
    TICK(UI23_HIDDEN); // Focus offered first. No opening without fresh readings.
    vehicle();
    TICK(UI23_VISIBLE);
    assert(app.checksum==menu);
    tag=ui23_native_target();
    assert(send_touch(tag,UI23_DOWN,650,100)==UI23_VISIBLE);
    assert(send_touch(tag,UI23_UP,650,100)==UI23_HIDDEN);
    assert(!app.visible && app.navigated==1);
    TICK(UI23_HIDDEN);
    resume();
    ui23_native_stop();
    TICK(UI23_OFFLINE);
    assert(!app.online && !app.visible);
    memset(screens,0,sizeof screens); // No access to the retired stack.
    assert(ui23_native_start(&port));
    vehicle();
    TICK(UI23_HIDDEN); // Same epoch used before shutdown.
    resume();
    // Input focus can disappear while a lift waits for the queue to drain.
    // Seeing it return with the old epoch must never complete the tap.
    tag=ui23_native_target();
    assert(send_touch(tag,UI23_DOWN,310,300)==UI23_VISIBLE);
    for(int i=0;i<32;i++)EVENT(12,1,3);
    assert(send_touch(tag,UI23_UP,310,300)==UI23_PENDING);
    app.input=0;
    assert(!ui23_native_target());
    app.input=1;
    assert(send_touch(tag,UI23_UP,310,300)==UI23_HIDDEN);
    assert(!app.visible && app.previous==app.epoch);
    assert(send_touch(0,UI23_UP,310,300)==UI23_HIDDEN);
    // An offer can also expire while draining BEFORE the first frame.
    app.epoch++;
    app.lose_after_offer=1;
    TICK(UI23_PENDING);
    assert(!app.input);
    app.input=1;
    TICK(UI23_HIDDEN);
    assert(!app.visible && app.previous==app.epoch);
    resume();

    // The last ParkPilot contact lifts while the next page is being
    // granted. Its UP may end the hold but cannot tap the page.
    EVENT(112,1,0x4b,1,1);
    TICK(UI23_HIDDEN);
    app.held=1;
    assert(send_touch(0,UI23_DOWN,310,300)==UI23_HIDDEN);
    EVENT(112,1,0x4b,2,0,0);
    app.held=0;
    app.epoch++;
    assert(!ui23_igdt_post(0,app.now,310,300,1));
    assert(ui23_igdt_post(0,app.now,310,300,3));
    assert(ui23_igdt_pump()==UI23_VISIBLE);
    tag=ui23_native_target();
    assert(tag && app.visible==app.epoch);
    // The same release position must not activate after IGDT cancels a
    // capture, even if the finger moved back into the original rectangle.
    const uint32_t cancelled[]={0x40000003u,0x80000003u,0xc0000003u};
    for(unsigned i=0;i<3;i++) {
        assert(ui23_igdt_post(tag,app.now,310,300,1));
        if(i==1)assert(ui23_igdt_post(tag,app.now,820,490,0x80000000u));
        assert(ui23_igdt_post(tag,app.now,310,300,cancelled[i]));
        assert(ui23_igdt_pump()==UI23_VISIBLE);
        if(i==1)assert(ui23_igdt_pump()==UI23_VISIBLE);
        assert(ui23_igdt_pump()==UI23_VISIBLE);
        assert(ui23_native_target()==tag);
    }
    assert(ui23_igdt_post(tag,app.now,310,300,1));
    assert(ui23_igdt_post(tag,app.now,310,300,0));
    assert(ui23_igdt_post(tag,app.now,310,300,3));
    for(int i=0;i<32;i++)EVENT(12,1,3);
    assert(ui23_igdt_pump()==UI23_PENDING);
    for(int i=0;i<3 && ui23_native_target()==tag;i++)assert(ui23_igdt_pump()==UI23_VISIBLE);
    assert(ui23_native_target()!=tag); // The first fresh tap changed page.
    TICK(UI23_VISIBLE);
    uint64_t fresh=ui23_native_target();
    assert(fresh && fresh!=tag);
    // Wrap the ring. A lost event retires the page before any touch.
    for(int i=0;i<60;i++)assert(ui23_igdt_post(fresh,app.now,310,300,i?0:1));
    // Movement alone leaves room for the lift; anything else can still fill it.
    int full=0;
    for(int i=0;i<64 && !full;i++)full=!ui23_igdt_post(fresh,app.now,820,490,0x80000000u);
    assert(full && !ui23_igdt_post(fresh,app.now,310,300,3));
    assert(ui23_igdt_pump()==UI23_HIDDEN);
    assert(!app.visible && !ui23_native_target());
    resume();
    assert(ui23_igdt_post(fresh,app.now,310,300,1));
    assert(ui23_igdt_post(fresh,app.now,310,300,3));
    tag=ui23_native_target();
    assert(ui23_igdt_pump()==UI23_VISIBLE && ui23_native_target()==tag);
    ui23_native_stop();
    puts("PASS UI23 native page: locked boot, joint focus, GLES upload, touch, ParkPilot and OEM return (mock owner, VMF and GL)");
    return 0;
}
#ifndef VST_TEST_INIT
int main(void) {return native23_cases();}
#endif
