#include "genetics/GeneWriter.h"

#include <algorithm>
#include "genetics/Expression.h"

namespace gen {

namespace {

void EnsureActiveSize(BrainCategory& c, int slot) {
    if (static_cast<int>(c.active.size()) <= slot) c.active.resize(static_cast<size_t>(slot) + 1, -1);
}

bool IsActiveLocus(const BrainCategory& c, int locus) {
    return std::find(c.active.begin(), c.active.end(), locus) != c.active.end();
}

// Relevance rule: which of the two (equal-dominance) alleles to replace. Returns 0 or 1.
int PickReplaceIndex(const IdLocus& l, const WriteRequest& req, const GameData& data, Rng& rng) {
    // 1. The gene of the ability being overridden from the UI.
    if (!req.uiOverrideId.empty()) {
        bool m0 = l.a.id == req.uiOverrideId, m1 = l.b.id == req.uiOverrideId;
        if (m0 != m1) return m0 ? 0 : 1;
    }
    // 2. The gene with no connection to the new ability's pool.
    std::string pool = data.poolOf(req.cat, req.newId);
    std::string p0 = data.poolOf(req.cat, l.a.id), p1 = data.poolOf(req.cat, l.b.id);
    bool c0 = !pool.empty() && p0 == pool, c1 = !pool.empty() && p1 == pool;
    if (c0 != c1) return c0 ? 1 : 0;
    // 3. Same pool: replace the one that isn't the currently shown ability.
    if (p0 == p1 && !req.shownId.empty()) {
        bool s0 = l.a.id == req.shownId, s1 = l.b.id == req.shownId;
        if (s0 != s1) return s0 ? 1 : 0;
    }
    // 4. Coin flip.
    return rng.coin() ? 0 : 1;
}

int ChooseFreeLocus(BrainCategory& c, Rng& rng) {
    std::vector<int> free;
    for (int i = 0; i < static_cast<int>(c.loci.size()); ++i)
        if (!IsActiveLocus(c, i)) free.push_back(i);
    if (!free.empty()) return free[rng.below(static_cast<int>(free.size()))];
    // Every locus is already driving a slot (only possible with a tiny multiplier): grow the pool.
    c.loci.push_back(IdLocus{});
    return static_cast<int>(c.loci.size()) - 1;
}

} // namespace

WriteResult WriteGeneOnSelection(Genome& g, const WriteRequest& req, const GameData& data,
                                 const Config& cfg, Rng& rng) {
    WriteResult res;
    BrainCategory& c = g.cat(req.cat);
    EnsureActiveSize(c, req.slot);

    int li = c.active[req.slot];
    if (li < 0 || li >= static_cast<int>(c.loci.size())) {
        li = ChooseFreeLocus(c, rng);
        c.active[req.slot] = li;
    }
    res.locus = li;
    IdLocus& l = c.loci[li];

    const bool dom = rng.chance(cfg.insertDominantChance);
    res.insertedDominant = dom;
    const IdAllele n{req.newId, dom};
    const bool identical = l.a == l.b;

    if (dom) {
        if (l.a.dom != l.b.dom) {
            (l.a.dom ? l.a : l.b) = n;                                  // dominant + recessive
        } else if (l.a.dom && identical) {
            if (rng.coin()) { l.a = n; l.b = n; res.replacedBoth = true; }  // 50/50 both
            else l[rng.coin() ? 0 : 1] = n;                             // or one
        } else {
            l[PickReplaceIndex(l, req, data, rng)] = n;                 // dom+dom different, or rec+rec
        }
    } else {
        if (l.a.dom != l.b.dom) {
            (l.a.dom ? l.a : l.b) = n;                                  // dominant -> N|0
        } else if (l.a.dom) {
            int i = PickReplaceIndex(l, req, data, rng);                // dom+dom: replace one,
            l[i] = n;
            l[1 - i].dom = false;                                       // the other flips to recessive
        } else if (identical) {
            if (rng.coin()) { l.a = n; l.b = n; res.replacedBoth = true; }
            else l[rng.coin() ? 0 : 1] = n;
        } else {
            l[PickReplaceIndex(l, req, data, rng)] = n;
        }
    }
    return res;
}

void DeactivateSlot(Genome& g, Brain cat, int slot) {
    BrainCategory& c = g.cat(cat);
    if (slot >= 0 && slot < static_cast<int>(c.active.size())) c.active[slot] = -1;
}

void WriteDirectBodyMutation(Genome& g, const std::string& part, int side, const std::string& variantId,
                             const GameData& data, const Config& cfg, Rng& rng) {
    auto it = g.body.find(part);
    if (it == g.body.end()) return;
    BodyPartGenes& bp = it->second;
    if (side < 0 || side > 1 || (side == 1 && !bp.paired)) return;
    IdLoci& loci = bp.side[side];
    if (loci.empty()) loci.push_back(IdLocus{});

    // A direct mutation is never Medicine-suppressed.
    g.suppressed.erase(SuppressKey(part, side, variantId));

    // Overwrite the alleles of the current winner (dominant first) until the new variant expresses.
    for (int guard = 0; guard < 8; ++guard) {
        std::string winner = ResolveBodySide(part, loci, data, cfg, rng);
        if (winner == variantId) return;
        bool changed = false;
        for (auto& l : loci)
            for (int i = 0; i < 2; ++i)
                if (l[i].id == winner && (l[i].dom || winner.empty())) { l[i] = {variantId, true}; changed = true; }
        if (!changed) {
            // Winner came from a recessive pair (aa) or nothing scored: write into a random locus.
            IdLocus& l = loci[rng.below(static_cast<int>(loci.size()))];
            l[rng.coin() ? 0 : 1] = {variantId, true};
            if (l.a.id == winner) l.a.dom = false;
            if (l.b.id == winner) l.b.dom = false;
            for (auto& o : loci)
                if (!o.a.dom && !o.b.dom && o.a.id == winner && o.b.id == winner) o.b = {variantId, false};
        }
    }
}

} // namespace gen
