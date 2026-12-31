#pragma once

#include <SDL3/SDL.h>
#include <filesystem>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

struct IndivoStyleTarget {
    std::string class_name;
    SDL_Color* color = nullptr;
};

void apply_indivo_styles(const std::filesystem::path& project_root,
                         const nlohmann::json& scene,
                         std::vector<IndivoStyleTarget> targets);
