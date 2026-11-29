// Reading a genome: pool weights, numeric traits, stats, body parts, symmetry, sex, attraction.
#pragma once
#include <array>
#include <map>
#include <set>
#include <string>
#include "Config.h"
#include "GameData.h"
#include "Rng.h"
#include "Types.h"

namespace gen {

// ---------- pools ("length") ----------
struct PoolLength { int dom = 0; int rec = 0; };

// Dominant / recessive allele counts per pool within one category of one cat.
std::map<std::string, PoolLength> PoolLengths(const Genome& g, Brain cat, const GameData& data);

// Strength comparison: more dominant length -> more recessive length -> coin flip.
// Returns true if `a` wins.
bool StrongerLength(const PoolLength& a, const PoolLength& b, Rng& rng);

// Weighted pool pick: weights = dominant length (recessive length if no dominants at all),
// plus optional extra weight per pool (e.g. FavorClass furniture). "" if nothing to pick.
std::string PickPoolByLength(const std::map<std::string, PoolLength>& lengths, Rng& rng,
                             const std::map<std::string, double>& extraWeight = {});

// ---------- numeric ----------
double ResolveLocus(const NumLocus& l);               // dom+rec -> dom value; same dominance -> sum
double NumericSum(const NumLoci& loci);
// Sum of resolved loci divided by sqrt(multiplier): same typical spread at any multiplier.
double NumericNormalized(const Genome& g, const std::string& key);

// Other numeric traits mapped through Config::traits (base + normalized * scale, clamped).
double TraitValue(const Genome& g, const std::string& key, const Config& cfg);

// Genders this cat is attracted to (straight / gay / bi falls out of this).
std::set<Sex> Attraction(const Genome& g, const Config& cfg);

// ---------- stats ----------
struct StatResult {
    std::array<double, 7> raw{};        // 5 + normalized
    std::array<double, 7> afterExtra{}; // + KittenChanceOfExtra rolls
    std::array<double, 7> afterCaps{};  // paired soft caps applied (one pass)
    std::array<int, 7> value{};         // rounded towards 5 (before class stat_mods)
};

double RoundTowardsBaseline(double x, double baseline);   // 6.9 -> 6, 3.2 -> 4 (baseline 5)

// extraStatRolls: +1 per stat index from KittenChanceOfExtra furniture (computed by the caller at birth;
// pass all zeros for existing cats).
StatResult ComputeStats(const Genome& g, const Config& cfg, const std::array<int, 7>& extraStatRolls);

// Rolls the KittenChanceOfExtra<Stat> / ExtraRandomStat furniture at birth.
std::array<int, 7> RollKittenExtraStats(const RoomStats& room, const Config& cfg, Rng& rng);

// ---------- body ----------
double VariantWeight(const BodyVariant* v, const Config& cfg);      // W (recessive score)
double VariantDomScore(const BodyVariant* v, const Config& cfg);    // set score or W x bodyDomK

// Score every variant on one side and return the winner ("" if nothing scores: caller keeps the current part).
// `skip`: variant ids not allowed to express on this side (Medicine-suppressed defects).
std::string ResolveBodySide(const std::string& part, const IdLoci& side, const GameData& data,
                            const Config& cfg, Rng& rng, double* winnerScore = nullptr,
                            const std::set<std::string>* skip = nullptr);
std::string SuppressKey(const std::string& part, int side, const std::string& id);
std::set<std::string> SuppressedOn(const Genome& g, const std::string& part, int side);

struct BodyPartResult {
    std::string side[2];   // variant ids; side[1] empty for unpaired parts
    bool symmetric = false;
};
BodyPartResult ResolveBodyPart(const Genome& g, const std::string& part, const GameData& data,
                               const Config& cfg, Rng& rng);

bool IsSymmetric(const Genome& g, const std::string& part);

} // namespace gen
