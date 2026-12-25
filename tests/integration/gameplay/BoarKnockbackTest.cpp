// The Bristle Boar is visibly knocked back by the sword, and each enemy picks its own art.
#include "Headless.hpp"
#include "TestLevels.hpp"
#include "gameplay/Enemy.hpp"
#include "world/Level.hpp"

#include <gtest/gtest.h>
#include <set>

namespace pp {
namespace {

constexpr float kFloor = 640.f; // level 1's ground

class BoarKnockback : public test::HeadlessTest {
  protected:
    EnemyDatabase db = EnemyDatabase::load(test::assetPath("data/enemies.json"));

    float pushedBy(const Hit& hit) {
        test::TempDir dir;
        PhysicsWorld physics;
        Level level(physics, renderer(),
                    test::derivedLevel(dir, "levels/bamboo_forest/level_01.tmj", {}));
        Enemy boar(*db.find("bristle_boar"), {200.f, kFloor});
        const SDL_FRect farAway{1500.f, 100.f, 20.f, 28.f};
        const auto x = [&boar] { return boar.hurtbox().x; };
        boar.update(test::kDt, level, farAway);
        const float before = x();
        EXPECT_TRUE(boar.takeHit(hit));
        while (boar.state() == Enemy::State::Hurt)
            boar.update(test::kDt, level, farAway);
        return x() - before;
    }
};

TEST_F(BoarKnockback, AnOrdinarySwordHitPushesItWellBack) {
    EXPECT_GT(pushedBy(Hit{10, {220.f, -120.f}, 1}), 16.f);
    EXPECT_LT(pushedBy(Hit{10, {-220.f, -120.f}, 1}), -16.f);
}

TEST_F(BoarKnockback, TheComboFinisherPushesItFurther) {
    const float ordinary = pushedBy(Hit{10, {220.f, -120.f}, 1});
    EXPECT_GT(pushedBy(Hit{18, {380.f, -220.f}, 1}), ordinary + 15.f);
}

TEST_F(BoarKnockback, ItTakesKnockbackLikeTheMossBeetle) {
    const EnemyDef& boar = *db.find("bristle_boar");
    const EnemyDef& beetle = *db.find("moss_beetle");
    EXPECT_FLOAT_EQ(boar.knockbackResist, beetle.knockbackResist);
    EXPECT_FLOAT_EQ(boar.hurtStun, beetle.hurtStun);
}

TEST_F(BoarKnockback, EveryShippedEnemyHasItsOwnLook) {
    std::set<EnemyLook> looks;
    for (const char* id :
         {"moss_beetle", "bristle_boar", "thorn_archer", "paper_bat", "iron_beetle"}) {
        ASSERT_NE(db.find(id), nullptr) << id;
        looks.insert(db.find(id)->look);
    }
    EXPECT_EQ(looks.size(), 5u);
}

} // namespace
} // namespace pp
