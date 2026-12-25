#pragma once
#include "input/InputManager.hpp"

#include <cstddef>
#include <string>
#include <vector>

// Text shared by the menu screens and on-screen prompts.
namespace pp::screens {

const char* actionLabel(Action a);
std::string bindingName(const Binding& b);
std::string bindingList(const std::vector<Binding>& list);
// The first key bound to an action, for prompts ("(none)" if unbound).
std::string keyName(const InputManager& input, Action a);
std::vector<std::string> wrapText(const std::string& text, std::size_t width);
// How-to text for an ability, built from the player's CURRENT key bindings.
std::vector<std::string> abilityDetail(const InputManager& input, const std::string& id);
// Wraps and trims lines to what the detail box under a menu can show.
std::vector<std::string> fitDetailBox(const std::vector<std::string>& raw);

} // namespace pp::screens
