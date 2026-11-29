// Flat allele strings ("id|1|id|0|...") and the genome JSON stored in the save table.
#pragma once
#include <string>
#include "Types.h"

namespace gen {

std::string EncodeIds(const IdLoci& loci);
bool DecodeIds(const std::string& s, IdLoci& out);          // false on malformed input

std::string EncodeNums(const NumLoci& loci);                 // values with 3 decimals
bool DecodeNums(const std::string& s, NumLoci& out);

std::string GenomeToJson(const Genome& g);
bool GenomeFromJson(const std::string& json, Genome& out);   // false on malformed input

} // namespace gen
