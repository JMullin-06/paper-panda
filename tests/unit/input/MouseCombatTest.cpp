// Unit: mouse buttons never reach gameplay actions, and the rules that keep keyboard
// bindings sane now that two actions start unbound.
#include "input/InputManager.hpp"

#include <gtest/gtest.h>

using namespace pp;

namespace {

Binding key(SDL_Scancode sc) {
    return Binding::key(sc);
}
using Keys = std::vector<Binding>;

std::size_t at(Action a) {
    return static_cast<std::size_t>(a);
}

void sendKey(InputManager& in, SDL_Scancode sc) {
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.scancode = sc;
    in.processEvent(e);
}

} // namespace

TEST(MouseCombat, NoMouseButtonTriggersAnyAction) {
    InputManager in;
    for (Uint8 button = 1; button <= 5; ++button) {
        for (const auto type : {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
            SDL_Event e{};
            e.type = type;
            e.button.button = button;
            in.processEvent(e);
            for (std::size_t i = 0; i < kActionCount; ++i) {
                const auto a = static_cast<Action>(i);
                EXPECT_FALSE(in.pressed(a)) << kActionIds[i] << " button " << int(button);
                EXPECT_FALSE(in.released(a)) << kActionIds[i] << " button " << int(button);
                EXPECT_FALSE(in.down(a)) << kActionIds[i] << " button " << int(button);
            }
        }
    }
}

TEST(MouseCombat, AttackAheadActionsStartUnboundAndArrowsStillAttack) {
    InputManager in;
    EXPECT_TRUE(in.bindings(Action::SwordAttack).empty());
    EXPECT_TRUE(in.bindings(Action::BoomerangThrow).empty());
    sendKey(in, SDL_SCANCODE_LEFT);
    EXPECT_TRUE(in.pressed(Action::AttackLeft));
}

TEST(Rebinding, AnUnboundActionTakesAKeyFromAnotherOptionalAction) {
    InputManager in;
    in.rebind(Action::SwordAttack, key(SDL_SCANCODE_J));
    const auto r = in.rebind(Action::BoomerangThrow, key(SDL_SCANCODE_J));
    EXPECT_TRUE(r.applied);
    EXPECT_EQ(r.conflict, Action::SwordAttack);
    EXPECT_TRUE(in.bindings(Action::SwordAttack).empty());
    EXPECT_EQ(in.bindings(Action::BoomerangThrow), Keys{key(SDL_SCANCODE_J)});
}

TEST(Rebinding, AnUnboundActionCannotStrandAnActionThatNeedsItsKey) {
    InputManager in;
    const auto r = in.rebind(Action::SwordAttack, key(SDL_SCANCODE_SPACE));
    EXPECT_FALSE(r.applied);
    EXPECT_EQ(r.conflict, Action::Jump);
    EXPECT_TRUE(in.bindings(Action::SwordAttack).empty());
    EXPECT_EQ(in.bindings(Action::Jump), Keys{key(SDL_SCANCODE_SPACE)});
}

TEST(Rebinding, AnActionWithASpareKeyGivesOneUp) {
    InputManager in;
    EXPECT_TRUE(in.rebind(Action::SwordAttack, key(SDL_SCANCODE_LSHIFT)).applied);
    EXPECT_EQ(in.bindings(Action::Sprint), Keys{key(SDL_SCANCODE_RSHIFT)});
}

TEST(Rebinding, BoundActionsStillSwapKeys) {
    InputManager in;
    EXPECT_TRUE(in.rebind(Action::Jump, key(SDL_SCANCODE_E)).applied);
    EXPECT_EQ(in.bindings(Action::Jump), Keys{key(SDL_SCANCODE_E)});
    EXPECT_EQ(in.bindings(Action::Interact), Keys{key(SDL_SCANCODE_SPACE)});
}

TEST(SavedBindings, AnActionFallingBackToItsDefaultReclaimsThatKey) {
    // An old save where Jump was on left click and the sword had taken Space in the swap.
    InputManager in;
    BindingTable saved;
    saved[at(Action::SwordAttack)] = {key(SDL_SCANCODE_SPACE)};
    in.applySavedBindings(saved);
    EXPECT_EQ(in.bindings(Action::Jump), Keys{key(SDL_SCANCODE_SPACE)});
    EXPECT_TRUE(in.bindings(Action::SwordAttack).empty());
}

TEST(SavedBindings, CustomKeyboardAttackKeysSurvive) {
    InputManager in;
    BindingTable saved;
    saved[at(Action::SwordAttack)] = {key(SDL_SCANCODE_J)};
    saved[at(Action::Jump)] = {key(SDL_SCANCODE_K)};
    in.applySavedBindings(saved);
    EXPECT_EQ(in.bindings(Action::SwordAttack), Keys{key(SDL_SCANCODE_J)});
    EXPECT_EQ(in.bindings(Action::Jump), Keys{key(SDL_SCANCODE_K)});
}
