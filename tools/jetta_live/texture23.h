#ifndef JETTA_TEXTURE23_H
#define JETTA_TEXTURE23_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Call only on the page owner's current GLES 2.0 context, with a clean
// error state and default extension unpack state (client memory, no PBO).
// The owner supplies a private GL_TEXTURE_2D with RGB level 0 allocated
// at 800 x 480, plus 480 consecutive 2400-byte RGB888 rows. Row zero is
// the top of the UI: use v=0 at the top of the quad, v=1 at the bottom.
// Returns 1 for a successful upload and state restore. Checks consume GL
// errors. A zero result must never be presented. The owner still controls
// visibility and must check focus/expiry again before committing the frame.
int ui23_upload_rgb(unsigned texture, const uint8_t *rgb);
// With the Vivante driver of the unit the texture is moved to memory the
// graphics chip reads directly, once a drawn and read back pattern proves it.
// That check saves and restores the program, framebuffer, buffer, viewport
// and capabilities; it uses vertex attribute 7.
// Only rows that differ from the last upload are sent. Call this whenever the
// texture is created or deleted, because GL reuses names.
void ui23_texture_reset(void);

#ifdef __cplusplus
}
#endif

#endif
