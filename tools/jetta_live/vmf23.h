#ifndef JETTA_VMF23_H
#define JETTA_VMF23_H
#include <stdint.h>

// Public client entry points for an ordinary, read-only group subscription.
extern int nw_vmf_connect(const char *, int, int, int, int);
extern int nw_vmf_register_msg_group(int, uint16_t, uint8_t *);
extern int nw_vmf_receive(int, void *, int);
extern int nw_vmf_disconnect(int);

enum { VMF23_CAPACITY = 4096, VMF23_HMI_POWER = 110, VMF23_WAKE = 200 };

// The reconstructed 5532 VAudioProxy dispatches group 0x3f by selector,
// independently of the sub-id. Match its minimum sizes in both readers.
static inline int vmf23_audio_status(const uint8_t *data,unsigned n) {
    if(!n)return 0;
    switch(data[0]) {
    case 0x00: return n>=4; // primary volume, two other bytes, optional tail
    case 0x04: return n>=5; // mute and three sink flags
    case 0x0b: case 0x0c: return n>=2; // balance and fader
    default: return 0;
    }
}

static inline int vmf23_subscribe(const char *name) {
    uint8_t groups[]={12,16,112,116,162,63,42,31,52,198,111,VMF23_HMI_POWER};
    int h=nw_vmf_connect(name,0,0,100,VMF23_CAPACITY);
    if(h<1)return -1;
    if(nw_vmf_register_msg_group(h,sizeof groups,groups)!=0) {
        nw_vmf_disconnect(h);
        return -1;
    }
    return h;
}
#endif
