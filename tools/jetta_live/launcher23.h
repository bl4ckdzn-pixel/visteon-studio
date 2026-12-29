#ifndef JETTA_LAUNCHER23_H
#define JETTA_LAUNCHER23_H
#include "link23.h"

// Resident, direct-to-UI variant of the homebrew launcher's app lifecycle.
// There is no parent menu waiting to reclaim focus on shutdown. A cooperating
// host must supply joint focus, frames and touch. No access to OEM devices.
// One owner on one event loop. Do not mix with standalone ui23_link_* calls.
int ui23_launcher_start(const struct ui23_host *host, const int calibration[9]);
// Alternative for a host delivering already mapped 800x480 coordinates.
// Pass NULL input to step (raw reports are ignored). Deliver live ui23_touch
// events only after PRESENTED, under that same still-authorized serial.
int ui23_launcher_start_xy(const struct ui23_host *host);
void ui23_launcher_stop(void);

// Query just after step returns DRAINED, outside callbacks. True means the
// queue drained without a grant and vehicle priority is still clear. Keep
// launch intent at the host and offer a NEW serial only with actual joint
// focus. The next step checks priority again before drawing.
int ui23_launcher_ready(void);

// Call at startup and on each refresh, including when the stock app owns the
// screen. On MORE retry the same report. On LOST discard input and keep
// calling without blocking the owner. Reconnection is rate limited.
// DRAINED means subscribed with no UI frame. PRESENTED means a committed frame.
enum ui23_link_status ui23_launcher_step(ui23_inspect inspect,
                                        const struct ui23_touch_report *input);
#endif
