// All tunables in one place. Defaults follow the design doc; placeholders are marked.
// Loaded from the mod's own .gon config later.
#pragma once
#include <map>
#include <string>

namespace gen {

struct Config {
    // ----- genome shape -----
    int geneticMultiplier = 2;
    int slots[4] = {1, 4, 2, 2};          // basic attack, abilities, passives, disorders (verify vs cat struct)

    // ----- genesis -----
    double genesisSd = 0.5;               // allele ~ N(0, sd), clamped
    double genesisClamp = 2.0;
    double genesisDominantChance = 0.5;   // dominance flag of a fresh allele
    double defectAllelesPerInbred = 6.0;  // hidden recessive defects = round(vanilla inbred [0..1] x this) (placeholder)

    // ----- stats -----
    double statBaseline = 5.0;
    double softCapHigh = 7.0;
    double softCapLow = 3.0;

    // ----- other numeric traits: value = base + sum/sqrt(mult) * scale, clamped -----
    struct TraitMap { double base, scale, min, max; };
    std::map<std::string, TraitMap> traits = {
        {"libido",      {0.5, 0.25, 0.0, 1.0}},
        {"aggression",  {0.5, 0.25, 0.0, 1.0}},
        {"fertility",   {0.5, 0.25, 0.0, 1.0}},
        {"lifespan",    {1.0, 0.25, 0.0, 1e9}},   // placeholder: vanilla range unknown, treat as multiplier
        {"attr_female", {0.5, 0.25, 0.0, 1.0}},
        {"attr_male",   {0.5, 0.25, 0.0, 1.0}},
        {"attr_ditto",  {0.2, 0.25, 0.0, 1.0}},
        {"volatility",  {0.10, 0.08, 0.0, 1.0}},  // chance to use gene pools instead of the normal pool
        {"drift",       {0.05, 0.05, 0.0, 1.0}},  // chance to swap within the picked ability's pool
        {"genetic",     {2.0, 1.0, 0.0, 10.0}},   // weight multiplier for gene-carried entries
    };
    double attractionThreshold = 0.5;     // attracted to a gender if its attraction value >= this

    // ----- grants -----
    // Grants and random activation may offer an ability the cat already has (some abilities are
    // one-use, so a second copy is meaningful). Choices inside one offering are still distinct.
    bool allowDuplicateGrants = true;

    // ----- symmetry -----
    // symmetric if resolved(part) + resolved(general) > 0

    // ----- body weights -----
    double tierWeight[4] = {1.0, 2.0, 4.0, 10.0};   // Weak Normal Strong Overriding (placeholders)
    double bodyDomK = 3.0;                          // auto dominant score = W x bodyDomK

    // ----- gene writing -----
    double insertDominantChance = 0.5;    // new allele written dominant vs recessive

    // ----- inheritance biases (per unit of furniture power) -----
    double favorParentDomChance = 0.15;   // Inherit*FavorMom/Dad: chance the favoured parent's allele comes in dominant
    double favorClassWeight = 0.5;        // Inherit*FavorClass: extra pick weight for the parent's class-pool allele
    double favorMutationWeight = 0.5;     // InheritPieceFavorMutation: extra pick weight for non-common body alleles
    double stabilizeWeightPerNegMutation = 0.1; // negative Mutation: extra weight for an allele identical to the other parent's pick
    double mutationChancePerPosMutation = 0.01; // positive Mutation: chance of one hidden mutation per birth / day
    double activationBase[4] = {1.0, 0.20, 0.20, 0.05};  // chance each slot starts activated at birth (placeholders)
    double activationPerPower[4] = {0.0, 0.05, 0.05, 0.02}; // + per power of Inherit*Chance
    double kittenExtraStatChancePerPower = 0.10;  // KittenChanceOfExtra<Stat>: chance of +1
    double strayMultiplyChancePerPower = 0.25;    // StrayChanceOfExtra<Stat>: chance per allele to be multiplied
    double strayMultiplyFactor = 2.0;

    // ----- mutation targeting -----
    double hiddenMutationWeight = 3.0;    // shimmer etc.: hidden alleles this many times more likely than visible ones
};

// Room / furniture stats by name, as the game passes them ({name, value} pairs).
struct RoomStats {
    std::map<std::string, double> values;
    double get(const std::string& k) const { auto it = values.find(k); return it == values.end() ? 0.0 : it->second; }
};

} // namespace gen
