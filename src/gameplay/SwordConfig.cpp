#include "gameplay/SwordConfig.hpp"

#include <fstream>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace pp {

using json = nlohmann::json;

SwordConfig SwordConfig::load(const std::filesystem::path& file) {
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
        const json& s = root.at("sword");
        SwordConfig cfg;
        cfg.comboWindow = s.value("comboWindow", cfg.comboWindow);
        cfg.cooldown = s.value("cooldown", cfg.cooldown);
        cfg.groundMoveScale = s.value("groundMoveScale", cfg.groundMoveScale);
        cfg.attackDecel = s.value("attackDecel", cfg.attackDecel);
        cfg.slashFade = s.value("slashFade", cfg.slashFade);

        for (const json& j : s.at("steps")) {
            SwordStep st;
            st.animation = j.at("animation").get<std::string>();
            st.damage = j.value("damage", st.damage);
            if (j.contains("knockback")) {
                const json& k = j["knockback"];
                if (!k.is_array() || k.size() != 2) {
                    throw std::runtime_error(where + ": 'knockback' must be [forward, vertical]");
                }
                st.knockback = SDL_FPoint{k[0].get<float>(), k[1].get<float>()};
            }
            st.windup = j.value("windup", st.windup);
            st.active = j.value("active", st.active);
            st.recovery = j.value("recovery", st.recovery);
            st.reach = j.value("reach", st.reach);
            st.arc = j.value("arc", st.arc);
            st.lunge = j.value("lunge", st.lunge);

            // active >= 0.03 guarantees the hitbox is live for at least one 60 Hz tick.
            if (st.windup < 0.f || st.active < 0.03f || st.recovery < 0.f || st.reach <= 0.f ||
                st.arc <= 0.f || st.damage < 0) {
                throw std::runtime_error(where + ": sword step '" + st.animation +
                                         "' has an invalid time, size or damage value");
            }
            cfg.steps.push_back(std::move(st));
        }
        if (cfg.steps.empty())
            throw std::runtime_error(where + ": sword needs at least one step");
        return cfg;
    } catch (const json::exception& e) {
        throw std::runtime_error(where + ": malformed weapon data: " + e.what());
    }
}

} // namespace pp