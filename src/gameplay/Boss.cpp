#include "gameplay/Boss.hpp"

#include "world/Level.hpp"

#include <algorithm>
#include <cmath>

namespace pp {

namespace {
constexpr float kGravity = 1800.f;
constexpr float kMaxFall = 900.f;
constexpr float kSkin = 0.01f;          // gap kept after snapping to a tile edge
constexpr float kTransitionTime = 1.4f; // phase-change roar
constexpr float kMinTelegraph = 0.45f;  // never shorter, however fast the phase
constexpr float kSpikeMinGap = 48.f;    // minimum distance between rain lanes
constexpr float kActiveTimeout = 4.f;   // watchdog: no attack may run longer than this

SDL_Color scaled(SDL_Color c, float f) {
    return {static_cast<Uint8>(c.r * f), static_cast<Uint8>(c.g * f), static_cast<Uint8>(c.b * f),
            c.a};
}

void drawExclaim(Renderer& r, const Camera& cam, float cx, float topY, SDL_Color c) {
    r.fillRect({cx - 2.f, topY, 4.f, 10.f}, c, cam);
    r.fillRect({cx - 2.f, topY + 13.f, 4.f, 4.f}, c, cam);
}
} // namespace

Boss::Boss(const BossDef& def, const SDL_FRect& arena, SDL_FPoint feet)
    : def_(&def), arena_(arena), home_(feet) {
    reset();
}

void Boss::reset() {
    x_ = home_.x;
    y_ = home_.y;
    vx_ = vy_ = 0.f;
    facing_ = -1;
    grounded_ = airborne_ = stunned_ = false;
    health_ = def_->maxHealth;
    phase_ = 0;
    attackIdx_ = 0;
    attack_ = nullptr;
    markX_ = home_.x;
    tongueLen_ = 0.f;
    rainXs_.clear();
    rainSpawned_ = 0;
    flash_ = deathCueTimer_ = 0.f;
    lastAttackId_ = 0;
    hazards_.clear();
    cues_.clear();
    rng_.seed(20240611u); // fixed seed: every attempt shows the same lane sequence
    enter(State::Dormant);
}

void Boss::start() {
    if (state_ != State::Dormant)
        return;
    enter(State::Intro);
    cues_.push_back(Cue{Cue::Type::Roar, center()});
}

float Boss::barReveal() const {
    if (state_ == State::Dormant)
        return 0.f;
    if (state_ == State::Intro && def_->introTime > 0.f) {
        return std::clamp(stateTime_ / def_->introTime, 0.f, 1.f);
    }
    return 1.f;
}

int Boss::phaseFor(float fraction) const {
    int p = 0;
    for (std::size_t i = 0; i < def_->phases.size(); ++i) {
        if (fraction <= def_->phases[i].fromHealthFraction)
            p = static_cast<int>(i);
    }
    return p;
}

SDL_FRect Boss::hurtbox() const {
    if (state_ == State::Dead)
        return {0.f, 0.f, 0.f, 0.f};
    return bodyBox();
}

bool Boss::takeHit(const Hit& hit) {
    const bool fightable = state_ == State::Rest || state_ == State::Telegraph ||
                           state_ == State::Active || state_ == State::Recover;
    if (!fightable || hit.attackId == lastAttackId_)
        return false; // once per attack
    lastAttackId_ = hit.attackId;
    health_ -= hit.damage;
    flash_ = 0.10f;

    if (health_ <= 0) {
        health_ = 0;
        hazards_.clear();
        tongueLen_ = 0.f;
        vx_ = 0.f;
        stunned_ = false;
        deathCueTimer_ = 0.f;
        enter(State::Dying, def_->deathTime);
        cues_.push_back(Cue{Cue::Type::Death, center()});
        return true;
    }

    const int next = phaseFor(healthFraction());
    if (next > phase_) {
        phase_ = next;
        attackIdx_ = 0; // each phase starts its pattern from the top
        hazards_.clear();
        tongueLen_ = 0.f;
        vx_ = 0.f;
        stunned_ = false;
        cues_.push_back(Cue{Cue::Type::Roar, center()});
        enter(State::Transition, kTransitionTime);
    }
    return true;
}

std::vector<DamageZone> Boss::damageZones() const {
    std::vector<DamageZone> zones;
    switch (state_) {
    case State::Rest:
    case State::Telegraph:
    case State::Recover:
        zones.push_back({bodyBox(), def_->contactDamage});
        break;
    case State::Active: {
        // Rain and tongue come from a standing boss, so its body only does contact damage.
        const bool bodyAttack =
            attack_ && attack_->type != AttackType::Rain && attack_->type != AttackType::Tongue;
        zones.push_back({bodyBox(), bodyAttack ? attack_->damage : def_->contactDamage});
        if (const auto tongue = tongueRect())
            zones.push_back({*tongue, attack_->damage, x_});
        break;
    }
    default:
        break; // Dormant, Intro, Transition, Dying, Dead: harmless
    }
    for (const Hazard& h : hazards_)
        zones.push_back({h.rect, h.damage});
    return zones;
}

SDL_FRect Boss::tongueBox(float length) const {
    const float mouthX = x_ + static_cast<float>(facing_) * def_->width * 0.5f;
    return {facing_ > 0 ? mouthX : mouthX - length,
            y_ - attack_->tongueHeight - attack_->tongueThickness * 0.5f, length,
            attack_->tongueThickness};
}

std::optional<SDL_FRect> Boss::tongueRect() const {
    if (state_ != State::Active || !attack_ || attack_->type != AttackType::Tongue ||
        tongueLen_ <= 0.f)
        return std::nullopt;
    return tongueBox(tongueLen_);
}

// ---------------------------------------------------------------------------
// Behavior
// ---------------------------------------------------------------------------

void Boss::update(float dt, const Level& level, const SDL_FRect& pb) {
    flash_ = std::max(0.f, flash_ - dt);
    stateTime_ += dt;
    const float playerX = pb.x + pb.w * 0.5f;
    const BossPhaseDef& ph = def_->phases[static_cast<std::size_t>(phase_)];

    switch (state_) {
    case State::Dormant:
    case State::Dead:
        vx_ = 0.f;
        break;
    case State::Intro:
        vx_ = 0.f;
        faceToward(playerX);
        if (stateTime_ >= def_->introTime)
            enter(State::Rest, ph.rest);
        break;
    case State::Rest:
        vx_ = 0.f;
        faceToward(playerX);
        if (stateTime_ >= stateDuration_)
            beginAttack(playerX);
        break;
    case State::Telegraph:
        vx_ = 0.f; // facing and target stay locked, so the attack can be dodged
        if (stateTime_ >= stateDuration_)
            beginActive();
        break;
    case State::Active:
        break; // driven by afterMove()
    case State::Recover:
    case State::Transition:
        vx_ = 0.f;
        if (stateTime_ >= stateDuration_) {
            stunned_ = false;
            enter(State::Rest, ph.rest);
        }
        break;
    case State::Dying: {
        vx_ = 0.f;
        deathCueTimer_ -= dt;
        if (deathCueTimer_ <= 0.f) {
            deathCueTimer_ = 0.25f;
            std::uniform_real_distribution<float> j(-0.5f, 0.5f);
            cues_.push_back(Cue{
                Cue::Type::Death,
                {x_ + j(rng_) * def_->width, y_ - def_->height * 0.5f + j(rng_) * def_->height}});
        }
        if (stateTime_ >= def_->deathTime)
            enter(State::Dead);
        break;
    }
    }

    vy_ = std::min(vy_ + kGravity * dt, kMaxFall);
    const bool hitWall = moveX(level, vx_ * dt);
    moveY(level, vy_ * dt);
    if (state_ == State::Active)
        afterMove(level, hitWall);
    updateHazards(dt, level);
}

void Boss::beginAttack(float playerX) {
    const BossPhaseDef& ph = def_->phases[static_cast<std::size_t>(phase_)];
    const std::string& key = ph.attacks[static_cast<std::size_t>(attackIdx_) % ph.attacks.size()];
    ++attackIdx_;
    attack_ = &def_->attacks.at(key);

    faceToward(playerX);
    const float half = def_->width * 0.5f;
    markX_ = std::clamp(playerX, arena_.x + half, arena_.x + arena_.w - half);
    if (attack_->type == AttackType::Rain)
        chooseRainLanes(playerX);
    enter(State::Telegraph, std::max(kMinTelegraph, attack_->telegraph / scale()));
}

void Boss::beginActive() {
    const float s = scale();
    enter(State::Active);
    switch (attack_->type) {
    case AttackType::Charge:
        vx_ = static_cast<float>(facing_) * attack_->speed * s;
        break;
    case AttackType::Slam:
    case AttackType::Leap: {
        const float airTime = 2.f * attack_->leapSpeedY / kGravity;
        const float vMax = attack_->leapSpeedX * s;
        vx_ = std::clamp((markX_ - x_) / airTime, -vMax, vMax);
        vy_ = -attack_->leapSpeedY;
        airborne_ = false;
        if (vx_ != 0.f)
            facing_ = vx_ > 0.f ? 1 : -1;
        break;
    }
    case AttackType::Rain:
        rainSpawned_ = 0;
        break;
    case AttackType::Tongue:
        tongueLen_ = 0.f;
        cues_.push_back(Cue{Cue::Type::Tongue, center()});
        break;
    }
}

void Boss::extendTongue(const Level& level) {
    const float s = scale();
    const float extend = attack_->extendTime / s;
    const float hold = attack_->holdTime / s;
    const float retract = attack_->retractTime / s;

    float out = 1.f; // fraction of full reach
    if (stateTime_ < extend)
        out = stateTime_ / extend;
    else if (stateTime_ > extend + hold)
        out = std::max(0.f, 1.f - (stateTime_ - extend - hold) / retract);

    // Stop at the arena edge and at anything solid.
    const float mouthX = x_ + static_cast<float>(facing_) * def_->width * 0.5f;
    const float room = facing_ > 0 ? arena_.x + arena_.w - mouthX : mouthX - arena_.x;
    float length = std::clamp(attack_->tongueReach * out, 0.f, std::max(0.f, room));
    while (length > 0.f && level.overlapsSolid(tongueBox(length)))
        length = std::max(0.f, length - 4.f);
    tongueLen_ = length;

    if (stateTime_ >= extend + hold + retract) {
        tongueLen_ = 0.f;
        stunned_ = true; // tired out: the opening to punish it
        enter(State::Recover, attack_->recovery);
    }
}

void Boss::afterMove(const Level& level, bool hitWall) {
    if (stateTime_ > kActiveTimeout) { // watchdog: never get stuck mid-attack
        vx_ = 0.f;
        tongueLen_ = 0.f;
        enter(State::Recover, 0.5f);
        return;
    }
    switch (attack_->type) {
    case AttackType::Charge:
        if (hitWall) {
            cues_.push_back(Cue{
                Cue::Type::WallHit,
                {x_ + static_cast<float>(facing_) * def_->width * 0.5f, y_ - def_->height * 0.5f}});
            stunned_ = true;
            enter(State::Recover, attack_->wallStun);
        } else if (stateTime_ >= attack_->maxTime) {
            vx_ = 0.f;
            enter(State::Recover, attack_->recovery);
        }
        break;

    case AttackType::Slam:
    case AttackType::Leap:
        if (!grounded_) {
            airborne_ = true;
        } else if (airborne_) { // just landed
            airborne_ = false;
            vx_ = 0.f;
            spawnWaves();
            cues_.push_back(Cue{Cue::Type::Land, {x_, y_}});
            enter(State::Recover, attack_->recovery);
        }
        break;

    case AttackType::Rain: {
        const float stagger = attack_->stagger / scale();
        while (rainSpawned_ < static_cast<int>(rainXs_.size()) &&
               stateTime_ >= static_cast<float>(rainSpawned_) * stagger) {
            spawnSpike(rainXs_[static_cast<std::size_t>(rainSpawned_)]);
            ++rainSpawned_;
        }
        if (rainSpawned_ >= static_cast<int>(rainXs_.size()))
            enter(State::Recover, attack_->recovery);
        break;
    }

    case AttackType::Tongue:
        extendTongue(level);
        break;
    }
}

void Boss::chooseRainLanes(float playerX) {
    rainXs_.clear();
    rainSpawned_ = 0;
    const float lo = arena_.x + attack_->spikeWidth;
    const float hi = arena_.x + arena_.w - attack_->spikeWidth;
    rainXs_.push_back(std::clamp(playerX, lo, hi)); // one lane is always on the player

    std::uniform_real_distribution<float> dist(lo, hi);
    for (int tries = 0; tries < 40 && static_cast<int>(rainXs_.size()) < attack_->count; ++tries) {
        const float x = dist(rng_);
        const bool clear = std::all_of(rainXs_.begin(), rainXs_.end(),
                                       [&](float o) { return std::fabs(o - x) >= kSpikeMinGap; });
        if (clear)
            rainXs_.push_back(x);
    }
    std::sort(rainXs_.begin(), rainXs_.end()); // spikes sweep left to right: easy to read
}

void Boss::spawnWaves() {
    const float w = attack_->waveWidth;
    const float h = attack_->waveHeight;
    const float speed = attack_->waveSpeed * scale();
    const float half = def_->width * 0.5f;
    for (const int dir : {-1, 1}) {
        const float x = x_ + static_cast<float>(dir) * (half + w * 0.5f);
        hazards_.push_back(Hazard{Hazard::Kind::Wave,
                                  {x - w * 0.5f, y_ - h, w, h},
                                  {static_cast<float>(dir) * speed, 0.f},
                                  attack_->waveDamage,
                                  attack_->waveLife});
    }
}

void Boss::spawnSpike(float x) {
    const float w = attack_->spikeWidth;
    hazards_.push_back(Hazard{Hazard::Kind::Spike,
                              {x - w * 0.5f, arena_.y, w, attack_->spikeHeight},
                              {0.f, attack_->fallSpeed * scale()},
                              attack_->damage,
                              4.f});
}

void Boss::updateHazards(float dt, const Level& level) {
    for (Hazard& h : hazards_) {
        h.life -= dt;
        h.rect.x += h.vel.x * dt;
        h.rect.y += h.vel.y * dt;
        if (level.overlapsSolid(h.rect)) { // floor, walls and closed gates all stop hazards
            if (h.kind == Hazard::Kind::Spike) {
                cues_.push_back(
                    Cue{Cue::Type::SpikeLand, {h.rect.x + h.rect.w * 0.5f, h.rect.y + h.rect.h}});
            }
            h.life = 0.f;
        }
    }
    std::erase_if(hazards_, [](const Hazard& h) { return h.life <= 0.f; });
}

bool Boss::moveX(const Level& level, float dx) {
    if (dx == 0.f)
        return false;
    x_ += dx;
    const float half = def_->width * 0.5f;
    const float lo = arena_.x + half;
    const float hi = arena_.x + arena_.w - half;
    bool hit = false;
    if (x_ < lo) {
        x_ = lo;
        hit = true;
    } else if (x_ > hi) {
        x_ = hi;
        hit = true;
    }
    const SDL_FRect b = bodyBox();
    if (level.overlapsSolid(b)) {
        const float tw = level.tileW();
        if (dx > 0.f)
            x_ = std::floor((b.x + b.w) / tw) * tw - half - kSkin;
        else
            x_ = (std::floor(b.x / tw) + 1.f) * tw + half + kSkin;
        hit = true;
    }
    if (hit)
        vx_ = 0.f;
    return hit;
}

void Boss::moveY(const Level& level, float dy) {
    grounded_ = false;
    if (dy == 0.f)
        return;
    y_ += dy;
    const SDL_FRect b = bodyBox();
    if (!level.overlapsSolid(b))
        return;
    const float th = level.tileH();
    if (dy > 0.f) {
        y_ = std::floor((b.y + b.h) / th) * th - kSkin;
        grounded_ = true;
    } else {
        y_ = (std::floor(b.y / th) + 1.f) * th + def_->height + kSkin;
    }
    vy_ = 0.f;
}

// ---------------------------------------------------------------------------
// Rendering (placeholder art)
// ---------------------------------------------------------------------------

void Boss::drawLanes(Renderer& r, const Camera& cam, std::size_t from, SDL_Color color) const {
    if (!attack_)
        return;
    for (std::size_t i = from; i < rainXs_.size(); ++i) {
        r.fillRect({rainXs_[i] - attack_->spikeWidth * 0.5f, arena_.y, attack_->spikeWidth,
                    home_.y - arena_.y},
                   color, cam);
    }
}

void Boss::drawTelegraph(Renderer& r, const Camera& cam) const {
    if (!attack_)
        return;
    const float pulse = 0.5f + 0.5f * std::sin(stateTime_ * 18.f);
    const SDL_Color red{230, 50, 40, static_cast<Uint8>(55.f + pulse * 75.f)};

    if (state_ == State::Active && attack_->type == AttackType::Rain) {
        drawLanes(r, cam, static_cast<std::size_t>(rainSpawned_), red); // lanes still to fall
        return;
    }
    // A leap keeps its landing mark up while airborne: it is the thing to get away from.
    const bool leaping = state_ == State::Active && attack_->type == AttackType::Leap;
    if (state_ != State::Telegraph && !leaping)
        return;

    switch (attack_->type) {
    case AttackType::Charge: {
        const float x0 = facing_ > 0 ? x_ + def_->width * 0.5f : arena_.x;
        const float x1 = facing_ > 0 ? arena_.x + arena_.w : x_ - def_->width * 0.5f;
        r.fillRect({x0, home_.y - 12.f, std::max(0.f, x1 - x0), 12.f}, red, cam);
        break;
    }
    case AttackType::Slam:
    case AttackType::Leap:
        r.fillRect({markX_ - def_->width * 0.5f, home_.y - 8.f, def_->width, 8.f}, red, cam);
        break;
    case AttackType::Rain:
        drawLanes(r, cam, 0, red);
        break;
    case AttackType::Tongue: { // the strip the tongue is about to cross
        const float room = facing_ > 0 ? arena_.x + arena_.w - (x_ + def_->width * 0.5f)
                                       : (x_ - def_->width * 0.5f) - arena_.x;
        r.fillRect(tongueBox(std::clamp(attack_->tongueReach, 0.f, std::max(0.f, room))), red, cam);
        break;
    }
    }
}

void Boss::drawWarden(Renderer& r, const Camera& cam, SDL_Color body) const {
    const SDL_FRect b = bodyBox();
    r.fillRect(b, body, cam);
    r.fillRect({b.x + 4.f, b.y + b.h * 0.45f, b.w - 8.f, 6.f}, scaled(body, 0.7f),
               cam); // armor bands
    r.fillRect({b.x + 4.f, b.y + b.h * 0.72f, b.w - 8.f, 6.f}, scaled(body, 0.7f), cam);

    for (const int side : {-1, 1}) { // bamboo horns
        const float hx = b.x + b.w * 0.5f + static_cast<float>(side) * 14.f - 3.f;
        r.fillRect({hx, b.y - 22.f, 6.f, 24.f}, {120, 170, 90, 255}, cam);
        r.fillRect({hx, b.y - 14.f, 6.f, 2.f}, {70, 100, 50, 255}, cam);
    }

    const bool angry = state_ == State::Telegraph || state_ == State::Active;
    const float ex = facing_ > 0 ? b.x + b.w - 18.f : b.x + 6.f;
    r.fillRect({ex, b.y + 10.f, 12.f, 8.f},
               angry ? SDL_Color{230, 60, 50, 255} : SDL_Color{255, 255, 255, 255}, cam);
    r.fillRect({ex + (facing_ > 0 ? 6.f : 2.f), b.y + 12.f, 4.f, 4.f}, {30, 20, 20, 255}, cam);
}

// The drawing squashes and stretches, but the hitbox stays bodyBox().
void Boss::drawFrog(Renderer& r, const Camera& cam, SDL_Color body) const {
    const SDL_FRect b = bodyBox();
    const bool airborne = !grounded_ && state_ == State::Active;
    const bool crouching = state_ == State::Telegraph;
    float squash = 0.f; // pixels the top of the body drops
    if (crouching)
        squash = 8.f * std::min(1.f, stateTime_ / 0.25f);
    else if (airborne)
        squash = -6.f;
    else if (state_ == State::Rest || state_ == State::Dormant)
        squash = 1.5f + 1.5f * std::sin(stateTime_ * 3.f); // breathing

    const float top = b.y + 10.f + squash;
    const float bottom = b.y + b.h;
    const SDL_Color dark = scaled(body, 0.7f);
    const SDL_Color belly{214, 222, 150, 255};

    // Body and belly
    r.fillRect({b.x + 4.f, top, b.w - 8.f, bottom - top - 4.f}, body, cam);
    r.fillRect({b.x + 14.f, top + 18.f, b.w - 28.f, std::max(0.f, bottom - top - 24.f)}, belly,
               cam);

    // Legs: tucked at its sides, trailing below while airborne
    for (const int side : {-1, 1}) {
        const float lx = side < 0 ? b.x : b.x + b.w - 14.f;
        r.fillRect({lx, bottom - (airborne ? 10.f : 18.f), 14.f, airborne ? 20.f : 14.f}, dark,
                   cam);
        r.fillRect({lx - (side < 0 ? 4.f : 0.f), bottom - (airborne ? -10.f : 5.f), 18.f, 5.f},
                   dark, cam);
    }

    // Eyes on stalks above the head
    const bool angry = state_ == State::Telegraph || state_ == State::Active;
    for (const int side : {-1, 1}) {
        const float ex = b.x + b.w * 0.5f + static_cast<float>(side) * 17.f - 9.f;
        r.fillRect({ex, top - 12.f, 18.f, 16.f}, body, cam);
        r.fillRect({ex + 3.f, top - 9.f, 12.f, 10.f},
                   angry ? SDL_Color{230, 60, 50, 255} : SDL_Color{255, 240, 150, 255}, cam);
        r.fillRect({ex + (facing_ > 0 ? 9.f : 5.f), top - 7.f, 4.f, 6.f}, {30, 20, 20, 255}, cam);
    }

    // Mouth: wide when the tongue is out; the throat puffs up as a warning before it
    const bool tongueAttack = attack_ && attack_->type == AttackType::Tongue;
    const float mouthW = b.w * 0.6f;
    const float mouthX = facing_ > 0 ? b.x + b.w - mouthW - 4.f : b.x + 4.f;
    r.fillRect({mouthX, top + 12.f, mouthW, tongueRect() ? 12.f : 3.f}, {60, 30, 30, 255}, cam);
    if (crouching && tongueAttack) {
        const float puff = 6.f + 3.f * std::sin(stateTime_ * 14.f);
        const float px = facing_ > 0 ? b.x + b.w - 14.f : b.x + 14.f - 12.f - puff;
        r.fillRect({px, top + 18.f, 12.f + puff, 10.f + puff}, {240, 190, 160, 255}, cam);
    }

    if (const auto t = tongueRect()) {
        r.fillRect(*t, {225, 90, 120, 255}, cam);
        const float tip = facing_ > 0 ? t->x + t->w - 10.f : t->x;
        r.fillRect({tip, t->y - 3.f, 10.f, t->h + 6.f}, {245, 130, 160, 255}, cam);
    }
}

void Boss::render(Renderer& r, const Camera& cam) const {
    drawTelegraph(r, cam);

    for (const Hazard& h : hazards_) {
        if (h.kind == Hazard::Kind::Wave) {
            r.fillRect(h.rect, {215, 130, 60, 255}, cam);
            r.fillRect({h.rect.x, h.rect.y, h.rect.w, 4.f}, {250, 200, 110, 255}, cam);
        } else { // bamboo shard, tip pointing down
            r.fillRect(h.rect, {150, 195, 100, 255}, cam);
            r.fillRect({h.rect.x + h.rect.w * 0.5f - 2.f, h.rect.y + h.rect.h - 8.f, 4.f, 8.f},
                       {90, 130, 60, 255}, cam);
        }
    }
    if (state_ == State::Dead)
        return;
    if (state_ == State::Dying && static_cast<int>(stateTime_ * 20.f) % 2 == 0)
        return; // flicker out

    const SDL_FRect b = bodyBox();
    SDL_Color body{def_->color[0], def_->color[1], def_->color[2], 255};
    if (state_ == State::Dormant)
        body = scaled(body, 0.6f);
    if (flash_ > 0.f) {
        body = {255, 255, 255, 255};
    } else if (state_ == State::Telegraph) {
        body = (static_cast<int>(stateTime_ * 16.f) % 2 == 0) ? SDL_Color{255, 140, 70, 255}
                                                              : SDL_Color{255, 90, 60, 255};
    } else if (state_ == State::Transition) {
        body =
            (static_cast<int>(stateTime_ * 14.f) % 2 == 0) ? SDL_Color{255, 235, 190, 255} : body;
    } else if (stunned_ && state_ == State::Recover) {
        body = {110, 130, 180, 255}; // dazed
    }

    if (def_->look == BossLook::Frog)
        drawFrog(r, cam, body);
    else
        drawWarden(r, cam, body);

    if (state_ == State::Telegraph)
        drawExclaim(r, cam, x_, b.y - 40.f, {230, 50, 40, 255});
    if (stunned_ && state_ == State::Recover) { // circling stars
        for (int i = 0; i < 3; ++i) {
            const float a = stateTime_ * 5.f + static_cast<float>(i) * 2.09f;
            r.fillRect({x_ + std::cos(a) * 16.f - 2.f, b.y - 28.f + std::sin(a) * 4.f, 4.f, 4.f},
                       {250, 220, 70, 255}, cam);
        }
    }
}

} // namespace pp