// Integration: Tiled "Hint" objects become on-screen teaching zones.
#include "world/LevelSession.hpp"

#include "GameData.hpp"
#include "Headless.hpp"
#include "TestLevels.hpp"

#include <nlohmann/json.hpp>

#include <vector>

using namespace pp;
using test::kDt;
using json = nlohmann::json;

namespace {
json hint(int id, double x, double y, double w, double h, const std::string& text) {
    return test::tiledObject(id, "Hint", x, y, w, h,
                             text.empty() ? json::object() : json{{"text", text}});
}
}  // namespace

class HintZones : public test::HeadlessTest {
  protected:
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)
    void open(const std::vector<json>& objects) {
        session = std::make_unique<LevelSession>(renderer(), test::derivedLevel(dir, "levels/bamboo_forest/level_04.tmj", objects, {"PlayerSpawn", "LevelExit"}), data.player,
                                                 data.enemies, data.bosses, Loadout{}, LevelRecord{});
        for (int i = 0; i < 30; ++i) {
            session->update(keys.input(), kDt);
            keys.endTick();
        }
    }
    test::TempDir dir;
    test::GameData data;
    test::ScriptedInput keys;
    std::unique_ptr<LevelSession> session;
};

TEST_F(HintZones, ShowsTheTextWhileThePlayerStandsInsideAndNotElsewhere) {
    open({hint(100, 64, 700, 100, 80, "Hold {sprint} to run")});  // around the spawn (x 112, floor y 768)
    ASSERT_NE(session->activeHint(), nullptr);
    EXPECT_EQ(*session->activeHint(), "Hold {sprint} to run");

    session->player().teleportToFeet({1200.f, 768.f});
    session->update(keys.input(), kDt);
    EXPECT_EQ(session->activeHint(), nullptr);
}

TEST_F(HintZones, NoZonesMeansNoHint) {
    open({});
    EXPECT_EQ(session->activeHint(), nullptr);
}

TEST_F(HintZones, HintsWithoutTextOrShapeAreIgnoredNotFatal) {
    json point = hint(101, 112, 768, 0, 0, "x");
    point["point"] = true;
    open({hint(100, 64, 700, 100, 80, ""), point});
    EXPECT_EQ(session->activeHint(), nullptr);
}
