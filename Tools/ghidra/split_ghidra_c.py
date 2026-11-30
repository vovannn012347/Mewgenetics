#!/usr/bin/env python3
"""Split a Ghidra "Export Program -> C/C++" .c file into loose, editor-friendly files.

Output folder:
  00_types_and_globals.h    everything before the first function (typedefs, structs, globals)
  funcs/NNNN_<first>.c      functions in address order, ~max-kb per file
  index.tsv                 name <TAB> file <TAB> line   (grep this to find a function)

Usage:  python split_ghidra_c.py Mewgenics_exe.c out_folder [--max-kb 512]
"""
import argparse
import os
import re
import sys

NAME_RE = re.compile(r"([A-Za-z_~][\w:~<>`'$@?.\-]*)\s*\(")


def safe(s, n=60):
    return re.sub(r"[^\w.\-]+", "_", s)[:n] or "func"


def find_functions(lines):
    """Yield (start, open_brace, end) line indices for each top-level function body."""
    i, total = 0, len(lines)
    while i < total:
        if lines[i].rstrip("\r\n") == "{":
            j = i + 1
            while j < total and lines[j].rstrip("\r\n") != "}":
                j += 1
            yield i, j
            i = j + 1
        else:
            i += 1


def signature_start(lines, brace):
    """Walk back from '{' over the blank line, the signature, and leading // comments."""
    k = brace - 1
    while k >= 0 and lines[k].strip() == "":
        k -= 1
    while k >= 0 and lines[k].strip() != "":          # signature (may wrap)
        k -= 1
    sig_first = k + 1
    while k >= 0 and (lines[k].strip() == "" or lines[k].lstrip().startswith("//")):
        k -= 1
    return k + 1, sig_first


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("input")
    ap.add_argument("outdir")
    ap.add_argument("--max-kb", type=int, default=512)
    a = ap.parse_args()

    with open(a.input, encoding="utf-8", errors="surrogateescape", newline="") as fh:
        lines = fh.readlines()

    funcs = []
    for brace, end in find_functions(lines):
        start, sig_first = signature_start(lines, brace)
        sig = " ".join(l.strip() for l in lines[sig_first:brace])
        sig = sig.replace("(*)", "")    # return types like "undefined1 (*) [32]"
        m = NAME_RE.search(sig)
        funcs.append((start, sig_first, end, m.group(1) if m else "func"))
    if not funcs:
        sys.exit("No functions found - is this a Ghidra C export?")

    os.makedirs(os.path.join(a.outdir, "funcs"), exist_ok=True)
    enc = dict(encoding="utf-8", errors="surrogateescape", newline="")

    with open(os.path.join(a.outdir, "00_types_and_globals.h"), "w", **enc) as fh:
        fh.writelines(lines[:funcs[0][0]])

    limit = a.max_kb * 1024
    index, out, size, fileno, rel, line_in_file = [], None, 0, 0, "", 0
    for idx, (start, sig_first, end, name) in enumerate(funcs):
        # Each chunk runs to the next function's start, so nothing between functions is lost.
        stop = funcs[idx + 1][0] if idx + 1 < len(funcs) else len(lines)
        chunk = lines[start:stop]
        nbytes = sum(len(l) for l in chunk)
        if out is None or size + nbytes > limit:
            if out:
                out.close()
            fileno += 1
            rel = "funcs/%04d_%s.c" % (fileno, safe(name))
            out = open(os.path.join(a.outdir, rel), "w", **enc)
            out.write('#include "../00_types_and_globals.h"\n\n')
            size, line_in_file = 0, 3
        index.append("%s\t%s\t%d\n" % (name, rel, line_in_file + (sig_first - start)))
        out.writelines(chunk)
        size += nbytes
        line_in_file += len(chunk)
    out.close()

    with open(os.path.join(a.outdir, "index.tsv"), "w", encoding="utf-8") as fh:
        fh.write("name\tfile\tline\n")
        fh.writelines(index)

    print("%d functions -> %d files in %s" % (len(funcs), fileno, a.outdir))


if __name__ == "__main__":
    main()
