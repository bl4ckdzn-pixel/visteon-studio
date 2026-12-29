// Native host scene probe only. No display, input, GL or ownership stubs.
#ifndef UI23_SCENE_PROBE
#error "Use build_scene_probe.sh for the host-only IGDT probe"
#endif

#ifdef UI23_POWER_ONLY
// The reconstructed swap routine reports its first frame through a Qt
// proxy. In this isolated test there is no power service to notify.
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_POWER_VPOWERPROXY_H
class VPowerProxy {
public:
    static VPowerProxy* Instance() {
        static VPowerProxy power;
        return &power;
    }
    void SendWakeStateToPowerAgent(int) {}
};
#else
#include "display/igdt/igdt_strings.h"
#include "display/igdt/igdt_text.h"
#include "service/osal/osal_api.h"
#include <cstdarg>
#include <cstdio>

// The probe draws the RGB page and IGDT geometry. Keep the actual string
// lookup and layout code but allow linkage without generated translations,
// an OEM font set, FreeType or the on-device log service.
extern const IgdtStringTables g_igdtStringsVw __attribute__((weak)) = {0, 0, 0, 0};
__attribute__((weak)) void IgdtDrawText(const IgdtElement&, const IgdtWchar*) {}

extern "C" __attribute__((weak)) void log_simple(const char* tag, const char* fmt, ...) {
    std::fprintf(stderr, "%s: ", tag);
    va_list args;
    va_start(args, fmt);
    std::vfprintf(stderr, fmt, args);
    va_end(args);
}
#endif
