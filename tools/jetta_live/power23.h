#ifndef JETTA_POWER23_H
#define JETTA_POWER23_H

// VMF 12/1 byte 0 and VPowerProxy::GetPowerState() use the same
// PA_OUT_MODE_CHG enumeration. This never grants focus or wakes the HMI.
static inline int running_mode(int mode) {
    return mode == 3 || mode == 6 || mode == 12; // RUN, TEMP_ON, IGN_ON
}
#endif
