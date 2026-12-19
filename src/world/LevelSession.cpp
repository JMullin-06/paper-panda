#include "world/LevelSession.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace pp {

namespace {
constexpr float kKillMargin = 96.f;  // fall this far below the level to count as a pit fall

// Point objects mark the feet position; rectangles use bottom-center.
SDL_FPoint feetOf(const TiledObject& o) {
  if (o.isPoint) return {o.bounds.x, o.bounds.y};
  return {o.bounds.x + o.bounds.w * 0.5f, o.bounds.y + o.bounds.h};
}

// Placeholder slash: a lens of strips that sweeps outward from the body and fades.
void drawSlash(Renderer& r, const Camera& cam, const SlashVisual& s) {
  constexpr int kStrips = 8;
  const float reveal = std::min(1.f, s.progress * 3.f);
  const int shown = std::max(1, static_cast<int>(std::ceil(reveal * kStrips)));
  const Uint8 alpha = static_cast<Uint8>(std::clamp((1.f - s.progress) * 235.f, 0.f, 255.f));
  const SDL_Color color{255, 250, 235, alpha};
  const SDL_FRect& b = s.rect;

  for (int i = 0; i < shown; ++i) {
    const float lens =
        std::sin((static_cast<float>(i) + 0.5f) / static_cast<float>(kStrips) * std::numbers::pi_v<float>);
    const float fi = static_cast<float>(i);
    switch (s.dir) {
      case AttackDir::Forward: {
        const float w = b.w / static_cast<float>(kStrips);
        const float h = std::max(2.f, b.h * lens);
        const float x = s.facing > 0 ? b.x + w * fi : b.x + b.w - w * (fi + 1.f);
        r.fillRect({x, b.y + (b.h - h) * 0.5f, w, h}, color, cam);
        break;
      }
      case AttackDir::Up: {
        const float h = b.h / static_cast<float>(kStrips);
        const float w = std::max(2.f, b.w * lens);
        r.fillRect({b.x + (b.w - w) * 0.5f, b.y + b.h - h * (fi + 1.f), w, h}, color, cam);
        break;
      }
      case AttackDir::Down: {
        const float h = b.h / static_cast<float>(kStrips);
        const float w = std::max(2.f, b.w * lens);
        r.fillRect({b.x + (b.w - w) * 0.5f, b.y + h * fi, w, h}, color, cam);
        break;
      }
    }
  }
}

// Placeholder spikes: a dark base with a row of three-tier spikes.
void drawHazard(Renderer& r, const Camera& cam, const SDL_FRect& h) {
  const float q = h.h * 0.25f;
  r.fillRect({h.x, h.y + 3.f * q, h.w, q}, {90, 70, 70, 255}, cam);
  for (float x = h.x; x + 8.f <= h.x + h.w + 0.01f; x += 8.f) {
    r.fillRect({x + 1.f, h.y + 2.f * q, 6.f, q}, {170, 170, 182, 255}, cam);
    r.fillRect({x + 2.f, h.y + q, 4.f, q}, {195, 195, 206, 255}, cam);
    r.fillRect({x + 3.f, h.y, 2.f, q}, {225, 225, 235, 255}, cam);
  }
}

// Applies a sword strike to every living target it overlaps (once per swing,
// enforced by each target's attack-id check) and spawns hit feedback.
template <class T>
void hitTargets(std::vector<T>& targets, const SwordStrike& strike, ParticleSystem& particles,
                float& shake) {
  for (T& t : targets) {
    if (t.dead()) continue;
    const SDL_FRect box = t.hurtbox();
    SDL_FRect overlap;
    if (!SDL_GetRectIntersectionFloat(&strike.rect, &box, &overlap)) continue;
    if (!t.takeHit(strike.hit)) continue;

    const float dir = strike.hit.knockback.x >= 0.f ? 1.f : -1.f;
    particles.burst({overlap.x + overlap.w * 0.5f, overlap.y + overlap.h * 0.5f}, 8,
                    {255, 240, 200, 255}, 160.f, 0.35f, {dir * 60.f, -40.f});
    shake = std::max(shake, t.dead() ? 4.f : 1.5f);
    if (t.dead()) {
      particles.burst({box.x + box.w * 0.5f, box.y + box.h * 0.5f}, 30, {220, 200, 160, 255}, 220.f,
                      0.7f);
    }
  }
}
}  // namespace

LevelSession::LevelSession(Renderer& renderer, const std::filesystem::path& mapFile,
                           const PlayerData& data, const EnemyDatabase& enemyDefs,
                           const Abilities& abilities)
    : physics_(PhysicsWorld::kDefaultGravity),
      level_(physics_, renderer, mapFile),
      player_(physics_, data, level_.spawnFeet()),
      respawnFeet_(level_.spawnFeet()) {
  player_.abilities() = abilities;

  for (const TiledObject* o : level_.objectsOfType("AbilityPickup")) {
    const std::string id = o->properties.getString("ability");
    if (!Abilities::isKnown(id)) {
      std::fprintf(stderr, "%s: AbilityPickup '%s' has unknown ability '%s'; ignoring\n",
                   mapFile.string().c_str(), o->name.c_str(), id.c_str());
      continue;
    }
    if (abilities.has(id)) continue;  // already owned: nothing to find here
    pickups_.emplace_back(id, feetOf(*o));
  }
  for (const TiledObject* o : level_.objectsOfType("TrainingDummy")) {
    dummies_.emplace_back(feetOf(*o));
  }
  for (const TiledObject* o : level_.objectsOfType("Enemy")) {
    const std::string id = o->properties.getString("enemy");
    const EnemyDef* def = enemyDefs.find(id);
    if (!def) {
      std::fprintf(stderr, "%s: Enemy '%s' has unknown type '%s'; ignoring\n",
                   mapFile.string().c_str(), o->name.c_str(), id.c_str());
      continue;
    }
    enemies_.emplace_back(*def, feetOf(*o));
  }
  for (const TiledObject* o : level_.objectsOfType("Hazard")) {
    if (o->isPoint || o->bounds.w <= 0.f || o->bounds.h <= 0.f) {
      std::fprintf(stderr, "%s: Hazard '%s' must be a rectangle; ignoring\n",
                   mapFile.string().c_str(), o->name.c_str());
      continue;
    }
    hazards_.push_back(Hazard{o->bounds, static_cast<int>(o->properties.getNumber("damage", 1.0))});
  }
}

void LevelSession::respawnPlayer() {
  player_.revive(respawnFeet_);
  for (Enemy& e : enemies_) e.reset();
  particles_.clear();
}

LevelSession::Event LevelSession::update(const InputManager& input, float dt) {
  player_.update(input, dt);
  physics_.step(dt);
  player_.postStep();

  const SDL_FRect playerBox = player_.bounds();
  for (Enemy& e : enemies_) e.update(dt, level_, playerBox);
  for (TrainingDummy& d : dummies_) d.update(dt);
  for (AbilityPickup& p : pickups_) p.update(dt);
  particles_.update(dt);

  resolveSwordHits();
  resolvePlayerDamage();
  if (player_.dead()) return Event::PlayerDied;

  // Pit fall: costs one health (ignoring invulnerability), then back to the respawn point.
  if (player_.feet().y > level_.heightPx() + kKillMargin) {
    player_.takeDamage(1, 0.f, /*ignoreInvuln=*/true);
    if (player_.dead()) return Event::PlayerDied;
    player_.teleportToFeet(respawnFeet_);
    return Event::Respawned;
  }

  for (AbilityPickup& p : pickups_) {
    if (p.collected()) continue;
    const SDL_FRect pb = p.bounds();
    if (!SDL_HasRectIntersectionFloat(&playerBox, &pb)) continue;
    p.collect();
    if (player_.abilities().unlock(p.abilityId())) {
      lastUnlocked_ = findAbilityInfo(p.abilityId());
      particles_.burst({pb.x + pb.w * 0.5f, pb.y + pb.h * 0.5f}, 40, {255, 220, 100, 255}, 220.f,
                       0.8f, {0.f, -80.f});
      shake_ = std::max(shake_, 2.f);
      return Event::AbilityUnlocked;
    }
  }

  if (const auto& exit = level_.exitRect()) {
    if (SDL_HasRectIntersectionFloat(&playerBox, &*exit)) return Event::ReachedExit;
  }
  return Event::None;
}

void LevelSession::resolveSwordHits() {
  const auto strike = player_.activeStrike();
  if (!strike) return;
  hitTargets(dummies_, *strike, particles_, shake_);
  hitTargets(enemies_, *strike, particles_, shake_);
}

void LevelSession::damagePlayer(int amount, float knockDir) {
  if (!player_.takeDamage(amount, knockDir)) return;
  const SDL_FRect b = player_.bounds();
  particles_.burst({b.x + b.w * 0.5f, b.y + b.h * 0.5f}, 14, {210, 60, 50, 255}, 200.f, 0.5f,
                   {knockDir * 40.f, -60.f});
  shake_ = std::max(shake_, player_.dead() ? 6.f : 4.f);
}

void LevelSession::resolvePlayerDamage() {
  const SDL_FRect pb = player_.bounds();
  const float pcx = pb.x + pb.w * 0.5f;

  for (const Enemy& e : enemies_) {
    if (!e.dealsContactDamage()) continue;
    const SDL_FRect eb = e.hurtbox();
    if (!SDL_HasRectIntersectionFloat(&pb, &eb)) continue;
    damagePlayer(e.contactDamage(), pcx >= eb.x + eb.w * 0.5f ? 1.f : -1.f);
    return;  // one hit per tick; invulnerability covers the rest
  }
  for (const Hazard& h : hazards_) {
    if (!SDL_HasRectIntersectionFloat(&pb, &h.rect)) continue;
    damagePlayer(h.damage, pcx >= h.rect.x + h.rect.w * 0.5f ? 1.f : -1.f);
    return;
  }
}

void LevelSession::render(Renderer& r, const Camera& cam, const SpriteSheet& playerSheet,
                          float alpha, bool debugBoxes) const {
  level_.render(r, cam);
  for (const Hazard& h : hazards_) drawHazard(r, cam, h.rect);
  for (const AbilityPickup& p : pickups_) p.render(r, cam);
  for (const TrainingDummy& d : dummies_) d.render(r, cam);
  for (const Enemy& e : enemies_) e.render(r, cam);

  if (!player_.blinkHidden()) {
    const SDL_FPoint sp = player_.spritePosition(alpha);
    r.drawSprite(playerSheet, player_.frame(), sp.x, sp.y, player_.facingLeft(), cam);
  }
  if (const auto slash = player_.slashVisual(alpha)) drawSlash(r, cam, *slash);
  particles_.render(r, cam);

  if (debugBoxes) {
    r.strokeRect(player_.bounds(), {80, 220, 80, 255}, cam);
    for (const TrainingDummy& d : dummies_) {
      if (!d.dead()) r.strokeRect(d.hurtbox(), {240, 220, 60, 255}, cam);
    }
    for (const Enemy& e : enemies_) {
      if (!e.dead()) r.strokeRect(e.hurtbox(), {240, 140, 40, 255}, cam);
    }
    for (const Hazard& h : hazards_) r.strokeRect(h.rect, {200, 60, 200, 255}, cam);
    if (const auto strike = player_.activeStrike()) r.strokeRect(strike->rect, {240, 60, 60, 255}, cam);
  }
}

}  // namespace pp