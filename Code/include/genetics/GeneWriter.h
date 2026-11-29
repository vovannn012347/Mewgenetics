// Post-hoc gene writes: whenever the game gives a cat an ability / passive / genetic disorder,
// or applies a visible mutation, the genome is rewritten so it explains what the cat now has.
#pragma once
#include <string>
#include "Config.h"
#include "GameData.h"
#include "Rng.h"
#include "Types.h"

namespace gen {

struct WriteRequest {
    Brain cat = Brain::Abilities;
    int slot = 0;                 // card slot that receives the new entry
    std::string newId;            // the ability / passive / disorder now in the slot
    std::string uiOverrideId;     // ability the player chose to overwrite in the UI ("" if none)
    std::string shownId;          // ability shown in the slot before the change ("" if the slot was empty)
};

struct WriteResult {
    int locus = -1;               // locus that was written
    bool insertedDominant = false;
    bool replacedBoth = false;
};

// Implements the "writing genes on selection" tables of the design doc.
WriteResult WriteGeneOnSelection(Genome& g, const WriteRequest& req, const GameData& data,
                                 const Config& cfg, Rng& rng);

// The slot was cleared (lock-off deactivation, cured disorder...). Genes stay; only the pointer goes.
void DeactivateSlot(Genome& g, Brain cat, int slot);

// The game applied a visible (direct) mutation: make `variantId` the expressed variant on that side.
// Overrides the alleles that currently express the part. Symmetry is ignored for mutations.
void WriteDirectBodyMutation(Genome& g, const std::string& part, int side, const std::string& variantId,
                             const GameData& data, const Config& cfg, Rng& rng);

} // namespace gen
