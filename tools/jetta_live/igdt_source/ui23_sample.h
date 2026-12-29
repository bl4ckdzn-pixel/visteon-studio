#ifndef JETTA_UI23_SAMPLE_H
#define JETTA_UI23_SAMPLE_H
#include <stdint.h>

// Metadata of a queued event in the source build only. The Qt sender,
// receiver and their moc objects must be built with the same definition.
// No coordinates, grant or page pointer are shared with the reader.
struct Ui23InputStamp {
    uint32_t generation;
    uint64_t milliseconds;
};

Ui23InputStamp Ui23StampInput();
void Ui23InputChanged();
// Independent prerequisites. A Qt connection alone does not mean tslib
// opened successfully, nor that the reader thread has begun running.
enum Ui23InputPart { UI23_DEVICE = 1, UI23_ROUTE = 2, UI23_READER = 4 };
bool Ui23InputReady();
void Ui23InputStatus(Ui23InputPart part, bool ready);
void Ui23DispatchTouch(int32_t x, int32_t y, int rawType, const Ui23InputStamp& stamp);
#endif
