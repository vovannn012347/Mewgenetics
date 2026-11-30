# Mewgenics vanilla breeding and level-up (reverse engineered)

Source: Ghidra decompilation of `Mewgenics.exe` (image base `0x140000000`), 2026-11-30.
Pinned build: SHA-256 `C3A41E436A93FA58CD386EC46DAD5C2A6F21A583D33C3A57A15A2604C726439E`.
RVA = address − `0x140000000`. Function names match `Tools/ghidra/mewgenics_names.tsv`
(run `Tools/ghidra/ApplyMewgenicsNames.py` in Ghidra to apply them).
The decompiled code itself is **not** in this repo (keep it in the git-ignored `Decompiled/` folder).

Confidence: everything below was read from the decompiled code. Items marked *(guess)* are
interpretations that still need an in-game check.

## Call chain

```
CatDatabase_CreateKitten  0x1400d7ce0   (db, parentAId, parentBId, RoomEffects*)
 ├─ Pedigree_AddBirthAndGetInbreeding 0x14076fbd0 -> inbreeding coefficient
 ├─ new CatData (0xC58 bytes), CatData_Construct 0x14005d660
 ├─ CatData_Breed 0x1400a7f00 (child, A, B, inbreeding, RoomEffects*)
 └─ child.catId = next id, child.birthDay = current day, insert into the database
```
The only direct caller of `CreateKitten` is a small callback (`0x140775020`, passes no room
effects). The nightly house breeding must reach it indirectly (vtable / std::function); the
Inheritor mod hooks `CatData_Breed` directly, which covers every path.

## Room effects → breeding modifiers

`CatData_Breed` starts each modifier at a base value, then for every room effect
`{name, value}` calls `RoomEffects_AccumulateModifier(effect, index, &modifier)` (`0x1401b3f10`),
which does `modifier += value × coefficient` when the name matches.
**These are the hidden furniture stats.** They already exist in vanilla, so mod furniture can
just declare them in `furniture_effects.gon`.

| # | Modifier (base in breed) | Furniture stat → added per point |
|---|---|---|
| 0 | 1st inherited ability chance (0.20) | InheritAbilityChance +0.025, GuaranteeInheritAbility +1, Stimulation +0.025 |
| 1 | 2nd inherited ability chance (0.02) | InheritSecondAbilityChance +0.01, Stimulation +0.005 |
| 2 | inherited passive chance (0.05) | InheritPassiveChance +0.025, Stimulation +0.01 |
| 3 | mom's disorder chance (0.15) | InheritDisorderChance +0.025 |
| 4 | dad's disorder chance (0.15) | InheritDisorderChance +0.025 |
| 5 | birth-defect disorder chance (clamp(inbreeding−0.2, 0, 1)×0.4 + 0.02) | NoBirthDefects → set to 0 |
| 6 | stat weight mom (1.0) | InheritStatFavorMom +0.25 |
| 7 | stat weight dad (1.0) | InheritStatFavorDad +0.25 |
| 8 | stat weight "best parent" (0) | InheritStatFavorBest +0.1, Stimulation +0.01 |
| 9 | ability weight mom (1.0) | InheritAbilityFavorMom +0.5 |
| 10 | ability weight dad (1.0) | InheritAbilityFavorDad +0.5 |
| 11 | ability favor-class chance (0) | InheritAbilityFavorClass +0.05, Stimulation +0.01 |
| 12 | passive weight mom (1.0) | InheritPassiveFavorMom +0.5 |
| 13 | passive weight dad (1.0) | InheritPassiveFavorDad +0.5 |
| 14 | passive favor-class chance (0) | InheritPassiveFavorClass +0.05, Stimulation +0.01 |
| 15 | body-part "favor mutation" weight (0) | InheritPieceFavorMutation +0.1, Stimulation +0.01 |
| 16 | birth-defect part weight (inbreeding × 2) | Stimulation −0.01 |
| 17 | (house) | BreedSuppression +1 |
| 18–21 | (house, appeal) | Appeal ×0.05 / ×0.1 / ×0.01 / ×0.005 |
| 22–26 | (strays) | GayStrayChance (#23 ×0.15, #24 ×0.075, #26 ×1; #22 and #25 read nothing) |
| 27 | (strays) | SpecialStrayChance |
| 28 | (house) | Comfort ×0.1 |
| 29 | (house) | AutoFeedCat |
| 30–34 | (house, health) | Health (several uses) |
| 35–36 | (house, mutation) | Evolution ×0.01 / ×0.025 |
| 37–38 | (fights) | FightBonusRewards, FightRisk |

Indices 17+ are used outside breeding (house day tick, strays, UI); only 0–16 are read by
`CatData_Breed`.

## What `CatData_Breed` does, in order

1. **Mom / dad:** the parent whose `sex` (`+0x58`) is non-zero is treated as the mother.
2. `CatData_InitRandom` gives the child a random base (seed, stats, default kit, Colorless ability roll).
3. **Stats** (7 ints at `+0x6F0`): for each stat, `Breed_InheritStat` takes mom's or dad's value
   with probability `wMom / (wMom + wDad)`; `wBest` is added to whichever parent is higher.
4. **SkillShare:** if a parent has passive `SkillShare` at level 2, the child gets that parent's
   *other* passive in slot 0.
5. **1st ability** (chance #0): ability slot 0 is cleared, then `Breed_PickInheritedAbility`
   picks a parent (weights #9/#10; with chance #11, if only one parent has a class ability,
   that parent wins outright) and `Breed_PickParentAbility` takes a random active ability from that parent
   (base name, upgrades dropped). Added with `Cat_AddAbility(child, id, allowDuplicate=false)`.
6. **2nd ability** (chance #1): same again.
7. **Passive** (chance #2): parent by weights #12/#13 (favor-class chance #14, via
   `Cat_HasClassPassive`), `Breed_PickParentPassive` (skips SkillShare), written to slot 0 at level 1.
8. **Disorders:** mom's (chance #3) and dad's (chance #4) via `Breed_PickParentDisorder` +
   `Cat_AddDisorder`. If fewer than 2 were inherited, chance #5 adds a random one from the data
   list `birth_defects` (`Cat_AddRandomDisorderFromPool`).
9. Abilities are copied to `birthAbilities` (`+0x890`).
10. **Birth-defect mutation:** if inbreeding ≥ 0.05, chance `inbreeding × 1.5` to call
    `Cat_ApplyTaggedMutation(child, …, "birth_defect")`, twice if inbreeding > 0.9.
11. **Appearance:**
    - 80%: every body-part group is inherited. 20%: one random group of 11 (fur or a part pair) keeps the child's own random value.
    - Fur (`furId`, `+0x78`): parent weights start 1 : 1. A parent's birth-defect fur gets modifier #16 (inbreeding × 2 − 0.01 × Stimulation) added to its weight, any other fur gets modifier #15 (InheritPieceFavorMutation); a negative value goes to the other parent instead.
    - Each part goes through `Breed_InheritBodyPart`.
    - 5 left/right pairs are made symmetric (50% copy left→right, else right→left).
    - Voice: 25% re-randomized, else (75%) copied from a random parent, respecting gender-locked voices *(guess: voice)*. `+0x6E8` is copied from a random parent with 98% chance *(guess: voice pitch)*.
12. `CatAppearance_Rebuild`.

Defaults with no furniture: 20% / 2% abilities, 5% passive, 15% + 15% disorders.

## Level-up ability offer

```
LevelUp_RollChoices        0x140383880
 └─ LevelUp_MakeChoice     0x14037f860 (one card per call: active / passive / stat / upgrade / special)
     └─ LevelUp_PickAbilityChoice 0x14037c1b0 (state, outChoice, candidateList)
          └─ LevelUp_GetExcludedAbilities 0x14037bd60
LevelUp_BuildCandidatePools 0x140377af0 fills the candidate lists first:
  class = LevelUp_GetClassForLevelUp (LevelUpClassOverride / MulticlassLevelUp / Jester)
  GameData_GetClassAbilityPool / GetClassPassivePool -> LevelUp_Add{Active,Passive}PoolCandidates
  (only unlocked ids are added; the pool names are recorded too)
```
- The level-up state keeps the cat pointer at `state+0xA0` and its own RNG at `state+0xB8`.
- **No-duplicates rule:** `LevelUp_GetExcludedAbilities` returns the base names of the cat's 4
  abilities plus everything already offered on this level-up (`state+0x360`).
  `LevelUp_PickAbilityChoice` drops those, and with chance `state+0xF0` also drops recently seen
  ids (`state+0x258`), then picks at random.
- **Genetics mod hook points:**
  - Allowing duplicates (one-use abilities): hook `LevelUp_GetExcludedAbilities` and keep only
    the already-offered list, so the cat's own abilities can be offered again while the 3 cards
    stay distinct.
  - Volatility / gene pools: hook `LevelUp_BuildCandidatePools` (or the two `Add*PoolCandidates`
    functions) to add the cat's gene pools.
  - Genetic-behavior weight and drift: hook `LevelUp_PickAbilityChoice`.
- `Cat_AddAbility(cat, id, allowDuplicate)` has its own duplicate check (by base name) unless
  `allowDuplicate` is true, so grants that should allow a second copy must pass true.

## Cat layout used by these functions

See the `CatData` struct created by the Ghidra script. Key offsets: abilities `+0x810` (4 × 0x20),
`birthAbilities` `+0x890`, passives `+0x910` and disorders `+0x960` (2 × 0x28 each, level at +0x20
of each slot), `className` `+0xC10`, `birthDay` `+0xC38`, `catId` `+0xC48`, `inbreeding` `+0xC50`,
size `0xC58`.
