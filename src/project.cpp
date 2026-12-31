#include "project.hpp"

#include <fstream>
#include <stdexcept>
#include <nlohmann/json.hpp>

namespace indivolp {
Project load_project(const std::filesystem::path& project_path) {
    std::error_code ec;
    auto root = std::filesystem::absolute(project_path, ec);
    if (ec || !std::filesystem::is_directory(root)) {
        throw std::runtime_error("Project folder does not exist: " + project_path.string());
    }

    const auto manifest = root / "project.indivo";
    if (!std::filesystem::is_regular_file(manifest)) {
        throw std::runtime_error("Missing project.indivo in: " + root.string());
    }

    std::ifstream input(manifest);
    if (!input) {
        throw std::runtime_error("Cannot open project.indivo");
    }

    nlohmann::json data;
    try {
        input >> data;
    } catch (const std::exception& e) {
        throw std::runtime_error(std::string("Invalid project.indivo: ") + e.what());
    }

    if (!data.is_object() || data.value("format_version", 0) != 1) {
        throw std::runtime_error("Unsupported or missing project format_version (expected 1)");
    }
    if (!data.contains("name") || !data["name"].is_string() ||
        !data.contains("entry_scene") || !data["entry_scene"].is_string()) {
        throw std::runtime_error("Project manifest requires string fields: name and entry_scene");
    }

    const auto scene_relative = std::filesystem::path(data["entry_scene"].get<std::string>());
    if (scene_relative.empty() || scene_relative.is_absolute()) {
        throw std::runtime_error("entry_scene must be a relative path inside the project");
    }

    const auto scene = (root / scene_relative).lexically_normal();
    const auto relative_check = scene.lexically_relative(root);
    if (relative_check.empty() || *relative_check.begin() == "..") {
        throw std::runtime_error("entry_scene cannot point outside the project folder");
    }
    if (!std::filesystem::is_regular_file(scene)) {
        throw std::runtime_error("Entry scene not found: " + scene.string());
    }

    return Project{root, data["name"].get<std::string>(), scene_relative.generic_string()};
}
}
