/* Host-only. Drive the real decoder and inspection callback with synthetic
 * reports, without starting the guest, a VMF client or a display owner. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include "live.h"
#include "priority23.h"

static char output[1024];
static void capture(const char *format,...) {
    size_t used=strlen(output);
    va_list args;
    va_start(args,format);
    int written=vsnprintf(output+used,sizeof output-used,format,args);
    va_end(args);
    assert(written>=0 && (size_t)written<sizeof output-used);
}

#define VST_VMF23_TEST 1
#define UI23_INSPECTOR_UNIT 1
#define printf capture
#include "test_vmf23_guest.c"
#undef printf

static struct live reports;
const struct live *ui23_test_reports(void) { return &reports; }
enum ui23_vehicle_state ui23_vehicle_status(void) {
    enum ownership23 state=owner23(&reports,1,now_ms(NULL));
    return state==OEM23?UI23_PARKING:state==PANEL23?UI23_CLEAR:UI23_WAITING;
}

static void feed(unsigned g,unsigned ev,const uint8_t *d,size_t n) {
    uint8_t p[32]={2};
    assert(n<=sizeof p-26);
    p[20]=g;p[21]=ev;p[24]=n;
    memcpy(p+26,d,n);
    assert(consume_vmf(&reports,p,26+n,now_ms(NULL)));
    output[0]=0;
    inspect(p,26+n);
}
#define FEED(g,e,...) do {const uint8_t d[]={__VA_ARGS__};feed(g,e,d,sizeof d);}while(0)
#define CLEAR(bank) FEED(112,1,bank,255,255,255,255)
#define HAS(s) (strstr(output,"UI23-OBS " s)!=NULL)

int main(void) {
    FEED(12,1,3);
    CLEAR(1);
    assert(HAS("OPS1=255,255,255,255") && !HAS("banks="));
    CLEAR(3);
    assert(HAS("OPS2=255,255,255,255") && HAS("banks=0"));
    CLEAR(3);
    assert(!HAS("OPS2=") && !HAS("banks="));

    // Even a RUN received between IDLE and the HMI wake cannot enable
    // the late reports. They must remain in the raw window counters.
    FEED(110,200,1);
    FEED(12,1,3);
    CLEAR(1);
    assert(!HAS("OPS1=") && !HAS("banks="));
    CLEAR(3);
    assert(!HAS("OPS2=") && !HAS("banks="));
    assert(!known && !active && banks==-1 && bank_reports==5 && ops==5);
    FEED(110,200,2);
    FEED(12,1,3);
    CLEAR(3);
    assert(HAS("OPS2=255,255,255,255") && !HAS("banks="));
    CLEAR(1);
    assert(HAS("OPS1=255,255,255,255") && HAS("banks=0"));
    assert(ui23_vehicle_status()==UI23_WAITING); // Both reverse reports absent.
    assert(!lifetime23(&reports,1,now_ms(NULL)));

    FEED(12,1,7);
    FEED(112,1,1,0,0,0,0);
    assert(!HAS("OPS1=") && !HAS("banks=") && ui23_vehicle_status()==UI23_PARKING);
    FEED(12,1,3);
    FEED(112,1,1,0,0,0,0);
    assert(HAS("OPS1=0,0,0,0") && !HAS("banks="));
    CLEAR(3);
    assert(HAS("banks=1"));
    // A rejected FF must not be inferred from expired numeric values.
    for(int i=0;i<4;i++)reports.field[OPS_1+i].expires=1;
    uint8_t stale[31]={2,[20]=112,1,[24]=5,0,1,255,255,255,255};
    output[0]=0;
    inspect(stale,sizeof stale);
    assert(!HAS("OPS1=") && !HAS("banks=") && known==OPS_REAR23);
    compare_start=1;
    delivered=499;
    CLEAR(1);
    assert(HAS("OPS1=255,255,255,255") && HAS("banks=0"));
    assert(HAS("window wake=2 power=5 banks=12 reverse=0/0 state=0."));
    puts("PASS VMF inspector: raw counts, wake, standby, repeated banks and stale samples");
    return 0;
}
