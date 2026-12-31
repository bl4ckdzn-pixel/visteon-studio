"""Run the real parent session in memory with no device or child process.

python3 -B test_launcher.py /path/to/rcd330-noname-mods/tools/homebrew
"""
import subprocess
import sys
import tempfile
from pathlib import Path

if __package__:
    from .prepare_launcher import prepare, source
else:
    from prepare_launcher import prepare, source


def function(unit, signature):
    start = unit.index("static " + signature + " {")
    return unit[start:unit.index("\n}", start) + 2]


def check(directory):
    adapted = prepare(directory)
    ui = source(directory, "hb_ui.h")
    mock = Path(__file__).with_name("parent_probe.c.in").read_text()
    with tempfile.TemporaryDirectory() as tmp:
        for changed, launcher in enumerate((source(directory, "hb_launcher.c"), adapted)):
            functions = [function(ui, "void " + name) for name in (
                "overlay_release(void)", "overlay_close(void)", "fb_close(int restore)", "touch_close(void)")]
            functions.extend([function(launcher, "int chord_wait(void)"),
                              function(launcher, "int launch_app(int i)"),
                              function(launcher, "void session(int idle_s)")])
            bench = Path(tmp) / "parent.c"
            bench.write_text(mock.replace("/* SOURCE */", "\n".join(functions)))
            executable = bench.with_suffix("")
            subprocess.run(["nice", "-n", "17", "cc", "-std=gnu11", "-Werror=implicit-function-declaration",
                            f"-DADAPTED={changed}", str(bench), "-o", str(executable)], check=True)
            subprocess.run([str(executable)], cwd=tmp, timeout=3, check=True)


if __name__ == "__main__":
    check(Path(sys.argv[1]))
