// Genesis: genomes for cats that have no parents in the system (strays, starters), and genomes fitted to
// what an existing cat already shows (single-cat back-fill; pedigree back-fill builds on this).
#pragma once
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <vector>
#include "Config.h"
#include "GameData.h"
#include "Rng.h"
#include "Types.h"

namespace gen {

// What the game shows for a cat. Empty / NaN fields are unknown and get random genes.
struct Observed {
    std::array<std::vector<std::string>, kBrainCount> active;   // per category, by slot ("" = empty slot)
    std::map<std::string, int> stats;                           // str..lck: shown value (before class stat_mods)
    std::map<std::string, double> traits;                       // libido, aggression, ..., attr_* (game units)
    std::map<std::string, std::array<std::string, 2>> parts;    // part -> variant id per side (side 2 "" if unpaired)
    Sex sex = Sex::Male;
    std::string classPool;                                      // collar class ("Colorless" if none)
    double vanillaInbred = 0.0;                                 // only used here, as defect load
};

// Fresh alleles.
NumAllele FreshNum(const Config& cfg, Rng& rng);
IdAllele FreshBrain(Brain cat, const std::string& classPool, const GameData& data, const Config& cfg, Rng& rng);
IdAllele FreshBody(const std::string& part, const GameData& data, const Config& cfg, Rng& rng, bool commonOnly);

// Full genome. `strayRoom`: furniture stats for StrayChanceOf... keys (nullptr = none). Stray multiplication only
// applies to stats that are not observed (new strays whose stats the engine decides).
Genome GenesisFromObserved(const Observed& obs, const GameData& data, const Config& cfg, Rng& rng,
                           const RoomStats* strayRoom = nullptr);

// Adjust a numeric trait's alleles so its normalized value equals `target` (spread over all loci).
void FitNumeric(NumLoci& loci, int multiplier, double target);

} // namespace gen
