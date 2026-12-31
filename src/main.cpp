#include "project.hpp"

#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#include <exception>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: indivolp-runtime.exe <project-folder>\n";
        return 2;
    }

    try {
        const auto project = indivolp::load_project(argv[1]);
        std::ifstream scene_file(project.root / project.entry_scene);
        nlohmann::json scene;
        scene_file >> scene;

        int width = 1280, height = 720;
        const auto settings_path = project.root / "exprsettigs.json";
        if (std::filesystem::is_regular_file(settings_path)) {
            std::ifstream settings_file(settings_path);
            nlohmann::json settings;
            settings_file >> settings;
            width = settings.value("width", width);
            height = settings.value("height", height);
        }

        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS))
            throw std::runtime_error(std::string("SDL initialization failed: ") + SDL_GetError());

        const std::string title = "INDIVolp - " + project.name;
        SDL_Window* window = SDL_CreateWindow(title.c_str(), width, height, SDL_WINDOW_RESIZABLE);
        if (!window) {
            const std::string error = SDL_GetError();
            SDL_Quit();
            throw std::runtime_error("Window creation failed: " + error);
        }
        SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
        if (!renderer) {
            const std::string error = SDL_GetError();
            SDL_DestroyWindow(window);
            SDL_Quit();
            throw std::runtime_error("Renderer creation failed: " + error);
        }

        bool running = true;
        while (running) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                if (event.type == SDL_EVENT_QUIT ||
                    (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE))
                    running = false;
            }

            const auto bg = scene.value("background", nlohmann::json::array({18, 20, 28}));
            SDL_SetRenderDrawColor(renderer, bg.at(0).get<Uint8>(),
                bg.at(1).get<Uint8>(), bg.at(2).get<Uint8>(), 255);
            SDL_RenderClear(renderer);

            if (scene.contains("objects") && scene["objects"].is_array()) {
                for (const auto& object : scene["objects"]) {
                    if (object.value("type", std::string("rect")) != "rect") continue;
                    const auto pos = object.value("position", nlohmann::json::array({0, 0}));
                    const auto size = object.value("size", nlohmann::json::array({100, 100}));
                    const auto color = object.value("color", nlohmann::json::array({230, 230, 230}));
                    SDL_FRect rect{pos.at(0).get<float>(), pos.at(1).get<float>(),
                        size.at(0).get<float>(), size.at(1).get<float>()};
                    SDL_SetRenderDrawColor(renderer, color.at(0).get<Uint8>(),
                        color.at(1).get<Uint8>(), color.at(2).get<Uint8>(), 255);
                    SDL_RenderFillRect(renderer, &rect);
                }
            }
            SDL_RenderPresent(renderer);
            SDL_Delay(8);
        }

        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Runtime error: " << e.what() << "\n";
        return 1;
    }
}
