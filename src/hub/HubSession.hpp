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
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace pp::hub {

class HubSession {
  public:
    static constexpr int kSpriteFrames = 9;   // see TopDownWalker::frame
    static constexpr Uint8 kSeeThrough = 110; // alpha of a landmark the panda is behind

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
    // Where a landmark's picture is drawn (the boat also bobs a pixel or two).
    std::optional<SDL_FRect> artRect(std::string_view name) const;
    // Alpha a landmark is drawn with: see-through while it would hide the panda.
    std::optional<Uint8> landmarkAlpha(std::string_view name) const;
    // Whether a landmark is drawn over the panda. Only one wholly further down the screen is:
    // a panda beside a building stands in front of anything that overhangs from it.
    static bool drawnOverPanda(SDL_FPoint feet, const SDL_FRect& footprint) {
        return feet.y <= footprint.y;
    }
    // The place the panda is close enough to use.
    std::optional<Place> placeInReach() const;

  private:
    struct Landmark {
        std::string name;
        SDL_FRect footprint;
        const SpriteSheet* art; // one frame, assets/sprites/hub/<name>.png

        // Centred on the footprint, standing on its bottom edge.
        SDL_FRect artRect() const;
    };

    const Landmark* find(std::string_view name) const;
    Uint8 alphaOf(const Landmark& l) const;

    PhysicsWorld physics_; // Level builds colliders in it; the HUB itself does not simulate
    Level level_;
    TopDownWalker walker_;
    float time_ = 0.f; // drives the small animations; stands still while the game is paused
    std::map<std::string, SpriteSheet> art_; // shared by everything of the same name
    std::vector<Landmark> landmarks_;        // and props; all solid, sorted back to front
    std::vector<PlaceArea> places_;
};

} // namespace pp::hub
