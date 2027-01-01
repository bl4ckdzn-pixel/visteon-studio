#include "texture23.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "test_gles23.h"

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
    if (viv_integer(pname, value)) return;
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

// One page through the driver's own memory. mode: 0 works, 1 never shows a
// second picture, 2 swaps colours, 3 switched off by the launcher.
static void direct(int mode) {
    memset(&viv, 0, sizeof viv);
    viv.offered = 1, viv.stale = mode == 1, viv.wrong = mode == 2;
    viv.program = 3, viv.fbo = 4, viv.buffer = 8, viv.view[2] = 800, viv.view[3] = 480;
    viv.on[0] = viv.on[1] = 1;
    if (mode == 3) setenv("UI23_GPU", "0", 1);
    bound = 31, alignment = 4, uploads = 0;
    ui23_texture_reset();
    assert(ui23_upload_rgb(17, pixels) && bound == 31 && alignment == 4 && !error);
    assert(viv.fbo == (mode == 3 ? 4 : 4) && viv.program == 3 && viv.buffer == 8);
    assert(viv.view[2] == 800 && viv.view[3] == 480 && viv.on[0] && viv.on[1] && !viv.on[2]);
    if (mode) {
        // Back to the plain storage, and the whole page sent the usual way.
        assert(uploads == 1 && !first && rows == 480 && viv.back == (mode == 3 ? 0 : 1));
        ui23_texture_reset();
        int maps = viv.maps;
        assert(ui23_upload_rgb(17, pixels) && uploads == 2 && viv.maps == maps);
        return;
    }
    assert(!uploads && !viv.back);
    for (int turn = 0; turn < 30; ++turn) {          // still, one row, everything
        if (turn > 2 && turn < 6) pixels[200 * 2400 + 31] ^= 1;
        if (turn > 8 && turn < 25) for (int y = 1; y < 479; ++y) pixels[y * 2400 + 40] ^= 7;
        assert(ui23_upload_rgb(17, pixels));
        for (int i = 0; i < 480 * 800; ++i)
            assert(viv.seen[4 * i + 2] == pixels[3 * i] && viv.seen[4 * i + 1] == pixels[3 * i + 1] &&
                   viv.seen[4 * i] == pixels[3 * i + 2] && viv.seen[4 * i + 3] == 255);
    }
    assert(viv.maps == 1 && !uploads);
}

int main(int argc, char **argv) {
    pixels[0] = 12;
    pixels[479 * 2400] = 67;
    if (argc > 1) {
        direct(atoi(argv[1]));
        printf("texture23: direct path, case %s OK\n", argv[1]);
        return 0;
    }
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
