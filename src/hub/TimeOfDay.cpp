#include "hub/TimeOfDay.hpp"

#include <array>
#include <cmath>

namespace pp::hub {
namespace {

constexpr Lighting kDay{};
constexpr Lighting kSunset{{255, 190, 142, 255}, {255, 128, 48, 120}, {90, 34, 20, 90}, 0.5f, 0.6f};
constexpr Lighting kNight{{72, 78, 138, 255}, {48, 30, 112, 110}, {8, 8, 34, 45}, 1.f, 0.22f};

struct Key {
    double time;
    Lighting light;
};

// Each phase holds its colours, then eases into the next one.
constexpr std::array<Key, 7> kColourKeys{{
    {0.0, kDay},
    {TimeOfDay::kSunsetStart, kDay},
    {TimeOfDay::kSunsetStart + TimeOfDay::kBlend, kSunset},
    {TimeOfDay::kNightStart - TimeOfDay::kBlend, kSunset},
    {TimeOfDay::kNightStart, kNight},
    {TimeOfDay::kCycle - TimeOfDay::kBlend, kNight},
    {TimeOfDay::kCycle, kDay},
}};

float mix(float a, float b, float t) {
    return a + (b - a) * t;
}

SDL_Color mix(SDL_Color a, SDL_Color b, float t) {
    const auto channel = [t](Uint8 x, Uint8 y) {
        return static_cast<Uint8>(
            std::lround(mix(static_cast<float>(x), static_cast<float>(y), t)));
    };
    return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b), channel(a.a, b.a)};
}

// Lanterns come on steadily through the whole sunset and go out as dawn breaks.
float lampsAt(double t) {
    if (t < TimeOfDay::kSunsetStart)
        return 0.f;
    if (t < TimeOfDay::kNightStart)
        return static_cast<float>((t - TimeOfDay::kSunsetStart) /
                                  (TimeOfDay::kNightStart - TimeOfDay::kSunsetStart));
    if (t < TimeOfDay::kCycle - TimeOfDay::kBlend)
        return 1.f;
    return static_cast<float>((TimeOfDay::kCycle - t) / TimeOfDay::kBlend);
}

} // namespace

const char* phaseName(DayPhase phase) {
    switch (phase) {
    case DayPhase::Day:
        return "DAY";
    case DayPhase::Sunset:
        return "SUNSET";
    case DayPhase::Night:
        return "NIGHT";
    }
    return "";
}

void TimeOfDay::advance(double dt) {
    setTime(time_ + dt);
}

void TimeOfDay::setTime(double seconds) {
    time_ = std::fmod(seconds, kCycle);
    if (time_ < 0.0)
        time_ += kCycle;
}

DayPhase TimeOfDay::phase() const {
    if (time_ < kSunsetStart)
        return DayPhase::Day;
    return time_ < kNightStart ? DayPhase::Sunset : DayPhase::Night;
}

Lighting TimeOfDay::lighting() const {
    Lighting out = kDay;
    for (std::size_t i = 1; i < kColourKeys.size(); ++i) {
        const Key &a = kColourKeys[i - 1], &b = kColourKeys[i];
        if (time_ > b.time)
            continue;
        float t = static_cast<float>((time_ - a.time) / (b.time - a.time));
        t = t * t * (3.f - 2.f * t); // ease in and out
        out.ambient = mix(a.light.ambient, b.light.ambient, t);
        out.sky = mix(a.light.sky, b.light.sky, t);
        out.shadow = mix(a.light.shadow, b.light.shadow, t);
        out.shadowLength = mix(a.light.shadowLength, b.light.shadowLength, t);
        break;
    }
    out.lamps = lampsAt(time_);
    return out;
}

void TimeOfDay::nextPhase() {
    switch (phase()) {
    case DayPhase::Day:
        setTime((kSunsetStart + kNightStart) * 0.5);
        break;
    case DayPhase::Sunset:
        setTime((kNightStart + kCycle) * 0.5);
        break;
    case DayPhase::Night:
        setTime(0.0);
        break;
    }
}

} // namespace pp::hub
