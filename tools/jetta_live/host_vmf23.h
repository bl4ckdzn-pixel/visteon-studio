#ifndef UI23_HOST_VMF_H
#define UI23_HOST_VMF_H
#include <stddef.h>
#include <stdint.h>

// Source integration only. One ordinary listener on the application's
// VMF thread, one consumer on the IGDT thread. No VMF writes or page grants.
static const uint8_t ui23_host_groups[]={12,16,31,32,42,63,110,111,112,116,162,198};
#ifdef __cplusplus
extern "C" {
#endif
// Select once, before starting either thread. Never switch transports
// during a session or fall back to a second subscription on failure.
int ui23_host_vmf_start(void);
void ui23_host_vmf_report(const uint8_t *packet,size_t length,uint64_t received_ms);
void ui23_host_vmf_lost(void);
int ui23_host_vmf_idle(void);
#ifdef __cplusplus
}
#endif
#endif
