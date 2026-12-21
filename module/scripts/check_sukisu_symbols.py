import os
import struct
import sys

modpath = sys.argv[1] if len(sys.argv) > 1 else "kernelsu.ko"
vmlinux_path = sys.argv[2] if len(sys.argv) > 2 else os.environ.get("VMLINUX_ELF", "vmlinux.elf")


def load_elf(path):
    with open(path, "rb") as f:
        b = f.read()
    e_shoff = struct.unpack_from("<Q", b, 0x28)[0]
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", b, 0x3A)
    secs = []
    for i in range(shnum):
        off = e_shoff + i * shentsize
        name, typ, flags, addr, offset, size, link, info, align, entsize = struct.unpack_from(
            "<IIQQQQIIQQ", b, off
        )
        secs.append(
            {
                "name_off": name,
                "type": typ,
                "addr": addr,
                "offset": offset,
                "size": size,
                "link": link,
                "entsize": entsize,
            }
        )
    shstr = secs[shstrndx]
    shstrtab = b[shstr["offset"] : shstr["offset"] + shstr["size"]]
    for s in secs:
        end = shstrtab.find(b"\0", s["name_off"])
        s["name"] = shstrtab[s["name_off"] : end].decode("utf-8", "replace")
    return b, secs


def symbols(b, secs, name):
    s = next(x for x in secs if x["name"] == name)
    strsec = secs[s["link"]]
    strtab = b[strsec["offset"] : strsec["offset"] + strsec["size"]]
    out = []
    for off in range(s["offset"], s["offset"] + s["size"], s["entsize"] or 24):
        st_name, st_info, st_other, st_shndx, st_value, st_size = struct.unpack_from(
            "<IBBHQQ", b, off
        )
        end = strtab.find(b"\0", st_name)
        nm = strtab[st_name:end].decode("utf-8", "replace")
        if nm:
            out.append((nm, st_shndx, st_info, st_value, st_size))
    return out


tb, tsecs = load_elf(vmlinux_path)
tsyms = symbols(tb, tsecs, ".symtab")
tnames = {n for n, *_ in tsyms}
texported = set()
for n, *_ in tsyms:
    if n.startswith("__ksymtab_gpl_"):
        texported.add(n[len("__ksymtab_gpl_") :])
    elif n.startswith("__ksymtab_"):
        texported.add(n[len("__ksymtab_") :])
print("target symbols", len(tnames), "exported", len(texported))

mb, msecs = load_elf(modpath)
msyms = symbols(mb, msecs, ".symtab")
undef = sorted({n for n, shndx, info, val, size in msyms if shndx == 0})
print("module", modpath, "undefined", len(undef))
exported = []
patched = []
missing = []
for n in undef:
    if n in texported:
        exported.append(n)
    elif n in tnames:
        patched.append(n)
    else:
        missing.append(n)
print("kernel-resolved exported", len(exported))
print("loader-patched non-exported", len(patched))
print("MISSING", len(missing))
for n in missing:
    print("  MISSING", n)
print("--- patched sample ---")
print("\n".join(patched[:80]))
