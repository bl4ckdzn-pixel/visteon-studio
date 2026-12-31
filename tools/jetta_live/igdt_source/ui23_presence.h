#ifndef UI23_PRESENCE_H
#define UI23_PRESENCE_H
#include "surface23.h"
#include <unistd.h>

// Single writer on VMF, IGDT reads one word. Record only the order of
// power/wake notifications. No payload copies or I/O in the VMF callback.
inline unsigned& Ui23PowerSequence() {
    static unsigned bits;
    return bits;
}
inline void Ui23NoticePowerEvent(unsigned group, unsigned event) {
    const unsigned kind = group==12 && event==1 ? 1 : group==110 && event==200 ? 2 : 0;
    if (kind) {
        unsigned& word=Ui23PowerSequence();
        unsigned prev=__atomic_load_n(&word,__ATOMIC_RELAXED);
        __atomic_store_n(&word,(prev<<2)|kind,__ATOMIC_RELAXED);
    }
}

// Bench only. The IGDT thread samples the same decoded state used to paint,
// even while the native layer is in front. No data values or user input.
static inline void Ui23ObserveServices() {
    static unsigned count;
    static unsigned lastSequence;
    static uint32_t prior[3];
    if (count>=256) return;
    unsigned sequence=__atomic_load_n(&Ui23PowerSequence(),__ATOMIC_RELAXED);
    if (sequence!=lastSequence) {
        lastSequence=sequence;
        char line[]="[UI23] power events ................\n";
        for(unsigned i=0;i<16;++i)
            line[35-i]=".PW?"[(sequence>>(2*i))&3];
        (void)::write(STDOUT_FILENO,line,sizeof line-1);
    }
    const uint32_t current[]={ui23_vehicle_gaps(), ui23_signal_mask(), ui23_service_mask()};
    if (count && current[0]==prior[0] && current[1]==prior[1] && current[2]==prior[2]) return;
    char row[]="[UI23] observed 00000000 00000000 00000000\n";
    for (unsigned i=0;i<3;++i) {
        prior[i]=current[i];
        for (unsigned j=0;j<8;++j)
            row[16+9*i+j]="0123456789abcdef"[(current[i]>>(28-4*j))&15];
    }
    (void)::write(STDOUT_FILENO,row,sizeof row-1);
    ++count;
}
#endif
