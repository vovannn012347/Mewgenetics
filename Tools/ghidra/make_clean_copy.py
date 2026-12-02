#!/usr/bin/env python3
"""Build a renamed mirror of a split Ghidra export (output of split_ghidra_c.py).

Every FUN_<address> (and thunk_FUN_<address>) that has a name in the names tables is replaced by
that name, in function bodies and in the types/globals header. Each output file starts with a
summary: every function in the file with its line in this file, its line in the original split
file, address, RVA and name. The tree and file names mirror the input exactly, so the two folders
can be compared side by side.

Usage:
  python make_clean_copy.py <split_dir> <out_dir> mewgenics_names.tsv [mewgenics_names_auto.tsv ...]
  e.g. python make_clean_copy.py MewGhydraed/mewgenics_exe MewGhydraedClean/mewgenics_exe ^
           Tools/ghidra/mewgenics_names.tsv Tools/ghidra/mewgenics_names_auto.tsv
Earlier tables win when an address is named twice (put the hand-verified table first).
"""
import os
import re
import sys

IMAGE_BASE = 0x140000000
FUN_RE = re.compile(r"\b(thunk_)?FUN_([0-9a-f]{9})\b")
ENC = dict(encoding="utf-8", errors="surrogateescape", newline="")


def read_names(paths):
    names = {}
    for path in paths:
        for line in open(path, encoding="utf-8"):
            if not line.startswith("0x"):
                continue
            parts = line.rstrip("\r\n").split("\t")
            if len(parts) >= 2:
                names.setdefault(int(parts[0], 16), (parts[1], parts[2] if len(parts) > 2 else ""))
    return names


def rename(text, names):
    def sub(m):
        hit = names.get(int(m.group(2), 16))
        if hit is None:
            return m.group(0)
        return ("thunk_" if m.group(1) else "") + hit[0]
    return FUN_RE.sub(sub, text)


def functions_in(lines):
    """Yield (signature_first_line, name) for each function body in a split file (0-based)."""
    i = 0
    while i < len(lines):
        if lines[i].rstrip("\r\n") == "{":
            k = i - 1
            while k >= 0 and lines[k].strip() == "":
                k -= 1
            while k >= 0 and lines[k].strip() != "":
                k -= 1
            sig = " ".join(l.strip() for l in lines[k + 1:i]).replace("(*)", "")
            m = re.search(r"([A-Za-z_~][\w:~<>`'$@?.\-]*)\s*\(", sig)
            yield k + 1, (m.group(1) if m else "?")
            while i < len(lines) and lines[i].rstrip("\r\n") != "}":
                i += 1
        i += 1


def convert_file(src, dst, names, index, rel):
    lines = open(src, **ENC).readlines()
    nl = "\r\n" if lines and lines[0].endswith("\r\n") else "\n"
    funcs = list(functions_in(lines))
    header = ["/* Mewgenetics clean copy of %s (names from the Tools/ghidra tables)%s" % (rel, nl),
              " * line   orig   address       rva        name%s" % nl]
    rows = []
    for orig, name in funcs:
        m = FUN_RE.fullmatch(name)
        if m:
            addr = int(m.group(2), 16)
            new = names.get(addr, (name, ""))[0]
            new = ("thunk_" + new) if m.group(1) and addr in names else new
            rows.append((orig, addr, new))
        else:
            rows.append((orig, None, name))
    body_offset = len(header) + len(rows) + 2      # + closing line + blank line
    for orig, addr, name in rows:
        a = "0x%x" % addr if addr else "-"
        r = "0x%x" % (addr - IMAGE_BASE) if addr else "-"
        header.append(" * %-6d %-6d %-13s %-10s %s%s" % (orig + 1 + body_offset, orig + 1, a, r, name, nl))
        index.append("%s\t%s\t%s\t%s\t%d\t%d\n" % (name, a, r, rel, orig + 1 + body_offset, orig + 1))
    header.append(" */" + nl)
    header.append(nl)
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "w", **ENC) as fh:
        fh.writelines(header)
        fh.write(rename("".join(lines), names))


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    src_dir, out_dir, tables = sys.argv[1], sys.argv[2], sys.argv[3:]
    names = read_names(tables)
    index = ["name\taddress\trva\tfile\tline\torig_line\n"]
    count = 0
    for root, _dirs, files in os.walk(src_dir):
        for fname in sorted(files):
            src = os.path.join(root, fname)
            rel = os.path.relpath(src, src_dir).replace("\\", "/")
            dst = os.path.join(out_dir, rel)
            if fname.endswith(".c"):
                convert_file(src, dst, names, index, rel)
                count += 1
            elif fname.endswith(".h"):
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                with open(dst, "w", **ENC) as fh:
                    fh.write(rename(open(src, **ENC).read(), names))
    with open(os.path.join(out_dir, "index.tsv"), "w", encoding="utf-8") as fh:
        fh.writelines(index)
    print("%d names, %d files -> %s" % (len(names), count, out_dir))


if __name__ == "__main__":
    main()
