#pragma once

#include <SDL3/SDL.h>
#include <filesystem>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

struct IndivoStyleTarget {
    // Metadata used by selectors. class_name accepts a whitespace-separated class list.
    std::string id;
    std::string name;
    std::string tag;
    std::string class_name;
    std::vector<std::string> component_names;

    // Visual and layout targets. Every pointer is optional.
    SDL_Color* color = nullptr;
    SDL_Color* text_color = nullptr;
    SDL_Color* tilemap_color = nullptr;
    SDL_Color* button_normal_color = nullptr;
    SDL_Color* button_hover_color = nullptr;
    SDL_Color* button_pressed_color = nullptr;
    SDL_Color* button_disabled_color = nullptr;
    SDL_Color* border_color = nullptr;
    SDL_Color* shadow_color = nullptr;

    float* x = nullptr;
    float* y = nullptr;
    float* width = nullptr;
    float* height = nullptr;
    float* rotation = nullptr;
    float* border_width = nullptr;
    float* shadow_offset_x = nullptr;
    float* shadow_offset_y = nullptr;
    float* shadow_blur = nullptr;
    float* font_size = nullptr;
    float* text_offset_x = nullptr;
    float* text_offset_y = nullptr;
    int* sorting_order = nullptr;
    bool* visible = nullptr;
    bool* pointer_events = nullptr;
    std::string* text_align = nullptr;

    bool is_button = false;
    bool is_text = false;
    bool is_tilemap = false;
    bool screen_space = false;
};

void apply_indivo_styles(const std::filesystem::path& project_root,
                         const nlohmann::json& scene,
                         std::vector<IndivoStyleTarget> targets);
