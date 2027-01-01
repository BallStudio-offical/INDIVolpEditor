#pragma once

#include <SDL3/SDL.h>

#include <string>
#include <unordered_map>
#include <vector>

namespace indivolp {

using InputActionMap = std::unordered_map<std::string, std::vector<SDL_Scancode>>;

bool input_action_down(const InputActionMap& actions,
                       const bool* keyboard_state,
                       const std::string& action);

bool input_action_just_pressed(const InputActionMap& actions,
                               const bool* current_state,
                               const bool* previous_state,
                               const std::string& action);

bool input_action_just_released(const InputActionMap& actions,
                                const bool* current_state,
                                const bool* previous_state,
                                const std::string& action);

} // namespace indivolp
