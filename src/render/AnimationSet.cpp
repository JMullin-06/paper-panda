#include "render/AnimationSet.hpp"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace pp {

using json = nlohmann::json;

AnimationSet AnimationSet::load(const std::filesystem::path& file) {
    std::ifstream in(file);
    if (!in)
        throw std::runtime_error("Cannot open '" + file.string() + "'");

    json root;
    try {
        root = json::parse(in);
    } catch (const json::parse_error& e) {
        throw std::runtime_error(file.string() + ": invalid JSON: " + e.what());
    }

    AnimationSet set;
    set.source_ = file.string();
    try {
        set.frameW_ = root.value("frameWidth", 0);
        set.frameH_ = root.value("frameHeight", 0);
        if (set.frameW_ <= 0 || set.frameH_ <= 0) {
            throw std::runtime_error(set.source_ +
                                     ": 'frameWidth' and 'frameHeight' must be positive");
        }
        for (const auto& [name, a] : root.at("animations").items()) {
            Animation anim;
            anim.firstFrame = a.value("first", 0);
            anim.frameCount = a.value("count", 1);
            anim.fps = a.value("fps", 8.f);
            anim.loop = a.value("loop", true);
            if (anim.firstFrame < 0 || anim.frameCount < 1 || anim.fps <= 0.f) {
                throw std::runtime_error(set.source_ + ": animation '" + name +
                                         "' needs first >= 0, count >= 1 and fps > 0");
            }
            set.anims_.emplace(name, anim);
        }
    } catch (const json::exception& e) {
        throw std::runtime_error(set.source_ + ": malformed animation data: " + e.what());
    }
    return set;
}

int AnimationSet::requiredFrames() const {
    int most = 0;
    for (const auto& [name, a] : anims_)
        most = std::max(most, a.firstFrame + a.frameCount);
    return most;
}

Animation AnimationSet::require(const std::string& name) const {
    const auto it = anims_.find(name);
    if (it == anims_.end()) {
        throw std::runtime_error(source_ + ": missing animation '" + name + "'");
    }
    return it->second;
}

} // namespace pp