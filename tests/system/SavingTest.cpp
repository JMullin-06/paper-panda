// System: when the real Game writes its save, and what it says when the storage fails.
#include "GameTestAccess.hpp"

#include "save/SaveFile.hpp"

#include <filesystem>

using namespace pp;

namespace {

struct FakeStorage : SaveStorage {
    bool ok = true;
    bool failure = false;
    int commits = 0;
    bool readable() const override { return ok; }
    void commit() override { ++commits; }
    bool takeFailure() override {
        const bool result = failure;
        failure = false;
        return result;
    }
};

constexpr int kTwoSeconds = 121; // ticks, with one spare for rounding

} // namespace

class Saving : public ::testing::Test {
  protected:
    test::TempDir dir;
    FakeStorage storage;
};

TEST_F(Saving, TheBrowserWritesUnsavedProgressSoon) {
    GameTestAccess g{dir / "save.json", platform::browserRules(), &storage};
    g.progress().restoreCoins(7);
    g.markUnsaved();
    g.tick(60);
    EXPECT_EQ(storage.commits, 0);
    g.tick(kTwoSeconds - 60);
    EXPECT_EQ(storage.commits, 1);
    EXPECT_FALSE(g.unsaved());
    EXPECT_EQ(SaveFile(dir / "save.json").load().data.progress.coins(), 7);
    g.tick(kTwoSeconds);
    EXPECT_EQ(storage.commits, 1) << "nothing new to write";
}

TEST_F(Saving, TheBrowserWritesASettingImmediately) {
    GameTestAccess g{dir / "save.json", platform::browserRules(), &storage};
    g.key(SDL_SCANCODE_P);
    g.click("Settings");
    g.key(SDL_SCANCODE_LEFT);
    EXPECT_EQ(storage.commits, 1);
    EXPECT_FALSE(g.unsaved());
    EXPECT_FLOAT_EQ(SaveFile(dir / "save.json").load().data.settings.masterVolume, 0.7f);
}

TEST_F(Saving, TheDesktopKeepsItsSavePoints) {
    GameTestAccess g{dir / "save.json", platform::desktopRules(), &storage};
    g.markUnsaved();
    g.tick(600);
    EXPECT_EQ(storage.commits, 0);
    EXPECT_TRUE(g.unsaved());
}

TEST_F(Saving, FlushWritesAtOnceAndOnlyWhatIsUnsaved) {
    GameTestAccess g{dir / "save.json", platform::browserRules(), &storage};
    g.flush();
    EXPECT_EQ(storage.commits, 0);
    g.markUnsaved();
    g.flush();
    EXPECT_EQ(storage.commits, 1);
}

TEST_F(Saving, AFailedCommitIsReportedAndRetried) {
    GameTestAccess g{dir / "save.json", platform::browserRules(), &storage};
    storage.failure = true;
    g.tick();
    EXPECT_EQ(g.toast(), "COULD NOT SAVE (see console)");
    EXPECT_EQ(g.message(), "COULD NOT SAVE (see console)");
    g.tick(kTwoSeconds);
    EXPECT_EQ(storage.commits, 1);
}

TEST_F(Saving, UnreadableStorageWarnsAndIsLeftAlone) {
    storage.ok = false;
    GameTestAccess g{dir / "save.json", platform::browserRules(), &storage};
    EXPECT_EQ(g.toast(), "Can't reach your saves - progress won't be kept");
    g.markUnsaved();
    g.tick(kTwoSeconds);
    g.save();
    EXPECT_EQ(storage.commits, 0);
}
