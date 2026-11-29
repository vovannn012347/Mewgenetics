# Mewgenics Genetics Mod: Design (draft v49)

Status: spec in progress. Decisions are marked ✅, open items ❓.

## Tooling / hook points
- Use **Mewtator** and **Mewjector** to hook:
  - **Day passed**: daily genome tick, stimulation events (see "Stimulation & daily events"), gene-reader snapshots
  - **Mutation functions** (the ones that apply mutations directly): write the mutation into the genome too
  - **Birth functions**: inheritance (one allele per locus from each parent), new mutations, mother → child disease transmission
  - **Ability / passive / disorder grant functions**: post-hoc gene writes (see "Writing genes on selection")
  - **House fights**: can inflict traumatic disorders
  - **Cure functions**: cure vs temporary deactivation (see "Disorders")
  - **Daily per room**: disease spread between cats in the same room
  - **Outside cats (daily)**: hunting/foraging, run-off, injury/trauma/heal rolls
- **Hidden furniture stats:** the game has a set of built-in but unused furniture stats that influence the chance to obtain specific class abilities. They have no icons or UI. The mod adds icons and representation for them. (The user has the full list on their home PC.)
- Attach furniture modifiers to **level 2 of passive abilities**.

## Storage ✅
- A separate SQL table inside the save, one row per owned cat, holding a JSON genome plus a schema version.
- A second table for the daily gene-reader snapshots (one per room).

## Allele encoding ✅
- Each category is a **flat string**: `idA|0|idB|1|idC|1|idD|0|...`
  - `|1` = dominant (active), `|0` = recessive (dormant).
  - Consecutive pairs form a locus: (idA, idB), (idC, idD), …
- **Brainwired gene ids are specific abilities** (or passives/disorders). Each ability belongs to a **pool** (`butcher`, `mage`, `collarless`, `thief`, …). So a gene names **both**: the ability itself, and through it, its pool.
  - Ability-level logic (which gene is active, what gets written) uses the **ability id**.
  - Pool-based logic (volatility, drift, genetic behavior, weights) uses the **ability's pool**.
- Number genes use the same layout with values in place of ids: `-0.533|1|1.5|0|1.5|1|-1|0`

## Genome JSON ✅ (as implemented in the core, `Codec.cpp`)
```json
{
  "v": 1,
  "genetic_multiplier": 2,
  "basic_attack": "id|1|id|0|...",  "attack_active":    [locus],
  "abilities":    "...",            "abilities_active": [locus, locus, locus, locus],
  "passives":     "...",            "passives_active":  [locus, locus],
  "disorders":    "...",            "disorders_active": [locus, locus],
  "numeric": {
    "str": "-0.533|1|1.500|0|...", "dex": "...", "con": "...", "int": "...", "spd": "...", "cha": "...", "lck": "...",
    "libido": "...", "aggression": "...", "fertility": "...", "lifespan": "...",
    "attr_female": "...", "attr_male": "...", "attr_ditto": "...",
    "volatility": "...", "drift": "...", "genetic": "..."
  },
  "general_symmetry": "...",
  "body": {
    "ears": { "paired": 1, "side1": "...", "side2": "...", "symmetry": "..." },
    "tail": { "paired": 0, "side1": "..." }
  },
  "sex": "XY",
  "suppressed": ["body/0/700"]
}
```
- `-1` in an `*_active` list = empty slot. `suppressed` = body defects Medicine kept from manifesting (`part/side/variant`).
- Pool length per brainwired category = slots × `genetic_multiplier` loci.
- **`*_active` = one locus index per card slot.** It says which locus "drives" that slot. Each slot has its own distinct locus (4 ability slots → 4 different active loci).
- **Paired parts** (arms, legs, eyes, ears, …): the allele count is ×2. The **first half is side 1**, the **second half is side 2**. Unpaired parts (body, tail, …) are single.
- "Arms" and "legs" are separate groups (the game uses terms like "arm mutation", e.g. for the bird transformation).

## "Length" = pool weight ✅
Strictly within the cat's own genes for that category:
- **Dominant length** of a pool = number of dominant alleles whose ability belongs to that pool. **Recessive length** = the same count for recessive alleles.
- Example: 3 dominant Butcher abilities + 2 dominant Mage abilities → Butcher 3, Mage 2. It doesn't matter which locus each allele sits in or what its partner is.
- **Weighted pick:** pools are weighted by dominant length (Butcher 3/5, Mage 2/5). Recessive length is only used as a tiebreaker, or as the weights when there are no dominants at all (rare).
- **Comparing strength** (tiebreaks, e.g. which symmetry side wins): more dominant length wins → tie: more recessive length wins → tie: coin flip.

Length is used for:
1. **Tiebreaking** (as above).
2. **Random activation ("in-house stimulation")**: when an ability that isn't active yet gets activated at random. Pools are weighted by length (dominant first, recessive as tiebreaker), then **drift, volatility and genetic behavior apply** on top of that pick.

## Stimulation & daily events ✅
Stimulation now plays a much bigger role. Vanilla stimulation still applies; these events run on top of it, **daily**.

**In-house stimulation** is triggered daily by the **stimulation stat**.

**Event: self-stimulation / self-learning**
- The **self-stimulation chance** decides whether the cat self-stimulates that day at all.
- If it does: the room's **`…FavorClass`** furniture stats weight the pick, then **gene strength** (length) does.
- Then drift, volatility and genetic behavior apply, then the gene-writing rules.

**Event: an older cat teaches a kitten**
- **What can be taught:** any ability the kitten carries in its genes, **dominant or dormant (recessive)**, that the older cat has **active**. Dominant genes have **double** the chance.
- A **higher-tier** ability on the teacher → **double** the chance to teach it (stacks with the dominant bonus).
- **Chance that teaching happens at all:**
  - Teacher: **intelligence** + **charisma**
  - Kitten: **intelligence**
  - Both: the **average of their other stats** (everything except CHA and INT), to a lesser degree
- **Who can teach** ✅: retired cat > non-retired cat > kitten (day 0). Teacher preference follows that order; a retired teacher is **not required**.
- **Requirements** ✅: the learner has an **unopened slot**, then (after a teacher is selected) a **successful stimulation check** using the **standard vanilla stimulation chances**.

**Negative stimulation = lock-off** ✅
- Either **deactivates** a trait (removes it from its active slot) or **downgrades** it (drops a tier). Simple: no new genome flag needed.

## Writing genes on selection (post-hoc dominance) ✅
Whenever an ability (or passive/genetic disorder) is gained by any means (level-up, event, self-stimulation, teaching, …), the genome is rewritten so it "explains" the new ability. Past history doesn't matter: the current state is all that counts.

**1. Which locus gets written**
- **Empty slot:** pick a random locus that isn't already active for another slot, make it the active locus for this slot, and write into it.
- **Occupied slot:** write directly into that slot's current active locus, overwriting whatever was there.

**2. Inserted allele** = the new ability's id (`N`), flagged **dominant or recessive** by a random roll (configurable chance).

"Identical" below means **exactly the same gene**: same ability id and same dominance (e.g. `cleave|1 cleave|1`).

**3. Inserting a DOMINANT `N|1`**
| Locus before | Result |
|---|---|
| dominant + recessive | the dominant gene → `N|1` |
| dominant + dominant, **identical** | 50/50: **both** → `N|1`, **or** one → `N|1` |
| dominant + dominant, different | one → `N|1` (relevance rule) |
| recessive + recessive | one → `N|1` (relevance rule) |

**4. Inserting a RECESSIVE `N|0`**
| Locus before | Result |
|---|---|
| dominant + recessive | the dominant gene → `N|0` |
| dominant + dominant | one → `N|0` (relevance rule), **the other flips to recessive** |
| recessive + recessive, **identical** | 50/50: **both** → `N|0`, **or** one → `N|0` |
| recessive + recessive, different | one → `N|0` (relevance rule) |

**5. Relevance rule** (picking which of two equal-dominance genes to replace), in order:
1. The gene of the ability being overridden from the UI (skipped if there's no UI override, e.g. an empty slot).
2. The gene with **no connection** to the new ability's pool (so an existing copy of that pool isn't wasted).
3. Both genes are from the **same pool** → replace the **least relevant** one: the gene that **isn't currently activated** (not the ability shown in the slot).
4. Coin flip.

(For identical pairs, "replace one" is just a coin flip, since both genes are the same.)

## Numeric genes ✅
- Allele values are in **[-2, 2]**. Genesis cats sample ~N(0, 0.5) clamped, so ~95% fall in [-1, 1]. Exception: stray furniture bonuses can multiply alleles beyond that range.
- A numeric trait can have **several loci**. Each locus resolves on its own:
  - dominant + recessive → only the dominant value counts;
  - both dominant or both recessive → the two values are **summed** (signed).
- The trait value = **sum of all its resolved loci**.
- Example: `[-0.533] A [1.5] b [1.5] B [-1] c` (upper = dominant) → loci (A, b) and (B, c) → A = -0.533 and B = 1.5 count → **0.967**.
- The genes **directly decide the value** (no vanilla roll underneath), in the trait's own measure.
- **Numeric genes never change during a cat's life.** Only **birth** (inheritance) and **genesis** (new cats: strays, starters) create them, matching vanilla where nothing else changes these traits. New alleles enter the bloodline only through new cats.
- **Intended design:** high values come from lining up matching dominance across strong alleles. A dominant/recessive split has a 50% chance to show up in offspring and the split is hidden, so breeding for it is a deliberate guessing game.
- **Loci count per numeric trait scales with `genetic_multiplier`** ✅
- **Translation to the game value** ✅ Genes and sums stay floats internally. Each trait has a config entry, set up beforehand:
  ```
  trait:  { type: int | float, base, scale, min, max }
  value = base + (sum / √genetic_multiplier) × scale
  if type == int: value = round(value)
  value = clamp(value, min, max)
  ```
  - **Dividing by the multiplier** keeps the *maximum* range the same (±4) whatever the multiplier is, but the *typical* spread shrinks as the multiplier grows (see the multiplier note under "Core stats").
  - `base` = the vanilla average for that trait, so an average genome gives an average cat.
  - `min` / `max` / `type` come from the game's real ranges (read from the save/game data).

### Core stats (STR DEX CON INT SPD CHA LCK) ✅
- Each stat's loci resolve as above; **stat = 5 + round_towards_5( sum of resolved loci / √genetic_multiplier )** ✅ (user). With multiplier 2 a stat has 4 alleles (2 pairs); dividing by √2 normalizes them, so the distribution is identical at any multiplier (simulated: same at ×1, ×2, ×4); a higher multiplier only raises the ceiling.
- Simulated result for genesis cats (alleles N(0, 0.5)): **4: 5%, 5: 90%, 6: 5%, 3 and 7: 0.1% each**. One pair reaches ±1 in ~10% of cats and ±2 in ~0.2%. **Accepted ✅**: most strays *show* 5, their hidden raw values still differ, and breeding pushes them. Stray furniture widens the spread (see the furniture mapping).
- Step order:
  1. **Raw values** for all seven stats.
  2. **Furniture `KittenChanceOfExtra<Stat>` / `ExtraRandomStat`**: chance of +1 to that stat (or a random one).
  3. **Paired soft caps** (no hard cap at 7). Pairs: **STR↔DEX, CON↔SPD, CHA↔INT**; **LCK** is the antagonist of all six.
     - Above **7**: the excess is **subtracted** from the partner (STR 8.125 → DEX −1.125). The stat itself keeps its value.
     - Below **3**: the deficit is **added** to the partner (STR 2.455 → DEX +0.545).
     - LCK's excess/deficit is **spread evenly** over the other six (each ±1/6).
     - All transfers are computed from the step-2 values at once (one pass, no cascading).
  4. **Round towards 5** (6.9 → 6, 3.2 → 4).
  5. Class `stat_mods` apply on top when a collar is worn (vanilla).
- Result: a stat can go well past 7 (e.g. 9) by breeding its partner down (DEX −2); stats aren't capped, they trade off.
- (Matches the dwarfism disorder's LCK-vs-everything theme.)
- ⚠️ **Balance check (simulated, multiplier 2, genesis alleles):** with scale 1 and rounding towards 5, **98% of new cats get exactly 5** in every stat. The raw spread (≈ ±0.4) is smaller than the 1 point needed to move off 5. Options:
  | Scale `k` in `5 + k × sum / multiplier` | Rounding | Share of stats at 3 / 4 / 5 / 6 / 7 |
  |---|---|---|
  | 1 | towards 5 | 0 / 1 / 98 / 1 / 0 % |
  | 1 | nearest | 0 / 12 / 76 / 12 / 0 % |
  | 2 | towards 5 | 1 / 11 / 76 / 11 / 1 % |
  | 2 | nearest | 4 / 24 / 44 / 24 / 4 % |
  | 3 | towards 5 | 5 / 16 / 56 / 16 / 5 % (2 and 8: 1% each) |
  | 3 | nearest | 9 / 23 / 30 / 22 / 10 % (2 and 8: 2% each) |
  Resolved ✅: no scale factor; √multiplier normalization + round towards 5, ~90% of strays at 5.
- **Multiplier balancing** ✅ (user): a higher `genetic_multiplier` means more alleles per stat (e.g. 2 loci → 4 loci), so the locus sum is **divided by the multiplier after resolving loci, before the stat logic** (soft caps etc.).
- ⚠️ Side effect (simulated): dividing by the multiplier keeps the **maximum** at ±4, but more loci average each other out, so the **typical** spread shrinks: ±0.61 (×1), ±0.43 (×2), ±0.36 (×3), ±0.31 (×4), ±0.25 (×6). Higher multiplier → more average strays, and extreme stats take longer to breed.
  - Alternative: divide by **√multiplier**. Typical spread stays ±0.61 at every multiplier, but the maximum grows (±4 × √multiplier), so a big multiplier allows higher peaks.
  - **Decision ✅: divide by √multiplier** for stats and all other numeric traits. Breeding stronger cats is the player's problem.

### Other numeric traits ✅
- Libido, aggression, fertility, lifespan, attraction values and the mod's behavior genes are **decimals**: `base + (sum / √genetic_multiplier) × scale`, clamped to the vanilla range.
- **Libido, aggression, fertility, attraction: range [0, 1]** (user's recollection; verify against the cat struct). Lifespan keeps its vanilla range. Fertility and lifespan feed **vanilla logic** with the genetic value.
- **Orientation** = an **attraction value per gender** (towards female, male, ditto). Which genders a cat is attracted to gives straight / gay / bi; everything else about pairing stays vanilla.

### Sex: XX / XY / YY ✅
One locus, **not** affected by `genetic_multiplier`, no dominance.
| Genotype | Sex |
|---|---|
| XX | female |
| XY | male |
| YY | ditto |
- Each parent passes one of its two chromosomes: XX + XY → 50% XX, 50% XY; XY + YY → 50% XY, 50% YY; YY + XX → 100% XY; YY + YY → 100% YY.
- Deliberately wacky: dittos have no natural source in normal genetics, so they are an **outside mutation**.
- Sex genes only change through **general mutation events**: all of the cat's alleles are laid out in one line and one is picked to mutate. The sex locus is a single pair among many (no multiplier), so a sex mutation is rare but possible; it uses the sex-specific mutation action.
- Males can't breed with males, so **XY + XY never happens** ✅; dittos really only come from mutation.
- Vanilla gender furniture keys (`KittenChanceOfMale/Female/Neutral`) are **dropped**.

## Symmetry ✅
- Part symmetry = expressed(part symmetry) + expressed(general_symmetry). Above 0 → symmetric.
- **Side copied:** the side whose winning variant has the higher score (see "Body-part expression: weights"); tie → random.
- Genesis dominance is random; most effects don't touch it.
- **Mutations ignore symmetry entirely.**

## Candidate ideas (not decided yet)
**Outside finds by class** (the class comes from the collar or the dominant gene pool; LCK/DEX scale it):
- Thief → items/coins/furniture (with a risk of being caught → injury)
- Hunter → food
- Butcher → extra food from prey
- Mage → mutation-related finds
- Collarless → more stray encounters

**House-side effects of passives** (hidden or visible; level 2 = the furniture modifier already planned):
- Thief *weak point*: if the thief is **aggressive**, house fights it's in have a higher chance of a **lethal** outcome for the other cat.
- Healer/support passives: cure roommates, lower disease spread in the room.
- Tank/guard passives: protect kittens in the room from fights.
- Mage passives: raise the room's Mutation locally.
- Each passive gets a small daily house effect, gated by temperament (aggression, libido).

**Stray matings outside**: outside cats with high libido can breed with strays. The unknown father is a genesis cat, so this is a **source of fresh genes** (the only other source is new cats), with a risk of defect load and diseases from strays.

**Revealing genes** ✅: **existing furniture as gene readers**, in three layers. Everything works **per room**: only the cats in the reader's room are shown.

**Layer 1: tab items (which genes you can see).** Each item unlocks a tab. By default a tab is **simple**: it shows what is present in the room, **all at once**, **without saying which cat** it belongs to. This applies to **every** tab whenever the room has no summary screen.
| Furniture (existing) | Tab |
|---|---|
| **Guts TV**, **Robo Body / Chest** | numeric stat genes (STR…LCK) + libido/aggression/orientation |
| **Robo Head**, **Crane Game** | abilities |
| **Robo Arms** | basic attack + passives |
| **Visible Man** (anatomy model) | body-part genes + symmetry |
| **Fortuneteller** | behavior genes (volatility, drift, genetic behavior) |
| **Crystal Ball** | kitten forecast for two cats in the room (odds per trait) |
| **Brain of Glorg** | disorders + hidden defect carriers |

**Layer 2: summary screen → advanced tab.** A **summary screen** in the room, i.e. a **PC** or a **Game System** (❓ also PC Monitor, Laptop?), switches every unlocked tab in that room to **advanced**: it **replaces** the simple view and shows results **per cat**.
- **Per-cat view layout (draft, user will finalize later):** an ordered table, **one row per cat**, with its dominant (and, with glassware, recessive) genes as **icons**, scrolling **sideways**. Which columns appear depends on the tab items in the room.
- ❓ Over ~20 cats: cap at ~20 (configurable), or just show all with scrolling. Undecided.
- **Daily snapshot** ✅ What the readers show is **frozen once per day** (at the day-passed hook) for all cats in the room at that moment. Moving cats or furniture during the day doesn't change it until the next day.
- The snapshot is **saved** in the save file (its own SQL table: room, day, snapshot data), so it survives save/load.

**Layer 3: lab glassware → recessives.** **Recessive** alleles are shown only if the room also has **lab bottles or similar** (Test Tubes, Erlenmeyer/Round Bottom Flask, Small Beaker, Lab Jug, Lab Tank, Boiling Flask, …). Without them, tabs show dominant genes only.

So: tab item alone = "these dominant abilities exist in this room"; + PC/Game System = "this cat has these"; + glassware = recessives too (anonymous without a summary screen, per cat with one).

- **Overlap is intentional** ✅ Several items unlock the same tab. Furniture is already hard to obtain, so any one of them should be useful.
- **Tink gives one free reader** at a certain story stage (he gets it from **Beanies' lab**), and **hints how to get more**.
- ❓ Which variants read genes: all versions, or only rare ones?
- Until the player has a reader, they breed blind.
- Furniture overhaul ideas (sets, broken furniture, repairs, zone-based breakage) are parked as a **separate mod**: see `mewgenics/furniture-mod-ideas.md`.

## Mutations ✅
- A mutation is a **gene modification that became prominent**.
- Mutations apply **hidden** changes to the gene pools **even when nothing manifests** on the cat.
- **Manifested** mutations (visible on the cat) are written into the genes **post-hoc**, like any other selection.
- **Shimmer**: keeps applying body-gene mutations. They can hit **both** hidden alleles and the alleles currently shaping a visible part, but **hidden is more probable**. A direct mutation of a visible part overrides that part's expressing genes.
- **White event**: re-rolls abilities and passives **from the cat's genes**. Volatility, drift and genetic behavior all apply.

## Disorders ✅
| Kind | In the genome? | How it's gained | Cure |
|---|---|---|---|
| **Genetic** | yes | manifests from genes, or learned (stimulation, teaching) | **low** chance; a cure only **temporarily deactivates** it (the gene stays) |
| **Traumatic** | **no**, except demonic-pact traumatics (e.g. *charred*), which **are** genetic | events, **house fights** | **higher** chance, fully cured |
| **Disease** | **no** | events; **spread to kittens and roommates** using each disease's own default contact-spread chance (read from the disease definition) | **higher** chance, fully cured |

- Traumatics and diseases **can override genetic disorders** in a slot.
- **Recovery chance** ✅ is boosted first by the room's **Health**, then by the cat's **Luck**. Both go through the vanilla luck function, so the boosts stack multiplicatively.
- Only genetic disorders (and pact traumatics) go through the post-hoc gene write.

## Body-part expression: weights ✅
Conflicts between body-part variants (normal parts, mutations, defects) are settled **purely by score**. No special rules, no "copies needed" setting.

**Simplified weights:** each variant has **one weight tier** `W` (its recessive score). Its **dominant score** is set **per body-part variant**, one of two ways (below).
| Tier | Weight `W` | Typical use |
|---|---|---|
| Weak | 1 | fragile parts that rarely show |
| Normal | 2 | **default for all normal parts and mutations** (mutations get no built-in advantage) |
| Strong | 4 | tuned on purpose, e.g. large ears |
| Overriding | 10 | birth defects |
- **Dominant score, chosen per body-part variant**, one of two ways:
  - **set score**: an explicit number in that variant's config (`dom: 15`);
  - **mathematical score**: computed from its tier (`dom: auto` → `W × k`, with `k` a global default, e.g. 3).
  Most variants use the formula; specific ones get a set score.

**Score per variant**, for one body-part slot (one side of a paired part), summed over the slot's loci:
- A **dominant** copy adds the variant's dominant score (set or computed).
- A **recessive** copy only counts when **both alleles** of its locus are that same recessive (`aa`); such a locus adds `W`. A recessive copy paired with anything else adds nothing (a silent carrier).
- **Highest score wins.** Exact tie → coin flip.

Examples (all on the formula, k = 3):
- Normal ears `E|1 e|0` vs nothing else → E scores 6, shows.
- Stub tail defect (Overriding): one copy `S|0 t|1` → adds 0, silent carrier. Two copies in one locus `S|0 S|0` → 10, which beats one dominant normal tail (2 × 3 = 6).
- Large ears (Strong) `L|1` = 12 beats normal ears `E|1` = 6.
- A variant with a set score `dom: 5` would score 5 when dominant, whatever its tier.

- This **replaces** the separate "homozygous defect" rule: defects are just Overriding-tier variants, and the `aa` rule keeps carriers silent.
- **Symmetry:** each side resolves on its own; when the part is symmetric, the side with the higher winning score is copied (tie → coin flip).
- Applies to **body parts only**. Abilities/passives/disorders keep the slot + `*_active` model.
- ❓ Tier values and the default `k` are placeholders to tune.
- ❓ If a slot has **no** scoring variant (no dominants, no `aa` loci): fall back to counting all recessive copies, or keep the vanilla/current part?

## Inbreeding & birth defects (proposed)
Defects are **not** a separate roll. They emerge from the genome by math.
- **Defect alleles** are ordinary alleles (body-part defects in the body loci, genetic defect disorders in `disorders`), almost always **recessive**.
- **Expression:** body defects use the weight system above (Overriding tier + the `aa` rule): one copy = a silent carrier, two copies in one locus = the defect overrides the part. Genetic defect disorders use the same two-copy rule.
- **Where defect alleles come from:**
  - **Genesis load:** a new cat (stray, starter) arrives with its **vanilla inbreeding number**. That number is used **only once, at genesis**, as the cat's "bad-iness": it sets how many hidden recessive defects the cat carries. After that the stat is ignored.
  - **Hidden mutations** (from the Mutation stat, shimmer, etc.) can add them.
- **Why inbreeding matters:** related parents often carry the **same** recessive defect inherited from a shared ancestor, so their kittens get two copies far more often. Nothing needs a special inbreeding multiplier.
- **Same math, good side:** inbreeding also locks in the traits the player is selecting for (two identical good alleles), so line-breeding is a real trade-off: fixing what you want vs exposing hidden defects.
- **Dominant defects:** rare (e.g. demonic pacts). They show in every carrier, so they get bred out naturally.
- **The vanilla inbreeding stat is ignored** ✅ It has no gameplay effect in the mod: the vanilla birth-defect roll is disabled at the birth hook. **All inbreeding effects come from the genetics engine**: recessive bad traits that surface as identical pairs. No extra chance or knob is scaled by an inbreeding number.
- (Optional, info only, not wired to anything: a genomic inbreeding readout could be computed from exact-equal numeric allele pairs, since genesis floats are effectively unique. Simulated: unrelated ≈ 0.00, siblings ≈ 0.25, two generations of siblings ≈ 0.38.)
- **Back-fill:** a living cat with a vanilla defect gets the homozygous pair. Its parents are given one recessive copy each, which the wave-collapse already handles.
- Tuning levers: genesis defect load (from the stray's inbreeding number), hidden-mutation rate, and the house stats below.

## House stats → genetics & health (proposed)

### Mutation, positive
- Hidden mutations on gene pools (even when nothing manifests), plus manifested mutations written post-hoc (see "Mutations").

### Mutation, negative = genetic stabilization ✅
- **No new mutations**, and at birth the crossover is **biased toward identical pairs** (AA / aa).
- Mechanism: when the kitten picks one allele from each parent for a locus, and one parent's pick has an identical copy available in the other parent's pair, that identical copy gets extra weight. No alleles are invented; it only favours copies the parents already share.
- Trade-off by design: it fixes the traits a line already shares faster, **and** it surfaces shared recessive defects faster. High Medicine is the counter (below).

### Medicine (Health) ✅
- **Birth:** chance that a defect pair does **not manifest** at birth. The gene stays, so the kitten is still a carrier and passes it on.
- **Daily:** chance to **cure** diseases and traumatic disorders.
- **Daily:** a **very small** chance to **deactivate** genetic disorders (temporary, gene stays).
- Reduces disease spread chance (below).

### House fights ✅
- Each fight outcome has a chance to inflict a **traumatic disorder** on the loser (and a smaller one on the winner). Stat-based (e.g. CON, the stat gap between fighters).

### Disease spread ✅
- **Daily:** each ill cat has a chance to infect each other cat **in the same room**.
- Modified by Medicine (and the target's CON).

### Room scope ✅
- The house has **up to 5 rooms** plus an **outside room**. House stats are read **per room**: each cat's rolls use the stats of the room it is in.
- The **outside room** shows no stats in the UI, but it **still has them** and the code can read them. ❓ Optional: show its stats (fits with the hidden-furniture-stat icon work).

### Outside cats: new stimulation-based event ✅
Cats in the **outside room** roll daily, using the outside room's (hidden) stats.
- **Driven by the cat's actives and passives** ✅, not only by stats: e.g. a Hunter with charm or ranged-hunter abilities brings more food and succeeds more often; a Thief's stealth abilities lower the chance of being caught/injured and raise good results.
- Set **per ability/passive** through **new fields in their `.gon` definitions** (e.g. an `outside { hunt 2 stealth 1 }` block). Modded abilities opt in the same way.
- The game does **not** accept unknown fields, so this needs a separate **field merger** mod that handles the custom fields (keeps them away from the game's parser and exposes them to DLL mods).
- Furniture stats granted through passives count like any other furniture stats ✅: they go through the **normal furniture stat calculation**, which is the point.
| Roll | Driven by | Result |
|---|---|---|
| **Hunting / foraging** | Stimulation + stats (e.g. DEX, SPD, LCK) | brings food in, and/or eats outside (doesn't consume house food that day). **Survivalist** cats get a big bonus. |
| **Stays vs runs off** | Appeal | chance the cat does not run off; also whether it's fed |
| **Hurt vs healed** | Medicine and Mutation | traumatized or healed |
| **Disorder vs injury** | Mutation + stats (e.g. CON, DEX) on the activity | a traumatic disorder, or a plain injury |

## Behavior genes (brainwired-hidden)
- **Volatility (BV):** chance that a grant uses the **gene pools** (pools of the abilities the cat carries) instead of the normal (collar/class) pool.
- **Genetic behavior (GB):** extra weight for the cat's gene pools inside whichever pool won.
- **Drift (BD):** after the pick, chance to swap the picked ability for another from **that ability's pool**.
- Order: BV picks the pool → the roll (weighted by GB) → BD may swap.
- Applies to abilities, passives and disorders whenever they are picked at random or granted by an event (unless the grant is static), and to random activation.
- **Duplicates are allowed** ✅: a grant or random activation may offer an ability the cat already has, since some abilities are one-use and a second copy is worth having. Only the choices inside one offering (e.g. the 3 level-up options) are kept distinct from each other. Configurable (`allowDuplicateGrants`, default on).
- After the final pick, the gene-writing rules above run.

## Back-filling existing cats ✅ (post-hoc wave collapse)
- Process **newest generation first**. Living cats are the fixed points.
- Inherited traits are explained by genes that are consistent with their parents.
- For cats that have been through combat or events, their current abilities are then applied as post-hoc writes using the same "writing genes on selection" rules.
- Then walk **back** through parents and ancestors (graveyard records where they exist). Each parent must be able to supply its children's alleles and explain its own recorded traits.
- Every unobserved position is a wildcard, filled at random only with values that wouldn't change anything observed. When no ancestor could have supplied an allele, it is explained as a mutation.
- Numeric traits: the cat's current value is the fixed point; allele values and dominance flags are sampled so the resolved loci sum to it.
- Traumatic and disease disorders are **not** back-filled into genes (except pact traumatics).

## Game data facts (from classes.gon / advanced_classes.gon / mutation docs) ✅
**Pools come from class definitions** (`data/classes/classes.gon`, `advanced_classes.gon`). Other mods can patch them, so the mod **builds the ability → pool map at load time** from the loaded data, never hard-coded.
- 14 classes: Fighter, Hunter, Mage, Medic, Tank, Thief, **Colorless** (= collarless), Monk, Butcher, Druid, Tinkerer, Necromancer, Psychic, Jester.
- Per class: `attack_pool` (basic attacks), `ability_pool` (50 each; Colorless 108), `passive_pool` (25 each; Colorless 64), `starter_abilities`, `complicated_abilities` / `complicated_passives`, `stat_mods`, `levelup_stats`.
- **`ability_groups`** splits each class pool into `attack` / `defense` / `move` / `misc`. Useful sub-pools: drift can prefer the same group (an attack drifts to another attack).
- In vanilla data every ability and passive belongs to **exactly one** class pool, so ability → pool is unambiguous. Exceptions: basic attacks are shared with Jester's `attack_pool`; Jester's pools are mostly hard-coded; Colorless lists `BasicMelee` twice (duplicates act as weight).
- 4 ids exist both as an ability and a passive (`PowerUp`, `Protection`, `Shadow`, `Smash`), so gene ids are always looked up within their own category (abilities vs passives).
- A few abilities are in a class pool but in no group (Medic: Anoint, Enlighten, HallowedGround; Tank: RockTomb; Butcher: Crushinator; Psychic: MassHysteria) → treat as `misc`.

**Body parts** = the mutation files: `body`, `head`, `ears`, `eyes`, `eyebrows`, `mouth`, `legs`, `tail`, `texture`. Variants are numbered ids per part (e.g. body 300 = Rock Bod) with **tags**:
| Tag | Count | Default weight tier |
|---|---|---|
| `common` | 378 | Normal |
| `animal`, `bird`, `extra`, `food`, `melted` | 48 / 3 / 5 / 1 / 3 | Normal (mutations get no built-in advantage) |
| `birth_defect` (ids 700+) | 53 | Overriding |
- **All** part variants found in the data are genes, including parts that never appear in the stray pool (e.g. enemy-only parts). A separate planned mod lets enemy cats be brought home to pick up their mutations, so those parts are covered automatically.
- Paired parts: the game uses `legs` for both arms and legs; not a priority.

## Vanilla breeding furniture stats → genetics (proposed mapping)
Vanilla furniture keys (power = 1 normally, scaled per effect). The genetics engine replaces vanilla inheritance, so each key is re-pointed at the engine and keeps its meaning:
| Vanilla key | Genetics meaning |
|---|---|
| `InheritAbilityChance`, `InheritSecondAbilityChance`, `InheritPassiveChance`, `InheritDisorderChance` | chance that an inherited gene starts **activated** in a card slot at birth (genes are always inherited; this decides how many show) |
| `Inherit{Ability,Passive}FavorMom` / `FavorDad` | that parent's allele comes in **dominant** more often, so that parent's traits show more |
| `InheritAbilityFavorClass`, `InheritPassiveFavorClass` | when a parent passes one of its two alleles, the one from **that parent's class pool** is picked more often |
| `InheritPieceFavorMutation` | body crossover: a parent passes its **non-`common`** allele more often, **birth defects included** (a spoon of dirt in the honey) |
| `KittenChanceOfExtra<Stat>` / `ExtraRandomStat` | **+1** to that stat (or a random one) after the raw calculation, before the paired soft caps |
| `StrayChanceOfExtra<Stat>` / `ExtraRandomStat` ✅ | chance to **multiply some of that stat's alleles** when the stray is generated: wider divergence in **both** directions, and the multiplied alleles **may go beyond [−2, 2]**, so furniture matters. Simulated (×2 on hit): 50% chance → 4/5/6 = 12/72/12%, 3 and 7 = 2% each; 100% → 15/60/15%, 3 and 7 = 4% each, 2 and 8 ≈ 1%. **Both directions ✅** (more extreme strays, not just better ones). Players who push it to extremes only hurt their own fun. |
| other `Stray…` keys | bias the **genesis** genome of strays (a class ability/passive gene, a bonus passive gene) |
| breed/fight chance, fertility, lifespan, econ, poop, death | unchanged vanilla behaviour |
| `FurnitureEffectsBoost{Global,Room,Adjacent,StuffOnTop}` | **not touched** (they act in the furniture stat calculation on placement; maybe a later separate mod) |
| **Dropped** ✅ | `InheritStatFavorMom`, `InheritStatFavorDad`, `InheritStatFavorBest`, `KittenChanceOfMale`, `KittenChanceOfFemale`, `KittenChanceOfNeutral`: don't fit the gene model |
- Fertility and lifespan **are** numeric genes ✅ (vanilla logic, genetic value).
- **Self-stimulation** ✅ follows the stimulation logic above, with `InheritAbilityFavorClass` / `InheritPassiveFavorClass` as the weight influence.

## Companion mods (separate) ✅
- **Description extensions** (required): below.
- **Field merger** (required): lets data files add custom `.gon` fields (e.g. `outside { … }` on abilities) without breaking the game's parser.
- **Enemy cats at home** (optional, planned): bring enemy cats home to pick up their mutations.
- **Furniture amplifiers** (maybe later): genetics-aware `FurnitureEffectsBoost…`.

### Description extensions (separate required mod) ✅
Mewgenics has no way to add text to an existing description. A **separate small mod** hooks the description loader and lets data files declare **append-only** extensions (text added after the vanilla description, never above or replacing it). The genetics mod depends on it for gene/furniture/passive info (new furniture stat icons and lines, outside-activity notes on abilities, etc.).

## Open questions
1. Verify the [0, 1] ranges for libido, aggression, fertility, attraction, and lifespan's vanilla range.
2. House-stat formulas: placeholders until the vanilla curves are found in the exe.
