#include "account/CloudSync.hpp"
#include "FakeAccountService.hpp"
#include "TestSupport.hpp"

#include <gtest/gtest.h>

namespace pp {
namespace {

using account::CloudSync;
using Phase = CloudSync::Phase;

SaveData withCoins(int coins) {
    SaveData data;
    data.progress.restoreCoins(coins);
    return data;
}

int coinsIn(const std::string& text) {
    return SaveFile::parse(text).value().progress.coins();
}

class CloudSyncTest : public ::testing::Test {
  protected:
    test::TempDir dir;
    test::FakeAccountService server;
    std::unique_ptr<CloudSync> sync;

    void SetUp() override {
        restart();
    }
    void restart() {
        sync = std::make_unique<CloudSync>(server, dir / "accounts", nullptr,
                                           [](const ProgressState& p) { return p.hasProgress(); });
        ASSERT_TRUE(sync->begin(server.account));
        sync->update(0.f);
    }
    void change(int coins) { // as the game does: write the file, then say so
        const SaveData data = withCoins(coins);
        SaveFile{sync->cachePath()}.save(data);
        sync->changed(data);
    }
    void run(float seconds) {
        for (float t = 0.f; t < seconds; t += 0.25f)
            sync->update(0.25f);
    }
};

TEST_F(CloudSyncTest, RefusesAnAccountIdThatIsNotAUuid) {
    for (const char* id : {"", "..", "../../etc", "11111111-1111-4111-8111-11111111111/"})
        EXPECT_FALSE(sync->begin(id)) << id;
}

TEST_F(CloudSyncTest, SendsAtOnceThenGathersChangesForFifteenSeconds) {
    EXPECT_EQ(sync->phase(), Phase::Ready);
    change(1);
    run(0.25f);
    ASSERT_EQ(server.puts.size(), 1u);
    for (int i = 2; i <= 20; ++i)
        change(i);
    run(14.f);
    EXPECT_EQ(server.puts.size(), 1u);
    run(2.f);
    ASSERT_EQ(server.puts.size(), 2u);
    EXPECT_EQ(coinsIn(server.save().data), 20);
    run(60.f);
    EXPECT_EQ(server.puts.size(), 2u); // nothing new
}

TEST_F(CloudSyncTest, AMilestoneDoesNotWait) {
    change(1);
    run(1.f);
    SaveData data = withCoins(2);
    data.progress.addMapPiece("piece");
    SaveFile{sync->cachePath()}.save(data);
    sync->changed(data);
    run(0.25f);
    EXPECT_EQ(server.puts.size(), 2u);
}

TEST_F(CloudSyncTest, HasOneRequestAtATimeAndIgnoresNoAnswer) {
    server.hold = true;
    change(1);
    run(1.f);
    change(2);
    sync->hidden();
    run(60.f);
    EXPECT_EQ(server.puts.size(), 1u);
    server.release();
    run(1.f);
    EXPECT_EQ(server.puts.size(), 2u);
    EXPECT_EQ(coinsIn(server.save().data), 2);
}

TEST_F(CloudSyncTest, RetriesTheSameWriteWithGrowingGaps) {
    server.down = true;
    change(1);
    run(1.f);
    EXPECT_TRUE(sync->offline());
    change(2);
    run(2.f);
    ASSERT_EQ(server.puts.size(), 2u);
    EXPECT_EQ(server.puts[1].mutationId, server.puts[0].mutationId);
    EXPECT_EQ(server.puts[1].data, server.puts[0].data);
    run(600.f);
    EXPECT_LT(server.puts.size(), 20u); // no more than about one a minute
    server.down = false;
    run(90.f);
    EXPECT_FALSE(sync->offline());
    EXPECT_EQ(coinsIn(server.save().data), 2);
    EXPECT_TRUE(sync->allSent());
}

TEST_F(CloudSyncTest, ALostAnswerIsNotAConflict) {
    server.loseAnswer = true;
    change(1);
    run(5.f);
    EXPECT_EQ(sync->phase(), Phase::Ready);
    EXPECT_EQ(server.save().revision, 1);
}

TEST_F(CloudSyncTest, ALostAnswerThenARestartIsNotAConflict) {
    server.loseAnswer = true;
    change(1);
    run(0.25f);
    change(2); // never sent
    restart();
    EXPECT_EQ(sync->phase(), Phase::Ready);
    EXPECT_EQ(sync->takeData().value().progress.coins(), 2);
    run(1.f);
    EXPECT_EQ(coinsIn(server.save().data), 2);
}

TEST_F(CloudSyncTest, AnEmptyGameNeverReplacesProgressUnlessStartedOnPurpose) {
    change(5);
    run(1.f);
    change(0);
    run(60.f);
    EXPECT_EQ(coinsIn(server.save().data), 5);

    sync->newGame();
    change(0);
    run(1.f);
    EXPECT_EQ(coinsIn(server.save().data), 0);
    EXPECT_TRUE(server.puts.back().replace);
    EXPECT_EQ(coinsIn(server.save().preserved), 5);
}

TEST_F(CloudSyncTest, ALostLocalCopyTakesTheCloudSave) {
    server.down = true;
    change(5);
    server.down = false;
    server.elsewhere(SaveFile::serialize(withCoins(8)));
    std::filesystem::remove(sync->cachePath());
    restart();
    EXPECT_EQ(sync->phase(), Phase::Ready);
    EXPECT_EQ(sync->takeData().value().progress.coins(), 8);
}

} // namespace
} // namespace pp
