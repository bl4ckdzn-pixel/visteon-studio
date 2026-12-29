// Compile as C++98 with -I<rcd330-fw/src/hmi>, -ffunction-sections,
// -fdata-sections and the platform's dead-code removal linker flag.
// Use the real IGDT device layer. Qt's power proxy is referenced only
// by the unused swap routine, so its declarations suffice here.
#include <cassert>
#include <cmath>
#include <cstring>
#ifdef NDEBUG
#error "Run this test with assertions enabled"
#endif
#define RCD330_HMI_CONTROL_LOGIC_SUBSYSTEM_POWER_VPOWERPROXY_H
class VPowerProxy {
public:
    static VPowerProxy* Instance();
    void SendWakeStateToPowerAgent(int);
};
#include "display/igdt/igdt_gl.cpp"
#include "ui23_gl.inc"

namespace {
GLuint fbo = 4, vbo = 5, program = 6, binding = 7;
GLenum unit = GL_TEXTURE0 + 1, errorCode;
bool failBind, failDraw;
unsigned draws, scissors;
bool closeEnough(float a, float b) { return std::fabs(a - b) < .00001f; }
void restored() {
    assert(fbo == 4 && vbo == 5 && program == 6 && binding == 7);
    assert(unit == GL_TEXTURE0 + 1 && !errorCode);
}
}

extern "C" {
GLenum glGetError() {
    GLenum old = errorCode;
    errorCode = 0;
    return old;
}
GLboolean glIsTexture(GLuint name) { return name == 7 || name == 8 || name == 9; }
void glGetIntegerv(GLenum key, GLint* out) {
    switch (key) {
    case 0x8ca6: *out = fbo; break;
    case 0x8894: *out = vbo; break;
    case 0x84e0: *out = unit; break;
    case 0x8b8d: *out = program; break;
    case 0x8069: assert(unit == GL_TEXTURE0); *out = binding; break;
    default: assert(false);
    }
}
GLenum glCheckFramebufferStatus(GLenum t) { assert(t == GL_FRAMEBUFFER); return 0x8cd5; }
void glActiveTexture(GLenum u) { unit = u; }
void glBindTexture(GLenum t, GLuint name) {
    assert(t == GL_TEXTURE_2D && unit == GL_TEXTURE0 && glIsTexture(name));
    if (failBind && name == 9) errorCode = 0x0502;
    else binding = name;
}
void glUseProgram(GLuint p) { program = p; }
void glScissor(GLint x, GLint y, GLsizei w, GLsizei h) {
    assert(x == 10 && y == 80 && w == 700 && h == 380);
    ++scissors;
}
GLint glGetUniformLocation(GLuint p, const char*) { assert(p == program); return 1; }
GLint glGetAttribLocation(GLuint p, const char* name) {
    assert(p == program);
    return std::strcmp(name, "tpos") == 0 ? 1 : 0;
}
void glUniformMatrix4fv(GLint, GLsizei, GLboolean, const GLfloat* m) {
    assert(closeEnough(m[0], 2.f / 800) && closeEnough(m[5], -2.f / 480));
    assert(closeEnough(m[12], -.95f) && closeEnough(m[13], .9f));
}
void glUniform1i(GLint, GLint index) { assert(!index); }
void glUniform1f(GLint, GLfloat a) { assert(closeEnough(a, 128.f / 255)); }
void glUniform4fv(GLint, GLsizei, const GLfloat* tint) {
    assert(closeEnough(tint[0], 51.f / 255) && closeEnough(tint[1], 102.f / 255));
    assert(closeEnough(tint[2], 153.f / 255) && tint[3] == 1);
}
void glBufferData(GLenum t, GLsizeiptr bytes, const void* data, GLenum usage) {
    assert(t == GL_ARRAY_BUFFER && bytes == 20 * sizeof(float) && usage == GL_DYNAMIC_DRAW);
    const float* q = static_cast<const float*>(data);
    for (int corner = 0; corner < 4; ++corner, q += 5) {
        assert(q[0] == (corner % 2) * 800 && q[1] == (corner / 2) * 480);
        assert(q[2] == 0 && q[3] == corner % 2 && q[4] == corner / 2);
    }
}
void glEnableVertexAttribArray(GLuint) {}
void glVertexAttribPointer(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) {}
void glDrawArrays(GLenum mode, GLint first, GLsizei count) {
    assert(mode == GL_TRIANGLE_STRIP && !first && count == 4);
    assert(program == 3 && unit == GL_TEXTURE0 && binding == 9 && fbo == 4);
    if (failDraw) errorCode = 0x0502;
    ++draws;
}
}

int main() {
    assert(!Ui23DrawPageTexture(9));
    g_gl.context = &g_gl;
    g_gl.w = 800; g_gl.h = 480;
    g_gl.prog_skin = 3; g_gl.fbo = 4; g_gl.vbo = 5; g_gl.fbo_tex = 8;
    g_base[0] = 2.f / 800; g_base[4] = -2.f / 480;
    IgdtDrawState& s = IgdtCurrentState();
    s.screen_w = 800; s.screen_h = 480;
    s.x = 20; s.y = 24; s.matrix[0] = s.matrix[4] = s.matrix[8] = 1;
    s.alpha = 128; s.tint = 0xff336699;
    s.clip_x0 = 10; s.clip_x1 = 710; s.clip_y0 = 20; s.clip_y1 = 400;

    assert(!Ui23DrawPageTexture(0) && !Ui23DrawPageTexture(8) && !Ui23DrawPageTexture(11));
    fbo = 0; assert(!Ui23DrawPageTexture(9)); fbo = 4;
    vbo = 0; assert(!Ui23DrawPageTexture(9)); vbo = 5;
    s.flags = IGDT_STATE_CLIPPED; assert(!Ui23DrawPageTexture(9)); s.flags = 0;
    s.alpha = 0; assert(!Ui23DrawPageTexture(9)); s.alpha = 128;
    failBind = true; assert(!Ui23DrawPageTexture(9)); failBind = false;
    restored();
    assert(!draws && !scissors);
    assert(Ui23DrawPageTexture(9) && draws == 1 && scissors == 1);
    restored();
    failDraw = true;
    assert(!Ui23DrawPageTexture(9) && draws == 2 && scissors == 1);
    restored();
    puts("PASS UI23: IGDT quad, UV, scissor, transform, tint, alpha, FBO and GL errors");
    return 0;
}
