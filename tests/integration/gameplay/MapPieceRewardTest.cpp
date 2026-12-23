// Integration: beating Level 5's boss drops the map piece; collecting it completes the island
// and unlocks the next one. Uses the shipped level with a one-hit-kill sword.
#include "progress/ProgressState.hpp"
#include "world/LevelSession.hpp"
#include "world/TiledMap.hpp"

#include "GameData.hpp"
#include "Headless.hpp"
#include "TestLevels.hpp"

using namespace pp;
using test::kDt;

namespace {
const char* kLevel5 = "levels/bamboo_forest/level_05.tmj";
constexpr float kFloor = 640.f;
constexpr float kBossX = 6160.f;  // Level 5's boss spawn
}  // namespace

class MapPieceReward : public test::HeadlessTest {
  protected:
    void TearDown() override { session.reset(); }  // before the renderer (suite teardown)

    void open(const LevelRecord& record = {}, const std::string& reward = "map_bamboo_forest") {
        Loadout loadout;
        loadout.abilities.sword = true;
        loadout.maxHealth = 1000;
        loadout.swordDamageBonus = 10000;
        session = std::make_unique<LevelSession>(renderer(), test::assetPath(kLevel5), data.player, data.enemies,
                                                 data.bosses, loadout, record);
        if (!reward.empty()) session->setMapPieceReward(reward);
    }
    void tick() {
        const auto e = session->update(keys.input(), kDt);
        if (e != LevelSession::Event::None) events.push_back(e);
        for (Sfx s : session->takeSfx())
            if (s == Sfx::BossDefeated) ++stings;
        keys.endTick();
    }
    void wait(int ticks) {
        for (int i = 0; i < ticks; ++i) tick();
    }
    bool saw(LevelSession::Event e) const { return std::count(events.begin(), events.end(), e) > 0; }
    void stand(float x) {
        session->player().teleportToFeet({x, kFloor});
        wait(2);
    }
    void killBoss() {
        stand(kBossX - 60.f);
        keys.press(SDL_SCANCODE_D);  // face the boss
        wait(2);
        keys.release(SDL_SCANCODE_D);
        wait(150);  // intro: it cannot be hurt yet
        stand(kBossX - 55.f);
        for (int i = 0; i < 40 && stings == 0; ++i) {
            keys.click(SDL_BUTTON_LEFT, true);
            tick();
            keys.click(SDL_BUTTON_LEFT, false);
            wait(20);
        }
    }

    test::GameData data;
    test::ScriptedInput keys;
    std::unique_ptr<LevelSession> session;
    std::vector<LevelSession::Event> events;
    int stings = 0;
};

TEST_F(MapPieceReward, BossDropsThePieceAndCollectingItOpensTheExit) {
    open();
    killBoss();
    ASSERT_EQ(stings, 1) << "the sting plays on the killing blow";
    EXPECT_FALSE(session->mapPiecePosition()) << "not before the death animation ends";
    stand(kBossX - 250.f);
    wait(240);
    EXPECT_EQ(stings, 1);
    ASSERT_TRUE(saw(LevelSession::Event::BossDefeated));
    ASSERT_TRUE(session->mapPiecePosition());
    EXPECT_FLOAT_EQ(session->mapPiecePosition()->y, kFloor) << "resting on the arena floor";
    EXPECT_FALSE(session->level().exitActive()) << "no leaving without the piece";

    stand(session->mapPiecePosition()->x);
    ASSERT_TRUE(saw(LevelSession::Event::MapPieceCollected));
    EXPECT_FALSE(session->mapPiecePending());
    EXPECT_FALSE(session->mapPiecePosition());
    EXPECT_TRUE(session->level().exitActive());

    WorldDatabase worlds = WorldDatabase::load(test::assetPath("data/worlds.json"));
    ProgressState progress;
    ASSERT_FALSE(progress.worldUnlocked(worlds, 1));
    progress.claimMapPiece("bamboo_forest", 5, session->mapPieceId());
    EXPECT_TRUE(progress.levelComplete("bamboo_forest", 5));
    EXPECT_TRUE(progress.worldUnlocked(worlds, 1));
}

TEST_F(MapPieceReward, APieceLeftBehindIsWaitingOnTheNextVisit) {
    LevelRecord beaten;
    beaten.bossDefeated = true;
    open(beaten);
    ASSERT_TRUE(session->mapPiecePosition());
    wait(120);
    EXPECT_FALSE(session->level().exitActive());
    EXPECT_FALSE(session->bossStatus()) << "no second fight";
    stand(session->mapPiecePosition()->x);
    EXPECT_TRUE(saw(LevelSession::Event::MapPieceCollected));
    EXPECT_TRUE(session->level().exitActive());
}

TEST_F(MapPieceReward, AReplayAfterCollectingItHasNoPieceAndAnOpenExit) {
    LevelRecord beaten;
    beaten.bossDefeated = true;
    open(beaten, "");
    wait(5);
    EXPECT_FALSE(session->mapPiecePosition());
    EXPECT_TRUE(session->level().exitActive());
}
