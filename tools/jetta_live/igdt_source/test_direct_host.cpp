// RAM only. Public VmfRouter -> application listener -> UI23 link -> embedded
// renderer. The host may revoke its test grant at any time. No VMF socket.
#include "ui23_vmf_listener.h"
extern "C" {
#include "link23.h"
}
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

extern "C" int nw_vmf_connect(const char*,int,int,int,int) { abort(); }
extern "C" int nw_vmf_register_msg_group(int,uint16_t,uint8_t*) { abort(); }
extern "C" int nw_vmf_timed_receive(int,void*,int,int) { abort(); }
extern "C" int nw_vmf_disconnect(int) { abort(); }

namespace {
uint64_t now=100,grant;
unsigned frames,releases;
VmfRouter router;
uint64_t tick(void*) { return now; }
uint64_t authorized(void*) { return grant; }
int present(void*,uint64_t session,const uint8_t* pixels,uint64_t until) {
    assert(pixels && session && session==grant && until>now && ui23_host_vmf_idle());
    ++frames;
    return 1;
}
void release(void*,uint64_t session) {
    assert(session);
    if(session==grant)grant=0;
    ++releases;
}

void sendSample(uint8_t* raw,unsigned n) {
    uint8_t packet[VMF_RX_BUF_SIZE];
    assert(n>=4 && n-4<256);
    raw[3]=n-4;
    assert(VmfPackMsg(packet,raw,n));
    router.Dispatch(packet);
}
#define REPORT(g,e,...) do { uint8_t raw[]={g,e,0,0,__VA_ARGS__};sendSample(raw,sizeof raw); }while(0)
void drain() { assert(ui23_link_frame(NULL,NULL)==UI23_DRAINED); }
void show(unsigned generation) {
    grant=generation;
    assert(ui23_link_frame(NULL,NULL)==UI23_PRESENTED);
}
void interrupted(unsigned count) {
    assert(!ui23_host_vmf_idle());
    drain();
    assert(!grant && frames==count && releases==count && ui23_vehicle_status()==UI23_PARKING);
}
}

int main() {
    const ui23_host host={NULL,tick,authorized,present,release};
    assert(Ui23VmfListener::Attach(router,tick,NULL));
    assert(ui23_link_open(&host));
    REPORT(12,4,5,0,0,0);
    REPORT(16,3,6,0x1a,0x90,0);
    REPORT(198,0,1,2,0xbd,0,0,0,125,0,0,0,0);
    REPORT(198,0,1,2,0xc0,0,0,0x25,8,0,0,0,0);
    REPORT(198,0,1,2,0xe4,0,0,0,45,0,0,0,0);
    drain();
    assert(!ui23_signal_mask() && !frames && ui23_vehicle_status()==UI23_WAITING);
    REPORT(12,1,3);
    REPORT(162,6,0,0,0,0,0,0,0);
    REPORT(198,0,1,2,0xae,0,0,0,0,0,0,0,0);
    REPORT(112,1,0x0c,4,4,0,0);
    REPORT(112,1,1,255,255,255,255);
    REPORT(112,1,3,255,255,255,255);
    drain();
    assert(ui23_signal_mask()==((1u<<31)|(31u<<25)|7u));
    assert(!frames && ui23_vehicle_status()==UI23_CLEAR);
    show(1);
    // Reverse, button popup and proximity with a full telemetry backlog.
    REPORT(162,6,0,0,0,0,0,0,1);
    interrupted(1);
    REPORT(162,6,0,0,0,0,0,0,0);
    drain();
    show(2);
    REPORT(112,1,0x4b,2,1,0);
    interrupted(2);
    REPORT(112,1,0x4b,2,0,0);
    drain();
    show(3);
    for(int i=0;i<256;i++) REPORT(12,4,5,0,0,0); // one whole batch
    REPORT(112,1,1,255,255,0,255);
    assert(ui23_link_frame(NULL,NULL)==UI23_MORE && frames==3);
    interrupted(3);
    REPORT(112,1,1,255,255,255,255);
    drain();
    show(4);
    REPORT(112,1,0x0c,4,2,0,0);
    interrupted(4);
    REPORT(112,1,0x0c,4,4,0,0);
    drain();
    assert(ui23_vehicle_status()==UI23_WAITING);
    REPORT(112,1,1,255,255,255,255);
    REPORT(112,1,3,255,255,255,255);
    drain();
    assert(ui23_vehicle_status()==UI23_CLEAR && frames==4);
    show(5);
    now+=2500;
    // Old parking readings give the display back. The session stays open for
    // the next report: a silent bus is only a parked car.
    assert(ui23_link_frame(NULL,NULL)==UI23_DRAINED);
    assert(!grant && releases==5);
    puts("PASS public router -> host listener -> VMF -> UI23. No socket, no automatic grant, 5 test releases.");
}
