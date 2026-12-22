// Integration: Tiled "Hint" objects become on-screen teaching zones.
#include "world/LevelSession.hpp"

#include "GameData.hpp"
#include "Headless.hpp"
#include "TestSupport.hpp"

#include <nlohmann/json.hpp>

#include <fstream>
#include <vector>

using namespace pp;
using test::kDt;
using json = nlohmann::json;

namespace {
// Copy of level 4 with extra objects appended to its first object layer.
std::filesystem::path levelWithObjects(const test::TempDir& dir, const std::vector<json>& extra) {
    std::ifstream in(test::assetPath("levels/bamboo_forest/level_04.tmj"));
    json map = json::parse(in);
    for (json& ts : map["tilesets"])  // the tileset path was relative to the original folder
        if (ts.contains("source")) ts["source"] = test::assetPath("tilesets/placeholder.tsj").string();
    for (json& layer : map["layers"]) {
        if (layer["type"] != "objectgroup") continue;
        for (const json& o : extra) layer["objects"].push_back(o);
        break;
    }
    return dir.write("level.tmj", map.dump());
}

json hint(int id, double x, double y, double w, double h, const std::string& text) {
    json o = {{"id", id}, {"name", "hint"}, {"type", "Hint"}, {"x", x}, {"y", y}, {"width", w}, {"height", h}};
    if (!text.empty()) o["properties"] = json::array({{{"name", "text"}, {"type", "string"}, {"value", text}}});
    return o;
}
}  // namespace

class HintZones : public test::HeadlessTest {
  protected:
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)
    void open(const std::vector<json>& objects) {
        session = std::make_unique<LevelSession>(renderer(), levelWithObjects(dir, objects), data.player,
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
