#!/usr/bin/env python3
"""Build a QEMU-only 5532 reference archive; does not run an updater."""
import copy
import hashlib
import io
import json
import os
import sys
import tarfile
from pathlib import Path

STOCK_SHA = "7789c68eba844d10aab929fb7919bd3db0d2a48509e824e9f2d080044c9a6b6f"
def sha(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda:f.read(1024*1024), b""):
            h.update(block)
    return h.hexdigest()

def norm(name):
    while name.startswith("./"):
        name = name[2:]
    return name

def omit(name):
    return name in {"config.txt", "u-boot.bin", "script"} or name.startswith("script/")

def main():
    original, graphics, output = map(Path, sys.argv[1:4])
    assert original.resolve() != output.resolve() and not output.exists(), "output must be new"
    assert sha(original) == STOCK_SHA, "unexpected firmware"
    with tarfile.open(graphics) as g:
        replacements = {}
        for m in g:
            name = norm(m.name)
            if name == "config.txt":
                continue
            assert m.isfile() and name.startswith("opt/gresfiles/") and name.endswith("_ovg.bin") and ".." not in name.split("/")
            assert name not in replacements
            replacements[name] = g.extractfile(m).read()
    assert replacements, "no replacement"
    pending = set(replacements)
    modified = {}
    skipped = []
    tmp = output.with_suffix(".tmp")
    assert not tmp.exists()
    try:
        with tarfile.open(original) as src, tarfile.open(tmp,"w",format=tarfile.PAX_FORMAT) as dst:
            for m in src:
                name = norm(m.name)
                if omit(name):
                    skipped.append(name)
                    continue
                if name in replacements:
                    assert name in pending and m.isfile(), f"duplicate/nonfile {name}"
                    pending.remove(name)
                    old = src.extractfile(m).read()
                    new = replacements[name]
                    assert len(new) <= len(old), f"resource grew: {name}"
                    # Preserve physical member size and exact descriptor context.
                    new = new + bytes(len(old)-len(new))
                    member = copy.copy(m)
                    dst.addfile(member,io.BytesIO(new))
                    if new != old:
                        modified[name] = {"before":hashlib.sha256(old).hexdigest(),"after":hashlib.sha256(new).hexdigest()}
                else:
                    dst.addfile(m,src.extractfile(m) if m.isfile() else None)
        assert not pending and modified
        with tarfile.open(original) as a, tarfile.open(tmp) as b:
            A = {norm(m.name):m for m in a if not omit(norm(m.name))}
            B = {norm(m.name):m for m in b}
            assert A.keys() == B.keys()
            for n in A:
                old,new=A[n],B[n]
                assert old.type==new.type and (old.mode & 0o7777)==(new.mode & 0o7777) and old.size==new.size and old.linkname==new.linkname, (n, old.type, new.type, old.mode, new.mode, old.size, new.size, old.linkname, new.linkname)
                if old.isfile():
                    same=a.extractfile(old).read()==b.extractfile(new).read()
                    assert same == (n not in modified), f"unexpected change {n}"
            assert all(n not in B for n in ("config.txt","u-boot.bin","script"))
        assert sha(original)==STOCK_SHA
        os.replace(tmp,output)
    finally:
        if tmp.exists(): tmp.unlink()
    print(json.dumps({"source_sha256":STOCK_SHA,"variant_sha256":sha(output),"resources_changed":len(modified),"omitted_updater_files":skipped,"changes":modified},indent=2))
if __name__=="__main__":
    main()
