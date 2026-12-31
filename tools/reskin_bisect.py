#!/usr/bin/env python3
"""Grow the safe auto-recolor set for the hmi reskin, group by group, in QEMU.

Offline/emulator only. Never writes to the head unit. For each candidate texture
group it builds a recolor package (baseline 105 + that group), overlays it on the
full 5532 tar, boots the QEMU emulator, sends SAFECODE 0, screendumps, and keeps
the group only if the hmi still renders (non-black frame). The proven-safe set
accumulates; a group that blanks the screen is dropped.

Usage: reskin_bisect.py   (paths are fixed to this project; edit CONFIG below)
Progress is appended to <OUT>/progress.log and the running safe set to
<OUT>/safe_set.txt; the final report is <OUT>/report.json.
"""
import json, os, re, socket, subprocess, sys, time, signal
from pathlib import Path

PROJ = Path(__file__).resolve().parent.parent
BIN = PROJ / ".build/debug/vstudio"
FW = PROJ / "emulator/firmware/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS.tar"
RUN = PROJ / "emulator/rcd330-fw/tools/run_rcd330.sh"
CODING = PROJ / "emulator/coding/coding_pq.json"
EMUCTL = PROJ / "tools/emu_ctl.py"
OUT = Path("/private/tmp/claude-501/s/200271104208/scratchpad/bisect")
BREW = "/opt/homebrew/bin"
VIP_PORT = 4499
QMP = "/tmp/vs_bisect_qmp.sock"
BOOT_SETTLE = 48        # seconds after qmp+vip before SAFECODE
LUMA_MIN = 8.0          # mean PPM byte value above which the frame "rendered"

FORBIDDEN = ("safe", "error", "warning", "alert", "climate", "car_", "driving",
             "park", "diag", "eol", "battery", "signal", "singnal", "disconnect",
             "disabled", "disable", "_d_", "misscall", "off_clock", "system_time",
             "_bt_", "bt_bonding", "bt_main", "rvc", "analog", "gauge", "tacho",
             "compass", "turn", "lane", "num", "digit")
CHROME = ("_bg", "_glow", "_divider", "_ln", "_sp", "progressbar")


def env():
    e = dict(os.environ)
    e["PATH"] = BREW + ":" + e.get("PATH", "")
    e["QEMU_VIP_PORT"] = str(VIP_PORT)
    return e


def log(msg):
    line = time.strftime("[%H:%M:%S] ") + msg
    print(line, flush=True)
    with open(OUT / "progress.log", "a") as f:
        f.write(line + "\n")


def chrome_eligible(name):
    n = name.lower()
    if any(k in n for k in FORBIDDEN):
        return False
    return any(k in n for k in CHROME)


def group_key(name):
    a = name.split("_")
    return "_".join(a[:3])


def kill_qemu():
    subprocess.run(["pkill", "-f", "qemu-system-arm|qemu-system-rh850"],
                   env=env())
    time.sleep(1)


def boot(tar):
    try:
        os.remove(QMP)
    except FileNotFoundError:
        pass
    logf = open(OUT / "qemu.log", "w")
    p = subprocess.Popen([str(RUN), "--fw", str(tar), "--coding-file", str(CODING),
                          "--headless", "--qmp", QMP], env=env(),
                         stdout=logf, stderr=subprocess.STDOUT)
    return p


def wait_ready(timeout=160):
    for _ in range(timeout):
        if os.path.exists(QMP):
            try:
                s = socket.create_connection(("127.0.0.1", VIP_PORT), timeout=1)
                s.close()
                return True
            except OSError:
                pass
        time.sleep(1)
    return False


def vip(cmd):
    try:
        s = socket.create_connection(("127.0.0.1", VIP_PORT), timeout=2)
        s.sendall((cmd + "\n").encode())
        time.sleep(0.3)
        s.close()
    except OSError:
        pass


def screendump(ppm):
    subprocess.run(["python3", str(EMUCTL), "screendump", QMP, ppm],
                   env=env(), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def mean_luma(ppm):
    try:
        with open(ppm, "rb") as f:
            data = f.read()
    except FileNotFoundError:
        return 0.0
    # P6 header: magic, w h, maxval, then binary
    if not data.startswith(b"P6"):
        return 0.0
    idx, fields = 2, []
    while len(fields) < 3 and idx < len(data):
        while idx < len(data) and data[idx:idx+1].isspace():
            idx += 1
        if data[idx:idx+1] == b"#":
            while idx < len(data) and data[idx:idx+1] != b"\n":
                idx += 1
            continue
        start = idx
        while idx < len(data) and not data[idx:idx+1].isspace():
            idx += 1
        fields.append(int(data[start:idx]))
    idx += 1  # single whitespace after maxval
    body = data[idx:]
    if not body:
        return 0.0
    step = max(1, len(body) // 60000)
    sample = body[::step]
    return sum(sample) / len(sample)


def build_and_boot(names, tag):
    names_file = OUT / f"names_{tag}.txt"
    names_file.write_text("\n".join(sorted(names)) + "\n")
    pkgdir = OUT / f"pkg_{tag}"
    subprocess.run(["rm", "-rf", str(pkgdir)])
    pkgdir.mkdir(parents=True)
    r = subprocess.run([str(BIN), "native-recolor-list", str(FW), str(pkgdir),
                        str(names_file)], env=env(), capture_output=True, text=True)
    log(f"  {tag}: {r.stdout.strip()}")
    pkg = pkgdir / "recolor-subset.tar"
    if not pkg.exists():
        return None
    # overlay onto full tar
    work = OUT / f"work_{tag}"
    subprocess.run(["rm", "-rf", str(work)])
    (work / "base").mkdir(parents=True)
    (work / "pkg").mkdir(parents=True)
    subprocess.run(["tar", "-xf", str(FW), "-C", str(work / "base")])
    subprocess.run(["tar", "-xf", str(pkg), "-C", str(work / "pkg")])
    subprocess.run(f"cp -a {work/'pkg'}/. {work/'base'}/", shell=True)
    out_tar = OUT / f"tar_{tag}.tar"
    subprocess.run(["tar", "-cf", str(out_tar), "-C", str(work / "base"), "."])
    kill_qemu()
    p = boot(out_tar)
    ok = wait_ready()
    luma = 0.0
    ppm = str(OUT / f"shot_{tag}.ppm")
    if ok:
        time.sleep(BOOT_SETTLE)
        # Poll for a drawn frame: boot time varies, so wait until the HMI paints
        # (non-black) before judging. SAFECODE each poll to pass antitheft.
        # Times out (stays 0.0 -> reject) for a genuinely broken/black trial.
        deadline = time.time() + 140
        while time.time() < deadline:
            vip("SAFECODE 0")
            time.sleep(6)
            screendump(ppm)
            luma = mean_luma(ppm)
            if luma >= LUMA_MIN:
                break
    kill_qemu()
    try:
        p.terminate()
    except Exception:
        pass
    # clean bulky work dirs, keep tar off
    subprocess.run(["rm", "-rf", str(work), str(out_tar)])
    return luma


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    rows = [l.split("\t") for l in (OUT / "textures.tsv").read_text().splitlines() if l]
    all_names = [r[0] for r in rows]

    # baseline 105: the proven native-executive-theme set
    base_pkgdir = OUT / "baseline"
    subprocess.run(["rm", "-rf", str(base_pkgdir)])
    base_pkgdir.mkdir(parents=True)
    subprocess.run([str(BIN), "native-executive-theme", str(FW), str(base_pkgdir)],
                   env=env(), capture_output=True, text=True)
    import tarfile
    with tarfile.open(base_pkgdir / "executivo-lab-resources.tar") as t:
        baseline = {m.name.split("/")[-1].replace("_ovg.bin", "")
                    for m in t.getmembers() if m.name.startswith("opt/gresfiles/")}
    # map stripped names back to real texture names
    baseline = {n for n in all_names if any(n == b or n.replace("_ovg", "") == b for b in baseline)}
    log(f"baseline (105 theme): {len(baseline)} names")

    # candidate groups: chrome-eligible names not in baseline, grouped
    cand = [n for n in all_names if chrome_eligible(n) and n not in baseline]
    groups = {}
    for n in cand:
        groups.setdefault(group_key(n), []).append(n)
    # order: visible UI groups first
    pri = ("img_btn_tuner", "img_tuner_main", "img_media_main", "img_media_brw",
           "img_btn_phone", "img_phone_main", "img_app_connect", "img_appconnect",
           "image_btn_appconnect", "img_main_page", "img_popup_volume", "img_popup_com",
           "img_btn_setup", "img_btn_number", "img_btn_text", "img_entry_field",
           "wdg_btn")
    def rank(g):
        for i, p in enumerate(pri):
            if g.startswith(p):
                return (0, i, g)
        return (1, 0, g)
    ordered = sorted(groups.keys(), key=rank)
    log(f"candidate groups: {len(ordered)} ({len(cand)} textures)")

    # confirm baseline renders
    luma = build_and_boot(baseline, "baseline")
    log(f"baseline luma={luma:.1f} ({'OK' if luma>=LUMA_MIN else 'BLACK!'})")
    if luma < LUMA_MIN:
        log("baseline did not render; aborting (check timing/env)")
        return

    safe = set(baseline)
    report = {"baseline": len(baseline), "accepted": [], "rejected": [], "groups": {}}
    for i, g in enumerate(ordered):
        tag = f"g{i:03d}"
        trial = safe | set(groups[g])
        luma = build_and_boot(trial, tag)
        ok = luma >= LUMA_MIN
        report["groups"][g] = {"textures": len(groups[g]), "luma": round(luma, 1), "ok": ok}
        if ok:
            safe = trial
            report["accepted"].append(g)
            (OUT / "safe_set.txt").write_text("\n".join(sorted(safe)) + "\n")
        else:
            report["rejected"].append(g)
        log(f"[{i+1}/{len(ordered)}] {g} (+{len(groups[g])}) luma={luma:.1f} "
            f"{'ACCEPT' if ok else 'reject'}  safe={len(safe)}")
        json.dump(report, open(OUT / "report.json", "w"), indent=2)

    log(f"DONE. safe set = {len(safe)} textures; "
        f"accepted {len(report['accepted'])} groups, rejected {len(report['rejected'])}.")


if __name__ == "__main__":
    main()
