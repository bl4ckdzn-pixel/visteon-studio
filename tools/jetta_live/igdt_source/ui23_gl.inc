// Source extension for dmaniaa/rcd330-fw b9f86a66, display/igdt/igdt_gl.cpp.
// Include at the end of that translation unit. Only the IGDT scene owner
// may call this, on its render thread inside the authorized page's pass.
#ifndef UI23_GL_INC
#define UI23_GL_INC

extern "C" GLenum glGetError();
extern "C" GLboolean glIsTexture(GLuint texture);

bool Ui23DrawPageTexture(unsigned texture) {
    // Only draw into IGDT's active offscreen pass. Never sample the
    // attachment itself or use IGDT's direct-to-window fallback.
    const IgdtDrawState& s = IgdtCurrentState();
    if (!texture || !g_gl.context || !g_gl.vbo || !g_gl.prog_skin ||
        !g_gl.fbo || g_gl.fbo == kNoFbo || !g_gl.fbo_tex || g_gl.fbo_tex == kNoFbo ||
        texture == g_gl.fbo_tex || g_gl.w != 800 || g_gl.h != 480 ||
        s.screen_w != 800 || s.screen_h != 480 || s.flags || !s.alpha ||
        s.clip_x1 <= s.clip_x0 || s.clip_y1 <= s.clip_y0) return false;

    const GLenum frameBinding = 0x8ca6, arrayBinding = 0x8894, complete = 0x8cd5;
    const GLenum activeUnit = 0x84e0, binding2D = 0x8069, currentProgram = 0x8b8d;
    GLint fbo = 0, vbo = 0, unit = 0, program = 0, previous = 0;
    if (glGetError() || !glIsTexture(texture)) return false;
    glGetIntegerv(frameBinding, &fbo);
    glGetIntegerv(arrayBinding, &vbo);
    glGetIntegerv(activeUnit, &unit);
    glGetIntegerv(currentProgram, &program);
    if (glGetError() || GLuint(fbo) != g_gl.fbo || GLuint(vbo) != g_gl.vbo ||
        unit < GLint(GL_TEXTURE0) || glCheckFramebufferStatus(GL_FRAMEBUFFER) != complete)
        return false;

    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(binding2D, &previous);
    if (glGetError()) {
        glActiveTexture(GLenum(unit));
        return false;
    }
    glBindTexture(GL_TEXTURE_2D, texture);
    bool ok = !glGetError();
    if (ok) {
        // The uploaded RGB rows start at the top. Use the image-node UVs,
        // not the vertically flipped UVs IGDT uses for its own FBO copy.
        static const float quad[20] = {
              0,   0, 0, 0, 0,   800,   0, 0, 1, 0,
              0, 480, 0, 0, 1,   800, 480, 0, 1, 1
        };
        const float skin[4] = {Channel(s.tint, 16), Channel(s.tint, 8),
                               Channel(s.tint, 0), 1.0f};
        SetScissorFromState(s);
        SetMvpFromState(s);
        // The scissor cache, shared VBO and vertex layout follow the same
        // lifetime as an IgdtDrawImage. The inherited draw state is read-only.
        if (glGetError()) ok = false;
        else {
            DrawTexturedQuad(g_gl.prog_skin, quad, float(s.alpha) / 255.0f, skin);
            ok = !glGetError();
        }
    }
    glUseProgram(GLuint(program));
    glBindTexture(GL_TEXTURE_2D, GLuint(previous));
    glActiveTexture(GLenum(unit));
    return !glGetError() && ok;
}

#endif
