#include "world/LevelSession.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <string_view>
#include <type_traits>

namespace pp {

namespace {
constexpr float kKillMargin = 96.f;     // fall this far below the level to count as a pit fall
constexpr float kGateOpenTime = 0.4f;   // visual retract time

// Point objects mark the feet position; rectangles use bottom-center.
SDL_FPoint feetOf(const TiledObject& o) {
  if (o.isPoint) return {o.bounds.x, o.bounds.y};
  return {o.bounds.x + o.bounds.w * 0.5f, o.bounds.y + o.bounds.h};
}

// Placeholder slash: a lens of strips that sweeps outward from the body and fades.
void drawSlash(Renderer& r, const Camera& cam, const SlashVisual& s) {
  constexpr int kStrips = 8;
  constexpr float kDot = 4.f;
  const float reveal = std::min(1.f, s.progress * 3.f);
  const int shown = std::max(1, static_cast<int>(std::ceil(reveal * kStrips)));
  const Uint8 alpha = static_cast<Uint8>(std::clamp((1.f - s.progress) * 235.f, 0.f, 255.f));
  const SDL_Color color{255, 250, 235, alpha};
  const StrikeArea& a = s.area;
  const float step = (a.to - a.from) / static_cast<float>(kStrips);

  for (int i = 0; i < shown; ++i) {
    const float lens =
        std::sin((static_cast<float>(i) + 0.5f) / static_cast<float>(kStrips) * std::numbers::pi_v<float>);
    const float half = std::max(1.f, a.halfWidth * lens);
    // Small squares, so the same code draws level, upright and diagonal slashes.
    for (float along = a.from + step * static_cast<float>(i); along < a.from + step * static_cast<float>(i + 1);
         along += kDot) {
      for (float across = -half; across < half; across += kDot) {
        const SDL_FPoint p = a.at(along + kDot * 0.5f, across + kDot * 0.5f);
        r.fillRect({p.x - kDot * 0.5f, p.y - kDot * 0.5f, kDot, kDot}, color, cam);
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

// Wooden gate that retracts upward as `open` goes 0 -> 1.
void drawGate(Renderer& r, const Camera& cam, const SDL_FRect& g, float open) {
  const float h = g.h * (1.f - open);
  if (h <= 0.5f) return;
  r.fillRect({g.x, g.y, g.w, h}, {118, 84, 54, 255}, cam);
  for (float y = g.y + 6.f; y < g.y + h - 2.f; y += 16.f) {
    r.fillRect({g.x, y, g.w, 3.f}, {75, 52, 34, 255}, cam);
  }
  r.fillRect({g.x, g.y, 3.f, h}, {75, 52, 34, 255}, cam);
  r.fillRect({g.x + g.w - 3.f, g.y, 3.f, h}, {75, 52, 34, 255}, cam);
}

// A post topped with an orb: red when off, green when on.
void drawSwitch(Renderer& r, const Camera& cam, const SDL_FRect& rc, bool on, float flash, float clock) {
  const float cx = rc.x + rc.w * 0.5f;
  const float base = rc.y + rc.h;
  const SDL_Color orb = flash > 0.f ? SDL_Color{255, 255, 255, 255}
                        : on        ? SDL_Color{90, 210, 100, 255}
                                    : SDL_Color{210, 70, 60, 255};
  r.fillRect({cx - 7.f, base - 5.f, 14.f, 5.f}, {85, 70, 60, 255}, cam);
  r.fillRect({cx - 2.f, rc.y + 14.f, 4.f, std::max(0.f, rc.h - 18.f)}, {110, 90, 70, 255}, cam);
  r.fillRect({cx - 8.f, rc.y, 16.f, 16.f}, {40, 30, 25, 255}, cam);
  r.fillRect({cx - 6.f, rc.y + 2.f, 12.f, 12.f}, orb, cam);
  if (!on) {  // a pulsing ring says "hit me"
    const float pulse = 0.5f + 0.5f * std::sin(clock * 6.f);
    const auto a = static_cast<Uint8>(90.f + 150.f * pulse);
    const float grow = 2.f + 2.f * pulse;
    r.strokeRect({cx - 8.f - grow, rc.y - grow, 16.f + 2.f * grow, 16.f + 2.f * grow}, {255, 225, 110, a}, cam);
  }
}

// Applies one weapon hit (sword strike or boomerang leg) to every living target
// it overlaps (once per attack id, enforced by each target) and spawns feedback.
bool overlaps(const SDL_FRect& area, const SDL_FRect& box) { return SDL_HasRectIntersectionFloat(&area, &box); }
bool overlaps(const StrikeArea& area, const SDL_FRect& box) { return area.overlaps(box); }

// Where an area and a target meet, for the impact effects.
SDL_FRect impactRect(const SDL_FRect& area, const SDL_FRect& box) {
  SDL_FRect out{};
  SDL_GetRectIntersectionFloat(&area, &box, &out);
  return out;
}
SDL_FRect impactRect(const StrikeArea& area, const SDL_FRect& box) { return impactRect(area.bounds(), box); }

template <class T, class Area>
void hitTargets(std::vector<T>& targets, const Area& area, const Hit& hit,
                ParticleSystem& particles, float& shake, std::vector<Sfx>& sfx) {
  for (T& t : targets) {
    if (t.dead()) continue;
    const SDL_FRect box = t.hurtbox();
    if (!overlaps(area, box)) continue;
    const SDL_FRect overlap = impactRect(area, box);
    if (!t.takeHit(hit)) continue;
    if constexpr (std::is_same_v<T, Breakable>) {
      sfx.push_back(t.dead() ? Sfx::WallBreak : Sfx::Hit);
    } else if constexpr (std::is_same_v<T, Boss>) {
      sfx.push_back(Sfx::Hit);  // its death has its own cues
    } else {
      sfx.push_back(t.dead() ? Sfx::EnemyDie : Sfx::Hit);
    }

    const float dir = hit.knockback.x >= 0.f ? 1.f : -1.f;
    particles.burst({overlap.x + overlap.w * 0.5f, overlap.y + overlap.h * 0.5f}, 8,
                    {255, 240, 200, 255}, 160.f, 0.35f, {dir * 60.f, -40.f});
    shake = std::max(shake, t.dead() ? 4.f : 1.5f);
    if (t.dead()) {
      particles.burst({box.x + box.w * 0.5f, box.y + box.h * 0.5f}, 30, {220, 200, 160, 255}, 220.f,
                      0.7f);
    }
  }
}

SDL_FRect snapToTiles(const SDL_FRect& r, float tw, float th) {
  const float x0 = std::floor(r.x / tw) * tw;
  const float y0 = std::floor(r.y / th) * th;
  const float x1 = std::ceil((r.x + r.w) / tw) * tw;
  const float y1 = std::ceil((r.y + r.h) / th) * th;
  return {x0, y0, x1 - x0, y1 - y0};
}

// Wall-colored tiles painted over a secret room; they fade out once it is found.
void drawSecretCover(Renderer& r, const Camera& cam, const SDL_FRect& rc, float tile, float amount,
                     SDL_Color tint) {
  if (amount <= 0.f) return;
  const auto m = [&](Uint8 v, Uint8 t) { return static_cast<Uint8>(v * t / 255); };
  const Uint8 a = static_cast<Uint8>(amount * 255.f);
  for (float y = rc.y; y < rc.y + rc.h; y += tile) {
    for (float x = rc.x; x < rc.x + rc.w; x += tile) {
      r.fillRect({x, y, tile, tile}, {m(120, tint.r), m(100, tint.g), m(80, tint.b), a}, cam);
      r.fillRect({x + tile - 1.f, y, 1.f, tile}, {m(100, tint.r), m(82, tint.g), m(64, tint.b), a}, cam);  // same seams as the tileset
      r.fillRect({x, y + tile - 1.f, tile, 1.f}, {m(100, tint.r), m(82, tint.g), m(64, tint.b), a}, cam);
    }
  }
}
}  // namespace

LevelSession::LevelSession(Renderer& renderer, const std::filesystem::path& mapFile,
                           const PlayerData& data, const EnemyDatabase& enemyDefs,
                           const BossDatabase& bossDefs, const Loadout& loadout,
                           const LevelRecord& record)
    : physics_(PhysicsWorld::kDefaultGravity),
      level_(physics_, renderer, mapFile),
      player_(physics_, data, level_.spawnFeet()),
      boomerang_(data.boomerang),
      respawnFeet_(level_.spawnFeet()) {
  player_.abilities() = loadout.abilities;
  player_.setMaxHealth(loadout.maxHealth);
  applyLoadout(loadout);
  const std::string where = mapFile.string();

  for (const TiledObject* o : level_.objectsOfType("AbilityPickup")) {
    const std::string id = o->properties.getString("ability");
    if (!Abilities::isKnown(id)) {
      std::fprintf(stderr, "%s: AbilityPickup '%s' has unknown ability '%s'; ignoring\n",
                   where.c_str(), o->name.c_str(), id.c_str());
      continue;
    }
    if (loadout.abilities.has(id)) continue;  // already owned: nothing to find here
    pickups_.emplace_back(id, feetOf(*o));
  }
  for (const TiledObject* o : level_.objectsOfType("TrainingDummy")) {
    dummies_.emplace_back(feetOf(*o));
  }
  for (const TiledObject* o : level_.objectsOfType("Enemy")) {
    const std::string id = o->properties.getString("enemy");
    const EnemyDef* def = enemyDefs.find(id);
    if (!def) {
      std::fprintf(stderr, "%s: Enemy '%s' has unknown type '%s'; ignoring\n", where.c_str(),
                   o->name.c_str(), id.c_str());
      continue;
    }
    enemies_.emplace_back(*def, feetOf(*o));
  }
  for (const TiledObject* o : level_.objectsOfType("Hazard")) {
    if (o->isPoint || o->bounds.w <= 0.f || o->bounds.h <= 0.f) {
      std::fprintf(stderr, "%s: Hazard '%s' must be a rectangle; ignoring\n", where.c_str(),
                   o->name.c_str());
      continue;
    }
    hazards_.push_back(Hazard{o->bounds, static_cast<int>(o->properties.getNumber("damage", 1.0))});
  }
  for (const TiledObject* o : level_.objectsOfType("Checkpoint")) {
    checkpoints_.emplace_back(feetOf(*o), o->id);
  }
  if (record.checkpoint >= 0) {  // resume from the last checkpoint touched
    for (Checkpoint& c : checkpoints_) {
      if (c.id() != record.checkpoint) continue;
      c.restoreActive();
      respawnFeet_ = c.feet();
      player_.teleportToFeet(c.feet());
    }
  }

  for (const TiledObject* o : level_.objectsOfType("Gate")) {
    const std::string id = o->properties.getString("id");
    if (o->isPoint || o->bounds.w <= 0.f || o->bounds.h <= 0.f || id.empty()) {
      std::fprintf(stderr, "%s: Gate '%s' must be a rectangle with a string property 'id'; ignoring\n",
                   where.c_str(), o->name.c_str());
      continue;
    }
    // Snap outward to the tile grid (enemy collision assumes tile-aligned solids).
    const float tw = level_.tileW();
    const float th = level_.tileH();
    const float x0 = std::floor(o->bounds.x / tw) * tw;
    const float y0 = std::floor(o->bounds.y / th) * th;
    const float x1 = std::ceil((o->bounds.x + o->bounds.w) / tw) * tw;
    const float y1 = std::ceil((o->bounds.y + o->bounds.h) / th) * th;
    const SDL_FRect snapped{x0, y0, x1 - x0, y1 - y0};
    gates_.push_back(Gate{id, snapped, level_.addBlocker(physics_, snapped)});
  }
  for (const TiledObject* o : level_.objectsOfType("Switch")) {
    const std::string target = o->properties.getString("target");
    if (target.empty()) {
      std::fprintf(stderr, "%s: Switch '%s' needs a string property 'target'; ignoring\\n",
                   where.c_str(), o->name.c_str());
      continue;
    }
    const SDL_FRect rect =
        o->isPoint ? SDL_FRect{o->bounds.x - 10.f, o->bounds.y - 44.f, 20.f, 44.f} : o->bounds;
    const bool hasGate = std::any_of(gates_.begin(), gates_.end(),
                                     [&](const Gate& g) { return g.id == target; });
    if (!hasGate) {
      std::fprintf(stderr, "%s: Switch '%s' targets '%s' but no Gate has that id\\n",
                   where.c_str(), o->name.c_str(), target.c_str());
    }
    switches_.push_back(Switch{rect, target});
  }

  for (const TiledObject* o : level_.objectsOfType("Coin")) {
    ++coinsTotal_;
    if (record.coins.count(o->id) != 0) {
      ++coinsFound_;  // collected in an earlier visit: counted, but not spawned
      continue;
    }
    const SDL_FPoint center =
        o->isPoint ? SDL_FPoint{o->bounds.x, o->bounds.y}
                   : SDL_FPoint{o->bounds.x + o->bounds.w * 0.5f,
                                o->bounds.y + o->bounds.h * 0.5f};
    const int value = std::max(1, static_cast<int>(o->properties.getNumber("value", 1.0)));
    coins_.emplace_back(o->id, value, center);
  }

  // --- Boss encounter: one Boss + one BossArena (+ optional ArenaSeal) ---
  bossBeatenBefore_ = record.bossDefeated;
  const auto bossObjs = level_.objectsOfType("Boss");
  const auto arenaObjs = level_.objectsOfType("BossArena");
  if (!bossObjs.empty() && !record.bossDefeated) {
    const std::string bossId = bossObjs.front()->properties.getString("boss");
    const BossDef* def = bossDefs.find(bossId);
    if (!def) {
      std::fprintf(stderr, "%s: Boss has unknown type '%s'; ignoring\\n", where.c_str(),
                   bossId.c_str());
    } else if (arenaObjs.empty() || arenaObjs.front()->isPoint) {
      std::fprintf(stderr, "%s: a Boss needs a rectangle object of class 'BossArena'; ignoring\\n",
                   where.c_str());
    } else {
      arena_ = arenaObjs.front()->bounds;
      bosses_.emplace_back(*def, arena_, feetOf(*bossObjs.front()));
      level_.setExitActive(false);  // unlocked when the boss falls

      for (const TiledObject* o : level_.objectsOfType("ArenaSeal")) {
        if (o->isPoint || o->bounds.w <= 0.f || o->bounds.h <= 0.f) continue;
        const SDL_FRect rect = snapToTiles(o->bounds, level_.tileW(), level_.tileH());
        const int id = level_.addBlocker(physics_, rect);
        level_.setBlockerOpen(id, true);  // open until the fight starts
        sealBlockers_.push_back(id);
        sealRects_.push_back(rect);
      }
    }
  }

  // --- Platforms, breakables and secrets ---
  for (const char* cls : {"MovingPlatform", "CollapsingPlatform"}) {
    for (const TiledObject* o : level_.objectsOfType(cls)) {
      if (o->isPoint || o->bounds.w <= 0.f || o->bounds.h <= 0.f) {
        std::fprintf(stderr, "%s: %s '%s' must be a rectangle; ignoring\n", where.c_str(), cls,
                     o->name.c_str());
        continue;
      }
      PlatformSpec spec;
      spec.rect = o->bounds;
      if (std::string_view(cls) == "MovingPlatform") {
        spec.offset = {static_cast<float>(o->properties.getNumber("dx", 0.0)),
                       static_cast<float>(o->properties.getNumber("dy", 0.0))};
        spec.speed = static_cast<float>(o->properties.getNumber("speed", 60.0));
        spec.wait = static_cast<float>(o->properties.getNumber("wait", 0.5));
        if (spec.speed <= 0.f) {
          std::fprintf(stderr, "%s: MovingPlatform '%s' needs speed > 0; ignoring\n", where.c_str(),
                       o->name.c_str());
          continue;
        }
      } else {
        spec.collapsing = true;
        spec.delay = static_cast<float>(o->properties.getNumber("delay", 0.6));
        spec.respawn = static_cast<float>(o->properties.getNumber("respawn", 3.0));
      }
      platforms_.emplace_back(physics_, spec);
    }
  }
  for (const TiledObject* o : level_.objectsOfType("Breakable")) {
    if (o->isPoint || o->bounds.w <= 0.f || o->bounds.h <= 0.f) {
      std::fprintf(stderr, "%s: Breakable '%s' must be a rectangle; ignoring\n", where.c_str(),
                   o->name.c_str());
      continue;
    }
    if (record.brokenWalls.count(o->id) != 0) continue;
    // Tile-aligned, because enemy collision snaps to tile edges.
    const SDL_FRect rect = snapToTiles(o->bounds, level_.tileW(), level_.tileH());
    const int hits = std::max(1, static_cast<int>(o->properties.getNumber("hits", 1.0)));
    breakables_.emplace_back(rect, hits, level_.addBlocker(physics_, rect), o->id);
  }
  for (const TiledObject* o : level_.objectsOfType("SecretArea")) {
    if (o->isPoint || o->bounds.w <= 0.f || o->bounds.h <= 0.f) continue;
    Secret s{snapToTiles(o->bounds, level_.tileW(), level_.tileH())};
    s.id = o->id;
    if (record.secrets.count(o->id) != 0) {  // already revealed in an earlier visit
      s.found = true;
      s.cover = 0.f;
    }
    secrets_.push_back(s);
  }

  for (const TiledObject* o : level_.objectsOfType("LevelExit"))
    exitNeedsClear_ = exitNeedsClear_ || o->properties.getBool("needsEnemiesDefeated");

  for (const TiledObject* o : level_.objectsOfType("Hint")) {
    std::string text = o->properties.getString("text");
    if (o->isPoint || o->bounds.w <= 0.f || o->bounds.h <= 0.f || text.empty()) {
      std::fprintf(stderr, "%s: Hint '%s' needs a rectangle and a 'text' property; ignoring\n",
                   where.c_str(), o->name.c_str());
      continue;
    }
    hints_.push_back(Hint{o->id, o->bounds, std::move(text)});
  }

  // --- Permanent collectibles ---
  const auto centerOf = [](const TiledObject& o) {
    return o.isPoint ? SDL_FPoint{o.bounds.x, o.bounds.y}
                     : SDL_FPoint{o.bounds.x + o.bounds.w * 0.5f, o.bounds.y + o.bounds.h * 0.5f};
  };
  for (const TiledObject* o : level_.objectsOfType("HeartContainer")) {
    if (record.hearts.count(o->id) != 0) continue;  // already collected
    collectibles_.emplace_back(Collectible::Kind::Heart, o->id, std::string{}, centerOf(*o));
  }
  for (const TiledObject* o : level_.objectsOfType("Relic")) {
    const std::string key = o->properties.getString("id");
    if (key.empty()) {
      std::fprintf(stderr, "%s: Relic '%s' needs a string property 'id'; ignoring\n", where.c_str(),
                   o->name.c_str());
      continue;
    }
    if (loadout.relics.count(key) != 0) continue;  // you already own it
    collectibles_.emplace_back(Collectible::Kind::Relic, o->id, key, centerOf(*o));
  }

  // The player asks the level whether there is room to stand up.
  player_.setSolidQuery([this](const SDL_FRect& r) { return level_.overlapsSolid(r); });
}

void LevelSession::setMapPieceReward(std::string id) {
  const auto bossObjs = level_.objectsOfType("Boss");
  if (id.empty() || bossObjs.empty()) return;  // nothing could ever drop it: don't lock the exit
  if (bosses_.empty() && !bossBeatenBefore_) return;  // the boss failed to load
  mapPieceId_ = std::move(id);
  level_.setExitActive(false);
  if (bosses_.empty()) mapPiece_.emplace(feetOf(*bossObjs.front()));
}

void LevelSession::respawnPlayer() {
  player_.revive(respawnFeet_);
  player_.resetBoomerang();
  boomerang_.reset();
  for (Enemy& e : enemies_) e.reset();
  if (!bosses_.empty() && !bossHandled_) {  // dying mid-fight resets the whole encounter
    bosses_.front().reset();
    fightStarted_ = false;
    bossKillCued_ = false;
    for (const int id : sealBlockers_) level_.setBlockerOpen(id, true);
  }
  projectiles_.clear();
  particles_.clear();
}

LevelSession::Event LevelSession::update(const InputManager& input, float dt) {
  clock_ += dt;
  level_.update(dt);
  // Platforms: find the one the player stands on (before anything moves), then step them.
  const SDL_FRect preBox = player_.bounds();
  const float preVy = player_.velocity().y;
  Platform* rider = nullptr;
  for (Platform& p : platforms_) {
    const bool riding = p.supports(preBox, preVy);
    if (riding && !rider) rider = &p;
    p.beginTick(dt, riding, preBox);
  }
  player_.setGroundVelocityY(rider ? rider->velocity().y : 0.f);

  player_.update(input, dt);
  physics_.step(dt);
  player_.postStep();
  for (const FxCue& f : player_.takeFx()) applyFx(f);

  for (Platform& p : platforms_) p.endTick();
  // Upward motion is already handled by contact; carrying only the horizontal and
  // downward parts avoids double-counting and keeps you attached on the way down.
  if (rider && player_.grounded()) {
    player_.carry({rider->delta().x, std::max(0.f, rider->delta().y)});
  }

  const SDL_FRect playerBox = player_.bounds();
  const SDL_FPoint playerCenter{playerBox.x + playerBox.w * 0.5f, playerBox.y + playerBox.h * 0.5f};

  // Boomerang: spawn a requested throw, fly, and catch.
  if (const auto t = player_.takeThrow()) boomerang_.throwFrom(playerCenter, t->dir, t->facing);
  if (boomerang_.update(dt, level_, playerCenter)) {
    player_.onBoomerangCaught();
    sfx_.push_back(Sfx::Catch);
    particles_.burst(playerCenter, 6, {255, 190, 90, 255}, 120.f, 0.25f);
  }
  if (const auto p = boomerang_.consumeBounce()) {
    particles_.burst(*p, 6, {230, 230, 235, 255}, 140.f, 0.25f);
  }

  for (Enemy& e : enemies_) {
    e.update(dt, level_, playerBox);
    if (const auto shot = e.takeShot()) {
      projectiles_.emplace_back(*shot);
      sfx_.push_back(Sfx::EnemyShoot);
    }
  }
  for (Projectile& p : projectiles_) p.update(dt, level_);
  std::erase_if(projectiles_, [](const Projectile& p) { return p.dead(); });
  for (Breakable& b : breakables_) b.update(dt);
  const bool bossDefeatedNow = updateBoss(dt, playerBox);
  for (TrainingDummy& d : dummies_) d.update(dt);
  for (AbilityPickup& p : pickups_) p.update(dt);
  for (Checkpoint& c : checkpoints_) c.update(dt);
  for (Switch& s : switches_) s.flash = std::max(0.f, s.flash - dt);
  for (Gate& g : gates_) {
    if (g.open) g.openAmount = std::min(1.f, g.openAmount + dt / kGateOpenTime);
  }
  particles_.update(dt);

  resolveSwordHits();
  resolveBoomerangHits();
  processBreakables();
  for (Enemy& e : enemies_) {
    if (const auto at = e.takeBlock()) {  // a shield stopped a hit
      particles_.burst(*at, 6, {230, 235, 245, 255}, 160.f, 0.2f);
      shake_ = std::max(shake_, 1.f);
      sfx_.push_back(Sfx::Clink);
    }
  }
  resolvePlayerDamage();
  if (player_.dead()) return Event::PlayerDied;

  for (Coin& c : coins_) {
  c.update(dt);
  if (c.collected()) continue;
  const SDL_FRect cb = c.bounds();
  if (!SDL_HasRectIntersectionFloat(&playerBox, &cb)) continue;
  c.collect();
  ++coinsFound_;
  sfx_.push_back(Sfx::Coin);
  newCoins_.push_back(CoinPickup{c.objectId(), c.value()});
  particles_.burst({cb.x + cb.w * 0.5f, cb.y + cb.h * 0.5f}, 8, {255, 220, 90, 255}, 120.f, 0.35f,
                    {0.f, -40.f});
}
  // Pit fall: costs one health (ignoring invulnerability), then back to the respawn point.
  if (player_.feet().y > level_.heightPx() + kKillMargin) {
    player_.takeDamage(1, 0.f, /*ignoreInvuln=*/true);
    if (player_.dead()) return Event::PlayerDied;
    player_.teleportToFeet(respawnFeet_);
    return Event::Respawned;
  }

  if (bossDefeatedNow) return Event::BossDefeated;

  if (mapPiece_) {
    mapPiece_->update(dt, level_);
    const SDL_FRect mb = mapPiece_->bounds();
    if (mapPiece_->ready() && SDL_HasRectIntersectionFloat(&playerBox, &mb)) {
      particles_.burst({mb.x + mb.w * 0.5f, mb.y + mb.h * 0.5f}, 40, {255, 225, 130, 255}, 220.f, 0.8f,
                       {0.f, -80.f});
      shake_ = std::max(shake_, 2.f);
      sfx_.push_back(Sfx::AbilityUnlock);
      mapPiece_.reset();
      mapPieceTaken_ = true;
      level_.setExitActive(true);
      return Event::MapPieceCollected;
    }
  }

  bool itemFoundNow = false;
  for (Collectible& c : collectibles_) {
    c.update(dt);
    if (c.collected()) continue;
    const SDL_FRect cb = c.bounds();
    if (!SDL_HasRectIntersectionFloat(&playerBox, &cb)) continue;
    c.collect();
    itemFoundNow = true;
    particles_.burst(c.center(), 24, {255, 235, 170, 255}, 200.f, 0.7f, {0.f, -60.f});
    shake_ = std::max(shake_, 2.f);
    if (c.kind() == Collectible::Kind::Heart) {
      player_.addMaxHealth(1);
      newHearts_.push_back(c.objectId());
      itemMessage_ = "MAX HEALTH UP!";
      sfx_.push_back(Sfx::AbilityUnlock);
    } else {
      newRelics_.push_back(c.key());
      itemMessage_ = "RELIC FOUND!";
      sfx_.push_back(Sfx::SecretFound);
    }
  }
  if (itemFoundNow) return Event::ItemFound;

  for (AbilityPickup& p : pickups_) {
    if (p.collected()) continue;
    const SDL_FRect pb = p.bounds();
    if (!SDL_HasRectIntersectionFloat(&playerBox, &pb)) continue;
    p.collect();
    if (player_.abilities().unlock(p.abilityId())) {
      player_.selectWeaponFor(p.abilityId());
      lastUnlocked_ = findAbilityInfo(p.abilityId());
      sfx_.push_back(Sfx::AbilityUnlock);
      particles_.burst({pb.x + pb.w * 0.5f, pb.y + pb.h * 0.5f}, 40, {255, 220, 100, 255}, 220.f,
                       0.8f, {0.f, -80.f});
      shake_ = std::max(shake_, 2.f);
      return Event::AbilityUnlocked;
    }
  }

  for (Checkpoint& c : checkpoints_) {
    if (c.active()) continue;
    const SDL_FRect trigger = c.trigger();
    if (!SDL_HasRectIntersectionFloat(&playerBox, &trigger)) continue;
    for (Checkpoint& other : checkpoints_) other.setActive(false);  // only one at a time
    c.setActive(true);
    newCheckpoint_ = c.id();
    sfx_.push_back(Sfx::Checkpoint);
    respawnFeet_ = c.feet();
    particles_.burst({c.feet().x, c.feet().y - 40.f}, 24, {255, 220, 110, 255}, 180.f, 0.7f,
                     {0.f, -60.f});
    return Event::CheckpointReached;
  }

  bool secretFoundNow = false;
  const SDL_FPoint pc{playerBox.x + playerBox.w * 0.5f, playerBox.y + playerBox.h * 0.5f};
  for (Secret& s : secrets_) {
    if (s.found) {
      s.cover = std::max(0.f, s.cover - dt / 0.5f);
    } else if (pc.x >= s.rect.x && pc.x <= s.rect.x + s.rect.w && pc.y >= s.rect.y &&
               pc.y <= s.rect.y + s.rect.h) {
      s.found = true;
      secretFoundNow = true;
      newSecrets_.push_back(s.id);
      sfx_.push_back(Sfx::SecretFound);
      particles_.burst(pc, 20, {255, 230, 140, 255}, 180.f, 0.7f, {0.f, -50.f});
    }
  }
  if (secretFoundNow) return Event::SecretFound;

  // A "needsEnemiesDefeated" exit opens once nothing is left alive (boss levels use the boss).
  if (exitNeedsClear_ && bosses_.empty() && !mapPiecePending()) level_.setExitActive(!exitWaitingForEnemies());
  if (const auto& exit = level_.exitRect(); exit && level_.exitActive()) {
    if (SDL_HasRectIntersectionFloat(&playerBox, &*exit)) return Event::ReachedExit;
  }
  return Event::None;
}

bool LevelSession::updateBoss(float dt, const SDL_FRect& playerBox) {
  if (bosses_.empty()) return false;
  Boss& boss = bosses_.front();

  // The fight starts once the player is well inside the arena, so closing the
  // seal behind them can never trap or push them.
  if (!fightStarted_ && !player_.dead()) {
    constexpr float kInset = 64.f;
    const float cx = playerBox.x + playerBox.w * 0.5f;
    const float cy = playerBox.y + playerBox.h * 0.5f;
    if (cx > arena_.x + kInset && cx < arena_.x + arena_.w - kInset &&
        cy > arena_.y + kInset && cy < arena_.y + arena_.h) {
      fightStarted_ = true;
      boss.start();
      for (const int id : sealBlockers_) level_.setBlockerOpen(id, false);
    }
  }

  boss.update(dt, level_, playerBox);
  for (const Boss::Cue& c : boss.takeCues()) applyCue(c);

  // The killing blow: one sting (Game also freezes the world on it) before the death plays out.
  if (boss.dead() && !bossKillCued_) {
    bossKillCued_ = true;
    sfx_.push_back(Sfx::BossDefeated);
    shake_ = std::max(shake_, 8.f);
  }

  if (boss.defeated() && !bossHandled_) {
    bossHandled_ = true;
    for (const int id : sealBlockers_) level_.setBlockerOpen(id, true);
    level_.setExitActive(!mapPiecePending());
    if (mapPiecePending()) {  // drop it where the boss fell
      const SDL_FRect body = boss.lastBody();
      mapPiece_.emplace(SDL_FPoint{body.x + body.w * 0.5f, body.y + body.h});
    }
    return true;
  }
  return false;
}

void LevelSession::applyCue(const Boss::Cue& cue) {
  switch (cue.type) {
    case Boss::Cue::Type::Roar:
      sfx_.push_back(Sfx::BossRoar);
      shake_ = std::max(shake_, 5.f);
      particles_.burst(cue.pos, 24, {255, 210, 120, 255}, 240.f, 0.7f);
      break;
    case Boss::Cue::Type::Land:
      sfx_.push_back(Sfx::BossLand);
      shake_ = std::max(shake_, 7.f);
      particles_.burst(cue.pos, 20, {210, 190, 150, 255}, 200.f, 0.5f, {0.f, -60.f});
      break;
    case Boss::Cue::Type::WallHit:
      sfx_.push_back(Sfx::BossWallHit);
      shake_ = std::max(shake_, 6.f);
      particles_.burst(cue.pos, 16, {240, 235, 225, 255}, 220.f, 0.5f);
      break;
    case Boss::Cue::Type::SpikeLand:
      sfx_.push_back(Sfx::BossSpike);
      particles_.burst(cue.pos, 5, {170, 210, 120, 255}, 100.f, 0.3f);
      break;
    case Boss::Cue::Type::Tongue:
      sfx_.push_back(Sfx::EnemyShoot);
      break;
    case Boss::Cue::Type::Death:
      sfx_.push_back(Sfx::BossDeath);
      shake_ = std::max(shake_, 4.f);
      particles_.burst(cue.pos, 16, {255, 230, 150, 255}, 200.f, 0.6f);
      break;
  }
}

SDL_FRect LevelSession::cameraBounds() const {
  if (!bosses_.empty() && fightStarted_ && !bossHandled_) return arena_;
  return {0.f, 0.f, level_.widthPx(), level_.heightPx()};
}

std::optional<LevelSession::BossStatus> LevelSession::bossStatus() const {
  if (bosses_.empty() || !fightStarted_) return std::nullopt;
  const Boss& b = bosses_.front();
  if (b.defeated()) return std::nullopt;
  return BossStatus{b.def().name, b.healthFraction(), b.barReveal(), b.phase(),
                    static_cast<int>(b.def().phases.size())};
}

void LevelSession::applyFx(const FxCue& f) {
  const SDL_Color dust{214, 200, 165, 200};
  switch (f.type) {
    case FxCue::Type::Jump:
      particles_.burst(f.pos, 5, dust, 70.f, 0.28f, {0.f, -20.f});
      break;
    case FxCue::Type::Land:
      particles_.burst(f.pos, 4 + static_cast<int>(8.f * f.strength), dust, 90.f, 0.32f, {0.f, -25.f});
      break;
    case FxCue::Type::Run:
      particles_.burst({f.pos.x, f.pos.y - 2.f}, 2, dust, 40.f, 0.22f, {f.dir * 25.f, -15.f});
      break;
    case FxCue::Type::WallSlide:
      particles_.burst(f.pos, 2, dust, 30.f, 0.25f, {0.f, -5.f});
      break;
    case FxCue::Type::WallJump:
      particles_.burst(f.pos, 7, dust, 90.f, 0.3f, {f.dir * 60.f, -10.f});
      break;
    case FxCue::Type::Pogo:
      particles_.burst(f.pos, 8, {255, 240, 200, 255}, 140.f, 0.3f, {0.f, 40.f});
      break;
  }
}

void LevelSession::resolveSwordHits() {
  const auto strike = player_.activeStrike();
  if (!strike) return;
  const std::size_t sfxBefore = sfx_.size();
  hitTargets(dummies_, strike->area, strike->hit, particles_, shake_, sfx_);
  hitTargets(enemies_, strike->area, strike->hit, particles_, shake_, sfx_);
  hitTargets(bosses_, strike->area, strike->hit, particles_, shake_, sfx_);
  hitTargets(breakables_, strike->area, strike->hit, particles_, shake_, sfx_);
  for (Projectile& p : projectiles_) {  // slash enemy shots out of the air
    const SDL_FRect pr = p.rect();
    if (!strike->area.overlaps(pr)) continue;
    p.kill();
    sfx_.push_back(Sfx::ProjectileBreak);
    particles_.burst(p.pos(), 6, {250, 220, 120, 255}, 140.f, 0.25f);
  }

  // Down-strike pogo: in the air, hitting anything with a downward strike (straight or diagonal)
  // bounces you: a target, a breakable, a shot or spikes.
  if (strike->dir.y > 0 && !player_.grounded()) {
    const bool hitSomething = sfx_.size() > sfxBefore;
    bool hitSpikes = false;
    for (const Hazard& h : hazards_) {
      if (strike->area.overlaps(h.rect)) hitSpikes = true;
    }
    if ((hitSomething || hitSpikes) && player_.pogo(strike->hit.attackId) && !hitSomething) {
      sfx_.push_back(Sfx::Clink);  // spikes are silent otherwise
    }
  }
}

void LevelSession::resolveBoomerangHits() {
  if (!boomerang_.active()) return;
  // A wall stops the boomerang just short of the wall's hurtbox, so breakables
  // are also tested where it actually struck.
  const auto wallStrike = boomerang_.consumeWallStrike();
  if (wallStrike) hitTargets(breakables_, wallStrike->box, wallStrike->hit, particles_, shake_, sfx_);
  const SDL_FRect box = boomerang_.hitbox();
  const Hit hit = boomerang_.currentHit();
  hitTargets(dummies_, box, hit, particles_, shake_, sfx_);
  hitTargets(enemies_, box, hit, particles_, shake_, sfx_);
  hitTargets(bosses_, box, hit, particles_, shake_, sfx_);
  if (wallStrike) {  // one bounce is one hit: the return leg must not count it again
    for (Breakable& b : breakables_) {
      const SDL_FRect wall = b.hurtbox();
      if (SDL_HasRectIntersectionFloat(&wallStrike->box, &wall)) b.ignoreAttack(hit.attackId);
    }
  }
  hitTargets(breakables_, box, hit, particles_, shake_, sfx_);
  for (Projectile& p : projectiles_) {
    const SDL_FRect pr = p.rect();
    if (!SDL_HasRectIntersectionFloat(&box, &pr)) continue;
    p.kill();
    sfx_.push_back(Sfx::ProjectileBreak);
    particles_.burst(p.pos(), 6, {250, 220, 120, 255}, 140.f, 0.25f);
  }

  for (Switch& s : switches_) {
    if (s.on) continue;
    if (SDL_HasRectIntersectionFloat(&box, &s.rect)) activateSwitch(s);
  }
}

void LevelSession::processBreakables() {
  for (Breakable& b : breakables_) {
    if (!b.consumeBroken()) continue;
    newWalls_.push_back(b.objectId());
    level_.setBlockerOpen(b.blocker(), true);  // opens the way for you, enemies and the boomerang
    const SDL_FRect& r = b.rect();
    particles_.burst({r.x + r.w * 0.5f, r.y + r.h * 0.5f}, 26, {170, 130, 80, 255}, 240.f, 0.8f);
    shake_ = std::max(shake_, 3.f);
  }
}

void LevelSession::activateSwitch(Switch& s) {
  sfx_.push_back(Sfx::SwitchOn);
  s.on = true;
  s.flash = 0.2f;
  particles_.burst({s.rect.x + s.rect.w * 0.5f, s.rect.y + 8.f}, 14, {110, 230, 120, 255}, 150.f,
                   0.5f, {0.f, -40.f});
  for (Gate& g : gates_) {
    if (g.id != s.target || g.open) continue;
    g.open = true;
    sfx_.push_back(Sfx::GateOpen);
    level_.setBlockerOpen(g.blocker, true);
    particles_.burst({g.rect.x + g.rect.w * 0.5f, g.rect.y + g.rect.h * 0.5f}, 24,
                     {170, 130, 90, 255}, 160.f, 0.6f);
    shake_ = std::max(shake_, 3.f);
  }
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
  for (const Boss& b : bosses_) {
    for (const DamageZone& z : b.damageZones()) {
      if (!SDL_HasRectIntersectionFloat(&pb, &z.rect)) continue;
      const float from = z.sourceX.value_or(z.rect.x + z.rect.w * 0.5f);
      damagePlayer(z.damage, pcx >= from ? 1.f : -1.f);
      return;
    }
  }
  for (Projectile& p : projectiles_) {
    const SDL_FRect r = p.rect();
    if (!SDL_HasRectIntersectionFloat(&pb, &r)) continue;
    const float dir = pcx >= p.pos().x ? 1.f : -1.f;  // pushed away from where it came from
    p.kill();  // consumed even if you were invulnerable, so it can't hit twice
    damagePlayer(p.damage(), dir);
    return;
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
  for (const Platform& p : platforms_) p.render(r, cam, alpha);
  for (const Gate& g : gates_) drawGate(r, cam, g.rect, g.openAmount);
  for (const Checkpoint& c : checkpoints_) c.render(r, cam);
  for (const Hazard& h : hazards_) drawHazard(r, cam, h.rect);
  for (const Switch& s : switches_) drawSwitch(r, cam, s.rect, s.on, s.flash, clock_);
  for (const AbilityPickup& p : pickups_) p.render(r, cam);
  for (const Coin& c : coins_) c.render(r, cam);
  for (const Collectible& c : collectibles_) c.render(r, cam);
  for (const TrainingDummy& d : dummies_) d.render(r, cam);
  for (const Enemy& e : enemies_) e.render(r, cam);
  for (const Breakable& b : breakables_) b.render(r, cam);
  for (const Projectile& p : projectiles_) p.render(r, cam);
  if (fightStarted_ && !bossHandled_) {
    for (const SDL_FRect& s : sealRects_) drawGate(r, cam, s, 0.f);  // sealed behind you
  }
  for (const Boss& b : bosses_) b.render(r, cam);
  if (mapPiece_) mapPiece_->render(r, cam);

  if (!player_.blinkHidden()) {
    const SDL_FPoint sp = player_.spritePosition(alpha);
    const SDL_FPoint sq = player_.squash();
    r.drawSprite(playerSheet, player_.frame(), sp.x, sp.y, player_.facingLeft(), cam, sq.x, sq.y);
  }
  if (const auto slash = player_.slashVisual(alpha)) drawSlash(r, cam, *slash);
  boomerang_.render(r, cam, alpha);
  particles_.render(r, cam);
  for (const Secret& s : secrets_) drawSecretCover(r, cam, s.rect, level_.tileW(), s.cover, level_.tint());

  if (debugBoxes) {
    r.strokeRect(player_.bounds(), {80, 220, 80, 255}, cam);
    for (const TrainingDummy& d : dummies_) {
      if (!d.dead()) r.strokeRect(d.hurtbox(), {240, 220, 60, 255}, cam);
    }
    for (const Enemy& e : enemies_) {
      if (!e.dead()) r.strokeRect(e.hurtbox(), {240, 140, 40, 255}, cam);
    }
    for (const Boss& b : bosses_) {
      if (!b.dead()) r.strokeRect(b.hurtbox(), {240, 140, 40, 255}, cam);
      for (const DamageZone& z : b.damageZones()) r.strokeRect(z.rect, {200, 60, 200, 255}, cam);
    }
    if (!bosses_.empty()) r.strokeRect(arena_, {80, 140, 240, 255}, cam);
    for (const Hazard& h : hazards_) r.strokeRect(h.rect, {200, 60, 200, 255}, cam);
    for (const Switch& s : switches_) r.strokeRect(s.rect, {200, 60, 200, 255}, cam);
    for (const Gate& g : gates_) r.strokeRect(g.rect, {200, 60, 200, 255}, cam);
    for (const Checkpoint& c : checkpoints_) r.strokeRect(c.trigger(), {80, 140, 240, 255}, cam);
    for (const Platform& p : platforms_) r.strokeRect(p.rect(), {200, 60, 200, 255}, cam);
    for (const Breakable& b : breakables_) r.strokeRect(b.hurtbox(), {240, 140, 40, 255}, cam);
    for (const Projectile& p : projectiles_) r.strokeRect(p.rect(), {240, 60, 60, 255}, cam);
    for (const Secret& s : secrets_) r.strokeRect(s.rect, {80, 140, 240, 255}, cam);
    if (boomerang_.active()) r.strokeRect(boomerang_.hitbox(), {60, 220, 230, 255}, cam);
    if (const auto strike = player_.activeStrike()) {
      for (const SDL_FPoint& p : strike->area.corners()) r.fillRect({p.x - 1.f, p.y - 1.f, 3.f, 3.f}, {240, 60, 60, 255}, cam);
    }
  }
}

const std::string* LevelSession::activeHint() const {
  const SDL_FRect b = player_.bounds();
  const SDL_FPoint c{b.x + b.w * 0.5f, b.y + b.h * 0.5f};
  for (const Hint& h : hints_) {
    if (c.x >= h.rect.x && c.x < h.rect.x + h.rect.w && c.y >= h.rect.y && c.y < h.rect.y + h.rect.h)
      return &h.text;
  }
  return nullptr;
}

bool LevelSession::exitWaitingForEnemies() const {
  if (!exitNeedsClear_) return false;
  for (const Enemy& e : enemies_) {
    if (!e.dead()) return true;
  }
  return false;
}

}  // namespace pp