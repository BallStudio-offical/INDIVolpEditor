#include "input_actions.hpp"

#include <algorithm>

namespace indivolp {

bool input_action_down(const InputActionMap& actions,
                       const bool* keyboard_state,
                       const std::string& action) {
    if (!keyboard_state) return false;
    const auto found = actions.find(action);
    if (found == actions.end()) return false;
    return std::any_of(found->second.begin(), found->second.end(),
        [&](SDL_Scancode code) {
            return code > SDL_SCANCODE_UNKNOWN && code < SDL_SCANCODE_COUNT &&
                   keyboard_state[static_cast<std::size_t>(code)];
        });
}

bool input_action_just_pressed(const InputActionMap& actions,
                               const bool* current_state,
                               const bool* previous_state,
                               const std::string& action) {
    return input_action_down(actions, current_state, action) &&
           !input_action_down(actions, previous_state, action);
}

bool input_action_just_released(const InputActionMap& actions,
                                const bool* current_state,
                                const bool* previous_state,
                                const std::string& action) {
    return !input_action_down(actions, current_state, action) &&
           input_action_down(actions, previous_state, action);
}

} // namespace indivolp
