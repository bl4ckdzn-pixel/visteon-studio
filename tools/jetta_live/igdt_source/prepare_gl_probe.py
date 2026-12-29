"""Prepare a RAM-only C test renderer from the public IGDT GLES shim."""
import hashlib
from pathlib import Path
import sys


# dmaniaa/rcd330-fw b9f86a66, tools/arm_gl/gl_fb_shim.c. Keep its actual
# conversion, sampling and rasterization code. Supply the state queried by
# texture23.c and ui23_gl.inc which the original IGDT demo does not query.
SHIM_SHA256 = "21b9920f48700a6034e8018e1df99d9fa02ff1537a2d49fe7403c49b783cb09e"


def prepare(source: Path, output: Path):
    raw = source.read_bytes()
    if hashlib.sha256(raw).hexdigest() != SHIM_SHA256:
        raise SystemExit("Expected the gl_fb_shim.c from b9f86a66")
    text = raw.decode("utf-8")

    def replace(old, new):
        nonlocal text
        if text.count(old) != 1:
            raise SystemExit("Unexpected GL shim layout at " + old.splitlines()[0])
        text = text.replace(old, new)

    # The original host test guard excludes open, ioctl and mmap. Define it
    # here so that even a standalone compile of this copy stays in memory.
    text = "#define GL_FB_SHIM_HOST_TEST 1\n" + text
    replace("    uint32_t fmt;", "    int bound_once;\n    uint32_t fmt;")
    replace("    int active_tex;", """    int active_tex;
    int unpack_alignment;
    uint32_t error;""")
    replace("    g_gl.fb_fd = -1;", "    g_gl.fb_fd = -1;\n    g_gl.unpack_alignment = 4;")
    replace("uint32_t glGetError(void) { return 0; }", """
static void probe_error(uint32_t code) {
    if (!g_gl.error) g_gl.error = code;
}
uint32_t glGetError(void) {
    uint32_t code = g_gl.error;
    g_gl.error = 0;
    return code;
}
uint8_t glIsTexture(uint32_t id) {
    return id && id < MAX_TEXTURES && g_gl.textures[id].bound_once;
}""")
    replace("    case 0x8069: /* GL_TEXTURE_BINDING_2D */", """
    case 0x84e0: /* GL_ACTIVE_TEXTURE */
        *params = 0x84c0 + g_gl.active_tex;
        break;
    case 0x0cf5: /* GL_UNPACK_ALIGNMENT */
        *params = g_gl.unpack_alignment;
        break;
    case 0x8069: /* GL_TEXTURE_BINDING_2D */""")
    replace("    g_gl.bound_tex[g_gl.active_tex] = tex;", """
    if (target != 0x0de1 || tex >= MAX_TEXTURES || (tex && !g_gl.textures[tex].used)) {
        probe_error(0x0502);
        return;
    }
    if (tex) g_gl.textures[tex].bound_once = 1;
    g_gl.bound_tex[g_gl.active_tex] = tex;""")
    replace("void glPixelStorei(uint32_t pname, int param) { (void)pname; (void)param; }", """
void glPixelStorei(uint32_t pname, int param) {
    if (pname != 0x0cf5 && pname != 0x0d05) probe_error(0x0500);
    else if (param != 1 && param != 2 && param != 4 && param != 8) probe_error(0x0501);
    else if (pname == 0x0cf5) g_gl.unpack_alignment = param;
}""")
    replace("    if (level != 0 || !data || w <= 0 || h <= 0) return;", """
    if (target != 0x0de1 || fmt != 0x1907 || type != 0x1401) {
        probe_error(0x0500);
        return;
    }
    if (level || !data || w <= 0 || h <= 0 || xoff < 0 || yoff < 0) {
        probe_error(0x0501);
        return;
    }
    if (!glIsTexture(g_gl.bound_tex[g_gl.active_tex])) {
        probe_error(0x0502);
        return;
    }""")
    replace("    if (!t->pixels) return;\n    int pb = pixel_bytes(fmt, type);", """
    if (!t->pixels || fmt != t->fmt) { probe_error(0x0502); return; }
    if (xoff > t->width - w || yoff > t->height - h) { probe_error(0x0501); return; }
    int pb = pixel_bytes(fmt, type);
    size_t mask = (size_t)g_gl.unpack_alignment - 1;
    size_t pitch = ((size_t)w * pb + mask) & ~mask;""")
    replace("src + (y * w + sx0) * pb", "src + y * pitch + sx0 * pb")
    replace("uint32_t glCheckFramebufferStatus(uint32_t target) { (void)target; return 0x8cd5; }", """
uint32_t glCheckFramebufferStatus(uint32_t target) {
    if (target != 0x8d40) { probe_error(0x0500); return 0; }
    uint32_t id = g_gl.bound_fbo;
    if (!id) return 0x8cd5;
    if (id >= MAX_FBOS || !g_gl.fbos[id].used) return 0x8cd7;
    uint32_t tex = g_gl.fbos[id].tex_id;
    if (!tex) return 0x8cd7;
    return glIsTexture(tex) && g_gl.textures[tex].pixels ? 0x8cd5 : 0x8cd6;
}""")
    with output.open("x", encoding="utf-8") as out:
        out.write(text)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit("usage: prepare_gl_probe.py gl_fb_shim.c new-test-copy.c")
    prepare(Path(sys.argv[1]), Path(sys.argv[2]))
