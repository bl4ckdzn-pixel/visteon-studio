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
static unsigned forwarded, layouts, devices, audio, bt;
static uint64_t sample_time;
void ui23_receive_at(const uint8_t *p,size_t len,uint64_t stamp) {
    if(p[20]==31 || p[20]==32) {
        assert(running && !socket_open && stamp==sample_time && ui23_host_vmf_idle());
        assert(len==26u+p[24] && !p[25]);
        if(!bt)assert(p[20]==31 && p[21]==0x25 && len==27 && p[26]==5);
        else if(bt==1)assert(p[20]==32 && p[21]==0x27 && len==27 && p[26]==0);
        else assert(bt==2 && p[21]==8 && len==26);
        ++bt;
        return;
    }
    if(p[20]==63) {
        assert(running && !socket_open && stamp==sample_time && ui23_host_vmf_idle());
        assert(p[21]==9 && len==26u+p[24]);
        if(!audio)assert(len==30 && p[26]==0 && p[27]==13);
        else assert(audio==1 && len==32 && p[26]==4 && p[27]==1);
        audio++;
        return;
    }
    if(len==30 && p[20]==12 && p[21]==4) {
        assert(running && !socket_open && p[26]==5 && stamp==sample_time);
        devices++;
        return;
    }
    if(len==31 && p[20]==112) {
        assert(running && !socket_open && p[21]==1 && p[26]==0x0c);
        assert(p[27]==4 && p[28]==4 && p[29]==4 && p[30]==4);
        assert(stamp==sample_time && !ui23_host_vmf_idle());
        layouts++;
        return;
    }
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
    assert(ui23_link_poll(NULL)==UI23_DRAINED && ui23_host_vmf_idle() && forwarded==36);
    data[20]=110; // unrelated group event is not a wake notification
    ui23_host_vmf_report(data,sizeof data,now);
    assert(ui23_link_poll(NULL)==UI23_DRAINED && forwarded==36);
    uint8_t device[30]={2,[20]=12,[21]=4,[24]=4,[26]=5};
    sample_time=now;
    ui23_host_vmf_report(device,sizeof device,now);
    assert(ui23_link_poll(NULL)==UI23_DRAINED && devices==1);
    // The same selector rules apply to the in-process listener. A short
    // status and an unrelated selector never reach the UI or affect focus.
    uint8_t level[30]={2,[20]=63,[21]=9,[24]=4,[26]=0,13,0,11};
    uint8_t mute[32]={2,[20]=63,[21]=9,[24]=6,[26]=4,1,0,1,0,77};
    ui23_host_vmf_report(level,sizeof level,now);
    ui23_host_vmf_report(mute,sizeof mute,now);
    level[26]=4;
    ui23_host_vmf_report(level,sizeof level,now);
    mute[26]=99;
    ui23_host_vmf_report(mute,sizeof mute,now);
    assert(ui23_link_poll(NULL)==UI23_DRAINED && audio==2 && ui23_host_vmf_idle());
    // Only status levels. Strip profile payloads and reject other BT data.
    uint8_t signal[27]={2,[20]=31,[21]=0x25,[24]=1,[26]=5};
    uint8_t battery[27]={2,[20]=32,[21]=0x27,[24]=1,[26]=0};
    uint8_t profile[26+140]={2,[20]=31,[21]=8,[24]=140,[26]=1};
    ui23_host_vmf_report(signal,sizeof signal,now);
    ui23_host_vmf_report(battery,sizeof battery,now);
    ui23_host_vmf_report(profile,sizeof profile,now);
    profile[21]=9;
    ui23_host_vmf_report(profile,sizeof profile,now);
    assert(ui23_link_poll(NULL)==UI23_DRAINED && bt==3 && ui23_host_vmf_idle());
    // A change during rendering must veto the pending frame before polling.
    uint8_t layout[31]={2,[20]=112,[21]=1,[24]=5,[26]=0x0c,4,4,4,4};
    sample_time=now;
    ui23_host_vmf_report(layout,sizeof layout,now);
    assert(!ui23_host_vmf_idle());
    assert(ui23_link_poll(NULL)==UI23_DRAINED && ui23_host_vmf_idle() && layouts==1);
    // A real car: failed receives, odd frames, bursts, silence and a late
    // consumer all happen. The page keeps its session through every one.
    ui23_host_vmf_lost();
    data[20]=12; data[26]=3;
    ui23_host_vmf_report(data,sizeof data,now);
    assert(ui23_link_poll(NULL)==UI23_DRAINED && running && forwarded==37);
    ui23_host_vmf_report(data,sizeof data-1,now);          // truncated: skipped
    uint8_t padded[40]={2,[2]=17,[20]=12,[21]=1,[24]=1,[26]=3};
    ui23_host_vmf_report(padded,sizeof padded,now);        // padded: accepted
    assert(ui23_link_poll(NULL)==UI23_DRAINED && running && forwarded==38);
    static uint8_t big[26+120]={2,[20]=162,[21]=0,[24]=120};
    ui23_host_vmf_report(big,sizeof big,now);              // oversized: skipped
    for(int i=0;i<600;i++)ui23_host_vmf_report(data,sizeof data,now);
    assert(ui23_link_poll(NULL)==UI23_MORE && ui23_link_poll(NULL)==UI23_MORE);
    assert(ui23_link_poll(NULL)==UI23_DRAINED && running && forwarded==638);
    for(int i=0;i<3000;i++)ui23_host_vmf_report(data,sizeof data,now);
    for(int i=0;i<8;i++)assert(ui23_link_poll(NULL)==UI23_MORE);
    assert(ui23_link_poll(NULL)==UI23_DRAINED && running && forwarded==638+2048);
    ui23_host_vmf_report(data,sizeof data,now);
    now+=60000;                                            // parked, no traffic
    sample_time=now-2499;                                  // never dated as fresh
    assert(ui23_link_poll(NULL)==UI23_DRAINED && running && forwarded==639+2048);
    now+=60000;
    assert(ui23_link_poll(NULL)==UI23_DRAINED && running);
    ui23_link_close();
    assert(!running);
    puts("PASS in-process VMF: no second client, bursts, silence, odd frames and event filtering");
}
