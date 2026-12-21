#include "gameplay/EnemyDef.hpp"

#include "TestSupport.hpp"

#include <gtest/gtest.h>

#include <string>

using namespace pp;

namespace {

// Builds {"enemies":{"e":{<body>}}} so each test states only the fields it cares about.
std::string one(const std::string& body) { return R"({"enemies":{"e":{)" + body + "}}}"; }

class EnemyDatabaseTest : public ::testing::Test {
  protected:
    EnemyDatabase loadText(const std::string& text) { return EnemyDatabase::load(dir.write("e.json", text)); }
    test::TempDir dir;
};

} // namespace

// ---- Happy path & defaults ---------------------------------------------------------------------

TEST_F(EnemyDatabaseTest, EmptyDefinitionGetsEveryDocumentedDefault) {
    const auto db = loadText(one(""));
    const EnemyDef* d = db.find("e");
    ASSERT_NE(d, nullptr);
    const EnemyDef defaults;
    EXPECT_EQ(d->id, "e");
    EXPECT_EQ(d->maxHealth, defaults.maxHealth);
    EXPECT_FLOAT_EQ(d->width, defaults.width);
    EXPECT_FLOAT_EQ(d->patrolSpeed, defaults.patrolSpeed);
    EXPECT_FLOAT_EQ(d->attackRange, 0.f);  // default enemy never attacks
    EXPECT_FALSE(d->flying);
    EXPECT_EQ(d->armor, 0);
}

TEST_F(EnemyDatabaseTest, ParsesEveryFieldIncludingColor) {
    const auto db = loadText(one(R"("maxHealth":33,"width":10,"height":12,"color":[1,2,3],
        "contactDamage":2,"flying":true,"hoverAmplitude":4,"hoverSpeed":2,"armor":3,"shielded":true,
        "knockbackResist":0.5,"deathTime":0.7)"));
    const EnemyDef* d = db.find("e");
    ASSERT_NE(d, nullptr);
    EXPECT_EQ(d->maxHealth, 33);
    EXPECT_FLOAT_EQ(d->width, 10.f);
    EXPECT_FLOAT_EQ(d->height, 12.f);
    EXPECT_EQ(d->color.r, 1);
    EXPECT_EQ(d->color.g, 2);
    EXPECT_EQ(d->color.b, 3);
    EXPECT_EQ(d->color.a, 255);
    EXPECT_EQ(d->contactDamage, 2);
    EXPECT_TRUE(d->flying);
    EXPECT_EQ(d->armor, 3);
    EXPECT_TRUE(d->shielded);
    EXPECT_FLOAT_EQ(d->knockbackResist, 0.5f);
}

TEST_F(EnemyDatabaseTest, FindUnknownIdReturnsNullptr) {
    const auto db = loadText(one(""));
    EXPECT_EQ(db.find("nope"), nullptr);
    EXPECT_EQ(db.find(""), nullptr);
}

TEST_F(EnemyDatabaseTest, MultipleEnemiesAreAllLoaded) {
    const auto db = loadText(R"({"enemies":{"a":{},"b":{"maxHealth":5},"c":{}}})");
    EXPECT_NE(db.find("a"), nullptr);
    EXPECT_EQ(db.find("b")->maxHealth, 5);
    EXPECT_NE(db.find("c"), nullptr);
}

TEST_F(EnemyDatabaseTest, UnknownFieldsAreIgnored) {
    EXPECT_NO_THROW(loadText(one(R"("someFutureField":123)")));
}

// ---- Boundaries of every validation rule: the last valid value passes, the first invalid fails ----

struct Case { const char* name; const char* body; bool valid; };
void PrintTo(const Case& c, std::ostream* os) { *os << c.name; }

class EnemyValidation : public EnemyDatabaseTest, public ::testing::WithParamInterface<Case> {};

TEST_P(EnemyValidation, AcceptsOrRejectsAtTheBoundary) {
    const Case& c = GetParam();
    if (c.valid) {
        EXPECT_NO_THROW(loadText(one(c.body))) << c.name;
    } else {
        EXPECT_THROW(loadText(one(c.body)), std::runtime_error) << c.name;
    }
}

INSTANTIATE_TEST_SUITE_P(
    Boundaries, EnemyValidation,
    ::testing::Values(
        Case{"health_1", R"("maxHealth":1)", true},
        Case{"health_0", R"("maxHealth":0)", false},
        Case{"health_neg", R"("maxHealth":-5)", false},
        Case{"width_tiny", R"("width":0.001)", true},
        Case{"width_0", R"("width":0)", false},
        Case{"height_0", R"("height":0)", false},
        Case{"height_neg", R"("height":-1)", false},
        Case{"patrol_0", R"("patrolSpeed":0)", true},  // stationary enemies (archer) are legitimate
        Case{"patrol_neg", R"("patrolSpeed":-1)", false},
        Case{"chase_0", R"("chaseSpeed":0)", true},
        Case{"chase_neg", R"("chaseSpeed":-0.1)", false},
        Case{"attackRange_neg", R"("attackRange":-1)", false},
        Case{"deathTime_tiny", R"("deathTime":0.0001)", true},
        Case{"deathTime_0", R"("deathTime":0)", false},
        Case{"resist_0", R"("knockbackResist":0)", true},
        Case{"resist_1", R"("knockbackResist":1)", true},
        Case{"resist_just_over", R"("knockbackResist":1.0001)", false},
        Case{"resist_neg", R"("knockbackResist":-0.0001)", false},
        Case{"armor_0", R"("armor":0)", true},
        Case{"armor_neg", R"("armor":-1)", false},
        Case{"hoverSpeed_neg", R"("hoverSpeed":-1)", false},
        Case{"hoverAmp_neg", R"("hoverAmplitude":-1)", false},
        Case{"projDamage_neg", R"("projectileDamage":-1)", false},
        // Melee attackers need positive active time and lunge speed
        Case{"melee_ok", R"("attackRange":50,"attackActive":0.1,"lungeSpeed":1)", true},
        Case{"melee_active_0", R"("attackRange":50,"attackActive":0)", false},
        Case{"melee_lunge_0", R"("attackRange":50,"lungeSpeed":0)", false},
        // Ranged attackers need positive projectile params and cannot also melee
        Case{"ranged_ok", R"("shootRange":100)", true},
        Case{"ranged_speed_0", R"("shootRange":100,"projectileSpeed":0)", false},
        Case{"ranged_size_0", R"("shootRange":100,"projectileSize":0)", false},
        Case{"ranged_life_0", R"("shootRange":100,"projectileLife":0)", false},
        Case{"ranged_and_melee", R"("shootRange":100,"attackRange":50)", false},
        // The same projectile params are NOT validated when the enemy does not shoot
        Case{"nonshooter_ignores_projectile_params", R"("projectileSpeed":0)", true}));

// ---- Structural failures: must throw runtime_error naming the file, never crash ----------------

class EnemyMalformed : public EnemyDatabaseTest, public ::testing::WithParamInterface<const char*> {};

TEST_P(EnemyMalformed, ThrowsRuntimeErrorNamingTheFile) {
    try {
        loadText(GetParam());
        FAIL() << "expected std::runtime_error";
    } catch (const std::runtime_error& e) {
        EXPECT_NE(std::string(e.what()).find("e.json"), std::string::npos) << e.what();
    }
}

INSTANTIATE_TEST_SUITE_P(
    Cases, EnemyMalformed,
    ::testing::Values("", "not json", "{", "[]", "{}", R"({"enemies":{}})", R"({"enemies":[]})",
                      R"({"enemies":{"e":5}})", R"({"enemies":{"e":{"maxHealth":"lots"}}})",
                      R"({"enemies":{"e":{"color":[1,2]}}})", R"({"enemies":{"e":{"color":"red"}}})",
                      R"({"enemies":{"e":{"color":[1,2,3,4]}}})",
                      R"({"enemies":{"e":{"color":["a","b","c"]}}})"),
    [](const ::testing::TestParamInfo<const char*>& i) { return "doc" + std::to_string(i.index); });

TEST_F(EnemyDatabaseTest, MissingFileThrowsAndNamesIt) {
    try {
        (void)EnemyDatabase::load(dir / "absent.json");
        FAIL() << "expected throw";
    } catch (const std::runtime_error& e) {
        EXPECT_NE(std::string(e.what()).find("absent.json"), std::string::npos);
    }
}

TEST_F(EnemyDatabaseTest, ErrorMessageNamesTheOffendingEnemy) {
    try {
        loadText(R"({"enemies":{"good":{},"bad_one":{"maxHealth":0}}})");
        FAIL() << "expected throw";
    } catch (const std::runtime_error& e) {
        EXPECT_NE(std::string(e.what()).find("bad_one"), std::string::npos) << e.what();
    }
}

// Characterisation: colour channels are narrowed to Uint8, so out-of-range values wrap.
// This documents current behaviour (see docs/TESTING.md "Known findings"); change deliberately.
TEST_F(EnemyDatabaseTest, ColorChannelsAreNarrowedToEightBits_Characterisation) {
    const auto db = loadText(one(R"("color":[256,300,-1])"));
    const EnemyDef* d = db.find("e");
    ASSERT_NE(d, nullptr);
    EXPECT_EQ(d->color.r, 0);
    EXPECT_EQ(d->color.g, 44);
    EXPECT_EQ(d->color.b, 255);
}
