#include "input_actions.hpp"

#include <array>
#include <cassert>
#include <iostream>

int main() {
    indivolp::InputActionMap actions{
        {"move_left", {SDL_SCANCODE_A, SDL_SCANCODE_LEFT}},
        {"jump", {SDL_SCANCODE_SPACE, SDL_SCANCODE_W}}
    };

    std::array<bool, SDL_SCANCODE_COUNT> previous{};
    std::array<bool, SDL_SCANCODE_COUNT> current{};

    current[SDL_SCANCODE_A] = true;
    assert(indivolp::input_action_down(actions, current.data(), "move_left"));
    assert(indivolp::input_action_just_pressed(actions, current.data(), previous.data(), "move_left"));
    assert(!indivolp::input_action_just_released(actions, current.data(), previous.data(), "move_left"));

    previous = current;
    current[SDL_SCANCODE_LEFT] = true;
    current[SDL_SCANCODE_A] = false;
    assert(indivolp::input_action_down(actions, current.data(), "move_left"));
    assert(!indivolp::input_action_just_pressed(actions, current.data(), previous.data(), "move_left"));
    assert(!indivolp::input_action_just_released(actions, current.data(), previous.data(), "move_left"));

    previous = current;
    current[SDL_SCANCODE_LEFT] = false;
    assert(!indivolp::input_action_down(actions, current.data(), "move_left"));
    assert(!indivolp::input_action_just_pressed(actions, current.data(), previous.data(), "move_left"));
    assert(indivolp::input_action_just_released(actions, current.data(), previous.data(), "move_left"));

    current[SDL_SCANCODE_SPACE] = true;
    assert(indivolp::input_action_just_pressed(actions, current.data(), previous.data(), "jump"));
    assert(!indivolp::input_action_down(actions, current.data(), "unknown_action"));

    std::cout << "Input action tests passed\n";
    return 0;
}
