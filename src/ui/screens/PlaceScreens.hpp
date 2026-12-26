#pragma once
#include "progress/ProgressState.hpp"
#include "world/WorldDatabase.hpp"

#include <string>
#include <vector>

// What the Colosseum and the Ancient say. The shop and the boat have screens of their own.
namespace pp::screens {

// Swarm Mode opens once Island 2 is finished.
bool colosseumOpen(const ProgressState& progress, const WorldDatabase& worlds);
std::vector<std::string> colosseumLines(bool open);
std::vector<std::string> ancientLines(const ProgressState& progress, std::size_t relicTotal);

} // namespace pp::screens
