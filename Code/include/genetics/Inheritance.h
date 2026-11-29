// Breeding: one allele per locus from each parent, furniture biases, stabilization, sex, birth activation,
// defect manifestation (with Medicine suppression), birth mutations and extra-stat rolls.
#pragma once
#include <array>
#include <string>
#include <vector>
#include "Config.h"
#include "GameData.h"
#include "Rng.h"
#include "Types.h"

namespace gen {

struct ParentInfo {
    const Genome* genome = nullptr;
    std::string classPool;     // the parent's collar class ("Colorless" if none)
};

struct BreedInput {
    ParentInfo mother;         // the parent treated as "mom" for FavorMom (the female / ditto acting as mother)
    ParentInfo father;
    RoomStats room;            // breeding room's furniture stats (vanilla keys + Mutation/Health)
    double mutationStat = 0.0; // room Mutation ("Evolution"): > 0 mutates, < 0 stabilizes
    double medicineStat = 0.0; // room Health: chance a defect doesn't manifest at birth
    double medicineSuppressPerPoint = 0.05;  // placeholder until the vanilla curve is known
};

struct BreedResult {
    Genome child;
    std::array<int, 7> extraStatRolls{};   // feed into ComputeStats for the newborn
    std::vector<std::string> notes;        // diagnostics for the log
};

BreedResult Breed(const BreedInput& in, const GameData& data, const Config& cfg, Rng& rng);

} // namespace gen
