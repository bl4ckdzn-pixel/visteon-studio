// Only included by the headless LS boot comparison. Draw using the
// original LS resources. No input handler, editable field, signal binding,
// verifier, timers or access to the unit's stored data.
#ifndef JETTA_LS_ARTWORK_PROBE_H
#define JETTA_LS_ARTWORK_PROBE_H
#include "display/page/base/basepage.h"
#include "display/base/controlcreator.h"
#include "display/controls/controlparts/compositeitem.h"
#include "display/igdt/extend/igdt_wrapper.h"

class Ui23LsArtwork : public VBasePage {
    void panel(uint32_t group, int x, int y, int w, int h, int form=3) {
        STDPlusLogicalControlLibrary::CompositeItem* p =
            ControlCreator::CreateComposite(this, GetScreenId(), group, x, y, w, h, form);
        if (p) p->SetSize(w,h);
    }
public:
    explicit Ui23LsArtwork(uint8_t id) {
        SetScreenId(id);
        if (id != 0xe8) {
            // LS roots 162, 161 and 160 have separate backgrounds and
            // six dynamic lines each. Keep the service-owned lines empty
            // unless supplied by the host. Never invent attempts or time.
            const unsigned n = id - 0xd9;
            panel(0x40102574 + 2*n,0,0,800,480);
            panel(0x40102575 + 2*n,0,-3,800,90);
            return;
        }
        // The default artwork shares branches with the phone dialer.
        // Select the closed, empty state from the LS scene at startup.
        hmi_wrapper_igdt_set_branch(0x01000d36,0);
        hmi_wrapper_igdt_set_branch(0x01000d3c,0);
        hmi_wrapper_igdt_set_branch(0x01000d3b,2);
        hmi_wrapper_igdt_set_branch(0x01000d56,2);
        hmi_wrapper_igdt_set_text_id(0xad3,0x1867d);
        panel(0x401026b7,0,61,800,12,1);
        for (unsigned i=0;i<3;++i)
            hmi_wrapper_igdt_set_color(0x4210588f+i,0xffd88000);
        panel(0x401026b8,188,70,346,70);
        panel(0x401026bc,521,70,91,70);
        panel(0x401026e5,470,400,136,76);
        for (unsigned i=0;i<8;++i)
            panel(0x401026e6+i,330+134*(i%2),141+85*(i/2),3,83,2);
        panel(0x401026ee,188,136,3,348,2);
        panel(0x401026ef,607,136,3,348,2);
        for (unsigned i=0;i<3;++i)
            panel(0x401026f0+i,202,223+85*i,395,3,1);
        for (unsigned i=0; i<10; ++i) {
            const char legend[2]={char('0' + (i+1)%10),0};
            hmi_wrapper_igdt_set_text_utf8(0xad5+i,legend);
        }
        for (unsigned i=0; i<8; ++i)
            hmi_wrapper_igdt_set_state(0x03001514 + 3*i,0);
    }
};
#endif
