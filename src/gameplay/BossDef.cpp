#include "gameplay/BossDef.hpp"

#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace pp {

using json = nlohmann::json;

namespace {
AttackType parseType(const std::string& s, const std::string& where) {
    if (s == "charge")
        return AttackType::Charge;
    if (s == "slam")
        return AttackType::Slam;
    if (s == "rain")
        return AttackType::Rain;
    if (s == "leap")
        return AttackType::Leap;
    if (s == "tongue")
        return AttackType::Tongue;
    throw std::runtime_error(where + ": unknown attack type '" + s +
                             "' (charge, slam, rain, leap or tongue)");
}

BossLook parseLook(const std::string& s, const std::string& where) {
    if (s == "warden")
        return BossLook::Warden;
    if (s == "frog")
        return BossLook::Frog;
    throw std::runtime_error(where + ": unknown look '" + s + "' (warden or frog)");
}

void validateAttack(const BossAttackDef& a, const std::string& where) {
    bool ok = a.telegraph >= 0.f && a.damage >= 0 && a.recovery >= 0.f;
    switch (a.type) {
    case AttackType::Charge:
        ok = ok && a.speed > 0.f && a.wallStun >= 0.f && a.maxTime > 0.f;
        break;
    case AttackType::Slam:
    case AttackType::Leap: // same jump and shockwave, so the same fields
        ok = ok && a.leapSpeedX > 0.f && a.leapSpeedY > 0.f && a.waveSpeed > 0.f &&
             a.waveHeight > 0.f && a.waveWidth > 0.f && a.waveDamage >= 0 && a.waveLife > 0.f;
        break;
    case AttackType::Rain:
        ok = ok && a.count >= 1 && a.stagger >= 0.f && a.fallSpeed > 0.f && a.spikeWidth > 0.f &&
             a.spikeHeight > 0.f;
        break;
    case AttackType::Tongue:
        ok = ok && a.tongueReach > 0.f && a.tongueThickness > 0.f &&
             a.tongueHeight >= a.tongueThickness * 0.5f && a.extendTime > 0.f &&
             a.holdTime >= 0.f && a.retractTime > 0.f &&
             a.extendTime + a.holdTime + a.retractTime <= 3.f;
        break;
    }
    if (!ok)
        throw std::runtime_error(where + " has an invalid value");
}
} // namespace

const BossDef* BossDatabase::find(const std::string& id) const {
    const auto it = defs_.find(id);
    return it == defs_.end() ? nullptr : &it->second;
}

BossDatabase BossDatabase::load(const std::filesystem::path& file) {
    std::ifstream in(file);
    if (!in)
        throw std::runtime_error("Cannot open '" + file.string() + "'");

    json root;
    try {
        root = json::parse(in);
    } catch (const json::parse_error& e) {
        throw std::runtime_error(file.string() + ": invalid JSON: " + e.what());
    }

    const std::string where = file.string();
    BossDatabase db;
    try {
        for (const auto& [id, b] : root.at("bosses").items()) {
            const std::string bw = where + ": boss '" + id + "'";
            BossDef d;
            d.id = id;
            d.name = b.value("name", id);
            d.look = parseLook(b.value("look", std::string("warden")), bw);
            d.maxHealth = b.value("maxHealth", d.maxHealth);
            d.width = b.value("width", d.width);
            d.height = b.value("height", d.height);
            d.contactDamage = b.value("contactDamage", d.contactDamage);
            d.introTime = b.value("introTime", d.introTime);
            d.deathTime = b.value("deathTime", d.deathTime);
            if (b.contains("color")) {
                const json& c = b["color"];
                if (!c.is_array() || c.size() != 3)
                    throw std::runtime_error(bw + ": 'color' must be [r, g, b]");
                for (int i = 0; i < 3; ++i)
                    d.color[i] =
                        static_cast<unsigned char>(c[static_cast<std::size_t>(i)].get<int>());
            }
            if (d.maxHealth <= 0 || d.width <= 0.f || d.height <= 0.f || d.contactDamage < 0 ||
                d.introTime < 0.f || d.deathTime <= 0.f) {
                throw std::runtime_error(bw + " has an invalid value");
            }

            for (const auto& [key, a] : b.at("attacks").items()) {
                BossAttackDef ad;
                ad.type = parseType(a.value("type", key), bw + ", attack '" + key + "'");
                ad.telegraph = a.value("telegraph", ad.telegraph);
                ad.damage = a.value("damage", ad.damage);
                ad.recovery = a.value("recovery", ad.recovery);
                ad.speed = a.value("speed", ad.speed);
                ad.wallStun = a.value("wallStun", ad.wallStun);
                ad.maxTime = a.value("maxTime", ad.maxTime);
                ad.leapSpeedX = a.value("leapSpeedX", ad.leapSpeedX);
                ad.leapSpeedY = a.value("leapSpeedY", ad.leapSpeedY);
                ad.waveSpeed = a.value("waveSpeed", ad.waveSpeed);
                ad.waveHeight = a.value("waveHeight", ad.waveHeight);
                ad.waveWidth = a.value("waveWidth", ad.waveWidth);
                ad.waveDamage = a.value("waveDamage", ad.waveDamage);
                ad.waveLife = a.value("waveLife", ad.waveLife);
                ad.count = a.value("count", ad.count);
                ad.stagger = a.value("stagger", ad.stagger);
                ad.fallSpeed = a.value("fallSpeed", ad.fallSpeed);
                ad.spikeWidth = a.value("spikeWidth", ad.spikeWidth);
                ad.spikeHeight = a.value("spikeHeight", ad.spikeHeight);
                ad.tongueReach = a.value("tongueReach", ad.tongueReach);
                ad.tongueThickness = a.value("tongueThickness", ad.tongueThickness);
                ad.tongueHeight = a.value("tongueHeight", ad.tongueHeight);
                ad.extendTime = a.value("extendTime", ad.extendTime);
                ad.holdTime = a.value("holdTime", ad.holdTime);
                ad.retractTime = a.value("retractTime", ad.retractTime);
                validateAttack(ad, bw + ", attack '" + key + "'");
                d.attacks.emplace(key, ad);
            }

            for (const json& p : b.at("phases")) {
                BossPhaseDef ph;
                ph.fromHealthFraction = p.value("fromHealthFraction", ph.fromHealthFraction);
                ph.speedScale = p.value("speedScale", ph.speedScale);
                ph.rest = p.value("rest", ph.rest);
                ph.attacks = p.at("attacks").get<std::vector<std::string>>();
                if (ph.speedScale <= 0.f || ph.rest < 0.f || ph.attacks.empty()) {
                    throw std::runtime_error(
                        bw + ": a phase needs speedScale > 0, rest >= 0 and attacks");
                }
                for (const std::string& key : ph.attacks) {
                    if (d.attacks.count(key) == 0) {
                        throw std::runtime_error(bw + ": phase uses unknown attack '" + key + "'");
                    }
                }
                d.phases.push_back(std::move(ph));
            }
            if (d.phases.empty())
                throw std::runtime_error(bw + " needs at least one phase");
            if (d.phases.front().fromHealthFraction < 0.999f) {
                throw std::runtime_error(bw +
                                         ": the first phase must start at fromHealthFraction 1.0");
            }
            for (std::size_t i = 1; i < d.phases.size(); ++i) {
                if (d.phases[i].fromHealthFraction >= d.phases[i - 1].fromHealthFraction) {
                    throw std::runtime_error(
                        bw + ": phases must have strictly descending fromHealthFraction");
                }
            }
            db.defs_.emplace(id, std::move(d));
        }
    } catch (const json::exception& e) {
        throw std::runtime_error(where + ": malformed boss data: " + e.what());
    }
    if (db.defs_.empty())
        throw std::runtime_error(where + ": no bosses defined");
    return db;
}

} // namespace pp