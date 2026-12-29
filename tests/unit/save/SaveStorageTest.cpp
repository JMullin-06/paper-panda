// Unit: SaveFile tells its storage when files change, and only then.
#include "save/SaveFile.hpp"

#include "TestSupport.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>

using namespace pp;

namespace {

struct FakeStorage : SaveStorage {
  bool ok = true;
  int commits = 0;
  bool readable() const override { return ok; }
  void commit() override { ++commits; }
};

void damage(const std::filesystem::path& file) { std::ofstream(file) << "not json"; }

}  // namespace

class SaveStorageHook : public ::testing::Test {
protected:
  test::TempDir dir;
  FakeStorage storage;
  SaveFile file{dir / "save.json", &storage};
};

TEST_F(SaveStorageHook, EverySaveIsCommitted) {
  file.save({});
  file.save({});
  EXPECT_EQ(storage.commits, 2);
}

TEST_F(SaveStorageHook, ReadingChangesNothing) {
  EXPECT_EQ(file.load().status, SaveFile::LoadStatus::Missing);
  SaveFile(dir / "save.json").save({});
  EXPECT_EQ(file.load().status, SaveFile::LoadStatus::Loaded);
  EXPECT_EQ(storage.commits, 0);
}

TEST_F(SaveStorageHook, SettingAsideADamagedSaveIsCommitted) {
  file.save({});
  file.save({});  // leaves a .bak
  damage(dir / "save.json");
  storage.commits = 0;
  EXPECT_EQ(file.load().status, SaveFile::LoadStatus::Recovered);
  EXPECT_EQ(storage.commits, 1);
}

TEST_F(SaveStorageHook, SettingAsideAnUnreadableSaveIsCommitted) {
  damage(dir / "save.json");
  EXPECT_EQ(file.load().status, SaveFile::LoadStatus::Unreadable);
  EXPECT_EQ(storage.commits, 1);
}

TEST_F(SaveStorageHook, ArchivingIsCommitted) {
  file.archive("nothing-yet");
  EXPECT_EQ(storage.commits, 0);
  file.save({});
  file.archive("copy");
  EXPECT_EQ(storage.commits, 2);
}

TEST_F(SaveStorageHook, AFailedSaveIsNotCommitted) {
  std::filesystem::create_directory(dir / "save.json.tmp");  // the temp file can't be opened
  EXPECT_THROW(file.save({}), std::runtime_error);
  EXPECT_EQ(storage.commits, 0);
}

TEST_F(SaveStorageHook, UnreadableStorageIsNeverWrittenTo) {
  storage.ok = false;
  file.save({});
  file.archive("copy");
  EXPECT_EQ(storage.commits, 0);
}
