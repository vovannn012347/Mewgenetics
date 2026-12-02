# Ghidra tools for Mewgenics.exe

- `ApplyMewgenicsNames.py`: Ghidra script. Applies the function names from the two tables below,
  plate comments, and the `/Mewgenics` data types (`CatData`, `GameString`, `PassiveSlot`,
  `RoomEffect(s)`). Re-run it whenever the tables grow, then re-export.
- `mewgenics_names.tsv`: hand-verified names (`address<TAB>name<TAB>comment`).
- `mewgenics_names_auto.tsv`: names taken from assert strings in the binary (strong hints only).
- `split_ghidra_c.py`: splits Ghidra's *Export Program → C/C++* `.c` file into ~500 KB files plus
  `index.tsv`: `python split_ghidra_c.py Mewgenics_exe.c Decompiled`.

- `make_clean_copy.py`: builds `MewGhydraedClean/`, a mirror of the split export with every named
  `FUN_…` replaced by its name and a per-file summary (line in this file, line in the original,
  address, RVA, name). Re-run whenever the names tables grow:
  `python make_clean_copy.py MewGhydraed/mewgenics_exe MewGhydraedClean/mewgenics_exe Tools/ghidra/mewgenics_names.tsv Tools/ghidra/mewgenics_names_auto.tsv`
- `fill_line_refs.py`: refreshes the `line at:` pointers in the hand-deobfuscated files
  (`MewGhydraedCleanDeobfuscated/`) from the clean copy's `index.tsv`.
- `port_names.py`: after a game update, carries the names to the new build by fingerprinting the
  decompiled code (exact / strings / fuzzy / call-graph rounds). Export + split the new exe, then
  `python port_names.py OLD_split NEW_split new_names.tsv Tools/ghidra/mewgenics_names.tsv Tools/ghidra/mewgenics_names_auto.tsv`
  and check `new_names.tsv.unmatched.txt`. Tested on the same build (220/220) and on a simulated
  update with every address shifted and 2% of functions removed (219/219 correct, 1 removed).

Update workflow: new exe → Ghidra analysis → export C → `split_ghidra_c.py` → `port_names.py` →
review → replace the tables → `ApplyMewgenicsNames.py` in Ghidra → `make_clean_copy.py` →
`fill_line_refs.py`.

Keep the decompiled output (`MewGhydraed*`, `Decompiled/`) out of git; it is ignored. Findings are written up in
`Documentation/ReverseEngineering/`.
