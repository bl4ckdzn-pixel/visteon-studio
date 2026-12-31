#ifndef JETTA_UI23_VMF_LISTENER_H
#define JETTA_UI23_VMF_LISTENER_H

#include "host_vmf23.h"
#include "service/vmf/vmf_frame.h"

// Append to the existing VmfThread before start(). Only the router's
// registration methods are needed, so the same code works with VmfRouter
// in host tests, without Qt, a socket, or a second VMF client.
class Ui23VmfListener : public IVmfListener {
public:
    typedef uint64_t (*Clock)(void*);

    template<class Router>
    static bool Attach(Router& router, Clock clock, void* ctx) {
        // Main thread only, before either worker exists. VmfThread retains
        // a raw pointer until process exit and has no RemoveListener.
        static bool attempted = false;
        if (attempted) return false;
        attempted = true;
        if (ui23_host_vmf_start() != 1 || !clock) return false;
        Ui23VmfListener* listener = new Ui23VmfListener(clock, ctx);
        for (size_t i = 0; i < sizeof(ui23_host_groups); ++i) {
            const uint8_t group = ui23_host_groups[i];
            router.AddListener(listener, group);
            // Already subscribed by an earlier proxy is normal.
            router.AddGroup(group);
        }
        return true;
    }

    virtual void OnVmfPacket(const uint8_t* packet) {
        // The upstream thread supplies a fixed VMF_RX_BUF_SIZE buffer.
        // VmfUnpackMsg checks both basic framing and the RX payload bound.
        VmfUnpacked frame;
        if (!VmfUnpackMsg(packet, &frame)) {
            ui23_host_vmf_lost();
            return;
        }
        for (size_t i = 0; i < sizeof(ui23_host_groups); ++i) {
            if (ui23_host_groups[i] != frame.group) continue;
#ifdef UI23_BENCH_PRESENCE
            Ui23NoticePowerEvent(frame.group, packet[21]);
#endif
            const uint64_t now = clock_(ctx_);
            if (!now) {
                ui23_host_vmf_lost();
                return;
            }
            // Called under the VMF dispatch mutex. The C consumer copies
            // the fields it needs synchronously, without retaining packet.
            ui23_host_vmf_report(packet, VMF_HDR_SIZE + frame.len, now);
            return;
        }
    }

private:
    Ui23VmfListener(Clock clock, void* ctx) : clock_(clock), ctx_(ctx) {}
    Clock clock_;
    void* ctx_;
};

#endif
