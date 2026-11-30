# Apply the Mewgenetics reverse-engineering results to a Ghidra project of Mewgenics.exe:
#   - function names + plate comments from mewgenics_names.tsv (hand-verified) and
#     mewgenics_names_auto.tsv (from assert strings; namespaces like glaiel::CatStats are created)
#   - data types /Mewgenics/GameString, PassiveSlot, RoomEffect, RoomEffects, CatData
#   - CatData* / RoomEffects* parameter types on the functions that take them
# Safe to re-run: it only renames functions that still have default (FUN_) names or our own names.
#
# Run: Script Manager -> add this folder -> ApplyMewgenicsNames. Then re-export to refresh the C files.
# @category Mewgenetics
# @runtime Jython
import os

from ghidra.app.util import NamespaceUtils
from ghidra.program.model.data import (ArrayDataType, ByteDataType, CategoryPath, CharDataType,
                                       DataTypeConflictHandler, DoubleDataType, IntegerDataType,
                                       LongLongDataType, PointerDataType, StructureDataType,
                                       UnsignedLongLongDataType)
from ghidra.program.model.listing import CodeUnit
from ghidra.program.model.symbol import SourceType

HERE = getSourceFile().getParentFile().getAbsolutePath()
TABLES = ["mewgenics_names.tsv", "mewgenics_names_auto.tsv"]
CAT = CategoryPath("/Mewgenics")
dtm = currentProgram.getDataTypeManager()
fm = currentProgram.getFunctionManager()


def read_table(fname):
    path = os.path.join(HERE, fname)
    rows = []
    if not os.path.exists(path):
        println("missing " + path)
        return rows
    for line in open(path):
        line = line.rstrip("\r\n")
        if not line or line.startswith("#"):
            continue
        parts = line.split("\t")
        if len(parts) < 2:
            continue
        rows.append((parts[0], parts[1], parts[2] if len(parts) > 2 else ""))
    return rows


def apply_name(addr_text, full_name, comment):
    addr = toAddr(addr_text)
    func = fm.getFunctionAt(addr)
    if func is None:
        func = createFunction(addr, None)
        if func is None:
            println("  no function at %s (%s)" % (addr_text, full_name))
            return False
    if func.getSymbol().getSource() == SourceType.IMPORTED:
        return False   # keep names that came from the binary itself
    parts = full_name.split("::")
    ns = None
    if len(parts) > 1:
        ns = NamespaceUtils.createNamespaceHierarchy("::".join(parts[:-1]), None, currentProgram,
                                                    SourceType.USER_DEFINED)
    func.setName(parts[-1], SourceType.USER_DEFINED)
    if ns is not None:
        func.setParentNamespace(ns)
    if comment:
        currentProgram.getListing().setComment(addr, CodeUnit.PLATE_COMMENT, "Mewgenetics: " + comment)
    return True


def struct(name, size, fields):
    s = StructureDataType(CAT, name, size)
    for off, dt, fname, cmt in fields:
        s.replaceAtOffset(off, dt, dt.getLength(), fname, cmt)
    return dtm.addDataType(s, DataTypeConflictHandler.REPLACE_HANDLER)


def build_types():
    ull, i32, dbl = UnsignedLongLongDataType.dataType, IntegerDataType.dataType, DoubleDataType.dataType
    gs = struct("GameString", 0x20, [
        (0x00, ArrayDataType(CharDataType.dataType, 16, 1), "buf",
         "inline chars, or char* heap pointer in the first 8 bytes when capacity > 15"),
        (0x10, ull, "size", None),
        (0x18, ull, "capacity", "15 = inline buffer"),
    ])
    slot = struct("PassiveSlot", 0x28, [
        (0x00, gs, "name", "\"None\" when empty"),
        (0x20, i32, "level", "2 = upgraded"),
    ])
    eff = struct("RoomEffect", 0x28, [
        (0x00, gs, "name", "furniture stat name, e.g. Stimulation, InheritAbilityChance"),
        (0x20, dbl, "value", None),
    ])
    effp = PointerDataType(eff)
    effs = struct("RoomEffects", 0x18, [
        (0x00, effp, "begin", None), (0x08, effp, "end", None), (0x10, effp, "capacity_end", None),
    ])
    cat = struct("CatData", 0xC58, [
        (0x000, ull, "seed", "random per cat"),
        (0x058, i32, "sex", "breed treats the parent with sex != 0 as the mother (meaning of 2 unverified)"),
        (0x078, i32, "furId", "body-part type 10; copied into every part's +8"),
        (0x6C8, gs, "voice", "probably the voice id (gender-restricted voices)"),
        (0x6E8, dbl, "voicePitch", "probably; 98% inherited from a parent"),
        (0x6F0, ArrayDataType(i32, 7, 4), "stats", "7 base stats (order unverified: str dex con int spd cha lck)"),
        (0x7D0, gs, "moveAbility", "DefaultMove / class move_pool"),
        (0x7F0, gs, "basicAttack", "BasicMelee / class attack_pool"),
        (0x810, ArrayDataType(gs, 4, 0x20), "abilities", "active ability slots, \"None\" = empty"),
        (0x890, ArrayDataType(gs, 4, 0x20), "birthAbilities", "copy of abilities made at birth / init"),
        (0x910, ArrayDataType(slot, 2, 0x28), "passives", "passive slots (Cat_SetPassiveSlot 0-1)"),
        (0x960, ArrayDataType(slot, 2, 0x28), "disorders", "disorder slots (Cat_SetPassiveSlot 2-3)"),
        (0xC10, gs, "className", "\"Colorless\" = no class"),
        (0xC30, i32, "classAssigned", None),
        (0xC38, LongLongDataType.dataType, "birthDay", "current day when created"),
        (0xC48, ull, "catId", None),
        (0xC50, dbl, "inbreeding", "coefficient passed to CatData_Breed"),
    ])
    return cat, effs


BY_NAME = {}


def set_param(name, index, dt):
    f = BY_NAME.get(name)
    if f is None or index >= f.getParameterCount():
        return
    try:
        f.getParameter(index).setDataType(dt, SourceType.USER_DEFINED)
    except Exception as e:
        println("  could not type %s param %d: %s" % (name, index, e))


done = 0
for table in TABLES:
    for addr, name, cmt in read_table(table):
        if apply_name(addr, name, cmt):
            done += 1
println("named %d functions" % done)

for f in fm.getFunctions(True):
    BY_NAME.setdefault(f.getName(), f)
catdt, effsdt = build_types()
catp, effsp = PointerDataType(catdt), PointerDataType(effsdt)
for fname, idxs in [("CatData_Breed", [0, 1, 2]), ("Cat_AddAbility", [0]), ("Cat_SetPassiveSlot", [0]),
                    ("Cat_AddDisorder", [0]), ("Cat_AddRandomAbilityFromPool", [0]),
                    ("Cat_AddRandomPassiveFromPool", [0]), ("Cat_AddRandomDisorderFromPool", [0]),
                    ("Cat_HasClassAbility", [0]), ("Cat_HasClassPassive", [0]), ("CatData_SetClass", [0]),
                    ("CatData_InitRandom", [0]), ("Cat_UpgradeAbility", [0]), ("Cat_UpgradePassive", [0]),
                    ("Breed_PickParentAbility", [1]), ("Breed_PickParentPassive", [1]),
                    ("Breed_PickParentDisorder", [1]), ("Breed_PickInheritedAbility", [1, 2]),
                    ("Cat_ApplyTaggedMutation", [0])]:
    for i in idxs:
        set_param(fname, i, catp)
set_param("CatData_Breed", 4, effsp)
set_param("CatDatabase_CreateKitten", 3, effsp)
println("types applied under /Mewgenics")
