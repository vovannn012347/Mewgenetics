#include "genetics/Mutation.h"

#include <algorithm>
#include "genetics/Expression.h"

namespace gen {

namespace {

struct Target {
    enum Kind { BrainAllele, BodyAllele, SexChromosome } kind;
    Brain cat = Brain::Abilities;
    std::string part;
    int side = 0;
    IdAllele* allele = nullptr;
    char* chromosome = nullptr;
    bool visible = false;
};

std::string RandomOtherBrainId(Brain cat, const std::string& current, const GameData& data, Rng& rng) {
    // 70%: another entry of the same pool (a sideways step); 30%: anything in the category.
    std::string pool = data.poolOf(cat, current);
    if (!pool.empty() && rng.chance(0.7)) {
        auto& m = data.members(cat, pool);
        std::vector<std::string> c;
        for (auto& id : m) if (id != current) c.push_back(id);
        if (!c.empty()) return c[rng.below(static_cast<int>(c.size()))];
    }
    auto pools = data.pools(cat);
    if (pools.empty()) return current;
    auto& m = data.members(cat, pools[rng.below(static_cast<int>(pools.size()))]);
    if (m.empty()) return current;
    std::string id = m[rng.below(static_cast<int>(m.size()))];
    return id;
}

std::string RandomOtherVariant(const std::string& part, const std::string& current, const GameData& data, Rng& rng) {
    auto& vs = data.variants(part);
    std::vector<const BodyVariant*> c;
    for (auto& v : vs) if (v.id != current) c.push_back(&v);
    if (c.empty()) return current;
    return c[rng.below(static_cast<int>(c.size()))]->id;
}

} // namespace

MutationReport ApplyRandomMutation(Genome& g, MutationScope scope, const GameData& data,
                                   const Config& cfg, Rng& rng) {
    MutationReport rep;
    std::vector<Target> line;

    if (scope == MutationScope::General) {
        for (int b = 0; b < kBrainCount; ++b) {
            BrainCategory& c = g.brain[b];
            for (int li = 0; li < static_cast<int>(c.loci.size()); ++li) {
                bool vis = std::find(c.active.begin(), c.active.end(), li) != c.active.end();
                for (int i = 0; i < 2; ++i) {
                    Target t{Target::BrainAllele};
                    t.cat = static_cast<Brain>(b);
                    t.allele = &c.loci[li][i];
                    t.visible = vis;
                    line.push_back(t);
                }
            }
        }
        for (int i = 0; i < 2; ++i) {
            Target t{Target::SexChromosome};
            t.chromosome = &g.sex[i];
            t.visible = true;
            line.push_back(t);
        }
    }
    for (auto& kv : g.body) {
        BodyPartGenes& bp = kv.second;
        for (int s = 0; s < (bp.paired ? 2 : 1); ++s) {
            std::string winner = ResolveBodySide(kv.first, bp.side[s], data, cfg, rng);
            for (auto& l : bp.side[s])
                for (int i = 0; i < 2; ++i) {
                    Target t{Target::BodyAllele};
                    t.part = kv.first;
                    t.side = s;
                    t.allele = &l[i];
                    t.visible = !winner.empty() && l[i].id == winner;
                    line.push_back(t);
                }
        }
    }
    if (line.empty()) return rep;

    std::vector<double> w;
    for (auto& t : line) w.push_back(t.visible ? 1.0 : cfg.hiddenMutationWeight);
    Target& t = line[rng.weighted(w)];
    rep.happened = true;
    rep.visible = t.visible;

    switch (t.kind) {
    case Target::BrainAllele:
        rep.where = BrainKey(t.cat);
        rep.from = t.allele->id;
        t.allele->id = RandomOtherBrainId(t.cat, t.allele->id, data, rng);
        rep.to = t.allele->id;
        break;
    case Target::BodyAllele:
        rep.where = "body:" + t.part + ":" + std::to_string(t.side);
        rep.from = t.allele->id;
        t.allele->id = RandomOtherVariant(t.part, t.allele->id, data, rng);
        rep.to = t.allele->id;
        break;
    case Target::SexChromosome:
        rep.where = "sex";
        rep.from = std::string(1, *t.chromosome);
        *t.chromosome = (*t.chromosome == 'X') ? 'Y' : 'X';
        rep.to = std::string(1, *t.chromosome);
        break;
    }
    return rep;
}

MutationReport MaybeMutate(Genome& g, double roomMutationStat, const GameData& data, const Config& cfg, Rng& rng) {
    if (roomMutationStat <= 0.0 || !rng.chance(roomMutationStat * cfg.mutationChancePerPosMutation))
        return MutationReport{};
    return ApplyRandomMutation(g, MutationScope::General, data, cfg, rng);
}

} // namespace gen
