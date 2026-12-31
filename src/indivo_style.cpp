#include "indivo_style.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace {
std::string trim_style(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

std::filesystem::path checked_path(const std::filesystem::path& root, const std::string& value) {
    const std::filesystem::path relative(value);
    if (relative.empty() || relative.is_absolute())
        throw std::runtime_error("Style sheet path must be relative to the project: " + value);
    const auto full = (root / relative).lexically_normal();
    const auto check = full.lexically_relative(root);
    if (check.empty() || *check.begin() == "..")
        throw std::runtime_error("Style sheet path escapes project folder: " + value);
    return full;
}

SDL_Color parse_hex_color(const std::string& raw) {
    std::string value = trim_style(raw);
    if (value.empty() || value[0] != '#')
        throw std::runtime_error("Indivo styles only accept hex colors like #AABBCC");
    value.erase(value.begin());
    if (value.size() != 6 && value.size() != 8)
        throw std::runtime_error("Invalid hex color in Indivo style: #" + value);
    auto channel = [&](std::size_t offset) {
        return static_cast<Uint8>(std::stoul(value.substr(offset, 2), nullptr, 16));
    };
    return {channel(0), channel(2), channel(4),
            static_cast<Uint8>(value.size() == 8 ? channel(6) : 255)};
}

void apply_rule(const std::string& selector, const std::string& declarations,
                std::vector<IndivoStyleTarget>& targets) {
    bool set_color = false;
    bool set_opacity = false;
    SDL_Color color{};
    float opacity = 1.0f;

    std::stringstream properties(declarations);
    std::string property;
    while (std::getline(properties, property, ';')) {
        const auto colon = property.find(':');
        if (colon == std::string::npos) continue;
        const auto name = trim_style(property.substr(0, colon));
        const auto value = trim_style(property.substr(colon + 1));
        if (name == "color" || name == "fill" || name == "background-color") {
            color = parse_hex_color(value);
            set_color = true;
        } else if (name == "opacity") {
            try { opacity = std::clamp(std::stof(value), 0.0f, 1.0f); }
            catch (...) { throw std::runtime_error("Invalid opacity in Indivo style: " + value); }
            set_opacity = true;
        } else if (!name.empty()) {
            throw std::runtime_error("Unknown Indivo style property: " + name);
        }
    }

    const auto class_selector = selector.size() > 1 && selector[0] == '.'
        ? selector.substr(1) : std::string{};
    for (auto& target : targets) {
        const bool matches = selector == "*" ||
            (!class_selector.empty() && target.class_name == class_selector);
        if (!matches || !target.color) continue;
        if (set_color) {
            target.color->r = color.r;
            target.color->g = color.g;
            target.color->b = color.b;
            target.color->a = color.a;
        }
        if (set_opacity)
            target.color->a = static_cast<Uint8>(std::clamp(opacity * 255.0f, 0.0f, 255.0f));
    }
}
} // namespace

void apply_indivo_styles(const std::filesystem::path& project_root,
                         const nlohmann::json& scene,
                         std::vector<IndivoStyleTarget> targets) {
    nlohmann::json files = scene.value("styles", nlohmann::json::array());
    if (scene.contains("style_sheets")) files = scene["style_sheets"];
    if (files.is_string()) files = nlohmann::json::array({files});
    if (!files.is_array())
        throw std::runtime_error("Scene 'styles' must be a string or an array of style sheet paths");

    for (const auto& entry : files) {
        if (!entry.is_string()) throw std::runtime_error("Every scene style sheet path must be a string");
        const auto path = checked_path(project_root, entry.get<std::string>());
        if (!std::filesystem::is_regular_file(path))
            throw std::runtime_error("Indivo style sheet not found: " + path.string());
        std::ifstream input(path);
        if (!input) throw std::runtime_error("Cannot open Indivo style sheet: " + path.string());
        std::ostringstream buffer;
        buffer << input.rdbuf();
        std::string content = buffer.str();

        // Remove simple CSS block comments before scanning rules.
        for (std::size_t start = content.find("/*"); start != std::string::npos;) {
            const auto end = content.find("*/", start + 2);
            if (end == std::string::npos) throw std::runtime_error("Unclosed comment in " + path.string());
            content.erase(start, end + 2 - start);
            start = content.find("/*", start);
        }

        std::size_t cursor = 0;
        while (cursor < content.size()) {
            const auto open = content.find('{', cursor);
            if (open == std::string::npos) break;
            const auto close = content.find('}', open + 1);
            if (close == std::string::npos) throw std::runtime_error("Unclosed style rule in " + path.string());
            const auto selector = trim_style(content.substr(cursor, open - cursor));
            const auto declarations = content.substr(open + 1, close - open - 1);
            if (selector.empty()) throw std::runtime_error("Empty selector in " + path.string());
            if (selector[0] != '.' && selector != "*")
                throw std::runtime_error("Indivo v0.1 supports only .class and * selectors: " + selector);
            apply_rule(selector, declarations, targets);
            cursor = close + 1;
        }
    }
}
