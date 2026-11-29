#include "genetics/Inheritance.h"

#include <algorithm>
#include "genetics/Behavior.h"
#include "genetics/Expression.h"
#include "genetics/Genesis.h"
#include "genetics/Mutation.h"

namespace gen {

namespace {

// Pick one of a parent's two alleles with weights.
template <class A, class W>
A PickFromParent(const Locus<A>& l, W weightOf, Rng& rng) {
    double w0 = weightOf(l.a), w1 = weightOf(l.b);
    return rng.unit() * (w0 + w1) < w0 ? l.a : l.b;
}

bool SameGene(const IdAllele& x, const IdAllele& y) { return x.id == y.id; }
bool SameGene(const NumAllele& x, const NumAllele& y) { return x.v == y.v; }

// Crossover of one list of loci. weightOf(parentIndex, allele) gives the pick weight inside one parent.
// Stabilization (negative Mutation): the second pick favours an allele identical to the first pick.
template <class A, class Fresh, class W>
std::vector<Locus<A>> Cross(const std::vector<Locus<A>>& mom, const std::vector<Locus<A>>& dad, size_t count,
                            W weightOf, Fresh fresh, double stabilize, double favorMomDom, double favorDadDom,
                            Rng& rng) {
    std::vector<Locus<A>> out(count);
    for (size_t i = 0; i < count; ++i) {
        A m = i < mom.size() ? PickFromParent(mom[i], [&](const A& a) { return weightOf(0, a); }, rng) : fresh();
        A d;
        if (i < dad.size()) {
            d = PickFromParent(dad[i], [&](const A& a) {
                double w = weightOf(1, a);
                if (stabilize > 0.0 && SameGene(a, m)) w *= 1.0 + stabilize;
                return w;
            }, rng);
        } else {
            d = fresh();
        }
        if (rng.chance(favorMomDom)) m.dom = true;
        if (rng.chance(favorDadDom)) d.dom = true;
        out[i].a = m;
        out[i].b = d;
    }
    return out;
}

std::string FavorKey(Brain cat, const char* who) {
    // Abilities and basic attacks use the ability keys; passives the passive keys; disorders have none.
    if (cat == Brain::Disorders) return std::string();
    return std::string(cat == Brain::Passives ? "InheritPassiveFavor" : "InheritAbilityFavor") + who;
}

} // namespace

BreedResult Breed(const BreedInput& in, const GameData& data, const Config& cfg, Rng& rng) {
    BreedResult res;
    const Genome& mom = *in.mother.genome;
    const Genome& dad = *in.father.genome;
    Genome& kid = res.child;
    kid.multiplier = std::max(1, cfg.geneticMultiplier);
    const int M = kid.multiplier;
    const double stabilize = in.mutationStat < 0.0 ? -in.mutationStat * cfg.stabilizeWeightPerNegMutation : 0.0;

    // ----- brain -----
    for (int b = 0; b < kBrainCount; ++b) {
        Brain cat = static_cast<Brain>(b);
        const std::string favorMomKey = FavorKey(cat, "Mom"), favorDadKey = FavorKey(cat, "Dad");
        const std::string favorClassKey = FavorKey(cat, "Class");
        const double pMom = favorMomKey.empty() ? 0.0 : in.room.get(favorMomKey) * cfg.favorParentDomChance;
        const double pDad = favorDadKey.empty() ? 0.0 : in.room.get(favorDadKey) * cfg.favorParentDomChance;
        const double classW = favorClassKey.empty() ? 0.0 : in.room.get(favorClassKey) * cfg.favorClassWeight;
        const std::string* classes[2] = {&in.mother.classPool, &in.father.classPool};

        auto weightOf = [&](int parent, const IdAllele& a) {
            double w = 1.0;
            if (classW > 0.0 && !classes[parent]->empty() && data.poolOf(cat, a.id) == *classes[parent]) w += classW;
            return w;
        };
        auto fresh = [&]() { return FreshBrain(cat, in.mother.classPool, data, cfg, rng); };
        BrainCategory& c = kid.brain[b];
        c.loci = Cross(mom.brain[b].loci, dad.brain[b].loci, static_cast<size_t>(cfg.slots[b] * M),
                       weightOf, fresh, stabilize, pMom, pDad, rng);
        c.active.assign(static_cast<size_t>(cfg.slots[b]), -1);
    }

    // ----- numeric (no furniture favour for stats: dropped by design) -----
    std::vector<std::string> keys;
    for (auto& kv : mom.numeric) keys.push_back(kv.first);
    for (auto& kv : dad.numeric) if (!mom.numeric.count(kv.first)) keys.push_back(kv.first);
    auto numW = [](int, const NumAllele&) { return 1.0; };
    auto freshNum = [&]() { return FreshNum(cfg, rng); };
    static const NumLoci kNone;
    for (auto& key : keys) {
        auto mi = mom.numeric.find(key), di = dad.numeric.find(key);
        kid.numeric[key] = Cross(mi == mom.numeric.end() ? kNone : mi->second,
                                 di == dad.numeric.end() ? kNone : di->second,
                                 static_cast<size_t>(M), numW, freshNum, stabilize, 0.0, 0.0, rng);
    }
    kid.generalSymmetry = Cross(mom.generalSymmetry, dad.generalSymmetry, static_cast<size_t>(M),
                                numW, freshNum, stabilize, 0.0, 0.0, rng);

    // ----- body -----
    const double mutW = in.room.get("InheritPieceFavorMutation") * cfg.favorMutationWeight;
    for (auto& part : data.bodyParts()) {
        BodyPartGenes bp;
        bp.paired = data.isPaired(part);
        auto mp = mom.body.find(part), dp = dad.body.find(part);
        static const BodyPartGenes kEmpty;
        const BodyPartGenes& mg = mp == mom.body.end() ? kEmpty : mp->second;
        const BodyPartGenes& dg = dp == dad.body.end() ? kEmpty : dp->second;
        auto weightOf = [&](int, const IdAllele& a) {
            const BodyVariant* v = data.variant(part, a.id);
            return 1.0 + ((mutW > 0.0 && v && v->isMutation()) ? mutW : 0.0);   // birth defects included
        };
        auto fresh = [&]() { IdAllele a = FreshBody(part, data, cfg, rng, true); return a; };
        for (int s = 0; s < (bp.paired ? 2 : 1); ++s)
            bp.side[s] = Cross(mg.side[s], dg.side[s], static_cast<size_t>(M), weightOf, fresh, stabilize, 0.0, 0.0, rng);
        if (bp.paired)
            bp.symmetry = Cross(mg.symmetry, dg.symmetry, static_cast<size_t>(M), numW, freshNum, stabilize, 0.0, 0.0, rng);
        kid.body[part] = bp;
    }

    // ----- sex: one chromosome from each parent -----
    kid.sex = {{mom.sex[rng.below(2)], dad.sex[rng.below(2)]}};

    // ----- birth mutation (positive Mutation) -----
    if (in.mutationStat > 0.0) {
        auto rep = MaybeMutate(kid, in.mutationStat, data, cfg, rng);
        if (rep.happened) res.notes.push_back("birth mutation " + rep.where + ": " + rep.from + " -> " + rep.to);
    }

    // ----- Medicine: defects that would manifest may be suppressed (genes stay) -----
    for (auto& kv : kid.body) {
        for (int s = 0; s < (kv.second.paired ? 2 : 1); ++s) {
            for (int guard = 0; guard < 4; ++guard) {
                auto skip = SuppressedOn(kid, kv.first, s);
                std::string w = ResolveBodySide(kv.first, kv.second.side[s], data, cfg, rng, nullptr, &skip);
                const BodyVariant* v = data.variant(kv.first, w);
                if (!v || !v->isDefect()) break;
                if (!rng.chance(in.medicineStat * in.medicineSuppressPerPoint)) break;
                kid.suppressed.insert(SuppressKey(kv.first, s, w));
                res.notes.push_back("defect suppressed by Medicine: " + kv.first + " " + w);
            }
        }
    }

    // ----- birth activation (Inherit...Chance furniture) -----
    auto activate = [&](Brain cat, int slot, double chance) {
        if (!rng.chance(chance)) return;
        int locus = -1;
        std::string id = PickRandomActivation(kid, cat, {}, data, cfg, rng, &locus);
        if (!id.empty() && locus >= 0) kid.cat(cat).active[slot] = locus;
    };
    auto chanceFor = [&](int b, const char* key) {
        return cfg.activationBase[b] + (key ? in.room.get(key) : 0.0) * cfg.activationPerPower[b];
    };
    activate(Brain::BasicAttack, 0, chanceFor(0, nullptr));
    activate(Brain::Abilities, 0, chanceFor(1, "InheritAbilityChance"));
    if (cfg.slots[1] > 1) activate(Brain::Abilities, 1, chanceFor(1, "InheritSecondAbilityChance"));
    activate(Brain::Passives, 0, chanceFor(2, "InheritPassiveChance"));

    // Genetic disorders: a matching recessive pair (aa) manifests, like body defects; otherwise roll.
    {
        BrainCategory& c = kid.cat(Brain::Disorders);
        int slot = 0;
        for (int li = 0; li < static_cast<int>(c.loci.size()) && slot < cfg.slots[3]; ++li) {
            const IdLocus& l = c.loci[li];
            bool pair = !l.a.id.empty() && l.a.id == l.b.id && !l.a.dom && !l.b.dom;
            bool dominant = (l.a.dom && !l.a.id.empty()) || (l.b.dom && !l.b.id.empty());
            if (!pair && !dominant) continue;
            if (pair && rng.chance(in.medicineStat * in.medicineSuppressPerPoint)) continue;
            if (dominant && !pair && !rng.chance(chanceFor(3, "InheritDisorderChance"))) continue;
            c.active[slot++] = li;
        }
    }

    // ----- KittenChanceOfExtra<Stat> -----
    res.extraStatRolls = RollKittenExtraStats(in.room, cfg, rng);
    return res;
}

} // namespace gen
