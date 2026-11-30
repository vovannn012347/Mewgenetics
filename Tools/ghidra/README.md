# Ghidra tools for Mewgenics.exe

- `ApplyMewgenicsNames.py`: Ghidra script. Applies the function names from the two tables below,
  plate comments, and the `/Mewgenics` data types (`CatData`, `GameString`, `PassiveSlot`,
  `RoomEffect(s)`). Re-run it whenever the tables grow, then re-export.
- `mewgenics_names.tsv`: hand-verified names (`address<TAB>name<TAB>comment`).
- `mewgenics_names_auto.tsv`: names taken from assert strings in the binary (strong hints only).
- `split_ghidra_c.py`: splits Ghidra's *Export Program → C/C++* `.c` file into ~500 KB files plus
  `index.tsv`: `python split_ghidra_c.py Mewgenics_exe.c Decompiled`.

Keep the decompiled output in `Decompiled/` (git-ignored). Findings are written up in
`Documentation/ReverseEngineering/`.
