#include "genetics/Types.h"
#include "genetics/GameData.h"

namespace gen {

const std::array<const char*, 7> kStatKeys = {{"str", "dex", "con", "int", "spd", "cha", "lck"}};
const std::array<const char*, 4> kTraitKeys = {{"libido", "aggression", "fertility", "lifespan"}};
const std::array<const char*, 3> kAttractionKeys = {{"attr_female", "attr_male", "attr_ditto"}};
const std::array<const char*, 3> kBehaviorKeys = {{"volatility", "drift", "genetic"}};

const char* BrainKey(Brain b) {
    switch (b) {
    case Brain::BasicAttack: return "basic_attack";
    case Brain::Abilities:   return "abilities";
    case Brain::Passives:    return "passives";
    case Brain::Disorders:   return "disorders";
    }
    return "?";
}

const char* BrainActiveKey(Brain b) {
    switch (b) {
    case Brain::BasicAttack: return "attack_active";
    case Brain::Abilities:   return "abilities_active";
    case Brain::Passives:    return "passives_active";
    case Brain::Disorders:   return "disorders_active";
    }
    return "?";
}

Sex SexOf(const Genome& g) {
    int y = (g.sex[0] == 'Y') + (g.sex[1] == 'Y');
    return y == 0 ? Sex::Female : (y == 1 ? Sex::Male : Sex::Ditto);
}

// ======================= GameData =======================

void GameData::addToPool(Brain cat, const std::string& pool, const std::string& id, const std::string& group) {
    int c = static_cast<int>(cat);
    if (!entries_[c].count(id)) entries_[c][id] = {pool, group};
    pools_[c][pool].push_back(id);
}

const PoolEntry* GameData::entry(Brain cat, const std::string& id) const {
    auto& m = entries_[static_cast<int>(cat)];
    auto it = m.find(id);
    return it == m.end() ? nullptr : &it->second;
}

std::string GameData::poolOf(Brain cat, const std::string& id) const {
    auto e = entry(cat, id);
    return e ? e->pool : std::string();
}

std::string GameData::groupOf(Brain cat, const std::string& id) const {
    auto e = entry(cat, id);
    return e ? e->group : std::string();
}

const std::vector<std::string>& GameData::members(Brain cat, const std::string& pool) const {
    static const std::vector<std::string> kEmpty;
    auto& m = pools_[static_cast<int>(cat)];
    auto it = m.find(pool);
    return it == m.end() ? kEmpty : it->second;
}

std::vector<std::string> GameData::pools(Brain cat) const {
    std::vector<std::string> r;
    for (auto& kv : pools_[static_cast<int>(cat)]) r.push_back(kv.first);
    return r;
}

bool GameData::isGeneticDisorder(const std::string& id) const {
    auto it = disorderGenetic_.find(id);
    return it != disorderGenetic_.end() && it->second;
}

double GameData::diseaseSpread(const std::string& id) const {
    auto it = diseaseSpread_.find(id);
    return it == diseaseSpread_.end() ? 0.0 : it->second;
}

void GameData::addBodyPart(const std::string& part, bool paired) {
    if (!paired_.count(part)) partOrder_.push_back(part);
    paired_[part] = paired;
}

void GameData::addBodyVariant(const std::string& part, const BodyVariant& v) {
    if (!paired_.count(part)) addBodyPart(part, false);
    auto& idx = variantIndex_[part];
    auto it = idx.find(v.id);
    if (it != idx.end()) { variants_[part][it->second] = v; return; }
    idx[v.id] = variants_[part].size();
    variants_[part].push_back(v);
}

bool GameData::isPaired(const std::string& part) const {
    auto it = paired_.find(part);
    return it != paired_.end() && it->second;
}

const BodyVariant* GameData::variant(const std::string& part, const std::string& id) const {
    auto pit = variantIndex_.find(part);
    if (pit == variantIndex_.end()) return nullptr;
    auto it = pit->second.find(id);
    if (it == pit->second.end()) return nullptr;
    return &variants_.at(part)[it->second];
}

const std::vector<BodyVariant>& GameData::variants(const std::string& part) const {
    static const std::vector<BodyVariant> kEmpty;
    auto it = variants_.find(part);
    return it == variants_.end() ? kEmpty : it->second;
}

} // namespace gen
