#include "render/Theme.hpp"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace pp {

using json = nlohmann::json;

namespace {

Uint8 byte(int v) { return static_cast<Uint8>(std::clamp(v, 0, 255)); }

SDL_Color readColor(const json& j, const std::string& where) {
  if (!j.is_array() || (j.size() != 3 && j.size() != 4)) {
    throw std::runtime_error(where + ": a color must be [r, g, b] or [r, g, b, a]");
  }
  return SDL_Color{byte(j[0].get<int>()), byte(j[1].get<int>()), byte(j[2].get<int>()),
                   j.size() == 4 ? byte(j[3].get<int>()) : Uint8{255}};
}

std::vector<LayerDef> readLayers(const json& node, const char* key, const std::string& where) {
  std::vector<LayerDef> out;
  if (!node.contains(key)) return out;
  for (const json& l : node[key]) {
    LayerDef d;
    d.image = l.at("image").get<std::string>();
    d.parallax = l.value("parallax", d.parallax);
    d.autoscroll = l.value("autoscroll", d.autoscroll);
    const std::string anchor = l.value("anchor", std::string("screen"));
    if (anchor != "screen" && anchor != "ground") {
      throw std::runtime_error(where + ", layer '" + d.image + "': unknown anchor '" + anchor +
                               "' (screen or ground)");
    }
    d.anchorGround = anchor == "ground";
    if (l.contains("tint")) d.tint = readColor(l["tint"], where + ", layer '" + d.image + "'");
    out.push_back(std::move(d));
  }
  return out;
}

AmbientKind parseKind(const std::string& s, const std::string& where) {
  if (s == "leaf") return AmbientKind::Leaf;
  if (s == "mote") return AmbientKind::Mote;
  if (s == "snow") return AmbientKind::Snow;
  if (s == "none") return AmbientKind::None;
  throw std::runtime_error(where + ": unknown ambient kind '" + s + "' (leaf, mote, snow or none)");
}

}  // namespace

const ThemeDef* ThemeDatabase::find(const std::string& id) const {
  const auto it = themes_.find(id);
  return it == themes_.end() ? nullptr : &it->second;
}

std::string ThemeDatabase::themeFor(const std::string& worldId, int levelNumber) const {
  char num[16];
  std::snprintf(num, sizeof num, "%02d", levelNumber);
  const auto it = overrides_.find(worldId + "/" + num);
  return it == overrides_.end() ? worldId : it->second;
}

ThemeDatabase ThemeDatabase::load(const std::filesystem::path& file) {
  ThemeDatabase db;
  std::ifstream in(file);
  if (!in) {
    std::fprintf(stderr, "themes: cannot open '%s'; using the plain look\n", file.string().c_str());
    return db;
  }

  json root;
  try {
    root = json::parse(in);
  } catch (const json::parse_error& e) {
    throw std::runtime_error(file.string() + ": invalid JSON: " + e.what());
  }

  const std::string where = file.string();
  try {
    if (root.contains("levelOverrides")) {
      for (const auto& [key, v] : root["levelOverrides"].items()) {
        db.overrides_[key] = v.get<std::string>();
      }
    }
    for (const auto& [id, t] : root.at("themes").items()) {
      const std::string tw = where + ": theme '" + id + "'";
      ThemeDef d;
      d.id = id;
      if (t.contains("sky")) {
        d.skyTop = readColor(t["sky"].at("top"), tw);
        d.skyBottom = readColor(t["sky"].at("bottom"), tw);
      }
      d.back = readLayers(t, "back", tw);
      d.front = readLayers(t, "front", tw);
      if (t.contains("ambient")) {
        const json& a = t["ambient"];
        d.ambient.kind = parseKind(a.value("kind", std::string("none")), tw);
        d.ambient.count = std::clamp(a.value("count", 0), 0, 400);
        d.ambient.fall = a.value("fall", d.ambient.fall);
        d.ambient.wind = a.value("wind", d.ambient.wind);
        d.ambient.sway = a.value("sway", d.ambient.sway);
        d.ambient.size = std::max(1.f, a.value("size", d.ambient.size));
        if (a.contains("colors")) {
          for (const json& c : a["colors"]) d.ambient.colors.push_back(readColor(c, tw));
        }
      }
      if (t.contains("tileTint")) d.tileTint = readColor(t["tileTint"], tw);
      if (t.contains("accent")) d.accent = readColor(t["accent"], tw);
      if (t.contains("select")) {
        const json& s = t["select"];
        d.select.art = s.value("art", std::string{});
        if (s.contains("ink")) d.select.ink = readColor(s["ink"], tw);
        if (s.contains("highlight")) d.select.highlight = readColor(s["highlight"], tw);
        if (s.contains("pressed")) d.select.pressed = readColor(s["pressed"], tw);
        if (s.contains("resting")) d.select.resting = readColor(s["resting"], tw);
      }
      d.vignette = std::clamp(t.value("vignette", 0.f), 0.f, 1.f);
      if (t.contains("paper")) {
        d.paperImage = t["paper"].value("image", std::string{});
        d.paperAlpha = std::clamp(t["paper"].value("alpha", 0.5f), 0.f, 1.f);
      }
      db.themes_.emplace(id, std::move(d));
    }
  } catch (const json::exception& e) {
    throw std::runtime_error(where + ": malformed theme data: " + e.what());
  }
  return db;
}

}  // namespace pp