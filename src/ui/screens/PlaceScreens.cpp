#include "ui/screens/PlaceScreens.hpp"

namespace pp::screens {

bool colosseumOpen(const ProgressState& progress, const WorldDatabase& worlds) {
    constexpr std::size_t kSecondIsland = 1;
    if (progress.debugUnlockAll)
        return true;
    if (worlds.worlds().size() <= kSecondIsland)
        return false;
    // Beating the second island's boss is what opens the third one.
    if (worlds.worlds().size() > kSecondIsland + 1)
        return progress.worldUnlocked(worlds, kSecondIsland + 1);
    const WorldDef& w = worlds.worlds()[kSecondIsland];
    return progress.levelComplete(w.id, w.levelCount);
}

std::vector<std::string> colosseumLines(bool open) {
    if (!open)
        return {"The gates are sealed.", "Complete Island 2 to open them."};
    return {"The gates stand open.", "Swarm Mode is coming soon."};
}

std::vector<std::string> ancientLines(const ProgressState& progress) {
    return {"Relics to offer: " + std::to_string(progress.relicBalance()),
            "Relics found: " + std::to_string(progress.relics().size()),
            "", "Relics will one day be traded here", "for mystery boxes. Not yet."};
}

} // namespace pp::screens
