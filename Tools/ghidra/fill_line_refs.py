#!/usr/bin/env python3
"""Fill / refresh the "line at:" pointers in hand-deobfuscated files.

A pointer line looks like  `// line at: @@FunctionName@@`  (first time) or the filled form
`// line at: MewGhydraedClean/<file>:<line> (MewGhydraed/<file>:<orig line>)  [FunctionName]`.
Both are (re)written from the index.tsv that make_clean_copy.py writes, so re-run this after
regenerating the clean copy.

Usage: python fill_line_refs.py MewGhydraedClean/mewgenics_exe/index.tsv MewGhydraedCleanDeobfuscated
"""
import os
import re
import sys

LINE = re.compile(r"(line at: )(?:@@([\w:~]+)@@|.*\[([\w:~]+)\])\s*$")


def main():
    index_path, root = sys.argv[1], sys.argv[2]
    clean_dir = os.path.basename(os.path.dirname(os.path.dirname(os.path.abspath(index_path))))
    sub = os.path.basename(os.path.dirname(os.path.abspath(index_path)))
    where = {}
    for row in open(index_path, encoding="utf-8").read().splitlines()[1:]:
        name, _addr, _rva, f, line, orig = row.split("\t")
        where.setdefault(name, (f, line, orig))
    orig_dir = clean_dir.replace("Clean", "") or clean_dir
    missing = 0
    for dirpath, _d, files in os.walk(root):
        for fn in files:
            if not fn.endswith((".cpp", ".h", ".c")):
                continue
            path = os.path.join(dirpath, fn)
            text = open(path, encoding="utf-8").read().splitlines(True)
            for i, l in enumerate(text):
                m = LINE.search(l)
                if not m:
                    continue
                name = m.group(2) or m.group(3)
                if name not in where:
                    missing += 1
                    print("not in index: %s (%s)" % (name, fn))
                    continue
                f, line, orig = where[name]
                text[i] = l[:m.start()] + "%s%s/%s/%s:%s (%s/%s/%s:%s)  [%s]\n" % (
                    m.group(1), clean_dir, sub, f, line, orig_dir, sub, f, orig, name)
            open(path, "w", encoding="utf-8").writelines(text)
    print("done, %d unresolved" % missing)


if __name__ == "__main__":
    main()
