#pragma once
// The HUB's day/night clock. Pure logic: it only says what the light is like; HubSession
// draws it. Levels never read it. It is not saved: every launch starts in daylight.
#include <SDL3/SDL.h>

namespace pp::hub {

enum class DayPhase { Day, Sunset, Night };

const char* phaseName(DayPhase phase);

struct Lighting {
    SDL_Color ambient{255, 255, 255, 255}; // multiplied over the town; white changes nothing
    SDL_Color sky{150, 200, 255, 0};       // haze from the top of the screen; alpha is strength
    SDL_Color shadow{20, 24, 40, 40};
    float lamps = 0.f;          // lanterns and windows, 0 (off) to 1 (fully lit)
    float shadowLength = 0.1f;  // of the height of whatever casts it
};

class TimeOfDay {
  public:
    static constexpr double kCycle = 600.0;       // seconds of play
    static constexpr double kSunsetStart = 240.0; // day lasts 4 minutes,
    static constexpr double kNightStart = 360.0;  // sunset 2, night 4
    static constexpr double kBlend = 30.0;        // colours ease over this long

    void advance(double dt);
    void setTime(double seconds); // wraps into the cycle
    double time() const {
        return time_;
    }
    DayPhase phase() const;
    Lighting lighting() const;
    // Developer tool: jumps to where the next phase looks most like itself.
    void nextPhase();

  private:
    double time_ = 0.0;
};

} // namespace pp::hub
