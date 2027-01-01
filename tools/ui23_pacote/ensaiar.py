#!/usr/bin/env python3
"""Checks the finished packages and rehearses their scripts in the factory 5532 kernel (QEMU, RAM only, no radio).

  ensaiar.py conferir PACKAGES STOCK.tar
  ensaiar.py instalador PACKAGES WORK [--cache DIR]
  ensaiar.py seletor WORK [--cache DIR]
"""
import argparse, gzip, hashlib, re, subprocess, sys, tarfile, time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(ROOT / 'tools/vip_climate'))
import patch_vip

EMU = ROOT / 'emulator/rcd330-fw'
CACHE = EMU / 'build/cache/std_plus_pss-6.5inch_5532_VW_PQ_ROW_LS_3339064799'
INIT = b'''#!/bin/sh
mount -t proc proc /proc; mount -t sysfs sys /sys; mount -t tmpfs tmp /tmp
[ -c /dev/ttymxc0 ] || { mkdir -p /dev; mknod /dev/ttymxc0 c 207 16; }
exec > /dev/ttymxc0 2>&1
sh /ensaio.sh
echo TEST-END; sleep 100
'''


def packages(folder):
    full, = folder.glob('UI23/*.tar')
    remove, = folder.glob('UI23_REMOVER/*.tar')
    return full, remove


def clean(name):
    return name.removeprefix('./').rstrip('/')


def compare(folder, stock):
    full, remove = packages(folder)
    for line in (folder / 'SHA256SUMS').read_text().splitlines():
        digest, name = line.split(maxsplit=1)
        assert hashlib.sha256((folder / name).read_bytes()).hexdigest() == digest, name
    with tarfile.open(stock) as a, tarfile.open(full) as b, tarfile.open(remove) as c:
        new = {clean(m.name): m for m in b}
        missing, changed, same = [], [], 0
        for m in a:
            n = new.pop(clean(m.name), None)
            if n is None:
                missing.append(clean(m.name)); continue
            equal = (m.type, m.size, m.linkname, m.mode) == (n.type, n.size, n.linkname, n.mode)
            if equal and m.isreg():
                equal = a.extractfile(m).read() == b.extractfile(n).read()
            if equal: same += 1
            else: changed.append(clean(m.name))
        factory = a.extractfile('vipImage.bin').read()
        text = lambda tar, name: tar.extractfile(name).read().decode()
        assert b.extractfile('vipImage.bin').read() == patch_vip.patch(factory)[0]
        assert c.extractfile('vipImage.bin').read() == factory
        for tar, version in ((b, '7.5.0.4'), (c, '7.5.0.3')):
            label, config = text(tar, 'opt/stdplus.ini'), text(tar, 'config.txt')
            assert f'\nVIPAP_VER={version}\n' in label.replace('\r', '') and '\nVIPBL_VER=2.0.5' in label
            assert dict(re.findall(r'(\w+)_update:(\d)', config)) == dict(kernel='0', bootloader='0', vip='1', bt='0', middleware='1')
    assert {n.split('/')[0] for n in missing} == {'kernelImage', 'u-boot.bin', 'bt_ac_firm'}, missing
    assert set(changed) == {'config.txt', 'opt/stdplus.ini', 'script/before_app_update.sh', 'script/after_app_update.sh', 'vipImage.bin'}, changed
    assert all(n.split('/')[0] in ('ui23', 'script') for n in new), list(new)
    print(f'OK: {same} factory members identical, changed {changed}, left out {sorted({n.split("/")[0] for n in missing})}, '
          f'added {len(new)} under ui23/ and script/')


def entry(name, data, mode, number):
    name = name.encode() + b'\0'
    head = b'070701' + b''.join(b'%08X' % v for v in (number, mode, 0, 0, 1, 0, len(data), 0, 0, 0, 0, len(name), 0)) + name
    head += bytes(-len(head) % 4) + data
    return head + bytes(-len(head) % 4)


def boot(work, cache, files, seconds):
    work.mkdir(parents=True, exist_ok=True)
    extra = entry('ensaio-init', INIT, 0o100755, 900001)
    for i, folder in enumerate(sorted({n.split('/')[0] for n in files if '/' in n} - {'opt'})):
        extra += entry(folder, b'', 0o040755, 900100 + i)
    for i, (name, data) in enumerate(files.items()):
        extra += entry(name, data, 0o100755, 900010 + i)
    extra += entry('TRAILER!!!', b'', 0, 0)
    base = (cache / 'rootfs.cpio.gz').read_bytes()
    (work / 'initrd').write_bytes(base + bytes(-len(base) % 4) + gzip.compress(extra, 1))
    log = work / 'serial.log'
    log.unlink(missing_ok=True)
    command = [EMU / 'qemu/build/qemu-system-arm', '-M', 'rcd330', '-smp', '1', '-kernel', cache / 'zImage', '-initrd', work / 'initrd',
               '-display', 'none', '-monitor', 'none', '-serial', f'file:{log}', '-nic', 'none',
               '-append', 'console=ttymxc0,115200 rdinit=/ensaio-init loglevel=4']
    guest = subprocess.Popen(command, cwd=work, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    end = time.monotonic() + seconds
    while time.monotonic() < end and guest.poll() is None:
        time.sleep(1)
        if log.exists() and b'TEST-END' in log.read_bytes(): break
    guest.kill(); guest.wait()
    text = log.read_text(errors='replace').replace('\r', '')
    good, bad = re.findall(r'^OK .*', text, re.M), re.findall(r'.*FALHA.*', text)
    print('\n'.join(good + bad))
    if bad or not good or 'TEST-END' not in text: raise SystemExit(f'FAILED: {len(bad)} failures, finished={"TEST-END" in text}; see {log}')
    print(f'{len(good)} checks passed')


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('what', choices=('conferir', 'instalador', 'seletor')); p.add_argument('paths', nargs='+', type=Path)
    p.add_argument('--cache', type=Path, default=CACHE)
    o = p.parse_args()
    box = (EMU / 'tools/prebuilt/busybox-armv5l').read_bytes()
    if o.what == 'conferir': return compare(*o.paths)
    if o.what == 'seletor':
        return boot(o.paths[0].resolve(), o.cache, {'ensaio.sh': (HERE / 'ensaio_seletor.sh').read_bytes(), 'busybox-t': box,
            'seletor.sh': (HERE / 'seletor.sh').read_bytes(), 'teclas23': (ROOT / '.build/teclas23').read_bytes()}, 500)
    full, remove = packages(o.paths[0]); work = o.paths[1].resolve(); work.mkdir(parents=True, exist_ok=True)
    # The untouched factory files do not fit in RAM: only what the scripts read goes in.
    small = work / 'small.tar'
    with tarfile.open(full) as a, tarfile.open(small, 'w', format=tarfile.GNU_FORMAT) as out:
        for m in a:
            n = clean(m.name)
            if n.split('/')[0] in ('script', 'ui23', 'config.txt') or n in ('opt', 'opt/hmi', 'opt/stdplus.ini', 'opt/launch.sh'):
                out.addfile(m, a.extractfile(m) if m.isreg() else None)
    boot(work, o.cache, {'ensaio.sh': (HERE / 'ensaio_instalador.sh').read_bytes(), 'busybox-t': box, 'pk/' + full.name: small.read_bytes(),
        'pk/' + remove.name: remove.read_bytes(), 'opt/hmi': (o.cache / 'stage/opt/hmi').read_bytes(),
        'opt/stdplus.ini': (o.cache / 'stage/opt/stdplus.ini').read_bytes()}, 300)


if __name__ == '__main__':
    main()
