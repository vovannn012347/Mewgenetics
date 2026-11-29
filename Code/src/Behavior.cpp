#include "genetics/Behavior.h"

#include <algorithm>
#include "genetics/Expression.h"
#include "genetics/GeneWriter.h"

namespace gen {

namespace {

std::set<std::string> CarriedIds(const Genome& g, Brain cat) {
    std::set<std::string> r;
    for (auto& l : g.cat(cat).loci) { r.insert(l.a.id); r.insert(l.b.id); }
    r.erase("");
    return r;
}

bool IsActiveLocus(const BrainCategory& c, int locus) {
    return std::find(c.active.begin(), c.active.end(), locus) != c.active.end();
}

std::string PickInPool(const std::vector<std::string>& members, const std::set<std::string>& exclude,
                       const std::set<std::string>& carried, double geneticWeight, Rng& rng) {
    std::vector<std::string> ids;
    std::vector<double> w;
    for (auto& id : members) {          // duplicates in a pool act as extra weight
        if (exclude.count(id)) continue;
        ids.push_back(id);
        w.push_back(carried.count(id) ? geneticWeight : 1.0);
    }
    int i = rng.weighted(w);
    return i < 0 ? std::string() : ids[i];
}

std::string ApplyDrift(const std::string& picked, Brain cat, const std::set<std::string>& exclude,
                       const GameData& data, const Config& cfg, const Genome& g, Rng& rng) {
    if (picked.empty() || !rng.chance(TraitValue(g, "drift", cfg))) return picked;
    std::string pool = data.poolOf(cat, picked), group = data.groupOf(cat, picked);
    if (pool.empty()) return picked;
    std::vector<std::string> same, any;
    for (auto& id : data.members(cat, pool)) {
        if (id == picked || exclude.count(id)) continue;
        any.push_back(id);
        if (data.groupOf(cat, id) == group) same.push_back(id);
    }
    auto& from = same.empty() ? any : same;
    return from.empty() ? picked : from[rng.below(static_cast<int>(from.size()))];
}

} // namespace

std::string PickGrant(const Genome& g, const GrantRequest& req, const GameData& data,
                      const Config& cfg, Rng& rng) {
    if (req.isStatic) return req.staticId;

    const auto carried = CarriedIds(g, req.cat);
    const double gw = TraitValue(g, "genetic", cfg);

    // Volatility: gene pools instead of the normal pool.
    std::string pool = req.normalPool;
    if (pool.empty() || rng.chance(TraitValue(g, "volatility", cfg))) {
        std::string genePool = PickPoolByLength(PoolLengths(g, req.cat, data), rng, req.poolWeight);
        if (!genePool.empty()) pool = genePool;
    }
    if (pool.empty()) return std::string();

    std::string picked = PickInPool(data.members(req.cat, pool), req.exclude, carried, gw, rng);
    if (picked.empty() && pool != req.normalPool && !req.normalPool.empty())
        picked = PickInPool(data.members(req.cat, req.normalPool), req.exclude, carried, gw, rng);
    return ApplyDrift(picked, req.cat, req.exclude, data, cfg, g, rng);
}

std::vector<std::string> PickGrantChoices(const Genome& g, GrantRequest req, int count, const GameData& data,
                                          const Config& cfg, Rng& rng) {
    std::vector<std::string> out;
    for (int i = 0; i < count; ++i) {
        std::string id = PickGrant(g, req, data, cfg, rng);
        if (id.empty()) break;
        out.push_back(id);
        req.exclude.insert(id);
    }
    return out;
}

std::string PickRandomActivation(const Genome& g, Brain cat, const std::map<std::string, double>& poolWeight,
                                 const GameData& data, const Config& cfg, Rng& rng, int* locusOut) {
    const BrainCategory& c = g.cat(cat);
    // Candidate alleles: in loci that don't drive a slot yet. Ids already shown in another slot are
    // skipped only when duplicates are disabled (one-use abilities make a second copy worthwhile).
    std::set<std::string> shown;
    if (!cfg.allowDuplicateGrants)
        for (int li : c.active)
            if (li >= 0 && li < static_cast<int>(c.loci.size())) { shown.insert(c.loci[li].a.id); shown.insert(c.loci[li].b.id); }

    std::map<std::string, std::vector<std::pair<int, IdAllele>>> byPool;   // pool -> (locus, allele)
    std::map<std::string, PoolLength> lengths;
    for (int li = 0; li < static_cast<int>(c.loci.size()); ++li) {
        if (IsActiveLocus(c, li)) continue;
        for (int i = 0; i < 2; ++i) {
            const IdAllele& a = c.loci[li][i];
            if (a.id.empty() || shown.count(a.id)) continue;
            std::string pool = data.poolOf(cat, a.id);
            if (pool.empty()) continue;
            byPool[pool].push_back({li, a});
            if (a.dom) lengths[pool].dom++; else lengths[pool].rec++;
        }
    }
    std::string pool = PickPoolByLength(lengths, rng, poolWeight);
    if (pool.empty()) return std::string();

    // Volatility / genetic behavior / drift on top of the pick, restricted to what the cat carries.
    GrantRequest req;
    req.cat = cat;
    req.normalPool = pool;
    req.exclude = shown;
    req.poolWeight = poolWeight;
    std::string id = PickGrant(g, req, data, cfg, rng);

    // Must be a gene the cat actually carries in a free locus; otherwise fall back to a dominant-weighted carried gene.
    for (auto& kv : byPool)
        for (auto& e : kv.second)
            if (e.second.id == id) { if (locusOut) *locusOut = e.first; return id; }
    auto& cands = byPool[pool];
    std::vector<double> w;
    for (auto& e : cands) w.push_back(e.second.dom ? 2.0 : 1.0);
    int k = rng.weighted(w);
    if (k < 0) return std::string();
    if (locusOut) *locusOut = cands[k].first;
    return cands[k].second.id;
}

std::string SelfStimulate(Genome& g, Brain cat, int emptySlot, double selfStimChance,
                          const std::map<std::string, double>& favorClass,
                          const GameData& data, const Config& cfg, Rng& rng) {
    if (!rng.chance(selfStimChance)) return std::string();
    int locus = -1;
    std::string id = PickRandomActivation(g, cat, favorClass, data, cfg, rng, &locus);
    if (id.empty()) return id;
    BrainCategory& c = g.cat(cat);
    if (static_cast<int>(c.active.size()) <= emptySlot) c.active.resize(static_cast<size_t>(emptySlot) + 1, -1);
    c.active[emptySlot] = locus;
    return id;
}

std::vector<std::pair<std::string, double>> TeachCandidates(const Genome& kitten, Brain cat,
                                                            const std::vector<TeacherAbility>& teacher) {
    std::map<std::string, bool> carriedDom;   // id -> carried dominant anywhere?
    for (auto& l : kitten.cat(cat).loci)
        for (int i = 0; i < 2; ++i)
            if (!l[i].id.empty()) carriedDom[l[i].id] = carriedDom[l[i].id] || l[i].dom;
    std::vector<std::pair<std::string, double>> out;
    for (auto& t : teacher) {
        auto it = carriedDom.find(t.id);
        if (it == carriedDom.end()) continue;
        double w = 1.0;
        if (it->second) w *= 2.0;
        if (t.tier > 1) w *= 2.0;
        out.push_back({t.id, w});
    }
    return out;
}

double TeachChance(const std::array<int, 7>& t, const std::array<int, 7>& k) {
    // Indices: str0 dex1 con2 int3 spd4 cha5 lck6. Placeholder weights until tuned.
    auto othersAvg = [](const std::array<int, 7>& s) { return (s[0] + s[1] + s[2] + s[4] + s[6]) / 5.0; };
    double score = 0.04 * (t[3] + t[5]) + 0.04 * k[3] + 0.01 * (othersAvg(t) + othersAvg(k));
    return std::clamp(score - 0.4, 0.0, 0.9);
}

} // namespace gen
