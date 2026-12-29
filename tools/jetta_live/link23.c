/* Read-only transport. No operations on the display, touchscreen or vehicle.
 * Keep VMF and UI on the same event loop so a report cannot race a redraw. */
#include "link23.h"
#include "vmf23.h"

// 5532 PQ LS libvmf_client. Positive timeout in milliseconds, 0 bytes on
// timeout. A zero timeout is not a portable nonblocking read on this client.
extern int nw_vmf_timed_receive(int handle, void *buffer, int size, int timeout_ms);
enum { BATCH = 32, WAIT_MS = 4, GAP_MS = 2500 };
static int client;
static uint64_t last_poll, last_report, last_sample;
static uint64_t (*clock_ms)(void *ctx);
static void *context;
static int stalled(uint64_t now);
#include "host_vmf23.inc"

void ui23_link_close(void) {
    if(!client)return;
    int old=client;
    client=0;
    // Hand the layer back before teardown can block in the client library.
    ui23_stop();
    clock_ms=NULL;
    context=NULL;
    if(old==HOST_CLIENT)host_discard();
    else nw_vmf_disconnect(old);
}

int ui23_link_open(const struct ui23_host *host) {
    // Be ready to drain VMF immediately on subscription. Inflating the
    // artwork while already subscribed can overrun the receive queue.
    if(client || !ui23_start(host,NULL,NULL))return 0;
    int h=bus.selected?HOST_CLIENT:vmf23_subscribe("ui23_live");
    if(!bus.selected && h<1) {
        ui23_stop();
        return 0;
    }
    client=h;
    clock_ms=host->milliseconds;
    context=host->ctx;
    last_sample=0;
    last_report=last_poll=clock_ms(context);
    if(last_poll>UINT64_MAX-65000) {
        ui23_link_close();
        return 0;
    }
    return 1;
}

static int stalled(uint64_t now) {
    return now<last_poll || now>UINT64_MAX-65000 ||
           now-last_poll>=GAP_MS || now-last_report>=GAP_MS;
}

enum ui23_link_status ui23_link_poll(ui23_inspect inspect) {
    if(!client)return UI23_LINK_LOST;
    if(client==HOST_CLIENT)return host_poll(inspect);
    uint8_t packet[VMF23_CAPACITY];
    int i;
    for(i=0;i<BATCH;i++) {
        // Never timestamp a backlog as fresh after suspend or a stalled loop.
        if(stalled(clock_ms(context)))break;
        int n=nw_vmf_timed_receive(client,packet,sizeof packet,WAIT_MS);
        uint64_t now=clock_ms(context);
        if(stalled(now) || n<0 || n>VMF23_CAPACITY)break;
        last_poll=now;
        if(n==0)return UI23_DRAINED;
        if(n<26 || packet[0]!=2 || packet[24]+256u*packet[25]>(unsigned)n-26)break;
        last_report=now;
        ui23_receive(packet,(size_t)n);
        if(inspect)inspect(packet,(size_t)n);
    }
    // A full batch is not a drain. The next message may be ParkPilot.
    if(i==BATCH && !stalled(clock_ms(context)))return UI23_MORE;
    ui23_link_close();
    return UI23_LINK_LOST;
}

enum ui23_link_status ui23_link_frame(ui23_inspect inspect,const struct ui23_touch_report *input) {
    enum ui23_link_status state=ui23_link_poll(inspect);
    if(state!=UI23_DRAINED)return state;
    // Only a page already presented under the same grant may see a touch.
    // Draw afterwards so the first frame never consumes a previous page's lift.
    if(input)ui23_input_report(input);
    return ui23_draw_granted()?UI23_PRESENTED:UI23_DRAINED;
}
