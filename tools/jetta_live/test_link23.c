#include "link23.h"
#include "host_vmf23.h"
#include "vmf23.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Replace the VMF ABI and the renderer with deterministic test endpoints.
static uint64_t now;
static int running, socket_open, refused,queued,timeout,bytes,delivered,seen;
static int inputs,frames,grant;
static const struct ui23_touch_report touch={.serial=1};
void ui23_input_report(const struct ui23_touch_report *r) {
    assert(!queued && running && r==&touch && seen==36 && !frames);
    inputs++;
}
int ui23_draw_granted(void){
    assert(!queued && running && inputs==1);
    frames++;
    return grant;
}
static uint64_t clock_ms(void *unused){ (void)unused; return now; }
static struct ui23_host host={.milliseconds=clock_ms};
int ui23_start(const struct ui23_host *h,const char *font,const char *atlas) {
    assert(!running && h==&host && !font && !atlas);
    running=1;
    return 1;
}
void ui23_stop(void){ assert(running); running=0; }
int nw_vmf_connect(const char *name,int a,int b,int depth,int size) {
    assert(!socket_open && !strcmp(name,"ui23_live") && !a && !b);
    assert(depth==100 && size==VMF23_CAPACITY);
    socket_open=1;
    return 7;
}
int nw_vmf_register_msg_group(int h,uint16_t n,uint8_t *groups) {
    assert(h==7 && memchr(groups,112,n) && memchr(groups,162,n) && memchr(groups,198,n));
    return refused;
}
int nw_vmf_disconnect(int h) {
    assert(h==7 && socket_open && (refused || !running));
    socket_open=0;
    return 0;
}
int nw_vmf_timed_receive(int h,void *buf,int size,int ms) {
    assert(h==7 && ms>0 && ms<=10 && size==VMF23_CAPACITY);
    now+=timeout;
    if(!queued)return 0;
    queued--;
    uint8_t packet[27]={2,[20]=12,[21]=1,[24]=1,[26]=3};
    memcpy(buf,packet,sizeof packet);
    return bytes;
}
void ui23_receive(const uint8_t *p,size_t len) {
    assert(running && socket_open && len==27 && p[20]==12);
    delivered++;
}
static unsigned forwarded;
static uint64_t sample_time;
void ui23_receive_at(const uint8_t *p,size_t len,uint64_t stamp) {
    assert(running && !socket_open && len==27 && p[20]==12 && p[26]==3 && !p[2]);
    assert(stamp==sample_time);
    forwarded++;
}
static void inspect(const uint8_t *p,size_t len) {
    assert(len==27 && p[26]==3 && delivered==seen+1);
    seen++;
}
static void lost(void) {
    assert(ui23_link_poll(NULL)==UI23_LINK_LOST);
    assert(!running && !socket_open);
    ui23_link_close();
}
int main(void) {
    lost();
    refused=1;
    assert(!ui23_link_open(&host) && !running && !socket_open);
    refused=0;
    assert(ui23_link_open(&host) && !ui23_link_open(&host));
    queued=36; bytes=27;
    assert(ui23_link_frame(inspect,&touch)==UI23_MORE && seen==32 && !inputs && !frames);
    assert(ui23_link_frame(inspect,&touch)==UI23_DRAINED && seen==36 && inputs==1 && frames==1);
    grant=1;
    assert(ui23_link_frame(NULL,NULL)==UI23_PRESENTED && frames==2);
    now+=2499;
    assert(ui23_link_poll(NULL)==UI23_DRAINED);
    now++; lost();
    int bad[]={-1,25,26,VMF23_CAPACITY+1};
    for(unsigned i=0;i<sizeof bad/sizeof bad[0];i++) {
        assert(ui23_link_open(&host));
        queued=1; bytes=bad[i]; lost();
    }
    assert(ui23_link_open(&host));
    now--; lost();
    assert(ui23_link_open(&host));
    timeout=2500; queued=1; bytes=27; lost();
    assert(delivered==36);
    assert(ui23_link_frame(NULL,&touch)==UI23_LINK_LOST && frames==2 && inputs==1);
    puts("PASS LS link: bounded batches, disconnect, stale, rollback, malformed, registration");
    assert(ui23_host_vmf_start() && !ui23_host_vmf_start());
    uint8_t data[27]={2,[2]=17,[20]=12,[21]=1,[24]=1,[26]=3};
    sample_time=now;
    for(unsigned i=0;i<36;i++)ui23_host_vmf_report(data,sizeof data,now);
    data[26]=0; // transport must not retain the sender's buffer
    assert(!ui23_host_vmf_idle() && ui23_link_open(&host) && !socket_open);
    now+=50;
    assert(ui23_link_poll(NULL)==UI23_MORE && !ui23_host_vmf_idle() && forwarded==32);
    assert(ui23_link_poll(NULL)==UI23_DRAINED && ui23_host_vmf_idle() && forwarded==36);
    data[20]=110; // unrelated group event is not a wake notification
    ui23_host_vmf_report(data,sizeof data,now);
    assert(ui23_link_poll(NULL)==UI23_DRAINED && forwarded==36);
    ui23_host_vmf_lost();
    assert(!ui23_host_vmf_idle());
    lost();
    data[20]=12; data[26]=3;
    assert(ui23_link_open(&host));
    ui23_host_vmf_report(data,sizeof data-1,now);
    lost();
    assert(ui23_link_open(&host));
    for(int i=0;i<600;i++)ui23_host_vmf_report(data,sizeof data,now);
    lost();
    ui23_host_vmf_report(data,sizeof data,now);
    now+=2500;
    assert(ui23_link_open(&host));
    lost();
    assert(ui23_link_open(&host));
    ui23_host_vmf_report(data,sizeof data,now+1);
    lost();
    assert(ui23_link_open(&host));
    sample_time=now;
    ui23_host_vmf_report(data,sizeof data,sample_time);
    assert(ui23_link_poll(NULL)==UI23_DRAINED && forwarded==37);
    ui23_link_close();
    puts("PASS in-process VMF: no second client, freshness, overflow, event filtering and loss");
}
