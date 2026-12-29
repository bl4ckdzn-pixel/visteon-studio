// Included by link23.c. VMF listener -> IGDT, single producer and consumer.
// No allocation, waiting, VMF calls or callbacks while the router is locked.
#include "host_vmf23.h"
#include <stdatomic.h>
#include <string.h>
_Static_assert(ATOMIC_INT_LOCK_FREE==2,"ARM requires lock-free word atomics");
enum { HOST_SLOTS=512, HOST_PAYLOAD=64, HOST_CLIENT=-1 };
struct host_sample {
    uint64_t time;
    unsigned generation, fence, length;
    uint8_t packet[26+HOST_PAYLOAD];
};
static struct {
    int selected;
    atomic_uint read, written, lost, generation, issued, consumed;
    struct host_sample slots[HOST_SLOTS];
} bus;

int ui23_host_vmf_start(void) {
    if(client || bus.selected)return 0;
    bus.selected=1;
    return 1;
}

void ui23_host_vmf_lost(void) {
    if(bus.selected)atomic_store(&bus.lost,1);
}

// Additional veto for an arriving priority event while an earlier frame
// is still being rendered. The host must independently revoke its grant.
int ui23_host_vmf_idle(void) {
    if(!bus.selected)return 1;
    unsigned consumed=atomic_load(&bus.consumed);
    return consumed==atomic_load(&bus.issued) && !atomic_load(&bus.lost);
}

// Keep only the selectors consumed by live.h. A payload is never retained
// for a diagnostic service, a phone, a PIN page or a media library list.
static int host_status(unsigned g,unsigned e,const uint8_t *d,unsigned n) {
    switch(g) {
    case 12: return e==1 || e==5;
    case 16: return e==3 || e==6;
    case 42: return e==2 && (!n || d[0]==0 || d[0]==0xb || d[0]==0x17 || d[0]==0x1a);
    case 63: return e<=1 && n && (d[0]==0 || d[0]==4 || d[0]==11 || d[0]==12);
    case VMF23_HMI_POWER: return e==VMF23_WAKE;
    case 111: return e==0 && (!n || d[0]==0x3d || d[0]==0x3e);
    case 112: return e==1 && (!n || d[0]==1 || d[0]==3 || d[0]==5 || d[0]==7 ||
                  d[0]==0x4b || d[0]==0x59 || d[0]==0x5c || d[0]==0x9e ||
                  (d[0]>=0x3b && d[0]<=0x3e) ||
                  (d[0]>=0x4f && d[0]<=0x52));
    case 116: return e==1 && n && d[0]==0x83;
    case 162: return e==0 || e==2 || e==3 || e==5 || e==6 || e==9;
    case 198: return e==0 && (n<3 || ((d[0]==1 || d[0]==2) &&
                  (d[2]==0xae || d[2]==0xbd || d[2]==0xc0 || d[2]==0xe4 ||
                   (d[2]>=0xca && d[2]<=0xdd))));
    default: return 0;
    }
}

static int host_priority(unsigned g,unsigned e,const uint8_t *d,unsigned n) {
    if(g==VMF23_HMI_POWER || (g==12 && e==1))return 1;
    if(g==112)return !n || d[0]<=7 || d[0]==0x4b || d[0]==0x59;
    if(g==162 && e==6)return n<7 || d[6]!=0;
    if(g==198)return n<3 || (d[0]==1 && d[2]==0xae &&
                             (n<7 || d[3] || d[4] || d[5] || d[6]));
    return 0;
}

void ui23_host_vmf_report(const uint8_t *p,size_t length,uint64_t received_ms) {
    if(!bus.selected)return;
    unsigned generation=atomic_load(&bus.generation);
    if(atomic_load(&bus.lost))return;
    if(!p || length<26 || p[0]!=2 || length!=26u+p[24]+256u*p[25] ||
       !received_ms || received_ms>UINT64_MAX-65000) {
        ui23_host_vmf_lost();
        return;
    }
    unsigned n=(unsigned)length-26;
    if(!host_status(p[20],p[21],p+26,n))return;
    unsigned w=atomic_load(&bus.written);
    if(n>HOST_PAYLOAD || w-atomic_load(&bus.read)>=HOST_SLOTS) {
        ui23_host_vmf_lost();
        return;
    }
    if(host_priority(p[20],p[21],p+26,n))atomic_fetch_add(&bus.issued,1);
    struct host_sample *s=&bus.slots[w%HOST_SLOTS];
    s->generation=generation;
    s->time=received_ms;
    s->length=(unsigned)length;
    s->fence=atomic_load(&bus.issued);
    // Strip sender metadata and padding. Only keep the logical VMF fields.
    s->packet[0]=2;
    s->packet[20]=p[20];
    s->packet[21]=p[21];
    memcpy(s->packet+24,p+24,n+2);
    atomic_store(&bus.written,w+1);
}

static void host_discard(void) {
    // Stop accepting reports until the consumer has discarded the backlog.
    atomic_store(&bus.lost,1);
    atomic_fetch_add(&bus.generation,1);
    atomic_store(&bus.read,atomic_load(&bus.written));
    atomic_store(&bus.consumed,atomic_load(&bus.issued));
    atomic_store(&bus.lost,0);
}

static enum ui23_link_status host_poll(ui23_inspect inspect) {
    for(int i=0;i<BATCH;i++) {
        unsigned r=atomic_load(&bus.read);
        unsigned w=atomic_load(&bus.written);
        uint64_t now=clock_ms(context);
        if(stalled(now) || atomic_load(&bus.lost))break;
        last_poll=now;
        if(r==w)return ui23_host_vmf_idle()?UI23_DRAINED:UI23_MORE;
        const struct host_sample *s=&bus.slots[r%HOST_SLOTS];
        if(s->generation!=atomic_load(&bus.generation) ||
           s->time>now || now-s->time>=GAP_MS ||
           (last_sample && s->time<last_sample))break;
        last_report=last_sample=s->time;
        ui23_receive_at(s->packet,s->length,s->time);
        if(inspect)inspect(s->packet,s->length);
        atomic_store(&bus.consumed,s->fence);
        atomic_store(&bus.read,r+1);
        if(i==BATCH-1 && !atomic_load(&bus.lost))return UI23_MORE;
    }
    ui23_link_close();
    return UI23_LINK_LOST;
}
