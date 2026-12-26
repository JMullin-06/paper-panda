#include "ui/screens/PlaceScreens.hpp"

namespace pp::screens {

bool colosseumOpen(const ProgressState& progress, const WorldDatabase& worlds) {
    constexpr std::size_t kSecondIsland = 1;
    if (progress.debugUnlockAll)
        return true;
    if (worlds.worlds().size() <= kSecondIsland)
        return false;
    const WorldDef& w = worlds.worlds()[kSecondIsland];
    // The same rule that opens the third island: its boss's map piece, else its last level.
    return w.mapPiece.empty() ? progress.levelComplete(w.id, w.levelCount) : progress.ownsMapPiece(w.mapPiece);
}

std::vector<std::string> colosseumLines(bool open) {
    if (!open)
        return {"The gates are sealed.", "Complete Island 2 to open them."};
    return {"The gates stand open.", "Swarm Mode is coming soon."};
}

std::vector<std::string> ancientLines(const ProgressState& progress, std::size_t relicTotal) {
    return {"Relics to offer: " + std::to_string(progress.relicBalance()),
            "Relics found: " + std::to_string(progress.relics().size()) + "/" + std::to_string(relicTotal),
            "", "The Ancient will one day trade relics", "for mystery boxes. Not yet."};
}

} // namespace pp::screens
