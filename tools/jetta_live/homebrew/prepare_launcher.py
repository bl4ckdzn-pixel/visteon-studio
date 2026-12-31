"""Adapt only the parent session of the public Homebrew launcher for a bench test.

Inputs: tools/homebrew from ergosteur/rcd330-noname-mods @ 0888b66f2c7e32aaf5c4afd30ccfb1886bf63554
Output: one new C file. Use the upstream headers and retain the upstream MIT license.
This does not register an app, manage radio authorization, detect OPS or install software.
"""
import argparse
from hashlib import sha256
from pathlib import Path

DIGESTS = {
    "hb_launcher.c": "aa832e659ba8285859dc1dfd549b57c95818abc9e227098ce097771210bf8e28",
    "hb_ui.h": "7fb4efdee3d65de0bea5a60dd4a2ca9b6e89520df04f55d005cf6e7dc42c61e8",
}


def source(directory: Path, name: str) -> str:
    raw = (directory / name).read_bytes()
    if sha256(raw).hexdigest() != DIGESTS[name]:
        raise ValueError(f"Unexpected launcher source: {name}")
    return raw.decode()


def prepare(directory: Path) -> str:
    # fb_close() and touch_close() must close their descriptors and become
    # no-ops on a second call from the ordinary session cleanup.
    source(directory, "hb_ui.h")
    original = source(directory, "hb_launcher.c")
    start = original.index("static int launch_app(int i) {")
    end = original.index("\nstatic void session(", start)
    body = original[start:end]

    def edit(old, new, count=1):
        nonlocal body
        if body.count(old) != count:
            raise ValueError(f"Unexpected launcher layout near {old}")
        body = body.replace(old, new)

    marker = "    if (i < 0 || i >= g_napp) return PAGE_APPS;"
    edit(marker, marker + '''
    /* UI23 must be a direct child of the top-level launcher. Its directory
     * chooses the exit behavior only. It conveys no permission to draw. */
    const char *leaf = strrchr(g_app_dir[i], '/');
    const int ui23 = leaf && strcmp(leaf + 1, "ui23") == 0;
    if (ui23) {
        if (g_app_mode) return PAGE_EXIT; /* cannot control an outer parent */
        /* Restore the original view BEFORE the handoff. Closing the old
         * mapping afterwards can copy a stale image over a parking alert. */
        g_fired = 1;
        touch_close();
        fb_close(1);
    }''')
    # On a preparation failure the session should end without a text page.
    edit("text_set(msg, ml); return PAGE_TEXT;",
         "return ui23 ? PAGE_EXIT : (text_set(msg, ml), PAGE_TEXT);", 4)
    first = body.index('    draw_title("Apps");')
    last = body.index('    logf_("app: launching', first)
    normal = "".join("    " + s if s.strip() else s for s in body[first:last].splitlines(True))
    edit(body[first:last], "    if (!ui23) {\n" + normal + "    }\n")
    edit("            if (waitpid(pid, &status, WNOHANG) == pid) break;",
         """            const pid_t result = waitpid(pid, &status, WNOHANG);
            if (result == pid || (ui23 && result < 0 && errno != EINTR)) break;""")
    resume = "        if (g_tfd >= 0) ioctl(g_tfd, EVIOCGRAB, 1);"
    edit(resume, """        if (ui23) {
            /* Never grab, remap, redraw or show a report on this path.
             * Consume a held exit chord until a key is released. */
            unlink(dst);
            g_close_key = 0; g_fired = 1; g_sess_pressed = 0;
            return PAGE_EXIT;
        }
""" + resume)
    return original[:start] + body + original[end:]


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("directory", type=Path)
    cli.add_argument("output", type=Path)
    args = cli.parse_args()
    code = prepare(args.directory)
    with args.output.open("x", encoding="utf-8") as dest:
        dest.write(code)
