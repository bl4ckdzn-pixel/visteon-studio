// Orders from the UI23 pages to the services of the reconstructed HMI.
// In-process source build only. Each order calls the same proxy function as
// the corresponding factory page, with the same preconditions. Nothing here
// opens a bus connection, builds a raw frame or handles an access code.
#ifndef JETTA_UI23_COMMANDS_H
#define JETTA_UI23_COMMANDS_H
#include <stdint.h>

uint64_t Ui23Clock();   // monotonic milliseconds, 0 on failure
// Display thread, after Ui23DisplayTick. Never called with the IGDT lock.
void Ui23CommandTick();
// VMF thread. data = decoded item 0x40 of the tuner, band byte first.
void Ui23StationList(const uint8_t* data, unsigned size);
// VMF thread. AVRCP lists of the phone, groups 0x1f / 0x20.
void Ui23BtBrowse(uint8_t group, uint8_t event, const uint8_t* data, unsigned size);
// VMF thread. Groups 0xc8 / 0xc9 from connect_mgr. True when a phone was
// plugged in and its name has to be requested.
bool Ui23PhoneLink(uint8_t group, uint8_t event, const uint8_t* data, unsigned size);
#endif
