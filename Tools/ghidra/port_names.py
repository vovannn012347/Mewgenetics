#!/usr/bin/env python3
"""Carry function names from one Mewgenics build to the next by fingerprinting the decompiled code.

Both builds must be exported from Ghidra (C/C++) and split with split_ghidra_c.py. Matching runs
in rounds, strongest first; every function is matched at most once:
  1. exact    - same code after normalising addresses and Ghidra's variable numbering, unique on both sides
  2. strings  - same set of string literals, unique on both sides (only sets with a distinctive string)
  3. fuzzy    - same code after also blanking every number (offsets, constants), unique on both sides
  4. calls    - two matched functions call the same number of functions in the same order:
                their unmatched callees are paired position by position when their sizes are close.
                Repeated until nothing new is found.
Only names from the tables are written, so the output is a names table for the new build that
ApplyMewgenicsNames.py / make_clean_copy.py can use directly. Check the report before trusting
"calls" matches.

Usage:
  python port_names.py OLD_SPLIT_DIR NEW_SPLIT_DIR OUT_NAMES.tsv names.tsv [names_auto.tsv ...]
"""
import collections
import hashlib
import os
import re
import sys

FUN = re.compile(r"\b(?:thunk_)?FUN_([0-9a-f]{9})\b")
NORMALISE = [
    (re.compile(r"//[^\n]*"), ""),
    (re.compile(r"\b(?:thunk_)?FUN_[0-9a-f]+\b"), "FUN"),
    (re.compile(r"\b(DAT|LAB|PTR|switchD|caseD|joined_r0x|code_r0x|s_\w+?|u_\w+?)_[0-9a-f]{6,}\b"), r"\1"),
    (re.compile(r"\b0x14[0-9a-f]{7}\b"), "ADDR"),
    (re.compile(r"\b(local|in_stack|auStack|uStack|iStack|lStack|pcStack|puStack|plStack|fStack|dStack|bStack|cStack|sStack|in)_[0-9a-zA-Z_]+\b"), r"\1"),
    (re.compile(r"\b([a-z]+)Var\d+\b"), r"\1Var"),
    (re.compile(r"\b(extraout|unaff|in)_\w+\b"), r"\1"),
    (re.compile(r"\s+"), " "),
]
NUMBERS = re.compile(r"\b(?:0x[0-9a-f]+|\d+(?:\.\d+)?(?:e-?\d+)?)\b")
STRING = re.compile(r'"((?:[^"\\]|\\.)*)"')


def h(text):
    return hashlib.blake2b(text.encode("utf-8", "surrogateescape"), digest_size=12).digest()


def load_split(split_dir):
    """address -> (normalised hash, fuzzy hash, strings frozenset, ordered callees, size)"""
    funcs = {}
    for root, _d, files in os.walk(split_dir):
        for fn in sorted(files):
            if not fn.endswith(".c"):
                continue
            lines = open(os.path.join(root, fn), encoding="utf-8", errors="surrogateescape").read().split("\n")
            i = 0
            while i < len(lines):
                if lines[i] == "{" or lines[i] == "{\r":
                    k = i - 1
                    while k >= 0 and lines[k].strip() == "":
                        k -= 1
                    while k >= 0 and lines[k].strip() != "":
                        k -= 1
                    sig = " ".join(l.strip() for l in lines[k + 1:i])
                    j = i
                    while j < len(lines) and lines[j].rstrip("\r") != "}":
                        j += 1
                    m = FUN.search(sig.replace("(*)", ""))
                    if m:
                        addr = int(m.group(1), 16)
                        body = "\n".join(lines[i:j + 1])
                        norm = sig.replace(m.group(0), "SELF") + body
                        for rx, rep in NORMALISE:
                            norm = rx.sub(rep, norm)
                        callees = [int(c, 16) for c in FUN.findall(body)]
                        callees = [c for c in dict.fromkeys(callees) if c != addr]
                        funcs[addr] = (h(norm), h(NUMBERS.sub("N", norm)),
                                       frozenset(STRING.findall(body)), callees, j - i)
                    i = j
                i += 1
    return funcs


def unique_by(funcs, key, todo):
    groups = collections.defaultdict(list)
    for a in todo:
        k = key(funcs[a])
        if k is not None:
            groups[k].append(a)
    return {k: v[0] for k, v in groups.items() if len(v) == 1}


def main():
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    old_dir, new_dir, out_path, tables = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:]
    names = {}
    for t in tables:
        for line in open(t, encoding="utf-8"):
            if line.startswith("0x"):
                p = line.rstrip("\r\n").split("\t")
                names.setdefault(int(p[0], 16), (p[1], p[2] if len(p) > 2 else ""))
    old, new = load_split(old_dir), load_split(new_dir)
    print("old %d functions, new %d functions" % (len(old), len(new)))

    match, how = {}, {}

    def round_unique(label, key):
        o_todo = [a for a in old if a not in match]
        used = set(match.values())
        n_todo = [a for a in new if a not in used]
        ou, nu = unique_by(old, key, o_todo), unique_by(new, key, n_todo)
        n = 0
        for k, oa in ou.items():
            if k in nu:
                match[oa], how[oa] = nu[k], label
                n += 1
        print("  %-8s %6d" % (label, n))

    round_unique("exact", lambda f: f[0])
    round_unique("strings", lambda f: f[2] if any(len(s) >= 6 for s in f[2]) else None)
    round_unique("fuzzy", lambda f: f[1])

    total = 0
    while True:
        used = set(match.values())
        added = 0
        for oa, na in list(match.items()):
            oc, nc = old[oa][3], new[na][3]
            if len(oc) != len(nc):
                continue
            for x, y in zip(oc, nc):
                if x in match or y in used or x not in old or y not in new:
                    continue
                sx, sy = old[x][4], new[y][4]
                if min(sx, sy) >= 0.7 * max(sx, sy):
                    match[x], how[x] = y, "calls"
                    used.add(y)
                    added += 1
        total += added
        if not added:
            break
    print("  %-8s %6d" % ("calls", total))

    ported, lost = [], []
    for oa, (name, cmt) in sorted(names.items()):
        if oa in match:
            ported.append("0x%x\t%s\t%s [ported from 0x%x, %s]\n" % (match[oa], name, cmt, oa, how[oa]))
        else:
            lost.append("0x%x\t%s\n" % (oa, name))
    with open(out_path, "w", encoding="utf-8") as fh:
        fh.write("# address\tname\tcomment\n# Ported by port_names.py from %s to %s\n" % (old_dir, new_dir))
        fh.writelines(ported)
    report = out_path + ".unmatched.txt"
    with open(report, "w", encoding="utf-8") as fh:
        fh.write("# named functions with no match in the new build: find them by hand\n")
        fh.writelines(lost)
    by = collections.Counter(how[a] for a in names if a in match)
    print("names: %d ported (%s), %d unmatched -> %s" % (
        len(ported), ", ".join("%s %d" % kv for kv in by.most_common()), len(lost), report))


if __name__ == "__main__":
    main()
