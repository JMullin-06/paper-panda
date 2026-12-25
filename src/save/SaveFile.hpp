#pragma once
#include "input/InputManager.hpp"
#include "progress/ProgressState.hpp"
#include "settings/Settings.hpp"
#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace pp {

struct SaveData {
  ProgressState progress;
  Settings settings;
  std::array<std::vector<Binding>, kActionCount> bindings;  // empty list = keep the default
};

class SaveFile {
public:
  static constexpr int kVersion = 3;  // 3 added relicsSpent

  enum class LoadStatus { Missing, Loaded, Recovered, Unreadable };
  struct LoadResult {
    LoadStatus status = LoadStatus::Missing;
    SaveData data;        // defaults unless status is Loaded or Recovered
    std::string message;  // non-empty when the player should be told something
  };

  SaveFile() = default;
  explicit SaveFile(std::filesystem::path path) : path_(std::move(path)) {}

  // Per-user data folder (survives reinstalling); falls back to the working directory.
  static std::filesystem::path defaultPath();
  const std::filesystem::path& path() const { return path_; }

  // Never throws. Damaged files are moved aside, never deleted.
  LoadResult load() const;
  // Writes atomically (temp file, backup, rename). Throws std::runtime_error on failure.
  void save(const SaveData& data) const;
  // Best-effort copy of the current save to "<name>.<tag>.json".
  void archive(const std::string& tag) const;

private:
  std::filesystem::path sibling(const std::string& suffix) const {
    std::filesystem::path p = path_;
    p += suffix;
    return p;
  }

  std::filesystem::path path_;
};

}  // namespace pp