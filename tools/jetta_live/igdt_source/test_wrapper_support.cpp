// Only used by build_wrapper_probe.sh. The real IGDT queue, scene, runtime
// and touch processing run on a manual tick. No Qt event loop or font data.
#ifndef HMI_HOST_TEST
#error "Requires the host probe build"
#endif
#include "igdt_probe_wrapper.h"
#include "service/osal/osal_api.h"

void igdtTask::SigInitialize() {}
void igdtTask::sigReflash() {}
extern "C" void printlog(int, const char*, const char*, const char*, int, const char*, ...) {}

bool IgdtTextInit(const char*) { return false; }
int IgdtFitText(const IgdtSkinTables&, unsigned, int16_t, IgdtTextFit*) {
    return IGDT_ERR_PARAM;
}
int IgdtMeasureText(const IgdtSkinTables&, unsigned, int16_t, IgdtTextFit*) {
    return IGDT_ERR_PARAM;
}
int IgdtGlyphMetrics(IgdtWchar, unsigned, IgdtGlyphInfo*) {
    return IGDT_ERR_PARAM;
}
