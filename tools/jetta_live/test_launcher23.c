/* Run the resident launcher, session and actual renderer together.
 * Only transport and the authorized owner are test doubles. */
#include "launcher23.h"
#include "vmf23.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint64_t now=100, grant, checksum;
static unsigned commit_ms;
static int attempts, connected, fail_rx, draws, releases;
static unsigned head, tail;
static uint8_t messages[64][40];

static void push(unsigned group,unsigned event,const uint8_t *data,unsigned n) {
    assert(tail<64 && n<=14);
    uint8_t *p=messages[tail++];
    p[0]=2;
    p[20]=group;
    p[21]=event;
    p[24]=n;
    memcpy(p+26,data,n);
}
#define MSG(g,e,...) do {const uint8_t d[]={__VA_ARGS__};push(g,e,d,sizeof d);}while(0)
static void fresh(void) {
    MSG(12,1,3);
    MSG(162,6,0,0,0,0,0,0,0);
    MSG(198,0,1,0,0xae,0,0,0,0);
    MSG(112,1,1,255,255,255,255);
    MSG(112,1,3,255,255,255,255);
}
int nw_vmf_connect(const char *name,int a,int b,int count,int size) {
    assert(!connected && !strcmp(name,"ui23_live"));
    assert(a==0 && b==0 && count==100 && size==VMF23_CAPACITY);
    if(++attempts==1)return -1; // Services have not started yet.
    return connected=9;
}
int nw_vmf_register_msg_group(int h,uint16_t n,uint8_t *groups) {
    assert(h==connected && memchr(groups,112,n));
    return 0;
}
int nw_vmf_timed_receive(int h,void *buf,int size,int ms) {
    assert(h==connected && size>=40 && ms>0);
    if(fail_rx)return -1;
    if(head==tail) { head=tail=0; return 0; }
    uint8_t *p=messages[head++];
    memcpy(buf,p,26+p[24]);
    return 26+p[24];
}
int nw_vmf_disconnect(int h) {
    assert(h==connected);
    connected=0;
    return 0;
}
static uint64_t clock_ms(void *ctx) { (void)ctx; return now; }
static uint64_t authorized(void *ctx) { (void)ctx; return grant; }
static int present(void *ctx,uint64_t id,const uint8_t *rgb,uint64_t until) {
    (void)ctx;
    assert(id && id==grant && head==tail && until>now);
    draws++;
    checksum=0;
    for(size_t i=0;i<800*480*3;i+=17)checksum=31*checksum+rgb[i];
    now+=commit_ms;
    commit_ms=0;
    return 1;
}
static void release(void *ctx,uint64_t id) {
    (void)ctx;
    releases++;
    if(id==grant)grant=0;
}
static enum ui23_link_status step(const struct ui23_touch_report *input) {
    return ui23_launcher_step(NULL,input);
}
// Atmel protocol A. An unchanged position may omit both coordinates.
static void touch_pair(int x,int y,uint64_t start,uint64_t end) {
    const struct ui23_event events[]={{3,53,x},{3,54,y},{0,2,0},{0,0,0}};
    struct ui23_touch_report press={grant,start,events,4}, lift={grant,end,events+2,2};
    if(x<0)press=(struct ui23_touch_report){grant,start,events+2,2};
    assert(step(&press)==UI23_PRESENTED);
    commit_ms=20;
    assert(step(&lift)==UI23_PRESENTED);
}
static void check_visible_input(uint64_t menu) {
    commit_ms=20;
    assert(step(NULL)==UI23_PRESENTED && checksum==menu);
    uint64_t first_shown=now;
    // Both events were queued while the host was still showing the VW page.
    touch_pair(186,496,now-15,now-4);
    assert(checksum==menu);
    // A press straddling presentation must not turn its lift into a new press.
    touch_pair(186,496,first_shown-2,now);
    assert(checksum==menu);
    // Redrawing the same page must not discard an otherwise valid touch.
    commit_ms=20;
    assert(step(NULL)==UI23_PRESENTED);
    touch_pair(186,496,now-12,now);
    uint64_t vehicle=checksum;
    assert(vehicle!=menu);
    // The second tap was made before the vehicle page actually appeared.
    touch_pair(42,741,now-6,now-3);
    assert(checksum==vehicle);
    touch_pair(42,741,now,now);
    uint64_t start=checksum;
    assert(start!=vehicle);
    touch_pair(405,60,now,now);
    uint64_t fuel=checksum;
    touch_pair(-1,-1,now,now);
    assert(checksum!=fuel && checksum!=start && fuel!=start);

    // The last report was sampled while the read-only climate alert covered
    // the trip page, then delivered after the trip page returned.
    struct ui23_climate air={.event=UI23_AC,.temp2={42,48},.fan=4,.flow=1,.ac=1,
                             .sampled_ms=now};
    assert(ui23_indicate(grant,&air) && step(NULL)==UI23_PRESENTED);
    for(int i=0;i<4;i++) {
        now+=1000;
        fresh();
        if(i==3)commit_ms=20;
        assert(step(NULL)==UI23_PRESENTED);
    }
    uint64_t restored=checksum;
    touch_pair(405,60,now-50,now-3);
    assert(checksum==restored);
    touch_pair(405,60,now,now);
    assert(checksum!=restored);
}

static void check_xy_start(const struct ui23_host *host,uint64_t menu) {
    int before=draws;
    assert(!ui23_launcher_ready() && !ui23_launcher_start_xy(NULL));
    assert(ui23_launcher_start_xy(host) && !ui23_launcher_start_xy(host));
    assert(!ui23_launcher_ready());
    MSG(110,200,2);
    MSG(12,1,3);
    assert(step(NULL)==UI23_DRAINED && !ui23_launcher_ready());
    // An early offer is retired. The host keeps only its intent to launch.
    grant=101;
    MSG(162,6,0,0,0,0,0,0,0);
    assert(step(NULL)==UI23_DRAINED && !grant && !ui23_launcher_ready());
    fresh();
    for(int i=0;i<27;i++)MSG(12,1,3);
    assert(step(NULL)==UI23_MORE && !ui23_launcher_ready());
    assert(step(NULL)==UI23_DRAINED && ui23_launcher_ready());
    grant=101;
    assert(step(NULL)==UI23_DRAINED && !grant && !ui23_launcher_ready());
    assert(step(NULL)==UI23_DRAINED && ui23_launcher_ready());
    // Parking can begin after the query, before the first frame.
    grant=102;
    MSG(112,1,0x4b,1,1);
    assert(step(NULL)==UI23_DRAINED && !grant && !ui23_launcher_ready());
    MSG(112,1,0x4b,2,0,0);
    assert(step(NULL)==UI23_DRAINED && ui23_launcher_ready() && draws==before);
    grant=103;
    assert(step(NULL)==UI23_PRESENTED && !ui23_launcher_ready() && checksum==menu);
    // Raw reports cannot cancel or complete an XY gesture.
    const struct ui23_touch_report bad={.serial=grant,.sampled_ms=now};
    ui23_touch(grant,UI23_DOWN,310,300);
    assert(step(&bad)==UI23_PRESENTED && grant==103 && checksum==menu);
    ui23_touch(grant,UI23_UP,310,300);
    assert(step(NULL)==UI23_PRESENTED && checksum!=menu);
    MSG(112,1,3,255,12,255,255);
    assert(step(NULL)==UI23_DRAINED && !grant && !ui23_launcher_ready());
    MSG(112,1,3,255,255,255,255);
    assert(step(NULL)==UI23_DRAINED && ui23_launcher_ready());
    now+=2500;
    assert(!ui23_launcher_ready());
    ui23_launcher_stop();
    assert(!connected && !ui23_launcher_ready());
}

int main(int argc,char **argv) {
    assert(argc==2);
    FILE *f=fopen(argv[1],"r");
    assert(f);
    int cal[9];
    for(unsigned i=0;i<9;i++)assert(fscanf(f,"%d",&cal[i])==1);
    fclose(f);
    struct ui23_host host={NULL,clock_ms,authorized,present,release};
    assert(!ui23_launcher_start(&host,(int[9]){0}));
    assert(ui23_launcher_start(&host,cal) && !ui23_launcher_start(&host,cal));
    assert(step(NULL)==UI23_LINK_LOST && attempts==1 && !draws);
    now+=99;
    assert(step(NULL)==UI23_LINK_LOST && attempts==1);
    now++;
    MSG(110,200,2);
    fresh();
    assert(step(NULL)==UI23_DRAINED && !draws && ui23_vehicle_status()==UI23_CLEAR);
    assert(step(NULL)==UI23_DRAINED && attempts==2);
    // The VW display still owns everything until the test host offers both.
    grant=1;
    assert(step(NULL)==UI23_PRESENTED && draws==1);
    uint64_t menu=checksum;
    const struct ui23_event events[]={{3,53,186},{3,54,496},{0,2,0},{0,0,0}};
    struct ui23_touch_report down={grant,now,events,4}, up={grant,now,events+2,2};
    assert(step(&down)==UI23_PRESENTED && checksum==menu);
    for(int i=0;i<32;i++)MSG(12,1,3);
    MSG(112,1,0x4b,1,1); // Request behind a full batch. No lift may reach UI.
    assert(step(&up)==UI23_MORE && draws==2);
    assert(step(&up)==UI23_DRAINED && !grant && releases==1 && draws==2);
    MSG(112,1,0x4b,2,0,0);
    assert(step(NULL)==UI23_DRAINED && connected && attempts==2);
    grant=1;
    assert(step(NULL)==UI23_DRAINED && !grant);
    grant=2;
    assert(step(&up)==UI23_PRESENTED && checksum==menu);
    down.serial=up.serial=grant;
    assert(step(&down)==UI23_PRESENTED && step(&up)==UI23_PRESENTED && checksum!=menu);
    MSG(162,6,0,0,0,0,0,0,1);
    MSG(112,1,1,255,20,255,255);
    assert(step(NULL)==UI23_DRAINED && !grant);
    MSG(162,6,0,0,0,0,0,0,0);
    grant=3;
    assert(step(NULL)==UI23_DRAINED && !grant && ui23_vehicle_status()==UI23_PARKING);
    MSG(112,1,1,255,255,255,255);
    assert(step(NULL)==UI23_DRAINED && attempts==2);
    grant=4;
    assert(step(NULL)==UI23_PRESENTED);
    grant=0;
    assert(step(NULL)==UI23_DRAINED && connected);
    MSG(110,200,1);
    MSG(110,200,2);
    fresh();
    assert(step(NULL)==UI23_DRAINED && attempts==2);
    grant=5;
    assert(step(NULL)==UI23_PRESENTED);
    fail_rx=1;
    assert(step(NULL)==UI23_LINK_LOST && !connected && !grant);
    fail_rx=0;
    now+=100;
    MSG(162,6,0,0,0,0,0,0,0);
    MSG(198,0,1,0,0xae,0,0,0,0);
    grant=6;
    assert(step(NULL)==UI23_DRAINED && !grant && attempts==3);
    fresh();
    assert(step(NULL)==UI23_DRAINED && ui23_vehicle_status()==UI23_CLEAR);
    grant=7;
    check_visible_input(menu);
    assert(step(NULL)==UI23_PRESENTED);
    now--;
    assert(step(NULL)==UI23_LINK_LOST && !grant && !connected);
    ui23_launcher_stop();
    assert(step(NULL)==UI23_LINK_LOST && attempts==3);
    check_xy_start(&host,menu);
    puts("PASS resident launcher: cold boot, late focus, calibrated and XY touch, parking, wake, reconnect");
}
