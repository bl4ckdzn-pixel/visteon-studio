#ifndef JETTA_EXTRA23_H
#define JETTA_EXTRA23_H
#include <stddef.h>
#include <stdint.h>

// Last reported tuning, not the active audio source. No RadioText or commands.
// HMI format: rcd330-noname-mods/re-notes/rds-pipeline.md (5532 HMI).
// Envelope: rcd330-fw/tools/tests/test_hmi_system_setup.py, radio fixture.
struct radio23 {
    unsigned khz;
    int fm;
    char station[9];
};

// 1: complete status, -1: discard previous tuning, 0: unrelated message.
// The caller clears the sample on loss of communication or a power change.
static inline int radio23_decode(struct radio23 *out,const uint8_t *packet,size_t size) {
    if(!out || !packet || size<22 || packet[0]!=2 || packet[20]!=111 || packet[21]!=0)
        return 0;
    if(size>=27 && size<=4096) {
        unsigned n=packet[24]+256u*packet[25];
        const uint8_t *d=packet+26;
        if(n && n<=size-26 && d[0]!=0x3d && d[0]!=0x3e)return 0; // e.g. presets
        if(n==15 && n<=size-26 && d[0]==0x3d && d[13]==1 && d[14]==0) {
            unsigned frequency=d[1]+256u*d[2];
            int fm=d[11]<3;
            // Bounds cover the union of tuner plans, not a claim about region.
            if((fm && frequency>=7600 && frequency<=10800) ||
               (!fm && d[11]<=5 && frequency>=522 && frequency<=1710)) {
                *out=(struct radio23){.khz=fm?frequency*10:frequency,.fm=fm};
                if(fm) {
                    // Never render a partially valid PS, or join successive PS fields.
                    for(int i=0;i<8;i++)if(d[i+3]<32 || d[i+3]>126)return 1;
                    int end=8;
                    while(end>0 && d[end+2]==' ')end--;
                    for(int i=0;i<end;i++)out->station[i]=(char)d[i+3];
                }
                return 1;
            }
        }
    }
    // Band change, seek, truncated report or out-of-range frequency.
    *out=(struct radio23){0};
    return -1;
}

// Last play-time reply from the media daemon (not proof of audible output).
// rcd330-fw/docs/ipc-and-vgw.md section 6. No pending seek requests here.
struct media23 {
    unsigned elapsed,total,device; // seconds, seconds (0 unknown), CD/USB/SD/iPod
    int playing;
};

// Pass the previous sample, zero-initialized at startup. Like radio23_decode,
// return 1 on status, -1 when the current sample must be cleared, 0 otherwise.
static inline int media23_decode(struct media23 *out,const uint8_t *packet,size_t size) {
    if(!out || !packet || size<22 || packet[0]!=2 || packet[20]!=42 || packet[21]!=2)
        return 0;
    if(size>=27 && size<=4096) {
        unsigned n=packet[24]+256u*packet[25];
        const uint8_t *d=packet+26;
        if(n && n<=size-26) {
            switch(d[0]) {
            case 0x00: // device availability
                if(n>=2 && out->device<4 && (d[1] & (1u<<out->device)))return 0;
                break;
            case 0x17: // removal
            case 0x1a: // error
                if(n>=2 && d[1]!=out->device)return 0;
                break;
            case 0x0b: // elapsed + total time
                if(n>=10 && d[3]<60 && d[6]<60 && d[7]<2 && d[8]<4) {
                    unsigned elapsed=(256u*d[1]+d[2])*60+d[3];
                    unsigned total=(256u*d[4]+d[5])*60+d[6];
                    if(total && elapsed>total)break;
                    *out=(struct media23){elapsed,total,d[8],d[7]==1};
                    return 1;
                }
                break;
            default:return 0;
            }
        }
    }
    *out=(struct media23){0};
    return -1;
}
#endif
