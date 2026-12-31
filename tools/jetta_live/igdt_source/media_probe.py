"""Offline diagnostics for the LS guest's GstBeepDec. No device or firmware writes.

The 3.0.8 plugin follows the Freescale key-file scheme documented at
https://community.nxp.com/t5/i-MX-Processors/Building-gst-fsl-plugins-for-i-MX6/td-p/193305
and in src/audio/beep/src/beep_registry.arm12.cf.in of
https://www.nxp.com/lgfiles/NMG/MAD/YOCTO/gst-fsl-plugins-3.0.11.tar.gz
Only declare wrappers present in this guest. This is a bench configuration,
not a copy of the physical unit's registry or a claim of successful playback.
"""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess

REGISTRY = "usr/share/beep_registry.arm12.cf"
PLUGIN = "usr/lib/gstreamer-0.10/libmfw_gst_beep.so"
CODECS = (
    ("aac", "aacd", "audio/mpeg, mpegversion=(int){2,4}"),
    ("mp3", "mp3d", "audio/mpeg, mpegversion=(int)1"),
    ("wma", "wma10d", "audio/x-wma, wmaversion=(int)[1,4]"),
    ("vorbis", "vorbisd", "audio/x-vorbis"),
)


def registry(stage):
    """Generate the four usable ARM12 entries from the LS stage, in memory."""
    if os.path.lexists(stage / REGISTRY):
        raise ValueError("Guest registry already present")
    plugin = (stage / PLUGIN).read_bytes()
    if (plugin[:6] != b"\x7fELF\x01\x01" or plugin[16:20] != b"\x03\0\x28\0"
            or not all(token in plugin for token in (REGISTRY.encode(), b"3.0.8\0", b"UniACodecQueryInterface"))):
        raise ValueError("Expected the LS gst-fsl-plugins 3.0.8 BEEP plugin")
    entries = []
    for name, codec, mime in CODECS:
        path = f"usr/lib/imx-mm/audio-codec/wrap/lib_{codec}_wrap_arm12_elinux.so.3"
        lib = stage / path
        if lib.is_symlink() or lib.read_bytes()[:20] != plugin[:20]:
            raise ValueError(f"Unexpected wrapper or ELF target: {path}")
        table = subprocess.check_output([os.environ.get("OBJDUMP", "objdump"), "-p", "-T", lib],
                                        text=True, env={**os.environ, "LC_ALL": "C"})
        needed = re.findall(r"^\s+NEEDED\s+(\S+)", table, re.M)
        if not needed or not re.search(r"\.text\s+.*\bUniACodecQueryInterface$", table, re.M):
            raise ValueError(f"Missing codec interface: {path}")
        for dep in needed:
            if not any((stage / folder / dep).is_file() for folder in ("lib", "usr/lib")):
                raise ValueError(f"Missing {dep} for {path}")
        rank = "rank=259\n" if name == "vorbis" else ""
        entries.append(f"[{name}]\nlongname={name.upper()} decoder\n{rank}mime={mime}\nlibrary=/{path}\n")
    return "\n".join(entries).encode("ascii")


def summarize(text):
    """Count failures without copying unrelated serial messages into the report."""
    failures = []
    warnings = []
    current = {}
    for number, line in enumerate(text.splitlines(), 1):
        trace = re.search(r"\d+:\d+:\d+\.\d+\s+(\d+)\s+0x[0-9a-f]+\s+\w+\s+GST_", line)
        if trace:
            pid = trace.group(1)
            if "gst_plugin_load_file: attempt to load plugin" in line or "initialised" in line:
                current.pop(pid, None)
            factory = re.search(r"gst_element_register:<([\w.-]+)> Created new elementfactory", line)
            if factory:
                current[pid] = factory.group(1)
        event = re.search(r"\(media:(\d+)\): GStreamer-(CRITICAL|WARNING) \*\*: (.+)", line)
        if event:
            pid, severity, detail = event.groups()
            if severity == "CRITICAL":
                failures.append(dict(line=number, function=detail.split(":")[0],
                                     registering=current.get(pid)))
            else:
                missing = re.search(r"': ([\w.-]+): cannot open shared object", detail)
                warnings.append(dict(line=number, missing=missing.group(1) if missing else None))
    return dict(media_started="proc_name is media" in text or "(media:" in text,
                audio_started="proc_name is audio_proc" in text,
                media_assertions=text.count("OSAL ASSERT FAILURE-Process Name: MEDIA_PROCESS"),
                critical=failures, warnings=warnings)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path, help="Private QEMU arm.log")
    parser.add_argument("--stage", type=Path, help="Check the optional guest codec registry inputs")
    args = parser.parse_args()
    report = summarize(args.log.read_text(errors="replace"))
    if args.stage:
        report["registry_bytes"] = len(registry(args.stage))
    print(json.dumps(report, indent=2))
    if not report["media_started"] or report["critical"] or report["media_assertions"] or report["warnings"]:
        raise SystemExit(1)
