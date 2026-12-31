"""Makes libmdns go on when the kernel does not know SO_REUSEPORT."""
import pathlib
import re
import sys

done = 0
for path in pathlib.Path(sys.argv[1]).glob("registry/src/*/libmdns-*/src/**/*.rs"):
    text = path.read_text()
    changed, count = re.subn(r"(?m)^(\s*)(\S*\.?set_reuse_port\(true\))\?;", r"\1let _ = \2;", text)
    if count:
        path.write_text(changed)
    done += count or text.count("let _ = ") * ("set_reuse_port" in text)
if not done:
    sys.exit("libmdns: set_reuse_port not found")
print("libmdns:", done, "call(s) made optional")
