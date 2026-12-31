#include "texture23.h"
#include <assert.h>
#include <stdio.h>

// Stand-in for the six GLES calls. Texture 17 is the page's private RGB
// texture, 31 belongs to another page, 23 is a cube map, 99 is unallocated.
static uint8_t pixels[800 * 480 * 3];
static unsigned bound, error, uploads;
static int first, rows;
static int alignment, fail_unpack, fail_upload, fail_restore;

unsigned char glIsTexture(unsigned id) {
    return id == 17 || id == 31 || id == 23;
}

unsigned glGetError(void) {
    unsigned result = error;
    error = 0;
    return result;
}

void glGetIntegerv(unsigned pname, int *value) {
    assert(pname == 0x8069 || pname == 0x0CF5);
    *value = pname == 0x8069 ? (int)bound : alignment;
}

void glBindTexture(unsigned target, unsigned id) {
    assert(target == 0x0DE1);
    assert(!id || glIsTexture(id));
    if (id == 23) error = 0x0502;
    else bound = id;
}

void glPixelStorei(unsigned pname, int value) {
    assert(pname == 0x0CF5);
    if ((fail_unpack && value == 1) || (fail_restore && value == 4))
        error = 0x0502;
    else alignment = value;
}

void glTexSubImage2D(unsigned target, int level, int x, int y,
                     int width, int height, unsigned format, unsigned type,
                     const void *data) {
    assert(bound == 17 && alignment == 1);
    assert(target == 0x0DE1 && !level && !x);
    first = y, rows = height;
    assert(width == 800 && y >= 0 && height > 0 && y + height <= 480 && format == 0x1907 && type == 0x1401);
    assert(data == pixels + y * 2400 && pixels[0] == 12 && pixels[479 * 2400] == 67);
    ++uploads;
    if (fail_upload) error = 0x0502;
}

int main(void) {
    pixels[0] = 12;
    pixels[479 * 2400] = 67;
    unsigned bindings[] = {0, 31, 17};
    for (unsigned i = 0; i < sizeof(bindings) / sizeof(bindings[0]); ++i) {
        bound = bindings[i];
        for (int a = 1; a <= 8; a *= 2) {
            alignment = a;
            ui23_texture_reset();
            assert(ui23_upload_rgb(17, pixels) && !first && rows == 480);
            assert(bound == bindings[i] && alignment == a && !error);
        }
    }
    assert(uploads == 12);
    // The same picture is not sent again. A changed band is sent alone.
    assert(ui23_upload_rgb(17, pixels) && uploads == 12);
    pixels[100 * 2400 + 7] ^= 1, pixels[120 * 2400] ^= 1;
    assert(ui23_upload_rgb(17, pixels) && uploads == 13 && first == 100 && rows == 21);
    assert(ui23_upload_rgb(17, pixels) && uploads == 13);
    uploads = 12;
    ui23_texture_reset();
    bound = 31;
    alignment = 4;
    assert(!ui23_upload_rgb(17, NULL));
    assert(!ui23_upload_rgb(0, pixels));
    assert(!ui23_upload_rgb(99, pixels));
    assert(!ui23_upload_rgb(23, pixels));
    error = 0x0502;
    assert(!ui23_upload_rgb(17, pixels));
    fail_unpack = 1;
    assert(!ui23_upload_rgb(17, pixels));
    assert(uploads == 12 && bound == 31 && alignment == 4 && !error);
    fail_unpack = 0;
    fail_upload = 1;
    assert(!ui23_upload_rgb(17, pixels));
    assert(uploads == 13 && bound == 31 && alignment == 4 && !error);
    fail_upload = 0;
    pixels[9] ^= 1;
    fail_restore = 1;
    assert(!ui23_upload_rgb(17, pixels));
    assert(uploads == 14 && bound == 31 && alignment == 1 && !error);
    puts("texture23: GLES2 upload, state restoration and error paths OK");
    return 0;
}
