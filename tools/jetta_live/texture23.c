#include "texture23.h"
#include <stdlib.h>
#include <string.h>
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>
#endif

// GLES 2.0 ABI used by the LS runtime, which ships without SDK headers.
extern unsigned char glIsTexture(unsigned texture);
extern unsigned glGetError(void);
extern void glGetIntegerv(unsigned pname, int *data);
extern void glBindTexture(unsigned target, unsigned texture);
extern void glPixelStorei(unsigned pname, int value);
extern void glTexSubImage2D(unsigned target, int level, int x, int y,
                            int width, int height, unsigned format,
                            unsigned type, const void *pixels);
extern void glTexImage2D(unsigned target, int level, int internal, int width,
                         int height, int border, unsigned format,
                         unsigned type, const void *pixels);
extern unsigned glCreateShader(unsigned type);
extern void glShaderSource(unsigned shader, int count, const char *const *text, const int *length);
extern void glCompileShader(unsigned shader);
extern void glDeleteShader(unsigned shader);
extern unsigned glCreateProgram(void);
extern void glAttachShader(unsigned program, unsigned shader);
extern void glBindAttribLocation(unsigned program, unsigned index, const char *name);
extern void glLinkProgram(unsigned program);
extern void glGetProgramiv(unsigned program, unsigned pname, int *value);
extern void glUseProgram(unsigned program);
extern void glDeleteProgram(unsigned program);
extern int glGetUniformLocation(unsigned program, const char *name);
extern void glUniform1i(int location, int value);
extern void glGenTextures(int n, unsigned *names);
extern void glDeleteTextures(int n, const unsigned *names);
extern void glTexParameteri(unsigned target, unsigned pname, int value);
extern void glGenFramebuffers(int n, unsigned *names);
extern void glBindFramebuffer(unsigned target, unsigned name);
extern void glDeleteFramebuffers(int n, const unsigned *names);
extern void glFramebufferTexture2D(unsigned target, unsigned attachment,
                                   unsigned textarget, unsigned texture, int level);
extern unsigned glCheckFramebufferStatus(unsigned target);
extern void glBindBuffer(unsigned target, unsigned buffer);
extern void glEnableVertexAttribArray(unsigned index);
extern void glVertexAttribPointer(unsigned index, int size, unsigned type,
                                  unsigned char normalized, int stride, const void *data);
extern void glDrawArrays(unsigned mode, int first, int count);
extern void glViewport(int x, int y, int width, int height);
extern void glEnable(unsigned cap);
extern void glDisable(unsigned cap);
// Present in the Vivante driver of the unit only. Without them the picture
// goes through glTexSubImage2D, as on the bench.
#pragma weak glTexDirectVIV
#pragma weak glTexDirectInvalidateVIV
#pragma weak glReadPixels
#pragma weak glDisableVertexAttribArray
extern void glTexDirectVIV(unsigned target, int width, int height, unsigned format, void **pixels);
extern void glTexDirectInvalidateVIV(unsigned target);
extern void glReadPixels(int x, int y, int width, int height, unsigned format,
                         unsigned type, void *pixels);
extern void glDisableVertexAttribArray(unsigned index);

enum {
    GL_TEXTURE_2D = 0x0DE1, GL_TEXTURE_BINDING_2D = 0x8069,
    GL_UNPACK_ALIGNMENT = 0x0CF5, GL_RGB = 0x1907, GL_RGBA = 0x1908,
    GL_BGRA = 0x80E1, GL_UNSIGNED_BYTE = 0x1401, GL_FLOAT = 0x1406,
    GL_FRAMEBUFFER = 0x8D40, GL_ARRAY_BUFFER = 0x8892,
    ROW = 2400, SIDE = 16
};

// What the texture holds. Most frames change a few rows (the clock, a needle,
// the folding bar), and sending the rest again costs more than drawing it.
static uint8_t held[480 * ROW];
static unsigned held_by;
static unsigned full, skip;    // whole frames in a row, frames left unchecked

// Memory the graphics chip reads by itself, 4 bytes per pixel. The ordinary
// upload makes the processor rearrange every pixel, too slow for 60 Hz.
static uint8_t *direct;
static unsigned direct_by;
static int refused;            // failed its check once: never again

void ui23_texture_reset(void) { held_by = 0; direct_by = 0; direct = 0; full = skip = 0; }

static void to_bgra(uint8_t *out, const uint8_t *rgb) {
    int x = 0;
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
    uint8x16x4_t q;
    q.val[3] = vdupq_n_u8(255);
    for (; x + 16 <= 800; x += 16) {
        uint8x16x3_t p = vld3q_u8(rgb + 3 * x);
        q.val[0] = p.val[2], q.val[1] = p.val[1], q.val[2] = p.val[0];
        vst4q_u8(out + 4 * x, q);
    }
#endif
    for (; x < 800; ++x) {
        out[4 * x] = rgb[3 * x + 2], out[4 * x + 1] = rgb[3 * x + 1];
        out[4 * x + 2] = rgb[3 * x], out[4 * x + 3] = 255;
    }
}

// Check pattern: two gradients and a chequer board, constant where the
// samples fall. The second round is the inverse of the first.
static void pattern(int x, int y, int round, uint8_t *rgb) {
    int i = x * SIDE / 800, j = y * SIDE / 480;
    rgb[0] = 8 + 15 * i, rgb[1] = 8 + 15 * j, rgb[2] = (i + j) & 1 ? 220 : 30;
    if (round) for (int k = 0; k < 3; ++k) rgb[k] = 255 - rgb[k];
}

static unsigned shader(unsigned type, const char *text) {
    unsigned id = glCreateShader(type);
    glShaderSource(id, 1, &text, 0);
    glCompileShader(id);
    return id;
}

// Draw the bound texture into a small private target and read it back. Twice,
// because the second picture only arrives if the chip notices new contents.
// Every piece of state touched here is put back.
static int check_direct(unsigned texture) {
    static const float quad[] = {-1, -1, 1, -1, -1, 1, 1, 1};
    static const unsigned caps[] = {0x0BE2, 0x0C11, 0x0B71, 0x0B44, 0x0B90}; // blend scissor depth cull stencil
    int program0 = 0, fbo0 = 0, buffer0 = 0, view[4] = {0}, on[5] = {0}, linked = 0, good = 1;
    unsigned fbo = 0, target = 0;
    glGetIntegerv(0x8B8D, &program0);
    glGetIntegerv(0x8CA6, &fbo0);
    glGetIntegerv(0x8894, &buffer0);
    glGetIntegerv(0x0BA2, view);
    for (int i = 0; i < 5; ++i) glGetIntegerv(caps[i], on + i);

    unsigned v = shader(0x8B31, "attribute vec2 a;varying vec2 t;void main(){t=a*.5+.5;gl_Position=vec4(a,0.,1.);}");
    unsigned p = shader(0x8B30, "precision mediump float;varying vec2 t;uniform sampler2D s;void main(){gl_FragColor=texture2D(s,t);}");
    unsigned program = glCreateProgram();
    glAttachShader(program, v);
    glAttachShader(program, p);
    glBindAttribLocation(program, 7, "a");      // the host uses the first ones
    glLinkProgram(program);
    glGetProgramiv(program, 0x8B82, &linked);
    glGenTextures(1, &target);
    glBindTexture(GL_TEXTURE_2D, target);
    glTexParameteri(GL_TEXTURE_2D, 0x2801, 0x2600);
    glTexParameteri(GL_TEXTURE_2D, 0x2800, 0x2600);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, SIDE, SIDE, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, 0x8CE0, GL_TEXTURE_2D, target, 0);
    glBindTexture(GL_TEXTURE_2D, texture);
    good = linked && target && fbo && glCheckFramebufferStatus(GL_FRAMEBUFFER) == 0x8CD5 && !glGetError();
    if (good) {
        int unit = 0;
        glGetIntegerv(0x84E0, &unit);
        for (int i = 0; i < 5; ++i) if (on[i]) glDisable(caps[i]);
        glViewport(0, 0, SIDE, SIDE);
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program, "s"), unit - 0x84C0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glVertexAttribPointer(7, 2, GL_FLOAT, 0, 0, quad);
        glEnableVertexAttribArray(7);
        for (int round = 0; round < 2 && good; ++round) {
            uint8_t line[ROW], seen[SIDE * SIDE * 4] = {0}, want[3];
            for (int y = 0; y < 480; ++y) {
                for (int x = 0; x < 800; ++x) pattern(x, y, round, line + 3 * x);
                to_bgra(direct + y * 3200, line);
            }
            glTexDirectInvalidateVIV(GL_TEXTURE_2D);
            glDrawArrays(5, 0, 4);
            glReadPixels(0, 0, SIDE, SIDE, GL_RGBA, GL_UNSIGNED_BYTE, seen);
            good = !glGetError();
            for (int j = 0; j < SIDE && good; ++j) for (int i = 0; i < SIDE && good; ++i) {
                pattern((2 * i + 1) * 800 / (2 * SIDE), (2 * j + 1) * 480 / (2 * SIDE), round, want);
                for (int k = 0; k < 3; ++k) {
                    int off = seen[4 * (j * SIDE + i) + k] - want[k];
                    if (off < -6 || off > 6) good = 0;
                }
            }
        }
        glDisableVertexAttribArray(7);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, (unsigned)fbo0);
    glUseProgram((unsigned)program0);
    glBindBuffer(GL_ARRAY_BUFFER, (unsigned)buffer0);
    glViewport(view[0], view[1], view[2], view[3]);
    for (int i = 0; i < 5; ++i) if (on[i]) glEnable(caps[i]);
    glDeleteFramebuffers(1, &fbo);
    glDeleteTextures(1, &target);
    glDeleteProgram(program);
    glDeleteShader(v);
    glDeleteShader(p);
    return good && !glGetError();
}

// The texture is bound. On any doubt it goes back to the plain RGB storage
// the owner allocated, and this is not tried again.
static void open_direct(unsigned texture) {
    if (refused || !glTexDirectVIV || !glTexDirectInvalidateVIV || !glReadPixels ||
        !glDisableVertexAttribArray) return;
    const char *wanted = getenv("UI23_GPU");    // the launcher clears it after a crash
    if (wanted && *wanted == '0') { refused = 1; return; }
    void *planes[3] = {0};
    glTexDirectVIV(GL_TEXTURE_2D, 800, 480, GL_BGRA, planes);
    direct = planes[0];
    if (!glGetError() && direct && check_direct(texture)) {
        direct_by = texture;
        return;
    }
    refused = 1;
    direct = 0;
    while (glGetError()) {}
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 800, 480, 0, GL_RGB, GL_UNSIGNED_BYTE, 0);
}

int ui23_upload_rgb(unsigned texture, const uint8_t *rgb) {
    if (!texture || !rgb || glGetError()) return 0;
    // Never create a texture implicitly by binding an unknown name.
    unsigned char exists = glIsTexture(texture);
    if (glGetError() || !exists) return 0;

    // While the whole page moves, comparing and copying it costs more than it
    // saves. Send it blindly and look again a few frames later.
    int known = held_by == texture && !skip;
    int first = 0, last = 479;
    if (known) {
        while (first < 480 && !memcmp(held + first * ROW, rgb + first * ROW, ROW)) ++first;
        if (first == 480) { full = 0; return 1; }
        while (!memcmp(held + last * ROW, rgb + last * ROW, ROW)) --last;
    }

    int previous = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previous);
    if (glGetError()) return 0;
    // Use only the already active texture unit. If the name belongs to a
    // different target, a failed bind leaves the owner's old texture bound.
    // Never send pixels to it in that case.
    int rebind = (unsigned)previous != texture;
    if (rebind) {
        glBindTexture(GL_TEXTURE_2D, texture);
        if (glGetError()) return 0;
    }

    int ok = 1;
    if (direct_by != texture) {
        direct = 0, direct_by = 0;
        open_direct(texture);
        ok = glGetError() == 0;
    }
    if (ok && direct) {
        for (int y = first; y <= last; ++y) to_bgra(direct + y * 3200, rgb + y * ROW);
        glTexDirectInvalidateVIV(GL_TEXTURE_2D);
    } else if (ok) {
        int alignment = 0;
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &alignment);
        ok = !glGetError() && (alignment == 1 || alignment == 2 || alignment == 4 || alignment == 8);
        if (ok && alignment != 1) {
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            ok = glGetError() == 0;
        }
        if (ok) {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, first, 800, last - first + 1,
                            GL_RGB, GL_UNSIGNED_BYTE, rgb + first * ROW);
            ok = glGetError() == 0;
        }
        if (alignment > 1) glPixelStorei(GL_UNPACK_ALIGNMENT, alignment);
    }
    if (rebind) glBindTexture(GL_TEXTURE_2D, (unsigned)previous);
    ok = glGetError() == 0 && ok;
    if (!ok) {
        held_by = 0, full = skip = 0;     // unknown contents: the next upload is complete
        return 0;
    }
    if (skip) {
        --skip;
        held_by = 0;
        return 1;
    }
    memcpy(held + first * ROW, rgb + first * ROW, (size_t)(last - first + 1) * ROW);
    held_by = texture;
    full = known && last - first >= 300 ? full + 1 : 0;
    if (full >= 2) skip = 6, full = 1;
    return 1;
}
