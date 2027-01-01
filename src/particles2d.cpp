#include "particles2d.hpp"

#include <cmath>

namespace indivolp {
namespace {
constexpr float kPi = 3.14159265358979323846f;

void emit_one(ParticleEmitter2D& emitter, float x, float y,
              std::mt19937& random_engine) {
    if (emitter.particles.size() >= emitter.max_particles) return;

    const float minimum_speed = std::min(emitter.speed_min, emitter.speed_max);
    const float maximum_speed = std::max(emitter.speed_min, emitter.speed_max);
    std::uniform_real_distribution<float> speed_distribution(
        std::max(0.0f, minimum_speed), std::max(0.0f, maximum_speed));
    const float half_spread = std::max(0.0f, emitter.spread_degrees) * 0.5f;
    std::uniform_real_distribution<float> angle_distribution(
        emitter.angle_degrees - half_spread, emitter.angle_degrees + half_spread);
    const float speed = speed_distribution(random_engine);
    const float angle = angle_distribution(random_engine) * kPi / 180.0f;

    Particle2D particle;
    particle.x = x;
    particle.y = y;
    particle.velocity_x = std::cos(angle) * speed;
    particle.velocity_y = std::sin(angle) * speed;
    particle.lifetime = std::max(0.01f, emitter.lifetime);
    particle.size = std::max(0.1f, emitter.particle_size);
    particle.color = emitter.color;
    emitter.particles.push_back(particle);
}
} // namespace

void burst_particles(ParticleEmitter2D& emitter, float x, float y, int count,
                     std::mt19937& random_engine) {
    if (count <= 0 || emitter.max_particles == 0) return;
    const auto available = emitter.max_particles > emitter.particles.size()
        ? emitter.max_particles - emitter.particles.size() : 0;
    const auto amount = std::min<std::size_t>(static_cast<std::size_t>(count), available);
    for (std::size_t i = 0; i < amount; ++i)
        emit_one(emitter, x, y, random_engine);
}

void update_particles(ParticleEmitter2D& emitter, float origin_x, float origin_y,
                      float gravity, float delta_time, std::mt19937& random_engine) {
    if (!std::isfinite(delta_time) || delta_time <= 0.0f) return;
    if (!std::isfinite(gravity)) gravity = 0.0f;

    emitter.max_particles = std::clamp<std::size_t>(emitter.max_particles, 1, 8192);
    emitter.emission_rate = std::clamp(emitter.emission_rate, 0.0f, 10000.0f);
    emitter.lifetime = std::clamp(emitter.lifetime, 0.01f, 120.0f);
    emitter.particle_size = std::clamp(emitter.particle_size, 0.1f, 512.0f);

    if (emitter.emitting && emitter.emission_rate > 0.0f) {
        emitter.emission_accumulator += emitter.emission_rate * delta_time;
        int emitted = 0;
        while (emitter.emission_accumulator >= 1.0f &&
               emitter.particles.size() < emitter.max_particles &&
               emitted < 8192) {
            emit_one(emitter, origin_x, origin_y, random_engine);
            emitter.emission_accumulator -= 1.0f;
            ++emitted;
        }
        if (emitter.particles.size() >= emitter.max_particles)
            emitter.emission_accumulator = std::min(emitter.emission_accumulator, 1.0f);
    }

    for (auto& particle : emitter.particles) {
        particle.age += delta_time;
        particle.velocity_y += gravity * emitter.gravity_scale * delta_time;
        particle.x += particle.velocity_x * delta_time;
        particle.y += particle.velocity_y * delta_time;
    }
    std::erase_if(emitter.particles, [](const Particle2D& particle) {
        return particle.age >= particle.lifetime;
    });
}

} // namespace indivolp
