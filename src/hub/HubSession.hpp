#pragma once
// The HUB: a top-down town you walk around between adventures. Landmarks are solid, and the
// ones that do something are used from anywhere close to them.
#include "core/Camera.hpp"
#include "hub/Interaction.hpp"
#include "hub/TopDownWalker.hpp"
#include "input/InputManager.hpp"
#include "physics/PhysicsWorld.hpp"
#include "render/Renderer.hpp"
#include "world/Level.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace pp::hub {

class HubSession {
  public:
    static constexpr int kSpriteFrames = 9; // see TopDownWalker::frame

    HubSession(Renderer& renderer, const std::filesystem::path& mapFile);

    // Walks with the move keys or the attack keys (WASD and the arrows by default).
    void update(const InputManager& input, float dt);
    void render(Renderer& r, const Camera& cam, const SpriteSheet& walker) const;

    TopDownWalker& walker() {
        return walker_;
    }
    bool blocked(const SDL_FRect& rect) const;
    float widthPx() const {
        return level_.widthPx();
    }
    float heightPx() const {
        return level_.heightPx();
    }
    // What the camera follows: the middle of the panda.
    SDL_FPoint focus() const {
        return {walker_.feet().x, walker_.feet().y - 16.f};
    }
    // The solid rectangle of a landmark in the map, by name.
    std::optional<SDL_FRect> landmark(std::string_view name) const;
    // The place the panda is close enough to use.
    std::optional<Place> placeInReach() const;

  private:
    struct Landmark {
        std::string name;
        SDL_FRect footprint;
    };

    PhysicsWorld physics_; // Level builds colliders in it; the HUB itself does not simulate
    Level level_;
    TopDownWalker walker_;
    SpriteSheet art_;   // one frame per landmark, see HubSession.cpp
    float time_ = 0.f;  // drives the small animations; stands still while the game is paused
    std::vector<Landmark> landmarks_; // sorted back to front
    std::vector<PlaceArea> places_;
};

} // namespace pp::hub
