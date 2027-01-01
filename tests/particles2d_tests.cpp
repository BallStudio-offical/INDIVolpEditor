#include "particles2d.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <random>

using indivolp::ParticleEmitter2D;

static void test_burst_respects_cap_and_velocity() {
    ParticleEmitter2D emitter;
    emitter.emitting = false;
    emitter.speed_min = 10.0f;
    emitter.speed_max = 10.0f;
    emitter.angle_degrees = 0.0f;
    emitter.spread_degrees = 0.0f;
    emitter.max_particles = 2;
    std::mt19937 random_engine(12345);

    indivolp::burst_particles(emitter, 12.0f, 20.0f, 8, random_engine);
    assert(emitter.particles.size() == 2);
    for (const auto& particle : emitter.particles) {
        assert(std::abs(particle.x - 12.0f) < 0.001f);
        assert(std::abs(particle.y - 20.0f) < 0.001f);
        assert(std::abs(particle.velocity_x - 10.0f) < 0.001f);
        assert(std::abs(particle.velocity_y) < 0.001f);
        assert(std::abs(particle.lifetime - 1.0f) < 0.001f);
    }
}

static void test_rate_emission_and_motion() {
    ParticleEmitter2D emitter;
    emitter.emitting = true;
    emitter.emission_rate = 10.0f;
    emitter.lifetime = 2.0f;
    emitter.speed_min = 0.0f;
    emitter.speed_max = 0.0f;
    emitter.gravity_scale = 1.0f;
    emitter.max_particles = 32;
    std::mt19937 random_engine(12345);

    indivolp::update_particles(emitter, 5.0f, 7.0f, 100.0f, 0.5f, random_engine);
    assert(emitter.particles.size() == 5);
    for (const auto& particle : emitter.particles) {
        assert(std::abs(particle.x - 5.0f) < 0.001f);
        assert(particle.y > 7.0f);
        assert(std::abs(particle.age - 0.5f) < 0.001f);
    }
}

static void test_pause_clear_and_expiration() {
    ParticleEmitter2D emitter;
    emitter.emitting = false;
    emitter.lifetime = 0.1f;
    emitter.speed_min = 0.0f;
    emitter.speed_max = 0.0f;
    std::mt19937 random_engine(12345);

    indivolp::burst_particles(emitter, 0, 0, 3, random_engine);
    assert(emitter.particles.size() == 3);
    indivolp::update_particles(emitter, 0, 0, 0, 0.05f, random_engine);
    assert(emitter.particles.size() == 3);
    indivolp::update_particles(emitter, 0, 0, 0, 0.06f, random_engine);
    assert(emitter.particles.empty());
    indivolp::burst_particles(emitter, 0, 0, 2, random_engine);
    emitter.particles.clear();
    assert(emitter.particles.empty());
}

int main() {
    test_burst_respects_cap_and_velocity();
    test_rate_emission_and_motion();
    test_pause_clear_and_expiration();
    std::cout << "Particles2D tests passed\n";
    return 0;
}
