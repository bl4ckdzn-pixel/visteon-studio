#ifndef JETTA_LINK23_H
#define JETTA_LINK23_H
#include "surface23.h"

/* Optional ARM transport for the 5532 LS client. One embedded UI instance,
 * one event loop. A successful open grants neither display nor touch.
 * Process any pending reports before offering a frame or delivering input.
 * The OEM host must still preempt display and input independently of VMF. */
int ui23_link_open(const struct ui23_host *host);
void ui23_link_close(void);
enum ui23_link_status { UI23_LINK_LOST=-1, UI23_DRAINED, UI23_MORE, UI23_PRESENTED };
// A bounded batch. Retry on MORE without drawing. LOST closes the session.
// Inspection is optional, synchronous and read-only, never retain the packet.
typedef void (*ui23_inspect)(const uint8_t *packet, size_t length);
enum ui23_link_status ui23_link_poll(ui23_inspect inspect);
// Call from the host's refresh loop, also while waiting for its first grant.
// MORE defers the entire input report. Retry with it until the queue drains.
// DRAINED means no presentation. LOST closes the client and drops the input.
enum ui23_link_status ui23_link_frame(ui23_inspect inspect,const struct ui23_touch_report *input);
#endif
