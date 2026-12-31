#include "audio.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

struct AudioEngine::Impl {
    struct Clip {
        SDL_AudioSpec spec{};
        std::vector<Uint8> bytes;
    };
    struct Voice {
        SDL_AudioStream* stream = nullptr;
        float remaining_seconds = 0.0f;
        float clip_gain = 1.0f;
    };

    std::unordered_map<std::string, Clip> clips;
    std::vector<Voice> voices;
};

AudioEngine::AudioEngine() = default;

AudioEngine::~AudioEngine() {
    shutdown();
}

bool AudioEngine::initialize() {
    if (device_) return true;
    if (!impl_) impl_ = std::make_unique<Impl>();
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "Audio subsystem unavailable: %s", SDL_GetError());
        return false;
    }
    device_ = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (!device_) {
        SDL_LogWarn(SDL_LOG_CATEGORY_AUDIO, "No playback device: %s", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }
    return true;
}

void AudioEngine::play(const std::filesystem::path& path, float volume) {
    if (!device_ || !impl_)
        throw std::runtime_error("Audio device is unavailable on this system");

    const std::string key = path.generic_string();
    auto found = impl_->clips.find(key);
    if (found == impl_->clips.end()) {
        Impl::Clip clip;
        Uint8* loaded = nullptr;
        Uint32 length = 0;
        if (!SDL_LoadWAV(path.string().c_str(), &clip.spec, &loaded, &length))
            throw std::runtime_error("Cannot load WAV '" + path.string() + "': " + SDL_GetError());
        clip.bytes.assign(loaded, loaded + length);
        SDL_free(loaded);
        found = impl_->clips.emplace(key, std::move(clip)).first;
    }

    const auto& clip = found->second;
    SDL_AudioStream* stream = SDL_CreateAudioStream(&clip.spec, nullptr);
    if (!stream) throw std::runtime_error("Cannot create audio stream: " + std::string(SDL_GetError()));
    if (!SDL_BindAudioStream(device_, stream)) {
        SDL_DestroyAudioStream(stream);
        throw std::runtime_error("Cannot bind audio stream: " + std::string(SDL_GetError()));
    }
    if (!SDL_SetAudioStreamGain(stream, std::clamp(volume, 0.0f, 1.0f) * master_volume_) ||
        !SDL_PutAudioStreamData(stream, clip.bytes.data(), static_cast<int>(clip.bytes.size())) ||
        !SDL_FlushAudioStream(stream)) {
        SDL_UnbindAudioStream(stream);
        SDL_DestroyAudioStream(stream);
        throw std::runtime_error("Cannot queue WAV audio: " + std::string(SDL_GetError()));
    }

    const int bytes_per_sample = SDL_AUDIO_BYTESIZE(clip.spec.format);
    const int bytes_per_frame = bytes_per_sample * clip.spec.channels;
    const float seconds = bytes_per_frame > 0 && clip.spec.freq > 0
        ? static_cast<float>(clip.bytes.size()) /
          static_cast<float>(clip.spec.freq * bytes_per_frame)
        : 1.0f;
    impl_->voices.push_back({stream, std::max(seconds, 0.05f) + 0.15f,
                             std::clamp(volume, 0.0f, 1.0f)});
}

void AudioEngine::tone(float frequency, float duration, float volume) {
    if (!device_ || !impl_)
        throw std::runtime_error("Audio device is unavailable on this system");
    frequency = std::clamp(frequency, 20.0f, 20000.0f);
    duration = std::clamp(duration, 0.01f, 10.0f);
    volume = std::clamp(volume, 0.0f, 1.0f);

    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_F32;
    spec.channels = 2;
    spec.freq = 48000;
    const auto frames = static_cast<std::size_t>(spec.freq * duration);
    std::vector<float> pcm(frames * 2);
    constexpr double pi = 3.14159265358979323846;
    for (std::size_t i = 0; i < frames; ++i) {
        const float phase = static_cast<float>(std::sin(2.0 * pi * frequency *
                                  static_cast<double>(i) / static_cast<double>(spec.freq)));
        const float attack = std::min(1.0f, static_cast<float>(i) / 240.0f);
        const float release = std::min(1.0f, static_cast<float>(frames - i) / 1200.0f);
        const float sample = phase * std::min(attack, release) * 0.2f;
        pcm[i * 2] = sample;
        pcm[i * 2 + 1] = sample;
    }

    SDL_AudioStream* stream = SDL_CreateAudioStream(&spec, nullptr);
    if (!stream) throw std::runtime_error("Cannot create tone stream: " + std::string(SDL_GetError()));
    if (!SDL_BindAudioStream(device_, stream) ||
        !SDL_SetAudioStreamGain(stream, volume * master_volume_) ||
        !SDL_PutAudioStreamData(stream, pcm.data(), static_cast<int>(pcm.size() * sizeof(float))) ||
        !SDL_FlushAudioStream(stream)) {
        SDL_UnbindAudioStream(stream);
        SDL_DestroyAudioStream(stream);
        throw std::runtime_error("Cannot play generated tone: " + std::string(SDL_GetError()));
    }
    impl_->voices.push_back({stream, duration + 0.15f, volume});
}

void AudioEngine::stop_all() {
    if (!impl_) return;
    for (auto& voice : impl_->voices) {
        if (!voice.stream) continue;
        SDL_UnbindAudioStream(voice.stream);
        SDL_DestroyAudioStream(voice.stream);
    }
    impl_->voices.clear();
}

void AudioEngine::set_master_volume(float volume) {
    master_volume_ = std::clamp(volume, 0.0f, 1.0f);
    if (!impl_) return;
    for (auto& voice : impl_->voices)
        if (voice.stream) SDL_SetAudioStreamGain(voice.stream, voice.clip_gain * master_volume_);
}

void AudioEngine::update(float delta_time) {
    if (!impl_) return;
    for (auto it = impl_->voices.begin(); it != impl_->voices.end();) {
        it->remaining_seconds -= delta_time;
        if (it->remaining_seconds <= 0.0f) {
            SDL_UnbindAudioStream(it->stream);
            SDL_DestroyAudioStream(it->stream);
            it = impl_->voices.erase(it);
        } else {
            ++it;
        }
    }
}

void AudioEngine::shutdown() {
    if (!impl_ && !device_) return;
    stop_all();
    if (device_) {
        SDL_CloseAudioDevice(device_);
        device_ = 0;
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    impl_.reset();
}
