#include "physics2d.hpp"

#include <algorithm>
#include <cmath>

namespace indivolp {
namespace {
constexpr float kEpsilon = 0.0001f;
constexpr int kMaxSubsteps = 64;

bool vertical_overlap(const PhysicsBody2D& a, const PhysicsBody2D& b) {
    return a.y < b.y + b.height - kEpsilon &&
           a.y + a.height > b.y + kEpsilon;
}

bool horizontal_overlap(const PhysicsBody2D& a, const PhysicsBody2D& b) {
    return a.x < b.x + b.width - kEpsilon &&
           a.x + a.width > b.x + kEpsilon;
}

bool is_solid_static(const PhysicsBody2D& body) {
    return body.has_collider && !body.is_trigger &&
           !(body.has_rigidbody && body.dynamic);
}

float combined_restitution(const PhysicsBody2D& a, const PhysicsBody2D& b) {
    return std::clamp(std::max(a.restitution, b.restitution), 0.0f, 1.0f);
}

float combined_friction(const PhysicsBody2D& a, const PhysicsBody2D& b) {
    return std::clamp(std::max(a.friction, b.friction), 0.0f, 1.0f);
}

void resolve_horizontal(PhysicsBody2D& body,
                        const std::vector<PhysicsBody2D>& bodies,
                        float displacement) {
    if (!body.has_collider || body.is_trigger || displacement == 0.0f) return;
    const float previous_x = body.x - displacement;

    for (const auto& other : bodies) {
        if (&other == &body || !is_solid_static(other) ||
            !collision_filter_allows(body, other) || !vertical_overlap(body, other))
            continue;

        if (displacement > 0.0f &&
            previous_x + body.width <= other.x + kEpsilon &&
            body.x + body.width > other.x + kEpsilon) {
            body.x = other.x - body.width;
            body.velocity_x = -body.velocity_x * combined_restitution(body, other);
            body.velocity_y *= 1.0f - combined_friction(body, other);
        } else if (displacement < 0.0f &&
                   previous_x >= other.x + other.width - kEpsilon &&
                   body.x < other.x + other.width - kEpsilon) {
            body.x = other.x + other.width;
            body.velocity_x = -body.velocity_x * combined_restitution(body, other);
            body.velocity_y *= 1.0f - combined_friction(body, other);
        }
    }
}

void resolve_vertical(PhysicsBody2D& body,
                      const std::vector<PhysicsBody2D>& bodies,
                      float displacement) {
    if (!body.has_collider || body.is_trigger || displacement == 0.0f) return;
    const float previous_y = body.y - displacement;
    const float previous_bottom = previous_y + body.height;
    const float previous_velocity = body.velocity_y;

    for (const auto& other : bodies) {
        if (&other == &body || !is_solid_static(other) ||
            !collision_filter_allows(body, other) || !horizontal_overlap(body, other))
            continue;

        if (displacement > 0.0f &&
            previous_bottom <= other.y + kEpsilon &&
            body.y + body.height > other.y + kEpsilon) {
            body.y = other.y - body.height;
            body.velocity_y = -previous_velocity * combined_restitution(body, other);
            body.velocity_x *= 1.0f - combined_friction(body, other);
            body.grounded = true;
        } else if (displacement < 0.0f &&
                   previous_y >= other.y + other.height - kEpsilon &&
                   body.y < other.y + other.height - kEpsilon) {
            body.y = other.y + other.height;
            body.velocity_y = -previous_velocity * combined_restitution(body, other);
            body.velocity_x *= 1.0f - combined_friction(body, other);
        }
    }
}
} // namespace

bool aabb_overlaps(const PhysicsBody2D& a, const PhysicsBody2D& b) {
    return a.x < b.x + b.width &&
           a.x + a.width > b.x &&
           a.y < b.y + b.height &&
           a.y + a.height > b.y;
}

bool collision_filter_allows(const PhysicsBody2D& a, const PhysicsBody2D& b) {
    return (a.mask & b.layer) != 0u && (b.mask & a.layer) != 0u;
}

void step_physics_2d(std::vector<PhysicsBody2D>& bodies, float gravity, float delta_time) {
    if (!std::isfinite(delta_time) || delta_time <= 0.0f) return;
    if (!std::isfinite(gravity)) gravity = 0.0f;

    for (auto& body : bodies) {
        if (!body.has_rigidbody || !body.dynamic) continue;
        body.grounded = false;
        if (!std::isfinite(body.velocity_x)) body.velocity_x = 0.0f;
        if (!std::isfinite(body.velocity_y)) body.velocity_y = 0.0f;
        body.restitution = std::clamp(body.restitution, 0.0f, 1.0f);
        body.friction = std::clamp(body.friction, 0.0f, 1.0f);
    }

    // Substeps reduce tunnelling for fast-moving small bodies. The swept
    // axis checks still determine the exact contact position within each step.
    for (auto& body : bodies) {
        if (!body.has_rigidbody || !body.dynamic) continue;

        const float safe_width = std::max(2.0f, std::min(body.width, body.height) * 0.5f);
        const float estimated_vy = body.velocity_y + gravity * body.gravity_scale * delta_time;
        const float travel = std::max(std::abs(body.velocity_x * delta_time),
                                      std::abs(estimated_vy * delta_time));
        const int steps = std::clamp(static_cast<int>(std::ceil(travel / safe_width)),
                                     1, kMaxSubsteps);
        const float step_dt = delta_time / static_cast<float>(steps);

        for (int step = 0; step < steps; ++step) {
            const float dx = body.velocity_x * step_dt;
            body.x += dx;
            resolve_horizontal(body, bodies, dx);

            body.velocity_y += gravity * body.gravity_scale * step_dt;
            const float dy = body.velocity_y * step_dt;
            body.y += dy;
            resolve_vertical(body, bodies, dy);
        }
    }
}

} // namespace indivolp
