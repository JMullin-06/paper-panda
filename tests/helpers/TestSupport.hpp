#pragma once
// Test-only helpers shared by every suite. Nothing here is linked into the game.
#include <filesystem>
#include <string>
#include <string_view>

namespace pp::test {

// Absolute path of a shipped game asset, e.g. assetPath("data/enemies.json").
std::filesystem::path assetPath(std::string_view relative);

// Absolute path of a test-owned data file under tests/data, e.g. dataPath("invalid/enemy_bad_color.json").
std::filesystem::path dataPath(std::string_view relative);

// A unique scratch directory removed (recursively) on destruction. Each test that touches
// the filesystem owns one, so tests never share files and can run in any order or in parallel.
class TempDir {
  public:
    TempDir();
    ~TempDir();
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;

    const std::filesystem::path& path() const { return dir_; }
    std::filesystem::path operator/(std::string_view name) const { return dir_ / name; }

    // Writes `content` to <dir>/<name> (creating parents) and returns the full path.
    std::filesystem::path write(std::string_view name, std::string_view content) const;

  private:
    std::filesystem::path dir_;
};

// Reads a whole file; returns "" if it cannot be opened.
std::string readAll(const std::filesystem::path& file);

} // namespace pp::test
