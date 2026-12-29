"""Read-only comparison of dmaniaa/rcd330-fw's SW5515 catalogs and 5624 recreation.

Usage: python3 catalog_status.py UPSTREAM_CHECKOUT TSV_DIRECTORY [--json]
TSVs come from docs/r340-analysis/catalogs/ at REVISION. No firmware is read.
An exact path match says nothing about completeness. TRACE counts addresses
in a different build, not one-to-one matches for SW5515 function names.
"""

import argparse
import csv
import hashlib
import io
import json
from collections import Counter
from pathlib import Path
import subprocess


REVISION = "b9f86a6651409a6b3a34aeaa5f08cf507ed4a043"
DIGESTS = {
    "host_source_files.tsv": "92e88fa76e8ff9ec9fed3d7bdbcb393a39a32747075f89f6fb5aa9ea1ef13529",
    "host_functions_hmi.tsv": "6e19a6c3f65c778e6aea3648f12b59e95ae95f5feb2b3c8d1e7056e6e78aeb5f",
}
PREFIX = "ai-hmi-igdt-stdplus/"
# Include both the named pages and shared infrastructure, keeping the latter
# separate so BAP methods for unrelated features do not inflate the OPS count.
GROUPS = {
    "Páginas": ("display/page/base/pagemanager.", "display/vdisplaytask.",
                "control_logic/subsystem/display/vdisplayproxy.", "control_logic/mode/display/"),
    "Vídeo": ("control_logic/mode/video/", "control_logic/subsystem/video/"),
    "Toque": ("display/multitouch/", "display/igdt/extend/ui_touch_deal",
              "display/controls/controlbase/igdttouchable.", "display/controls/controlbase/screentouchable.",
              "display/igdt/igdt_touch."),
    "OPS e PDC": ("display/page/car/vcar_ops.", "display/page/car/vcarpdcsetup.",
                  "display/page/system_setup/vsystempopup_alert_system_ops_errorpage."),
    "BAP e avisos de câmera": ("control_logic/subsystem/bap/", "control_logic/mode/camera/vcameranotifyfilter."),
}


def catalog(directory, name):
    data = (directory / name).read_bytes()
    if hashlib.sha256(data).hexdigest() != DIGESTS[name]:
        raise ValueError(f"{name} não corresponde a {REVISION}")
    return csv.DictReader(io.StringIO(data.decode("utf-8")), delimiter="\t")


def compare(checkout, directory):
    # Use committed paths, even on case-insensitive or sparse checkouts.
    def git(*args):
        return subprocess.check_output(["git", "-C", checkout, *args], text=True)

    tree = REVISION + ":src/hmi"
    paths = set(git("ls-tree", "-r", "--name-only", tree).splitlines())
    trace = json.loads(git("show", tree + "/TRACE.json"))
    addresses = Counter(entry["file"] for key, entry in trace.items() if key.startswith("0x"))
    if set(addresses) - paths or sum(addresses.values()) != trace["_coverage"]["recreated"]:
        raise ValueError("TRACE.json inconsistente com a árvore da reconstrução")

    files = {row["path"][len(PREFIX):] for row in catalog(directory, "host_source_files.tsv")
             if row["path"].startswith(PREFIX)}
    symbols = Counter(row["source_file"] for row in catalog(directory, "host_functions_hmi.tsv"))
    if set(symbols) - files:
        raise ValueError("Há funções sem arquivo no catálogo da HMI")
    # The reconstruction roots src/ at src/hmi/. service/ is its sibling
    # in the file list and already has the right relative path.
    reference = {name.removeprefix("src/"): symbols[name] for name in files}
    if len(reference) != len(files):
        raise ValueError("Colisão ao normalizar os caminhos da HMI")

    groups = {}
    for label, prefixes in GROUPS.items():
        relevant = {name for name in reference if name.startswith(prefixes)}
        groups[label] = {
            "paths": [{"file": name, "present": name in paths,
                       "symbols_5515": reference[name], "addresses_5624": addresses[name]}
                      for name in sorted(relevant)],
            "other_paths": sorted(name for name in paths - relevant if name.startswith(prefixes)),
        }
    return {
        "revision": REVISION, "files_5515": len(files), "symbols_5515": sum(symbols.values()),
        "matching_paths": len(reference.keys() & paths), "trace_5624": trace["_coverage"],
        "groups": groups,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("checkout", type=Path)
    parser.add_argument("catalogs", type=Path)
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()
    try:
        report = compare(args.checkout, args.catalogs)
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        parser.error(str(exc))
    if args.json:
        print(json.dumps(report, indent=2, ensure_ascii=False))
        return
    print(f"SW5515 · {report['symbols_5515']} símbolos · {report['matching_paths']} de "
          f"{report['files_5515']} caminhos presentes em {REVISION[:12]}")
    print("Correspondência de caminhos não comprova equivalência funcional.")
    print("Símbolos da 5515 e endereços da 5624 são contagens independentes.")
    for group, section in report["groups"].items():
        records = section["paths"]
        print(f"\n{group} · {sum(r['present'] for r in records)}/{len(records)} caminhos")
        print("Caminho  Símbolos  Endereços  Arquivo")
        for r in records:
            print(f"{'sim' if r['present'] else 'não':<8} {r['symbols_5515']:>8} "
                  f"{r['addresses_5624']:>10}  {r['file']}")
        for name in section["other_paths"]:
            print(f"Apenas na reconstrução      {name}")


if __name__ == "__main__":
    main()
