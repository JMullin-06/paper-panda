// Island 1 against the arrow-key combat: what the hints say, and what each level can assume.
#include "input/InputManager.hpp"
#include "world/TiledMap.hpp"

#include "TestSupport.hpp"

#include <gtest/gtest.h>

#include <set>
#include <string>

using namespace pp;

namespace {
TiledMap level(int n) {
    return TiledMap::load(test::assetPath("levels/bamboo_forest/level_0" + std::to_string(n) + ".tmj"));
}
}  // namespace

TEST(Island1Hints, UseKnownControlsTeachTheArrowsAndFitTheScreen) {
    const std::set<std::string> known(std::begin(kActionIds), std::end(kActionIds));
    bool taughtArrows = false, taughtSwitching = false;
    for (int n = 1; n <= 5; ++n) {
        for (const TiledObject& o : level(n).objects) {
            if (o.type != "Hint") continue;
            const std::string text = o.properties.getString("text");
            std::string shown;  // as drawn, taking a key name to be about 6 characters
            for (std::size_t i = 0; i < text.size(); ++i) {
                if (text[i] != '{') {
                    shown += text[i];
                    continue;
                }
                const std::size_t close = text.find('}', i);
                ASSERT_NE(close, std::string::npos) << text;
                const std::string token = text.substr(i + 1, close - i - 1);
                EXPECT_TRUE(known.count(token)) << "level " << n << ": " << token;
                EXPECT_NE(token, "swordAttack") << "level " << n << " still teaches the mouse";
                EXPECT_NE(token, "boomerangThrow") << "level " << n << " still teaches the mouse";
                taughtArrows = taughtArrows || token == "attackRight";
                taughtSwitching = taughtSwitching || token == "weaponMelee";
                shown += "Xxxxxx";
                i = close;
            }
            std::size_t start = 0;
            while (start <= shown.size()) {
                std::size_t end = shown.find('\n', start);
                if (end == std::string::npos) end = shown.size();
                EXPECT_LE(end - start, 76u) << "level " << n << ": " << text;
                start = end + 1;
            }
        }
    }
    EXPECT_TRUE(taughtArrows);
    EXPECT_TRUE(taughtSwitching);
}

TEST(Island1Progression, EveryWeaponIsFoundBeforeALevelNeedsIt) {
    std::set<std::string> owned;
    const std::vector<std::set<std::string>> needed = {
        {}, {}, {}, {}, {"sword", "boomerang", "doubleJump"}};
    for (int n = 1; n <= 5; ++n) {
        for (const std::string& ability : needed[static_cast<std::size_t>(n - 1)])
            EXPECT_TRUE(owned.count(ability)) << "level " << n << " needs " << ability;
        for (const TiledObject& o : level(n).objects)
            if (o.type == "AbilityPickup") owned.insert(o.properties.getString("ability"));
    }
}
