// Mutations as gene modifications. Hidden mutations change alleles even when nothing shows.
#pragma once
#include <string>
#include "Config.h"
#include "GameData.h"
#include "Rng.h"
#include "Types.h"

namespace gen {

enum class MutationScope {
    General,    // all id alleles (brain + body) plus the sex locus, laid out in one line
    BodyOnly,   // shimmer and similar: body alleles only
};

struct MutationReport {
    bool happened = false;
    bool visible = false;       // hit an allele that currently drives a slot / expressed part
    std::string where;          // "abilities", "body:ears:1", "sex", ...
    std::string from, to;
};

// One random mutation. Hidden alleles are Config::hiddenMutationWeight times more likely than visible ones.
// Numeric genes never mutate during life; the sex locus only in General scope.
MutationReport ApplyRandomMutation(Genome& g, MutationScope scope, const GameData& data,
                                   const Config& cfg, Rng& rng);

// Positive room Mutation stat: chance of one hidden mutation (call daily and at birth).
MutationReport MaybeMutate(Genome& g, double roomMutationStat, const GameData& data, const Config& cfg, Rng& rng);

} // namespace gen
