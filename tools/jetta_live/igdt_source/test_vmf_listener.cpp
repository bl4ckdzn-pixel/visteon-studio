// Host only. Link the public service/vmf/vmf_frame.cpp, with no VMF daemon.
#include "ui23_vmf_listener.h"
#include <assert.h>
#include <string.h>

namespace {
int starts, reports, losses, order;
bool startOk;
uint64_t now;
size_t expectedSize;
uint8_t packet[VMF_RX_BUF_SIZE];

uint64_t clockMs(void* ctx) {
    assert(ctx == &now);
    return now;
}

struct PriorListener : IVmfListener {
    explicit PriorListener(int index) : index_(index) {}
    virtual void OnVmfPacket(const uint8_t* p) {
        assert(p == packet && order == index_);
        ++order;
    }
    int index_;
};
}

extern "C" int ui23_host_vmf_start() {
    ++starts;
    return startOk;
}
extern "C" void ui23_host_vmf_lost() { ++losses; }
extern "C" void ui23_host_vmf_report(const uint8_t* p, size_t n, uint64_t ms) {
    assert(p == packet && n == expectedSize && ms == now && now != 0);
    if (p[0x14] == ui23_host_groups[0]) assert(order == 2);
    ++reports;
}

int main(int argc, char**) {
    startOk = argc == 1;
    VmfRouter router;
    PriorListener first(0), second(1);
    const uint8_t shared = ui23_host_groups[0];
    assert(router.AddGroup(shared));
    router.AddListener(&first, shared);
    router.AddListener(&second, shared);
    assert(Ui23VmfListener::Attach(router, clockMs, &now) == startOk);
    assert(!Ui23VmfListener::Attach(router, clockMs, &now) && starts == 1);

    const uint8_t raw[] = {shared, 1, 0, 1, 0x35};
    assert(VmfPackMsg(packet, raw, sizeof(raw)));
    expectedSize = VMF_HDR_SIZE + 1;
    now = (uint64_t(1) << 32) + 17;
    router.Dispatch(packet);
    assert(order == 2 && reports == int(startOk) && !losses);
    if (!startOk) {
        assert(router.Groups().size() == 1);
        return 0;
    }
    assert(router.Groups().size() == sizeof(ui23_host_groups));
    assert(!memcmp(&router.Groups()[0], ui23_host_groups, sizeof(ui23_host_groups)));
    for (size_t i = 1; i < sizeof(ui23_host_groups); ++i) {
        packet[0x14] = ui23_host_groups[i];
        ++now;
        router.Dispatch(packet);
        assert(reports == int(i + 1));
    }
    packet[0x14] = 0xff;
    router.Dispatch(packet);
    assert(reports == int(sizeof(ui23_host_groups)) && !losses);

    // Check the upstream receive bound, not the smaller transmit buffer.
    packet[0x14] = ui23_host_groups[1];
    packet[0x18] = uint8_t(VMF_RX_MAX_PAYLOAD);
    packet[0x19] = uint8_t(VMF_RX_MAX_PAYLOAD >> 8);
    expectedSize = sizeof(packet);
    router.Dispatch(packet);
    const int count = int(sizeof(ui23_host_groups)) + 1;
    assert(reports == count && !losses);
    ++packet[0x18];
    router.Dispatch(packet);
    assert(reports == count && losses == 1);
    packet[0x18] = packet[0x19] = 0;
    packet[0] = 0;
    router.Dispatch(packet);
    assert(reports == count && losses == 2);
    packet[0] = 2;
    now = 0;
    router.Dispatch(packet);
    assert(reports == count && losses == 3);
    expectedSize = VMF_HDR_SIZE;
    now = 71;
    router.Dispatch(packet);
    assert(reports == count + 1 && losses == 3);
    return 0;
}
