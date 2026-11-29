#include "genetics/Genesis.h"

#include <algorithm>
#include "genetics/Expression.h"

namespace gen {

NumAllele FreshNum(const Config& cfg, Rng& rng) {
    double v = std::clamp(rng.normal(0.0, cfg.genesisSd), -cfg.genesisClamp, cfg.genesisClamp);
    return {v, rng.chance(cfg.genesisDominantChance)};
}

IdAllele FreshBrain(Brain cat, const std::string& classPool, const GameData& data, const Config& cfg, Rng& rng) {
    if (cat == Brain::Disorders) return {"", false};   // no disorder gene unless defect load / observed
    // Half from the cat's class pool, half collarless (Colorless). Falls back to any pool.
    std::string pool = (!classPool.empty() && rng.coin()) ? classPool : std::string("Colorless");
    auto* m = &data.members(cat, pool);
    if (m->empty()) {
        auto pools = data.pools(cat);
        if (pools.empty()) return {"", false};
        m = &data.members(cat, pools[rng.below(static_cast<int>(pools.size()))]);
        if (m->empty()) return {"", false};
    }
    return {(*m)[rng.below(static_cast<int>(m->size()))], rng.chance(cfg.genesisDominantChance)};
}

IdAllele FreshBody(const std::string& part, const GameData& data, const Config& cfg, Rng& rng, bool commonOnly) {
    std::vector<const BodyVariant*> c;
    for (auto& v : data.variants(part))
        if (!v.isDefect() && (!commonOnly || !v.isMutation())) c.push_back(&v);
    if (c.empty()) return {"", false};
    return {c[rng.below(static_cast<int>(c.size()))]->id, rng.chance(cfg.genesisDominantChance)};
}

void FitNumeric(NumLoci& loci, int multiplier, double target) {
    if (loci.empty()) return;
    double need = target * std::sqrt(static_cast<double>(std::max(1, multiplier))) - NumericSum(loci);
    double per = need / static_cast<double>(loci.size());
    for (auto& l : loci) {
        if (l.a.dom != l.b.dom) (l.a.dom ? l.a : l.b).v += per;   // only the dominant allele counts
        else { l.a.v += per / 2.0; l.b.v += per / 2.0; }          // both count (summed)
    }
}

namespace {

double StatTarget(int shown, double baseline, Rng& rng) {
    // Inverse of "round towards baseline": pick a raw value that rounds to `shown`.
    double lo, hi;
    if (shown > baseline) { lo = shown; hi = shown + 1.0; }
    else if (shown < baseline) { lo = shown - 1.0; hi = shown; }
    else { lo = baseline - 1.0; hi = baseline + 1.0; }
    const double eps = 1e-3;
    return lo + eps + rng.unit() * (hi - lo - 2 * eps);
}

void StrayMultiply(NumLoci& loci, double power, const Config& cfg, Rng& rng) {
    double p = power * cfg.strayMultiplyChancePerPower;
    if (p <= 0.0) return;
    for (auto& l : loci)
        for (int i = 0; i < 2; ++i)
            if (rng.chance(p)) l[i].v *= cfg.strayMultiplyFactor;   // may exceed [-2, 2]: intended
}

} // namespace

Genome GenesisFromObserved(const Observed& obs, const GameData& data, const Config& cfg, Rng& rng,
                           const RoomStats* strayRoom) {
    Genome g;
    g.multiplier = std::max(1, cfg.geneticMultiplier);
    const int M = g.multiplier;

    // ----- brain -----
    for (int b = 0; b < kBrainCount; ++b) {
        Brain cat = static_cast<Brain>(b);
        BrainCategory& c = g.brain[b];
        const int slots = cfg.slots[b];
        c.loci.resize(static_cast<size_t>(slots * M));
        for (auto& l : c.loci) { l.a = FreshBrain(cat, obs.classPool, data, cfg, rng); l.b = FreshBrain(cat, obs.classPool, data, cfg, rng); }
        c.active.assign(static_cast<size_t>(slots), -1);
        std::vector<int> freeLoci;
        for (int i = 0; i < static_cast<int>(c.loci.size()); ++i) freeLoci.push_back(i);
        const auto& shown = obs.active[b];
        for (int s = 0; s < slots && s < static_cast<int>(shown.size()); ++s) {
            if (shown[s].empty() || freeLoci.empty()) continue;
            int k = rng.below(static_cast<int>(freeLoci.size()));
            int li = freeLoci[k];
            freeLoci.erase(freeLoci.begin() + k);
            c.loci[li].a = {shown[s], true};                                   // observed entry, dominant
            if (c.loci[li].b.id == shown[s]) c.loci[li].b.dom = true;
            c.active[s] = li;
        }
    }

    // ----- numeric -----
    auto makeNum = [&](const std::string& key) {
        NumLoci loci(static_cast<size_t>(M));
        for (auto& l : loci) { l.a = FreshNum(cfg, rng); l.b = FreshNum(cfg, rng); }
        return loci;
    };
    static const char* kStrayKeys[7] = {"StrayChanceOfExtraStr", "StrayChanceOfExtraDex", "StrayChanceOfExtraCon",
                                        "StrayChanceOfExtraInt", "StrayChanceOfExtraSpd", "StrayChanceOfExtraCha",
                                        "StrayChanceOfExtraLck"};
    int randomStat = rng.below(7);
    for (int i = 0; i < 7; ++i) {
        const std::string key = kStatKeys[i];
        NumLoci loci = makeNum(key);
        auto it = obs.stats.find(key);
        if (it != obs.stats.end()) {
            FitNumeric(loci, M, StatTarget(it->second, cfg.statBaseline, rng) - cfg.statBaseline);
        } else if (strayRoom) {
            double power = strayRoom->get(kStrayKeys[i]);
            if (i == randomStat) power += strayRoom->get("StrayChanceOfExtraRandomStat");
            StrayMultiply(loci, power, cfg, rng);
        }
        g.numeric[key] = loci;
    }
    auto traitKeys = std::vector<std::string>(kTraitKeys.begin(), kTraitKeys.end());
    traitKeys.insert(traitKeys.end(), kAttractionKeys.begin(), kAttractionKeys.end());
    traitKeys.insert(traitKeys.end(), kBehaviorKeys.begin(), kBehaviorKeys.end());
    for (auto& key : traitKeys) {
        NumLoci loci = makeNum(key);
        auto it = obs.traits.find(key);
        auto tm = cfg.traits.find(key);
        if (it != obs.traits.end() && !std::isnan(it->second) && tm != cfg.traits.end() && tm->second.scale != 0.0)
            FitNumeric(loci, M, (it->second - tm->second.base) / tm->second.scale);
        g.numeric[key] = loci;
    }

    // ----- body -----
    g.generalSymmetry = makeNum("general_symmetry");
    for (auto& part : data.bodyParts()) {
        BodyPartGenes bp;
        bp.paired = data.isPaired(part);
        auto ob = obs.parts.find(part);
        for (int s = 0; s < (bp.paired ? 2 : 1); ++s) {
            bp.side[s].resize(static_cast<size_t>(M));
            std::string want = (ob != obs.parts.end()) ? ob->second[s] : std::string();
            for (auto& l : bp.side[s]) {
                // Hidden variety as recessive, non-matching pairs (silent carriers).
                l.a = FreshBody(part, data, cfg, rng, false); l.a.dom = false;
                l.b = FreshBody(part, data, cfg, rng, false); l.b.dom = false;
                if (l.a.id == l.b.id) l.b = FreshBody(part, data, cfg, rng, true), l.b.dom = false;
            }
            if (want.empty()) want = FreshBody(part, data, cfg, rng, true).id;
            if (!want.empty()) bp.side[s][rng.below(M)].a = {want, true};
        }
        if (bp.paired) {
            bp.symmetry = makeNum("symmetry");
            bool wantSym = ob != obs.parts.end() && !ob->second[0].empty() && ob->second[0] == ob->second[1];
            double total = NumericSum(bp.symmetry) + NumericSum(g.generalSymmetry);
            if ((total > 0.0) != wantSym) {
                // Push the part's own symmetry across zero (general symmetry is shared by all parts).
                double partTarget = (wantSym ? 0.25 : -0.25) - NumericSum(g.generalSymmetry);
                FitNumeric(bp.symmetry, 1, partTarget);
            }
        }
        g.body[part] = bp;
    }

    // ----- defect load (vanilla inbred number, genesis only) -----
    int defects = static_cast<int>(std::lround(std::clamp(obs.vanillaInbred, 0.0, 1.0) * cfg.defectAllelesPerInbred));
    for (int d = 0; d < defects; ++d) {
        // Pick a random part with defect variants and hide one recessive copy (a carrier, not expressed).
        std::vector<std::pair<std::string, const BodyVariant*>> pool;
        for (auto& part : data.bodyParts())
            for (auto& v : data.variants(part)) if (v.isDefect()) pool.push_back({part, &v});
        if (pool.empty()) break;
        auto& pick = pool[rng.below(static_cast<int>(pool.size()))];
        BodyPartGenes& bp = g.body[pick.first];
        int s = bp.paired ? rng.below(2) : 0;
        if (bp.side[s].empty()) continue;
        IdLocus& l = bp.side[s][rng.below(static_cast<int>(bp.side[s].size()))];
        IdAllele& slot = l.a.dom ? l.b : l.a;                 // never overwrite the expressing allele
        slot = {pick.second->id, false};
        if (l.a.id == l.b.id && !l.a.dom && !l.b.dom) l.b = FreshBody(pick.first, data, cfg, rng, true), l.b.dom = false;
    }

    // ----- sex -----
    switch (obs.sex) {
    case Sex::Female: g.sex = {{'X', 'X'}}; break;
    case Sex::Male:   g.sex = {{'X', 'Y'}}; break;
    case Sex::Ditto:  g.sex = {{'Y', 'Y'}}; break;
    }
    return g;
}

} // namespace gen
