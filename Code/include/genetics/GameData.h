// Game data the engine needs, filled at load time by the Mewjector layer from the loaded .gon data
// (class pools, mutation files). Never hard-coded: other mods can patch pools and parts.
#pragma once
#include <map>
#include <set>
#include <string>
#include <vector>
#include "Types.h"

namespace gen {

enum class BodyTier { Weak, Normal, Strong, Overriding };

struct BodyVariant {
    std::string id;                 // "300"
    std::string tag;                // common, animal, bird, extra, food, melted, birth_defect, ...
    BodyTier tier = BodyTier::Normal;
    bool domAuto = true;            // true: dominant score = W x Config::bodyDomK
    double domScore = 0.0;          // used when domAuto == false (set score)
    bool isMutation() const { return tag != "common"; }
    bool isDefect() const { return tag == "birth_defect"; }
};

struct PoolEntry {
    std::string pool;    // class name: Fighter, Mage, Colorless, ...
    std::string group;   // attack / defense / move / misc ("" for passives, basic attacks)
};

class GameData {
public:
    // ----- pools -----
    // Register one id of a category into a class pool (duplicates add weight, e.g. Colorless BasicMelee x2).
    void addToPool(Brain cat, const std::string& pool, const std::string& id, const std::string& group = "misc");

    const PoolEntry* entry(Brain cat, const std::string& id) const;   // nullptr if unknown
    std::string poolOf(Brain cat, const std::string& id) const;        // "" if unknown
    std::string groupOf(Brain cat, const std::string& id) const;
    // Members of a pool, with duplicates (weight). Empty vector if unknown.
    const std::vector<std::string>& members(Brain cat, const std::string& pool) const;
    std::vector<std::string> pools(Brain cat) const;
    bool known(Brain cat, const std::string& id) const { return entry(cat, id) != nullptr; }

    // Disorders: genetic vs non-genetic (traumatic/disease), pact traumatics are genetic.
    void setDisorderGenetic(const std::string& id, bool genetic) { disorderGenetic_[id] = genetic; }
    bool isGeneticDisorder(const std::string& id) const;
    void setDiseaseSpread(const std::string& id, double chance) { diseaseSpread_[id] = chance; }
    double diseaseSpread(const std::string& id) const;

    // ----- body -----
    void addBodyPart(const std::string& part, bool paired);
    void addBodyVariant(const std::string& part, const BodyVariant& v);
    const std::vector<std::string>& bodyParts() const { return partOrder_; }
    bool isPaired(const std::string& part) const;
    const BodyVariant* variant(const std::string& part, const std::string& id) const;
    const std::vector<BodyVariant>& variants(const std::string& part) const;

    // Defaults when loading from tags: birth_defect -> Overriding, everything else -> Normal.
    static BodyTier DefaultTier(const std::string& tag) {
        return tag == "birth_defect" ? BodyTier::Overriding : BodyTier::Normal;
    }

private:
    std::map<std::string, PoolEntry> entries_[kBrainCount];
    std::map<std::string, std::vector<std::string>> pools_[kBrainCount];
    std::map<std::string, bool> disorderGenetic_;
    std::map<std::string, double> diseaseSpread_;
    std::vector<std::string> partOrder_;
    std::map<std::string, bool> paired_;
    std::map<std::string, std::vector<BodyVariant>> variants_;
    std::map<std::string, std::map<std::string, size_t>> variantIndex_;
};

} // namespace gen
