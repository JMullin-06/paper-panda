#include "ui/SelectMenus.hpp"

#include <filesystem>
#include <string>

namespace pp {

std::vector<MenuItem> worldSelectItems(const WorldDatabase& db, const ProgressState& progress) {
    std::vector<MenuItem> items;
    for (std::size_t i = 0; i < db.worlds().size(); ++i) {
        const WorldDef& w = db.worlds()[i];
        const bool unlocked = progress.worldUnlocked(db, i);
        const bool playable = std::filesystem::exists(w.levelPath(1));
        std::string status;
        if (!unlocked) {
            // Only the next island in line says what opens it; later ones are just locked.
            const bool next =
                progress.worldUnlocked(db, i - 1) && !db.worlds()[i - 1].mapPiece.empty();
            status = next ? "MAP PIECE REQUIRED" : "LOCKED";
        } else if (!playable) {
            status = "COMING SOON";
        } else {
            status =
                std::to_string(progress.completedCount(w)) + "/" + std::to_string(w.levelCount);
        }
        items.push_back({w.name, status, unlocked && playable});
    }
    return items;
}

std::vector<MenuItem> levelSelectItems(const WorldDef& world, const ProgressState& progress) {
    std::vector<MenuItem> items;
    for (int n = 1; n <= world.levelCount; ++n) {
        const bool exists = std::filesystem::exists(world.levelPath(n));
        const bool unlocked = progress.levelUnlocked(world, n);
        std::string status;
        if (progress.levelComplete(world.id, n))
            status = "DONE";
        else if (!exists)
            status = "COMING SOON";
        else if (!unlocked)
            status = "LOCKED";
        else
            status = "NEW";
        const std::string label = (n < 10 ? "Level 0" : "Level ") + std::to_string(n);
        items.push_back({label, status, exists && unlocked});
    }
    return items;
}

} // namespace pp
