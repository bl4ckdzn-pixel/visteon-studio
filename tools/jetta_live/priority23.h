#ifndef JETTA_PRIORITY23_H
#define JETTA_PRIORITY23_H
#include "live.h"

// This only describes vehicle conditions. Display and touch still require
// a separate grant. The OEM parking display takes priority over the panel.
enum ownership23 { UNKNOWN23, OEM23, PANEL23 };
static enum ownership23 owner23(const struct live *s, int online, uint64_t now) {
    if (!online) return UNKNOWN23;
    if ((available(s, REVERSE, now) && s->field[REVERSE].value) ||
        (available(s, EX_REVERSE, now) && s->field[EX_REVERSE].value))
        return OEM23;
    if (parking_active23(s) || s->parking_layout==OPS_LAYOUT_OTHER23) return OEM23;
    if (s->hmi_suspended || s->parking_seen!=OPS_8K23) return UNKNOWN23;
    if (!available(s, POWER_MODE, now) || !running_mode(s->field[POWER_MODE].value) ||
        !available(s, REVERSE, now) || !available(s, EX_REVERSE, now))
        return UNKNOWN23;
    return PANEL23;
}

static unsigned lifetime23(const struct live *s, int online, uint64_t now) {
    if (owner23(s,online,now)!=PANEL23) return 0;
    uint64_t remaining=s->field[REVERSE].expires-now;
    uint64_t secondary=s->field[EX_REVERSE].expires-now;
    if (remaining>secondary) remaining=secondary;
    return remaining<1300 ? (unsigned)remaining : 1300;
}
#endif
