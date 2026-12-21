from pathlib import Path
import sys

p = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent / "renoir.config"
out = []
for line in p.read_text(encoding="utf-8").splitlines():
    if line.startswith("CONFIG_LOCALVERSION="):
        out.append('CONFIG_LOCALVERSION="-qgki-ga2bfd24da692"')
    elif line.startswith("CONFIG_LOCALVERSION_AUTO="):
        out.append("# CONFIG_LOCALVERSION_AUTO is not set")
    else:
        out.append(line)
p.write_text("\n".join(out) + "\n", encoding="utf-8")
