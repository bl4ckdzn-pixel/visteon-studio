#ifndef JETTA_CLIMATE23_TYPES_H
#define JETTA_CLIMATE23_TYPES_H
#include <stdint.h>

// UI events, NOT CAN/VMF identifiers. One event per confirmed physical
// change. UI23_AIR opens the status view without a confirmation message.
enum ui23_climate_event {
    UI23_AIR=1, UI23_FACE, UI23_FEET, UI23_GLASS, UI23_RECIRC,
    UI23_AUTO, UI23_AC, UI23_POWER, UI23_REAR, UI23_FAN,
    UI23_SYNC, UI23_TEMP_L, UI23_TEMP_R, UI23_SEAT_L, UI23_SEAT_R
};

// Only populated from verified calibration. code[driver/passenger][off..3]
// contains the four wire values for that seat. No default vehicle mapping.
struct ui23_heat_codes {
    uint8_t driver_zone; // 1 or 2
    uint8_t code[2][4];
};

// Normalized, post-change readings. Missing fields must not be replaced by
// simulated values. Seat events need only both heat levels and the timestamp.
// Air events require a complete observation, including both heat levels.
struct ui23_climate {
    uint64_t sampled_ms;         // monotonic host clock, strictly increasing
    uint8_t temp2[2];            // driver, passenger. 33 LO, 34..52 half °C, 53 HI.
                                 // 1 or 2 in both: not known, 2 only tells a rise from 1
    uint8_t fan, flow;           // 0..7. Outlet mask 1 dash, 2 feet, 4 glass
    uint8_t ac, sync, automatic, recirc, rear; // boolean states
    uint8_t heat[2];             // driver, passenger. 0 off, 1..3 heat
    uint8_t event;               // enum ui23_climate_event
};
#endif
