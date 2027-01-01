#include "save/SaveFile.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <system_error>

namespace pp {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

constexpr const char* kAbilityIds[] = {"sword", "doubleJump", "boomerang"};

json toJson(const SaveData& d) {
  json root = json::object();
  root["version"] = SaveFile::kVersion;

  json abilities = json::object();
  for (const char* id : kAbilityIds) abilities[id] = d.progress.abilities().has(id);

  json levels = json::object();
  for (const auto& [key, rec] : d.progress.records()) {
    json r = json::object();
    r["complete"] = rec.complete;
    r["coins"] = rec.coins;
    r["secrets"] = rec.secrets;
    r["brokenWalls"] = rec.brokenWalls;
    r["hearts"] = rec.hearts;
    r["bossDefeated"] = rec.bossDefeated;
    r["checkpoint"] = rec.checkpoint;
    levels[key] = r;
  }

  json progress = json::object();
  progress["coins"] = d.progress.coins();
  progress["lastPlayed"] = d.progress.lastPlayedKey();
  progress["abilities"] = abilities;
  json weapons = json::object();
  for (std::size_t i = 0; i < kWeaponSlots; ++i) weapons[kWeaponSlotIds[i]] = d.progress.equippedWeapons()[i];
  progress["weapons"] = weapons;
  progress["levels"] = levels;
  json relics = json::array();
  for (const std::string& id : d.progress.relics()) relics.push_back(id);
  progress["relics"] = relics;
  progress["relicsSpent"] = d.progress.relicsSpent();
  json mapPieces = json::array();
  for (const std::string& id : d.progress.mapPieces()) mapPieces.push_back(id);
  progress["mapPieces"] = mapPieces;
  json upgrades = json::object();
  for (const auto& [id, level] : d.progress.upgrades()) upgrades[id] = level;
  progress["upgrades"] = upgrades;
  json cosmetics = json::array();
  for (const std::string& id : d.progress.cosmetics()) cosmetics.push_back(id);
  progress["cosmetics"] = cosmetics;
  progress["equipped"] = d.progress.equippedCosmetic();
  root["progress"] = progress;

  const Settings& s = d.settings;
  json settings = json::object();
  settings["masterVolume"] = s.masterVolume;
  settings["musicVolume"] = s.musicVolume;
  settings["sfxVolume"] = s.sfxVolume;
  settings["fullscreen"] = s.fullscreen;
  settings["windowWidth"] = s.windowWidth;
  settings["windowHeight"] = s.windowHeight;
  settings["vsync"] = s.vsync;
  settings["integerScaling"] = s.integerScaling;
  root["settings"] = settings;

  // Keys are stored by name ("Space", "Left Shift") so the file stays readable
  // and does not depend on numeric scancodes.
  json bindings = json::object();
  for (std::size_t i = 0; i < kActionCount; ++i) {
    json list = json::array();
    for (const Binding& b : d.bindings[i]) {
      const char* name = SDL_GetScancodeName(static_cast<SDL_Scancode>(b.code));
      if (!name || !*name) continue;
      json entry = json::object();
      entry["key"] = name;
      list.push_back(entry);
    }
    bindings[kActionIds[i]] = list;
  }
  root["bindings"] = bindings;
  return root;
}

std::set<int> readInts(const json& node, const char* key) {
  std::set<int> out;
  if (!node.contains(key)) return out;
  for (const json& v : node.at(key)) out.insert(v.get<int>());
  return out;
}

SaveData fromJson(const json& root) {
  const int version = root.value("version", 0);
  if (version < 1 || version > SaveFile::kVersion) {
    throw std::runtime_error("unsupported save version " + std::to_string(version));
  }

  SaveData d;
  if (root.contains("progress")) {
    const json& p = root["progress"];
    d.progress.restoreCoins(std::max(0, p.value("coins", 0)));
    d.progress.restoreLastPlayedKey(p.value("lastPlayed", std::string{}));
    if (p.contains("abilities")) {
      for (const char* id : kAbilityIds) {
        if (p["abilities"].value(id, false)) d.progress.abilities().unlock(id);
      }
    }
    if (p.contains("weapons")) {  // absent in older saves: the defaults stay
      for (std::size_t i = 0; i < kWeaponSlots; ++i) {
        const auto slot = static_cast<WeaponSlot>(i);
        d.progress.equipWeapon(slot, p["weapons"].value(kWeaponSlotIds[i], d.progress.equippedWeapons()[i]));
      }
    }
    if (p.contains("levels")) {
      for (const auto& [key, r] : p["levels"].items()) {
        LevelRecord rec;
        rec.complete = r.value("complete", false);
        rec.coins = readInts(r, "coins");
        rec.secrets = readInts(r, "secrets");
        rec.brokenWalls = readInts(r, "brokenWalls");
        rec.hearts = readInts(r, "hearts");
        rec.bossDefeated = r.value("bossDefeated", false);
        rec.checkpoint = r.value("checkpoint", -1);
        d.progress.restoreRecord(key, std::move(rec));
      }
    }
    if (p.contains("relics")) {
      for (const json& v : p["relics"]) d.progress.addRelic(v.get<std::string>());
    }
    d.progress.restoreRelicsSpent(p.value("relicsSpent", 0));  // absent before version 3
    if (p.contains("upgrades")) {
      for (const auto& [id, level] : p["upgrades"].items()) {
        d.progress.setUpgradeLevel(id, std::max(0, level.get<int>()));
      }
    }
    if (p.contains("cosmetics")) {
      for (const json& v : p["cosmetics"]) d.progress.addCosmetic(v.get<std::string>());
    }
    if (p.contains("mapPieces")) {
      for (const json& v : p["mapPieces"]) d.progress.addMapPiece(v.get<std::string>());
    }
    d.progress.equipCosmetic(p.value("equipped", std::string{}));
  }
  // Migration 1 -> 2: Bamboo Forest was redesigned as five levels, so v1 level records no
  // longer describe the same levels. Everything else (coins, abilities, hearts...) carries over.
  if (version < 2) d.progress.resetWorldRecordsKeepingHearts("bamboo_forest");

  if (root.contains("settings")) {
    const json& s = root["settings"];
    Settings& out = d.settings;
    out.masterVolume = s.value("masterVolume", out.masterVolume);
    out.musicVolume = s.value("musicVolume", out.musicVolume);
    out.sfxVolume = s.value("sfxVolume", out.sfxVolume);
    out.fullscreen = s.value("fullscreen", out.fullscreen);
    out.windowWidth = s.value("windowWidth", out.windowWidth);
    out.windowHeight = s.value("windowHeight", out.windowHeight);
    out.vsync = s.value("vsync", out.vsync);
    out.integerScaling = s.value("integerScaling", out.integerScaling);
    out.sanitize();
  }

  if (root.contains("bindings")) {
    const json& all = root["bindings"];
    for (std::size_t i = 0; i < kActionCount; ++i) {
      const auto it = all.find(kActionIds[i]);
      if (it == all.end() || !it->is_array()) continue;
      std::vector<Binding> list;
      for (const json& b : *it) {
        if (b.contains("key")) {
          const std::string name = b["key"].get<std::string>();
          const SDL_Scancode sc = SDL_GetScancodeFromName(name.c_str());
          if (sc == SDL_SCANCODE_UNKNOWN) {
            std::fprintf(stderr, "save: unknown key '%s' for %s; ignoring\n", name.c_str(), kActionIds[i]);
          } else {
            list.push_back(Binding::key(sc));
          }
        }
        // Older saves may hold {"mouse": n} entries. Mouse buttons no longer drive any
        // action, so they are dropped here and disappear at the next save.
      }
      d.bindings[i] = std::move(list);  // an empty list keeps the default binding
    }
  }
  return d;
}

SaveData readFile(const fs::path& file) {
  std::ifstream in(file, std::ios::binary);
  if (!in) throw std::runtime_error("cannot open '" + file.string() + "'");
  return fromJson(json::parse(in));
}

}  // namespace

std::string SaveFile::serialize(const SaveData& data) { return toJson(data).dump(); }

std::optional<SaveData> SaveFile::parse(const std::string& text) {
  try {
    return fromJson(json::parse(text));
  } catch (const std::exception&) {
    return std::nullopt;
  }
}

fs::path SaveFile::defaultPath() {
  if (char* dir = SDL_GetPrefPath("PaperPanda", "PaperPanda")) {
    // SDL returns UTF-8; construct from char8_t so non-ASCII user names work on Windows.
    const fs::path p = fs::path(reinterpret_cast<const char8_t*>(dir)) / "save.json";
    SDL_free(dir);
    return p;
  }
  return "save.json";
}

SaveFile::LoadResult SaveFile::load() const {
  LoadResult res;
  std::error_code ec;
  const fs::path bak = sibling(".bak");
  const bool haveMain = fs::exists(path_, ec);
  const bool haveBak = fs::exists(bak, ec);
  if (!haveMain && !haveBak) return res;  // Missing: a fresh install

  std::string problem;
  if (haveMain) {
    try {
      res.data = readFile(path_);
      res.status = LoadStatus::Loaded;
      return res;
    } catch (const std::exception& e) {
      problem = e.what();
    }
  }
  if (haveBak) {
    try {
      res.data = readFile(bak);
      res.status = LoadStatus::Recovered;
      res.message = haveMain ? "Your save was damaged - restored the previous one"
                             : "Restored your previous save";
      if (haveMain) {
        fs::rename(path_, sibling(".corrupt"), ec);  // keep the damaged file for inspection
        commit();
      }
      std::fprintf(stderr, "save: %s (%s); recovered from backup\n", path_.string().c_str(),
                   problem.c_str());
      return res;
    } catch (const std::exception& e) {
      problem += "; backup: " + std::string(e.what());
    }
  }

  // Nothing usable. Move the unreadable file aside so a new save can never destroy it.
  if (haveMain) {
    fs::rename(path_, sibling(".unreadable"), ec);
    commit();
  }
  res.data = SaveData{};
  res.status = LoadStatus::Unreadable;
  res.message = "Could not read your save - starting fresh (old file kept)";
  std::fprintf(stderr, "save: %s unreadable (%s); old file kept as .unreadable\n",
               path_.string().c_str(), problem.c_str());
  return res;
}

void SaveFile::save(const SaveData& data) const {
  if (path_.empty()) throw std::runtime_error("no save path");
  std::error_code ec;
  if (path_.has_parent_path()) fs::create_directories(path_.parent_path(), ec);

  const fs::path tmp = sibling(".tmp");
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("cannot write '" + tmp.string() + "'");
    out << toJson(data).dump(2) << '\n';
    out.flush();
    if (!out) throw std::runtime_error("write failed (disk full?)");
  }
  // Keep the previous good save as .bak (best effort), then swap the new one in.
  if (fs::exists(path_, ec)) {
    fs::copy_file(path_, sibling(".bak"), fs::copy_options::overwrite_existing, ec);
  }
  fs::rename(tmp, path_, ec);
  if (ec) throw std::runtime_error("cannot replace '" + path_.string() + "': " + ec.message());
  commit();
}

void SaveFile::archive(const std::string& tag) const {
  std::error_code ec;
  if (!fs::exists(path_, ec)) return;
  fs::path dst = path_;
  dst.replace_extension();
  dst += "." + tag + ".json";
  fs::copy_file(path_, dst, fs::copy_options::overwrite_existing, ec);
  if (!ec) commit();
}

}  // namespace pp