// Mewgenics Genetics - core types.
// Game-independent C++17. The Mewjector layer fills GameData / BreedContext and calls the engine.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace gen {

// ---------- alleles & loci ----------
struct IdAllele {
    std::string id;     // ability / passive / disorder id, or body variant id ("300")
    bool dom = false;   // true = dominant (active), false = recessive (dormant)
    bool operator==(const IdAllele& o) const { return id == o.id && dom == o.dom; }
};

struct NumAllele {
    double v = 0.0;     // usually [-2, 2]; stray furniture may push beyond
    bool dom = false;
};

template <class A>
struct Locus {
    A a, b;
    A& operator[](int i) { return i == 0 ? a : b; }
    const A& operator[](int i) const { return i == 0 ? a : b; }
};

using IdLocus  = Locus<IdAllele>;
using NumLocus = Locus<NumAllele>;
using IdLoci   = std::vector<IdLocus>;
using NumLoci  = std::vector<NumLocus>;

// ---------- brainwired categories ----------
enum class Brain : int { BasicAttack = 0, Abilities = 1, Passives = 2, Disorders = 3 };
constexpr int kBrainCount = 4;
const char* BrainKey(Brain b);        // "basic_attack", "abilities", ...
const char* BrainActiveKey(Brain b);  // "attack_active", "abilities_active", ...

struct BrainCategory {
    IdLoci loci;               // slots x genetic_multiplier loci
    std::vector<int> active;   // active[slot] = locus index driving that slot, -1 = empty slot
};

// ---------- body ----------
struct BodyPartGenes {
    bool paired = false;
    IdLoci side[2];            // unpaired parts use side[0] only
    NumLoci symmetry;          // paired parts only
};

// ---------- sex ----------
// One locus, no multiplier, no dominance. XX female, XY male, YY ditto.
enum class Sex { Female, Male, Ditto };

// ---------- genome ----------
struct Genome {
    int version = 1;
    int multiplier = 2;
    std::array<BrainCategory, kBrainCount> brain;
    // Numeric traits by key: str dex con int spd cha lck, libido aggression fertility lifespan,
    // attr_female attr_male attr_ditto, volatility drift genetic.
    std::map<std::string, NumLoci> numeric;
    NumLoci generalSymmetry;
    std::map<std::string, BodyPartGenes> body;   // body head ears eyes eyebrows mouth legs tail texture
    std::array<char, 2> sex{{'X', 'Y'}};
    // Body defects that Medicine kept from manifesting at birth: "part/side/variantId".
    // The genes stay (the cat is a carrier); only expression is skipped.
    std::set<std::string> suppressed;

    BrainCategory& cat(Brain b) { return brain[static_cast<int>(b)]; }
    const BrainCategory& cat(Brain b) const { return brain[static_cast<int>(b)]; }
};

Sex SexOf(const Genome& g);

// Stat keys in fixed order (pairs: str-dex, con-spd, cha-int; lck antagonist of all).
extern const std::array<const char*, 7> kStatKeys;
extern const std::array<const char*, 4> kTraitKeys;     // libido aggression fertility lifespan
extern const std::array<const char*, 3> kAttractionKeys; // attr_female attr_male attr_ditto
extern const std::array<const char*, 3> kBehaviorKeys;   // volatility drift genetic

} // namespace gen
