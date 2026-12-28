// Every sound the game can ask for is listed in sounds.json and its file is shipped.
#include "audio/Sfx.hpp"

#include "TestSupport.hpp"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <string>

using namespace pp;

TEST(SoundTable, EveryCueHasAShippedFile) {
    std::ifstream in(test::assetPath("data/sounds.json"));
    const auto table = nlohmann::json::parse(in);
    const auto root = test::assetPath("").parent_path().parent_path();
    for (const char* id : kSfxIds) {
        ASSERT_TRUE(table["sounds"].contains(id)) << id;
        const std::string file = table["sounds"][id]["file"];
        EXPECT_TRUE(std::filesystem::exists(root / file)) << file;
    }
}
