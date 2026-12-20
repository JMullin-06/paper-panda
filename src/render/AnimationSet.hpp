#pragma once
#include "render/Animator.hpp"

#include <filesystem>
#include <string>
#include <unordered_map>

namespace pp {

// Named animations for one sprite sheet, loaded from JSON.
class AnimationSet {
  public:
    // Throws std::runtime_error naming the file and the problem.
    static AnimationSet load(const std::filesystem::path& file);

    int frameWidth() const {
        return frameW_;
    }
    int frameHeight() const {
        return frameH_;
    }

    // Highest frame index used plus one: the minimum frame count a sheet needs.
    int requiredFrames() const;

    // Throws std::runtime_error if the animation does not exist.
    Animation require(const std::string& name) const;

  private:
    std::string source_;
    int frameW_ = 32;
    int frameH_ = 32;
    std::unordered_map<std::string, Animation> anims_;
};

} // namespace pp