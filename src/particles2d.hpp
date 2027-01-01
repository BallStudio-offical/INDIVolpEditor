#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace indivolp {

struct ParticleColor {
    std::uint8_t r = 255;
    std::uint8_t g = 255;
    std::uint8_t b = 255;
    std::uint8_t a = 255;
};

struct Particle2D {
    float x = 0.0f;
    float y = 0.0f;
    float velocity_x = 0.0f;
    float velocity_y = 0.0f;
    float age = 0.0f;
    float lifetime = 1.0f;
    float size = 4.0f;
    ParticleColor color;
};

struct ParticleEmitter2D {
    bool emitting = true;
    float emission_rate = 0.0f;
    float lifetime = 1.0f;
    float speed_min = 30.0f;
    float speed_max = 80.0f;
    float angle_degrees = -90.0f;
    float spread_degrees = 360.0f;
    float gravity_scale = 0.0f;
    float particle_size = 4.0f;
    std::size_t max_particles = 256;
    float emission_accumulator = 0.0f;
    ParticleColor color;
    std::vector<Particle2D> particles;
};

void burst_particles(ParticleEmitter2D& emitter, float x, float y, int count,
                     std::mt19937& random_engine);
void update_particles(ParticleEmitter2D& emitter, float origin_x, float origin_y,
                      float gravity, float delta_time, std::mt19937& random_engine);

} // namespace indivolp
