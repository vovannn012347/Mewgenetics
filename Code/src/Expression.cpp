#include "genetics/Expression.h"

#include <algorithm>
#include <cmath>

namespace gen {

// ======================= pools =======================

std::map<std::string, PoolLength> PoolLengths(const Genome& g, Brain cat, const GameData& data) {
    std::map<std::string, PoolLength> r;
    for (const auto& l : g.cat(cat).loci)
        for (int i = 0; i < 2; ++i) {
            std::string pool = data.poolOf(cat, l[i].id);
            if (pool.empty()) continue;
            if (l[i].dom) r[pool].dom++; else r[pool].rec++;
        }
    return r;
}

bool StrongerLength(const PoolLength& a, const PoolLength& b, Rng& rng) {
    if (a.dom != b.dom) return a.dom > b.dom;
    if (a.rec != b.rec) return a.rec > b.rec;
    return rng.coin();
}

std::string PickPoolByLength(const std::map<std::string, PoolLength>& lengths, Rng& rng,
                             const std::map<std::string, double>& extraWeight) {
    bool anyDom = false;
    for (auto& kv : lengths) if (kv.second.dom > 0) { anyDom = true; break; }
    std::vector<std::string> names;
    std::vector<double> w;
    for (auto& kv : lengths) {
        double base = anyDom ? kv.second.dom : kv.second.rec;
        auto it = extraWeight.find(kv.first);
        double extra = it == extraWeight.end() ? 0.0 : it->second;
        // Extra weight scales the pool's own weight (furniture favours what the cat already carries).
        double weight = base * (1.0 + extra);
        if (weight <= 0.0) continue;
        names.push_back(kv.first);
        w.push_back(weight);
    }
    int i = rng.weighted(w);
    return i < 0 ? std::string() : names[i];
}

// ======================= numeric =======================

double ResolveLocus(const NumLocus& l) {
    if (l.a.dom != l.b.dom) return l.a.dom ? l.a.v : l.b.v;
    return l.a.v + l.b.v;
}

double NumericSum(const NumLoci& loci) {
    double s = 0.0;
    for (auto& l : loci) s += ResolveLocus(l);
    return s;
}

double NumericNormalized(const Genome& g, const std::string& key) {
    auto it = g.numeric.find(key);
    if (it == g.numeric.end() || it->second.empty()) return 0.0;
    int m = std::max(1, g.multiplier);
    return NumericSum(it->second) / std::sqrt(static_cast<double>(m));
}

double TraitValue(const Genome& g, const std::string& key, const Config& cfg) {
    auto it = cfg.traits.find(key);
    if (it == cfg.traits.end()) return NumericNormalized(g, key);
    const auto& t = it->second;
    double v = t.base + NumericNormalized(g, key) * t.scale;
    return std::clamp(v, t.min, t.max);
}

std::set<Sex> Attraction(const Genome& g, const Config& cfg) {
    std::set<Sex> r;
    const Sex order[3] = {Sex::Female, Sex::Male, Sex::Ditto};
    for (int i = 0; i < 3; ++i)
        if (TraitValue(g, kAttractionKeys[i], cfg) >= cfg.attractionThreshold) r.insert(order[i]);
    return r;
}

// ======================= stats =======================

double RoundTowardsBaseline(double x, double baseline) {
    return x >= baseline ? std::floor(x) : std::ceil(x);
}

std::array<int, 7> RollKittenExtraStats(const RoomStats& room, const Config& cfg, Rng& rng) {
    static const char* kKeys[7] = {"KittenChanceOfExtraStr", "KittenChanceOfExtraDex", "KittenChanceOfExtraCon",
                                   "KittenChanceOfExtraInt", "KittenChanceOfExtraSpd", "KittenChanceOfExtraCha",
                                   "KittenChanceOfExtraLck"};
    std::array<int, 7> r{};
    for (int i = 0; i < 7; ++i)
        if (rng.chance(room.get(kKeys[i]) * cfg.kittenExtraStatChancePerPower)) r[i] += 1;
    if (rng.chance(room.get("KittenChanceOfExtraRandomStat") * cfg.kittenExtraStatChancePerPower)) r[rng.below(7)] += 1;
    return r;
}

StatResult ComputeStats(const Genome& g, const Config& cfg, const std::array<int, 7>& extra) {
    StatResult r;
    for (int i = 0; i < 7; ++i) {
        r.raw[i] = cfg.statBaseline + NumericNormalized(g, kStatKeys[i]);
        r.afterExtra[i] = r.raw[i] + extra[i];
    }
    // Paired soft caps, one pass from the step-2 values. Indices: str0 dex1 con2 int3 spd4 cha5 lck6.
    static const int kPartner[6] = {1, 0, 4, 5, 2, 3};   // str-dex, con-spd, int-cha
    r.afterCaps = r.afterExtra;
    auto overflow = [&](double v) {
        if (v > cfg.softCapHigh) return v - cfg.softCapHigh;   // positive: excess
        if (v < cfg.softCapLow) return v - cfg.softCapLow;     // negative: deficit
        return 0.0;
    };
    for (int i = 0; i < 6; ++i) {
        double d = overflow(r.afterExtra[i]);
        if (d != 0.0) r.afterCaps[kPartner[i]] -= d;   // excess subtracted, deficit (negative) added
    }
    double dl = overflow(r.afterExtra[6]);
    if (dl != 0.0)
        for (int i = 0; i < 6; ++i) r.afterCaps[i] -= dl / 6.0;
    for (int i = 0; i < 7; ++i)
        r.value[i] = static_cast<int>(RoundTowardsBaseline(r.afterCaps[i], cfg.statBaseline));
    return r;
}

// ======================= body =======================

double VariantWeight(const BodyVariant* v, const Config& cfg) {
    BodyTier t = v ? v->tier : BodyTier::Normal;
    return cfg.tierWeight[static_cast<int>(t)];
}

double VariantDomScore(const BodyVariant* v, const Config& cfg) {
    if (v && !v->domAuto) return v->domScore;
    return VariantWeight(v, cfg) * cfg.bodyDomK;
}

std::string SuppressKey(const std::string& part, int side, const std::string& id) {
    return part + "/" + std::to_string(side) + "/" + id;
}

std::set<std::string> SuppressedOn(const Genome& g, const std::string& part, int side) {
    std::set<std::string> r;
    std::string prefix = part + "/" + std::to_string(side) + "/";
    for (auto& k : g.suppressed)
        if (k.compare(0, prefix.size(), prefix) == 0) r.insert(k.substr(prefix.size()));
    return r;
}

std::string ResolveBodySide(const std::string& part, const IdLoci& side, const GameData& data,
                            const Config& cfg, Rng& rng, double* winnerScore,
                            const std::set<std::string>* skip) {
    std::map<std::string, double> score;
    for (const auto& l : side) {
        for (int i = 0; i < 2; ++i)
            if (l[i].dom) score[l[i].id] += VariantDomScore(data.variant(part, l[i].id), cfg);
        // Recessive counts only as a matching pair (aa) in one locus.
        if (!l.a.dom && !l.b.dom && l.a.id == l.b.id)
            score[l.a.id] += VariantWeight(data.variant(part, l.a.id), cfg);
    }
    std::string best;
    double bestScore = 0.0;
    int ties = 0;
    for (auto& kv : score) {
        if (kv.second <= 0.0 || kv.first.empty()) continue;
        if (skip && skip->count(kv.first)) continue;
        if (kv.second > bestScore) { best = kv.first; bestScore = kv.second; ties = 1; }
        else if (kv.second == bestScore) {
            // Reservoir-style coin flip across all tied variants.
            ++ties;
            if (rng.below(ties) == 0) best = kv.first;
        }
    }
    if (winnerScore) *winnerScore = bestScore;
    return best;
}

bool IsSymmetric(const Genome& g, const std::string& part) {
    auto it = g.body.find(part);
    if (it == g.body.end() || !it->second.paired) return false;
    return NumericSum(it->second.symmetry) + NumericSum(g.generalSymmetry) > 0.0;
}

BodyPartResult ResolveBodyPart(const Genome& g, const std::string& part, const GameData& data,
                               const Config& cfg, Rng& rng) {
    BodyPartResult r;
    auto it = g.body.find(part);
    if (it == g.body.end()) return r;
    const BodyPartGenes& bp = it->second;
    double s0 = 0.0, s1 = 0.0;
    auto skip0 = SuppressedOn(g, part, 0);
    r.side[0] = ResolveBodySide(part, bp.side[0], data, cfg, rng, &s0, &skip0);
    if (!bp.paired) return r;
    auto skip1 = SuppressedOn(g, part, 1);
    r.side[1] = ResolveBodySide(part, bp.side[1], data, cfg, rng, &s1, &skip1);
    r.symmetric = IsSymmetric(g, part);
    if (r.symmetric) {
        bool firstWins = s0 != s1 ? s0 > s1 : rng.coin();
        if (firstWins) r.side[1] = r.side[0]; else r.side[0] = r.side[1];
    }
    return r;
}

} // namespace gen
