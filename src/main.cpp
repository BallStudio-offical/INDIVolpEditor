#include "project.hpp"

#include <SDL3/SDL.h>
#include <exception>
#include <iostream>

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: indivolp-runtime <project-folder>\n";
        return 2;
    }

    try {
        const auto project = indivolp::load_project(argv[1]);
        std::cout << "Project: " << project.name << "\n"
                  << "Entry scene: " << project.entry_scene << "\n";

        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
            throw std::runtime_error(std::string("SDL initialization failed: ") + SDL_GetError());
        }

        const std::string title = "INDIVolp Runtime - " + project.name;
        SDL_Window* window = SDL_CreateWindow(title.c_str(), 1280, 720, SDL_WINDOW_RESIZABLE);
        if (!window) {
            const std::string error = SDL_GetError();
            SDL_Quit();
            throw std::runtime_error("Window creation failed: " + error);
        }

        bool running = true;
        while (running) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                if (event.type == SDL_EVENT_QUIT) running = false;
                if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE) running = false;
            }
            SDL_Delay(8);
        }

        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Runtime error: " << e.what() << "\n";
        return 1;
    }
}
