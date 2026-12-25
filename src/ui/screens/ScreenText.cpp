#include "ui/screens/ScreenText.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <sstream>

namespace pp::screens {

namespace {
// Order must match the Action enum.
constexpr std::array<const char*, kActionCount> kActionLabels = {
    "Move left", "Move right", "Move up", "Move down", "Jump",
    "Sprint", "Sword attack", "Boomerang", "Interact", "Pause",
    "Attack up", "Attack down", "Attack left", "Attack right",
    "Melee weapon", "Ranged weapon", "Magic weapon"};

} // namespace

const char* actionLabel(Action a) {
    return kActionLabels[static_cast<std::size_t>(a)];
}

std::string bindingName(const Binding& b) {
  const char* n = SDL_GetScancodeName(static_cast<SDL_Scancode>(b.code));
  return (n && *n) ? n : "?";
}

std::string bindingList(const std::vector<Binding>& list) {
  std::string out;
  for (const Binding& b : list) {
    if (!out.empty()) out += ", ";
    out += bindingName(b);
  }
  return out.empty() ? "(none)" : out;
}

std::string keyName(const InputManager& input, Action a) {
    const auto& list = input.bindings(a);
    return list.empty() ? "(none)" : bindingName(list.front());
}

std::vector<std::string> wrapText(const std::string& text, std::size_t width) {
  std::vector<std::string> out;
  std::string line, word;
  std::istringstream in(text);
  while (in >> word) {
    if (!line.empty() && line.size() + 1 + word.size() > width) {
      out.push_back(line);
      line.clear();
    }
    if (!line.empty()) line += ' ';
    line += word;
  }
  if (!line.empty()) out.push_back(line);
  return out;
}

// How-to text for an ability, built from the player's CURRENT key bindings.
std::vector<std::string> abilityDetail(const InputManager& input, const std::string& id) {
  const auto keys = [&](Action a) { return bindingList(input.bindings(a)); };
  const auto bound = [&](Action a) { return !input.bindings(a).empty(); };
  if (id == "sword") {
    return {"Strike any of 8 ways: " + keys(Action::AttackUp) + ", " + keys(Action::AttackDown) + ", " +
                keys(Action::AttackLeft) + ", " + keys(Action::AttackRight) + ".",
            bound(Action::SwordAttack) ? "Or " + keys(Action::SwordAttack) + " to strike ahead. Chain 3 hits."
                                       : std::string("Chain up to 3 hits."),
            "A down-strike on an enemy or spikes bounces you up."};
  }
  if (id == "doubleJump") {
    return {"Press " + keys(Action::Jump) + " again in midair to jump twice.",
            "Push into a wall to slide down it, then " + keys(Action::Jump) + " kicks you off.",
            "The extra jump comes back when you land or bounce off something."};
  }
  if (id == "boomerang") {
    return {"Throw 8 ways: press " + keys(Action::WeaponRanged) + ", then the arrows.",
            bound(Action::BoomerangThrow)
                ? "Or " + keys(Action::BoomerangThrow) + " throws straight ahead."
                : std::string("It flies straight back to you."),
            "It hits on the way out and on the way back.",
            "Throw again once it returns. It also trips switches."};
  }
  return {};
}

std::vector<std::string> fitDetailBox(const std::vector<std::string>& raw) {
    std::vector<std::string> out; // wrap to the 40 characters the box can show
    for (const std::string& s : raw)
        for (const std::string& line : wrapText(s, 40))
            out.push_back(line);
    if (out.size() > 7)
        out.resize(7);
    return out;
}

} // namespace pp::screens
