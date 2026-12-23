#include "gameplay/BossDef.hpp"

#include "TestSupport.hpp"

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace pp {
namespace {

using nlohmann::json;

json validBoss() {
    return json::parse(R"({
      "look": "frog",
      "attacks": { "tongue": { "type": "tongue" }, "leap": { "type": "leap" } },
      "phases": [ { "attacks": ["tongue", "leap"] } ]
    })");
}

BossDatabase loadBoss(const json& boss) {
    test::TempDir dir;
    return BossDatabase::load(dir.write("bosses.json", json{{"bosses", {{"b", boss}}}}.dump()));
}

TEST(BossDef, ParsesLookTongueAndLeap) {
    const BossDatabase db = loadBoss(validBoss());
    const BossDef* d = db.find("b");
    ASSERT_NE(d, nullptr);
    EXPECT_EQ(d->look, BossLook::Frog);
    EXPECT_EQ(d->attacks.at("tongue").type, AttackType::Tongue);
    EXPECT_EQ(d->attacks.at("leap").type, AttackType::Leap);
}

TEST(BossDef, LookDefaultsToWarden) {
    json b = validBoss();
    b.erase("look");
    EXPECT_EQ(loadBoss(b).find("b")->look, BossLook::Warden);
}

TEST(BossDef, RejectsUnknownLookAndAttackType) {
    json b = validBoss();
    b["look"] = "toad";
    EXPECT_THROW((void)loadBoss(b), std::runtime_error);
    b = validBoss();
    b["attacks"]["leap"]["type"] = "hop";
    EXPECT_THROW((void)loadBoss(b), std::runtime_error);
}

TEST(BossDef, RejectsInvalidTongueAndLeapValues) {
    const std::pair<const char*, double> tongue[] = {
        {"tongueReach", 0}, {"tongueThickness", 0}, {"tongueHeight", 1}, {"extendTime", 0},
        {"holdTime", -0.1}, {"retractTime", 0},     {"holdTime", 5}};
    for (const auto& [key, value] : tongue) {
        json b = validBoss();
        b["attacks"]["tongue"][key] = value;
        EXPECT_THROW((void)loadBoss(b), std::runtime_error) << key << " = " << value;
    }
    for (const char* key : {"leapSpeedX", "leapSpeedY", "waveSpeed"}) {
        json b = validBoss();
        b["attacks"]["leap"][key] = 0;
        EXPECT_THROW((void)loadBoss(b), std::runtime_error) << key;
    }
}

TEST(BossDef, ShippedFrogBossUsesBothNewAttacks) {
    const auto db = BossDatabase::load(test::assetPath("data/bosses.json"));
    const BossDef* frog = db.find("frog_boss");
    ASSERT_NE(frog, nullptr);
    EXPECT_EQ(frog->look, BossLook::Frog);
    EXPECT_EQ(frog->phases.size(), 3u);
    EXPECT_EQ(frog->attacks.at("tongue").type, AttackType::Tongue);
    EXPECT_EQ(frog->attacks.at("leap").type, AttackType::Leap);
}

} // namespace
} // namespace pp
