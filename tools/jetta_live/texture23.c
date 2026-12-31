#include "texture23.h"
#include <string.h>

// GLES 2.0 ABI used by the LS runtime, which ships without SDK headers.
extern unsigned char glIsTexture(unsigned texture);
extern unsigned glGetError(void);
extern void glGetIntegerv(unsigned pname, int *data);
extern void glBindTexture(unsigned target, unsigned texture);
extern void glPixelStorei(unsigned pname, int value);
extern void glTexSubImage2D(unsigned target, int level, int x, int y,
                            int width, int height, unsigned format,
                            unsigned type, const void *pixels);

enum {
    GL_TEXTURE_2D = 0x0DE1, GL_TEXTURE_BINDING_2D = 0x8069,
    GL_UNPACK_ALIGNMENT = 0x0CF5, GL_RGB = 0x1907, GL_UNSIGNED_BYTE = 0x1401
};

// What the texture holds. Most frames change a few rows (the clock, a needle,
// the folding bar), and sending the rest again costs more than drawing it.
static uint8_t held[480 * 2400];
static unsigned held_by;

void ui23_texture_reset(void) { held_by = 0; }

int ui23_upload_rgb(unsigned texture, const uint8_t *rgb) {
    if (!texture || !rgb || glGetError()) return 0;
    // Never create a texture implicitly by binding an unknown name.
    unsigned char exists = glIsTexture(texture);
    if (glGetError() || !exists) return 0;

    int first = 0, last = 479;
    if (held_by == texture) {
        while (first < 480 && !memcmp(held + first * 2400, rgb + first * 2400, 2400)) ++first;
        if (first == 480) return 1;
        while (!memcmp(held + last * 2400, rgb + last * 2400, 2400)) --last;
    }

    int previous = 0, alignment = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
    if (glGetError() || (alignment != 1 && alignment != 2 &&
                         alignment != 4 && alignment != 8)) return 0;

    // Use only the already active texture unit. If the name belongs to a
    // different target, a failed bind leaves the owner's old texture bound.
    // Never send pixels to it in that case.
    int rebind = (unsigned)previous != texture;
    if (rebind) {
        glBindTexture(GL_TEXTURE_2D, texture);
        if (glGetError()) return 0;
    }

    int ok = 1;
    if (alignment != 1) {
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        ok = glGetError() == 0;
    }
    if (ok) {
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, first, 800, last - first + 1,
                        GL_RGB, GL_UNSIGNED_BYTE, rgb + first * 2400);
        ok = glGetError() == 0;
    }
    if (alignment != 1) glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
    if (rebind) glBindTexture(GL_TEXTURE_2D, (unsigned)previous);
    ok = glGetError() == 0 && ok;
    if (ok) {
        memcpy(held + first * 2400, rgb + first * 2400, (size_t)(last - first + 1) * 2400);
        held_by = texture;
    } else held_by = 0;     // unknown contents: the next upload is complete
    return ok;
}
