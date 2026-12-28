"""Local-only ARM test image with OEM services. No head unit updater."""
import copy
import io
from pathlib import Path
import sys
import tarfile
import tempfile
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from verify_jetta_5532 import BACKUP, GUEST, LS_SHA, ROOT, digest, read
from probe_jetta_5532 import MEASURED_GUEST, included, fingerprint

# Run the listener as an independent client, after the original startup.
# The OEM HMI keeps exclusive ownership of display, audio and touch input.
START = b"""
(
    umask 077
    mkdir /tmp/jetta-panel || exit 1
    exec /opt/vstudio/jetta22 </dev/null >/tmp/jetta-panel/boot.log 2>&1
) &
"""
LAUNCH = "opt/launch.sh"
PAYLOAD = {"opt/vstudio/jetta22", "opt/vstudio/font.raw"}


def prepare(binary):
    if digest(BACKUP)!=LS_SHA or digest(GUEST)!=MEASURED_GUEST:
        raise ValueError("Unrecognized local package")
    image=binary.read_bytes()
    if (image[:6]!=b"\x7fELF\x01\x01" or image[18:20]!=b"\x28\x00"
        or b"nw_vmf_send" in image or b"nw_vmf_receive" not in image
        or b"/dev/fb" in image or b"/dev/input" in image):
        raise ValueError("Expected an ARM read-only VMF listener")
    version=digest(binary)[:12]
    out=ROOT / f"variants/5532-VMF-UI22-{version}-QEMU-APENAS.tar"
    with tarfile.open(BACKUP,"r:") as src, tarfile.open(GUEST,"r:") as previous:
        extra={"opt/vstudio/jetta22":image,
               "opt/vstudio/font.raw":read(previous,"opt/vstudio/font.raw",4<<20)}
        names={item.name for item in src if included(item.name)}
        with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
            candidate=out if out.exists() else Path(tmp)/"test.tar"
            if not candidate.exists():
                with tarfile.open(candidate,"x:") as dst:
                    for item in src:
                        if item.name not in names: continue
                        new=copy.copy(item)
                        if item.name==LAUNCH:
                            body=read(src,LAUNCH)+START
                            new.size=len(body)
                            dst.addfile(new,io.BytesIO(body))
                        else:
                            dst.addfile(new,src.extractfile(item) if item.isfile() else None)
                    for name,body in extra.items():
                        entry=tarfile.TarInfo(name)
                        entry.size=len(body)
                        entry.mode=0o555 if name.endswith("jetta22") else 0o444
                        dst.addfile(entry,io.BytesIO(body))
            with tarfile.open(candidate,"r:") as dst:
                if set(dst.getnames())!=names|PAYLOAD or len(dst.getmembers())!=len(names)+2:
                    raise ValueError("Unexpected test manifest")
                for item in dst:
                    name=item.name
                    if name in extra:
                        if read(dst,name,4<<20)!=extra[name]: raise ValueError(name)
                    elif name==LAUNCH:
                        if read(dst,name)!=read(src,name)+START: raise ValueError(name)
                    else:
                        old=src.getmember(name)
                        if (old.type!=item.type or (old.mode&0o7777)!=item.mode
                                or fingerprint(src,old)!=fingerprint(dst,item)):
                            raise ValueError(name)
            if candidate!=out: out.hardlink_to(candidate)
    return out


if __name__=="__main__":
    print(prepare(Path(sys.argv[1])))
