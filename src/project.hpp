#pragma once

#include <filesystem>
#include <string>

namespace indivolp {
struct Project {
    std::filesystem::path root;
    std::string name;
    std::string entry_scene;
};

Project load_project(const std::filesystem::path& project_path);
}
