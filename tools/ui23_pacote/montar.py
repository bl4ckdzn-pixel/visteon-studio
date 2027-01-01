#!/usr/bin/env python3
"""Builds the UI23 system and the removal package for the owner's 6RF035187C on the 5532 LS.

UI23 is a whole system: every file of the owner's own 5532 update, member for member, plus the UI23 folder. The four
image flags are 0 and the images are left out, so the updater never writes the kernel, boot loader, car controller or
Bluetooth firmware. The radio already runs the 5532 ones. The removal package holds only scripts.
"""
import argparse, hashlib, io, tarfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
STOCK_SHA = '44ccad4211fc8f2fb21f2db46a04271155b8d894735427802baee7467630a6f2'
TAR_SHA = '7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f'
UI_SHA = '918f35694afcd988ea09a75034901fe45469d530efed16859a83915ac4eaefb8'
# Number shown as Software in the system information. The updater never reads it.
VERSION = '5547'
IMAGES = ('kernelImage', 'u-boot.bin', 'vipImage.bin', 'bt_ac_firm')
FLAGS = ''.join(f'{k}_update:{v}\n' for k, v in dict(kernel=0, bootloader=0, vip=0, bt=0, middleware=1).items())


def sha(data):
    return hashlib.sha256(data).hexdigest()


def add(tar, name, data):
    info = tarfile.TarInfo(name)
    info.size, info.mode = len(data), 0o755
    tar.addfile(info, io.BytesIO(data))


def write(path, files, stock=None):
    files = dict(files)
    with tarfile.open(path, 'w', format=tarfile.GNU_FORMAT) as tar:
        folders = {str(p) for n in files for p in Path(n).parents if str(p) != '.'}
        if stock:
            # Every factory member goes in as its original bytes, header included.
            raw = stock.read_bytes()
            for info in tarfile.open(stock):
                name = info.name.removeprefix('./').rstrip('/')
                folders.discard(name)
                if name.split('/')[0] in IMAGES:
                    continue
                if name in files:
                    add(tar, name, files.pop(name))
                    continue
                end = info.offset_data + (-(-info.size // 512) * 512 if info.isreg() else 0)
                tar.fileobj.write(raw[info.offset:end])
                tar.offset += end - info.offset
        else:
            folders.add('usr')
        for folder in sorted(folders):
            info = tarfile.TarInfo(folder + '/')
            info.type, info.mode = tarfile.DIRTYPE, 0o755
            tar.addfile(info)
        for name, data in files.items():
            add(tar, name, data)


def main():
    cli = argparse.ArgumentParser()
    cli.add_argument('stock', type=Path, help='original 5532 LS update')
    cli.add_argument('out', type=Path)
    a = cli.parse_args()
    if sha(a.stock.read_bytes()) != TAR_SHA:
        raise SystemExit('Not the 5532 LS update.')
    with tarfile.open(a.stock) as tar:
        label = tar.extractfile('opt/stdplus.ini').read()
        after = tar.extractfile('script/after_app_update.sh').read()
        items = [s for s in tar.extractfile('config.txt').read().decode().splitlines() if s.startswith('[file]')]
        if sha(tar.extractfile('opt/hmi').read()) != STOCK_SHA:
            raise SystemExit('Not the 5532 LS update.')
    # The updater accepts any mark that starts with 0, whatever is installed.
    if label.count(b'AP_VER=7.5.0.3') != 2:
        raise SystemExit('Unexpected version label.')
    label = label.replace(b'\nAP_VER=7.5.0.3', b'\nAP_VER=0.5.0.3', 1)
    for key in (b'CUSTM_PQ=', b'CUSTM_MQB='):
        if label.count(b'\n' + key + b'5532') != 1:
            raise SystemExit('Unexpected software number.')
        label = label.replace(b'\n' + key + b'5532', b'\n' + key + VERSION.encode())
    box = (ROOT / 'emulator/rcd330-fw/tools/prebuilt/busybox-armv5l').read_bytes()
    ui = (ROOT / '.build/Native23/ui23.arm').read_bytes()
    if sha(ui) != UI_SHA:
        raise SystemExit('Unexpected UI23 binary.')
    payload = {'hmi': ui, 'busybox': box, 'teclas23': (ROOT / '.build/teclas23').read_bytes(), 'hmi.sh': (HERE / 'hmi.sh').read_bytes(), 'seletor.sh': (HERE / 'seletor.sh').read_bytes()}
    for name in ('tela23', 'tela23.sh', 'ORIGEM.txt'):
        payload['tela23/' + name] = (ROOT / '.build/tela23' / name).read_bytes()
    listing = ''.join(f'{sha(d)}  {n}\n' for n, d in payload.items()).encode()
    need = (sum(map(len, payload.values())) + 9832364) // 1024 + 1024
    a.out.mkdir(parents=True, exist_ok=True)
    sums = []
    for mode, tail in (('instalar', 'UI23'), ('remover', 'UI23_REMOVER')):
        name = f'std_plus_pss-6.5inch_{VERSION}_VW_PQ_ROW_{tail}.tar'
        conf = f'MODE={mode}\nPACKAGE={name}\nVERSION={VERSION}\nHMI_SHA={STOCK_SHA}\nLIST_SHA={sha(listing)}\nNEED_KB={need}\n'
        full = mode == 'instalar'
        config = FLAGS + '\n'.join(items if full else ['[file]:[usr]']) + '\n'
        files = {'config.txt': config.encode(), 'opt/stdplus.ini': label,
                 'script/before_app_update.sh': (HERE / 'before_app_update.sh').read_bytes() if full else b'#!/bin/sh\necho before_app_update\n',
                 'script/after_app_update.sh': (HERE / 'after_app_update.sh').read_bytes(),
                 'script/instalar.sh': (HERE / 'instalar.sh').read_bytes(), 'script/pacote.conf': conf.encode(), 'script/busybox': box}
        if full:
            files['script/preparar.sh'] = (HERE / 'preparar.sh').read_bytes()
            files['script/after_app_update.fabrica.sh'] = after
            files.update({'ui23/' + n: d for n, d in payload.items()})
            files['ui23/SHA256SUMS'] = listing
        # One package per folder: the updater takes whatever matches its name on the stick.
        folder = a.out / tail
        folder.mkdir(exist_ok=True)
        write(folder / name, files, a.stock if full else None)
        sums.append(f'{sha((folder / name).read_bytes())}  {tail}/{name}\n')
    (a.out / 'SHA256SUMS').write_text(''.join(sums))
    print(''.join(sums), 'NEED_KB', need)


if __name__ == '__main__':
    main()
