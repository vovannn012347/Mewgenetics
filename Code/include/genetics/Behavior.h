// Picking what a cat gets: grants (level-up, events), random activation (in-house stimulation),
// self-stimulation and teaching. Behavior genes: volatility -> pool, genetic behavior -> weight, drift -> swap.
#pragma once
#include <array>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "Config.h"
#include "GameData.h"
#include "Rng.h"
#include "Types.h"

namespace gen {

struct GrantRequest {
    Brain cat = Brain::Abilities;
    std::string normalPool;                    // collar/class pool for this grant ("" = gene pools only)
    bool isStatic = false;                     // static grants bypass the behavior genes
    std::string staticId;
    std::set<std::string> exclude;             // ids not to pick. Duplicates of owned abilities are allowed
                                               // (cfg.allowDuplicateGrants); PickGrantChoices adds earlier
                                               // choices here so one offering stays distinct.
    std::map<std::string, double> poolWeight;  // furniture ...FavorClass: extra weight per pool
};

// Volatility picks the pool (gene pools vs normal pool), genetic behavior weights gene-carried entries,
// drift may swap the pick for another entry of the same pool (same group preferred). "" if nothing.
std::string PickGrant(const Genome& g, const GrantRequest& req, const GameData& data,
                      const Config& cfg, Rng& rng);

// Several distinct picks (e.g. a level-up offering 3 choices). Choices differ from each other,
// but may repeat abilities the cat already has.
std::vector<std::string> PickGrantChoices(const Genome& g, GrantRequest req, int count, const GameData& data,
                                          const Config& cfg, Rng& rng);

// Random activation of a not-yet-active gene (in-house stimulation, birth activation).
// Pool by length (+ furniture FavorClass), then the grant logic above restricted to genes the cat carries
// in non-active loci. An id already shown in another slot can be activated again unless
// cfg.allowDuplicateGrants is false. Returns the chosen id ("" if none) and the locus that carries it.
std::string PickRandomActivation(const Genome& g, Brain cat, const std::map<std::string, double>& poolWeight,
                                 const GameData& data, const Config& cfg, Rng& rng, int* locusOut);

// ----- self-stimulation -----
// Daily: chance the cat self-stimulates (vanilla stimulation chance computed by the caller),
// then FavorClass-weighted random activation. Returns the activated id or "".
std::string SelfStimulate(Genome& g, Brain cat, int emptySlot, double selfStimChance,
                          const std::map<std::string, double>& favorClass,
                          const GameData& data, const Config& cfg, Rng& rng);

// ----- teaching -----
struct TeacherAbility { std::string id; int tier = 1; };   // an ability the teacher has ACTIVE

// Which of the teacher's active abilities the kitten could learn, with weights:
// kitten carries it (dominant or dormant); dominant x2; teacher tier > 1 x2.
std::vector<std::pair<std::string, double>> TeachCandidates(const Genome& kitten, Brain cat,
                                                            const std::vector<TeacherAbility>& teacher);

// Placeholder chance that teaching happens at all (teacher INT+CHA, kitten INT, both other-stat averages).
double TeachChance(const std::array<int, 7>& teacherStats, const std::array<int, 7>& kittenStats);

} // namespace gen
