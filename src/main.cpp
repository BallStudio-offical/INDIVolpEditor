#include "project.hpp"
#include "indivo.hpp"
#include "indivo_style.hpp"

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using json = nlohmann::json;

struct GameObject {
    std::string name;
    std::string style_class;
    SDL_FRect rect{0, 0, 64, 64};
    SDL_Color color{220, 220, 230, 255};
    SDL_Texture* texture = nullptr;
    std::unique_ptr<IndivoScript> script;

    bool has_rigidbody = false;
    bool dynamic = false;
    bool has_collider = false;
    bool grounded = false;
    float vx = 0.0f;
    float vy = 0.0f;
    float gravity_scale = 1.0f;
};

static SDL_Color read_color(const json& value, SDL_Color fallback) {
    if (!value.is_array() || value.size() < 3) return fallback;
    return {
        static_cast<Uint8>(std::clamp(value[0].get<int>(), 0, 255)),
        static_cast<Uint8>(std::clamp(value[1].get<int>(), 0, 255)),
        static_cast<Uint8>(std::clamp(value[2].get<int>(), 0, 255)),
        static_cast<Uint8>(value.size() > 3 ? std::clamp(value[3].get<int>(), 0, 255) : 255)
    };
}

static std::filesystem::path safe_project_path(const std::filesystem::path& root,
                                                const std::string& value,
                                                const std::string& resource_type) {
    const std::filesystem::path relative(value);
    if (relative.empty() || relative.is_absolute())
        throw std::runtime_error(resource_type + " path must be relative to the project: " + value);
    const auto full = (root / relative).lexically_normal();
    const auto check = full.lexically_relative(root);
    if (check.empty() || *check.begin() == "..")
        throw std::runtime_error(resource_type + " path escapes project folder: " + value);
    return full;
}

static GameObject load_object(const json& source,
                              const std::filesystem::path& root,
                              SDL_Renderer* renderer) {
    if (!source.is_object()) throw std::runtime_error("Scene objects must be JSON objects");

    GameObject object;
    object.name = source.value("name", std::string("Object"));
    object.style_class = source.value("class", std::string{});

    // Keep the older flat fields readable for existing sample projects.
    if (source.contains("position") && source["position"].is_array() && source["position"].size() >= 2) {
        object.rect.x = source["position"][0].get<float>();
        object.rect.y = source["position"][1].get<float>();
    }
    if (source.contains("size") && source["size"].is_array() && source["size"].size() >= 2) {
        object.rect.w = source["size"][0].get<float>();
        object.rect.h = source["size"][1].get<float>();
    }
    object.color = read_color(source.value("color", json::array({220, 220, 230})), object.color);
    if (source.value("body", std::string("none")) != "none") {
        object.has_rigidbody = true;
        object.dynamic = source.value("body", std::string("dynamic")) == "dynamic";
        object.has_collider = true;
        object.vx = source.value("velocity_x", 0.0f);
        object.vy = source.value("velocity_y", 0.0f);
    }

    const json empty = json::object();
    const json& components = source.contains("components") && source["components"].is_object()
        ? source["components"] : empty;

    if (components.contains("Transform")) {
        const auto& component = components["Transform"];
        if (component.contains("position")) {
            object.rect.x = component["position"].at(0).get<float>();
            object.rect.y = component["position"].at(1).get<float>();
        }
        if (component.contains("size")) {
            object.rect.w = component["size"].at(0).get<float>();
            object.rect.h = component["size"].at(1).get<float>();
        }
    }

    if (components.contains("SpriteRenderer")) {
        const auto& component = components["SpriteRenderer"];
        object.color = read_color(component.value("color", json::array({255, 255, 255, 255})), object.color);
        if (component.contains("texture") && component["texture"].is_string()) {
            const auto path = safe_project_path(root, component["texture"].get<std::string>(), "Texture");
            if (!std::filesystem::is_regular_file(path))
                throw std::runtime_error("Texture not found for object '" + object.name + "': " + path.string());
            object.texture = IMG_LoadTexture(renderer, path.string().c_str());
            if (!object.texture)
                throw std::runtime_error("Cannot load texture for object '" + object.name + "': " + SDL_GetError());
        }
    }

    if (components.contains("Rigidbody2D")) {
        const auto& component = components["Rigidbody2D"];
        object.has_rigidbody = true;
        object.dynamic = component.value("body_type", std::string("dynamic")) == "dynamic";
        object.gravity_scale = component.value("gravity_scale", 1.0f);
        object.vx = component.value("velocity_x", object.vx);
        object.vy = component.value("velocity_y", object.vy);
    }
    if (components.contains("BoxCollider2D")) object.has_collider = true;

    if (components.contains("IndivoScript")) {
        const auto& component = components["IndivoScript"];
        if (!component.contains("source") || !component["source"].is_string())
            throw std::runtime_error("IndivoScript component requires a string 'source' path on object '" + object.name + "'");
        const auto path = safe_project_path(root, component["source"].get<std::string>(), "Indivo script");
        if (!std::filesystem::is_regular_file(path))
            throw std::runtime_error("Indivo script not found for object '" + object.name + "': " + path.string());
        object.script = IndivoScript::load(path);
    }

    return object;
}

static IndivoContext make_script_context(GameObject& object,
                                         const bool* keys,
                                         const std::array<bool, SDL_SCANCODE_COUNT>& previous_keys) {
    return IndivoContext{
        &object.rect.x,
        &object.rect.y,
        &object.rect.w,
        &object.rect.h,
        &object.vx,
        &object.vy,
        &object.grounded,
        keys,
        previous_keys.data(),
        object.name,
        0.0f
    };
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: indivolp-runtime.exe <project-folder>\n";
        return 2;
    }

    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    std::vector<GameObject> objects;

    try {
        const auto project = indivolp::load_project(argv[1]);
        std::ifstream scene_file(project.root / project.entry_scene);
        if (!scene_file) throw std::runtime_error("Cannot open entry scene");
        json scene;
        scene_file >> scene;
        if (!scene.is_object()) throw std::runtime_error("Scene root must be a JSON object");

        int width = 1280;
        int height = 720;
        // Prefer the correctly named settings.json. Keep the historical typo
        // as a fallback so older projects remain loadable.
        auto settings_path = project.root / "settings.json";
        if (!std::filesystem::is_regular_file(settings_path))
            settings_path = project.root / "exprsettigs.json";
        if (std::filesystem::is_regular_file(settings_path)) {
            std::ifstream settings_file(settings_path);
            if (!settings_file) throw std::runtime_error("Cannot open project settings: " + settings_path.string());
            json settings;
            settings_file >> settings;
            width = std::clamp(settings.value("width", width), 320, 7680);
            height = std::clamp(settings.value("height", height), 240, 4320);
        }

        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS))
            throw std::runtime_error(SDL_GetError());

        window = SDL_CreateWindow(project.name.c_str(), width, height, SDL_WINDOW_RESIZABLE);
        if (!window) throw std::runtime_error(SDL_GetError());
        renderer = SDL_CreateRenderer(window, nullptr);
        if (!renderer) throw std::runtime_error(SDL_GetError());
        SDL_SetRenderVSync(renderer, 1);

        if (scene.contains("objects")) {
            if (!scene["objects"].is_array())
                throw std::runtime_error("Scene 'objects' must be an array");
            for (const auto& source : scene["objects"])
                objects.push_back(load_object(source, project.root, renderer));
        }

        std::vector<IndivoStyleTarget> style_targets;
        style_targets.reserve(objects.size());
        for (auto& object : objects)
            style_targets.push_back({object.style_class, &object.color});
        apply_indivo_styles(project.root, scene, std::move(style_targets));

        const auto background = read_color(scene.value("background", json::array({20, 24, 34})),
                                            SDL_Color{20, 24, 34, 255});
        const float gravity = scene.value("gravity", 900.0f);
        std::array<bool, SDL_SCANCODE_COUNT> previous_keys{};
        bool running = true;
        Uint64 previous_tick = SDL_GetTicks();

        while (running) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                if (event.type == SDL_EVENT_QUIT ||
                    (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE))
                    running = false;
            }
            if (!running) break;

            const Uint64 now = SDL_GetTicks();
            const float dt = std::min(static_cast<float>(now - previous_tick) / 1000.0f, 0.033f);
            previous_tick = now;
            const bool* keys = SDL_GetKeyboardState(nullptr);

            // Scripts run for every object, independent of object names or test-scene conventions.
            for (auto& object : objects) {
                if (!object.script) continue;
                auto context = make_script_context(object, keys, previous_keys);
                try {
                    object.script->start(context);
                    object.script->update(context, dt);
                } catch (const std::exception& error) {
                    throw std::runtime_error("Indivo script error on '" + object.name + "' (" +
                                             object.script->path().string() + "): " + error.what());
                }
            }

            // The current 2D physics slice only simulates objects with an explicit Rigidbody2D.
            for (auto& object : objects) {
                if (!object.has_rigidbody || !object.dynamic) continue;
                object.grounded = false;
                object.vy += gravity * object.gravity_scale * dt;
                object.rect.x += object.vx * dt;
                object.rect.y += object.vy * dt;

                if (object.has_collider && object.vy >= 0.0f) {
                    for (const auto& other : objects) {
                        if (&other == &object || !other.has_collider) continue;
                        const bool other_static = !other.has_rigidbody || !other.dynamic;
                        if (!other_static) continue;
                        const bool overlaps =
                            object.rect.x < other.rect.x + other.rect.w &&
                            object.rect.x + object.rect.w > other.rect.x &&
                            object.rect.y < other.rect.y + other.rect.h &&
                            object.rect.y + object.rect.h > other.rect.y;
                        if (overlaps) {
                            object.rect.y = other.rect.y - object.rect.h;
                            object.vy = 0.0f;
                            object.grounded = true;
                        }
                    }
                }
            }

            SDL_SetRenderDrawColor(renderer, background.r, background.g, background.b, background.a);
            SDL_RenderClear(renderer);
            for (auto& object : objects) {
                if (object.texture) {
                    SDL_SetTextureColorMod(object.texture, object.color.r, object.color.g, object.color.b);
                    SDL_SetTextureAlphaMod(object.texture, object.color.a);
                    SDL_RenderTexture(renderer, object.texture, nullptr, &object.rect);
                } else {
                    SDL_SetRenderDrawColor(renderer, object.color.r, object.color.g, object.color.b, object.color.a);
                    SDL_RenderFillRect(renderer, &object.rect);
                }
            }
            SDL_RenderPresent(renderer);

            for (std::size_t i = 0; i < previous_keys.size(); ++i)
                previous_keys[i] = keys[i];
        }

        for (auto& object : objects)
            if (object.texture) SDL_DestroyTexture(object.texture);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Runtime error: " << error.what() << "\n";
        for (auto& object : objects)
            if (object.texture) SDL_DestroyTexture(object.texture);
        if (renderer) SDL_DestroyRenderer(renderer);
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
}
