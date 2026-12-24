#include "gameplay/BoomerangConfig.hpp"

#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace pp {

using json = nlohmann::json;

BoomerangConfig BoomerangConfig::load(const std::filesystem::path& file) {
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
    try {
        const json& b = root.at("boomerang");
        BoomerangConfig c;
        c.damage = b.value("damage", c.damage);
        if (b.contains("knockback")) {
            const json& k = b["knockback"];
            if (!k.is_array() || k.size() != 2) {
                throw std::runtime_error(where +
                                         ": boomerang 'knockback' must be [forward, vertical]");
            }
            c.knockback = SDL_FPoint{k[0].get<float>(), k[1].get<float>()};
        }
        c.throwSpeed = b.value("throwSpeed", c.throwSpeed);
        c.outTime = b.value("outTime", c.outTime);
        c.returnStartSpeed = b.value("returnStartSpeed", c.returnStartSpeed);
        c.returnAccel = b.value("returnAccel", c.returnAccel);
        c.returnMaxSpeed = b.value("returnMaxSpeed", c.returnMaxSpeed);
        c.catchRadius = b.value("catchRadius", c.catchRadius);
        c.hitSize = b.value("hitSize", c.hitSize);
        c.cooldown = b.value("cooldown", c.cooldown);
        c.throwAnimTime = b.value("throwAnimTime", c.throwAnimTime);

        if (c.damage < 0 || c.throwSpeed <= 0.f || c.outTime <= 0.f || c.returnAccel <= 0.f ||
            c.returnMaxSpeed <= 0.f || c.returnStartSpeed < 0.f || c.catchRadius <= 0.f || c.hitSize <= 0.f ||
            c.cooldown < 0.f || c.throwAnimTime < 0.f) {
            throw std::runtime_error(where + ": boomerang has an invalid value");
        }
        return c;
    } catch (const json::exception& e) {
        throw std::runtime_error(where + ": malformed boomerang data: " + e.what());
    }
}

} // namespace pp