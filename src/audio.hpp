#pragma once

#include <SDL3/SDL.h>
#include <filesystem>
#include <memory>
#include <string>

class AudioEngine {
public:
    AudioEngine() = default;
    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    bool initialize();
    void play(const std::filesystem::path& path, float volume = 1.0f);
    void tone(float frequency, float duration, float volume = 1.0f);
    void stop_all();
    void set_master_volume(float volume);
    void update(float delta_time);
    void shutdown();
    bool available() const { return device_ != 0; }

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    SDL_AudioDeviceID device_ = 0;
    float master_volume_ = 1.0f;
};
