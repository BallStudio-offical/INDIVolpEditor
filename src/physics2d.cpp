#include "physics2d.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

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

void resolve_dynamic_pairs(std::vector<PhysicsBody2D>& bodies) {
    constexpr int kIterations = 4;
    for (int iteration = 0; iteration < kIterations; ++iteration) {
        for (std::size_t i = 0; i < bodies.size(); ++i) {
            auto& a = bodies[i];
            if (!a.has_rigidbody || !a.dynamic || !a.has_collider || a.is_trigger) continue;

            for (std::size_t j = i + 1; j < bodies.size(); ++j) {
                auto& b = bodies[j];
                if (!b.has_rigidbody || !b.dynamic || !b.has_collider || b.is_trigger ||
                    !collision_filter_allows(a, b) || !aabb_overlaps(a, b))
                    continue;

                const float overlap_x = std::min(a.x + a.width, b.x + b.width) -
                                        std::max(a.x, b.x);
                const float overlap_y = std::min(a.y + a.height, b.y + b.height) -
                                        std::max(a.y, b.y);
                if (overlap_x <= 0.0f || overlap_y <= 0.0f) continue;

                const float inverse_mass_a = 1.0f / std::max(0.001f, a.mass);
                const float inverse_mass_b = 1.0f / std::max(0.001f, b.mass);
                const float inverse_mass_sum = inverse_mass_a + inverse_mass_b;
                const float restitution = std::max(a.restitution, b.restitution);
                const float friction = std::max(a.friction, b.friction);

                if (overlap_x < overlap_y) {
                    const float normal_x =
                        (a.x + a.width * 0.5f < b.x + b.width * 0.5f) ? 1.0f : -1.0f;
                    const float correction = overlap_x / inverse_mass_sum;
                    a.x -= normal_x * correction * inverse_mass_a;
                    b.x += normal_x * correction * inverse_mass_b;

                    const float relative_normal = (b.velocity_x - a.velocity_x) * normal_x;
                    if (relative_normal < 0.0f) {
                        const float impulse = -(1.0f + restitution) *
                                              relative_normal / inverse_mass_sum;
                        a.velocity_x -= impulse * inverse_mass_a * normal_x;
                        b.velocity_x += impulse * inverse_mass_b * normal_x;
                        const float tangent_impulse = std::clamp(
                            -(b.velocity_y - a.velocity_y) / inverse_mass_sum,
                            -impulse * friction, impulse * friction);
                        a.velocity_y -= tangent_impulse * inverse_mass_a;
                        b.velocity_y += tangent_impulse * inverse_mass_b;
                    }
                } else {
                    const float normal_y =
                        (a.y + a.height * 0.5f < b.y + b.height * 0.5f) ? 1.0f : -1.0f;
                    const float correction = overlap_y / inverse_mass_sum;
                    a.y -= normal_y * correction * inverse_mass_a;
                    b.y += normal_y * correction * inverse_mass_b;

                    const float relative_normal = (b.velocity_y - a.velocity_y) * normal_y;
                    if (relative_normal < 0.0f) {
                        const float impulse = -(1.0f + restitution) *
                                              relative_normal / inverse_mass_sum;
                        a.velocity_y -= impulse * inverse_mass_a * normal_y;
                        b.velocity_y += impulse * inverse_mass_b * normal_y;
                        const float tangent_impulse = std::clamp(
                            -(b.velocity_x - a.velocity_x) / inverse_mass_sum,
                            -impulse * friction, impulse * friction);
                        a.velocity_x -= tangent_impulse * inverse_mass_a;
                        b.velocity_x += tangent_impulse * inverse_mass_b;
                    }
                    if (normal_y > 0.0f) a.grounded = true;
                    else b.grounded = true;
                }
            }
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

std::optional<RaycastHit2D> raycast_2d(
    const std::vector<PhysicsBody2D>& bodies,
    float origin_x, float origin_y,
    float direction_x, float direction_y,
    float maximum_distance,
    std::uint32_t layer_mask) {

    if (!std::isfinite(origin_x) || !std::isfinite(origin_y) ||
        !std::isfinite(direction_x) || !std::isfinite(direction_y) ||
        !std::isfinite(maximum_distance) || maximum_distance < 0.0f)
        return std::nullopt;

    const float direction_length = std::hypot(direction_x, direction_y);
    if (direction_length <= kEpsilon || maximum_distance <= 0.0f)
        return std::nullopt;
    direction_x /= direction_length;
    direction_y /= direction_length;

    std::optional<RaycastHit2D> nearest;
    float nearest_distance = maximum_distance + 1.0f;

    for (const auto& body : bodies) {
        if (!body.has_collider || (layer_mask & body.layer) == 0u ||
            body.width <= 0.0f || body.height <= 0.0f)
            continue;

        float entry = 0.0f;
        float exit = maximum_distance;
        float normal_x = 0.0f;
        float normal_y = 0.0f;
        bool missed = false;

        const auto clip_axis = [&](float origin, float direction, float minimum,
                                   float maximum, float axis_normal_x, float axis_normal_y,
                                   float& t_entry, float& t_exit,
                                   float& hit_normal_x, float& hit_normal_y) {
            if (std::abs(direction) <= kEpsilon)
                return origin >= minimum && origin <= maximum;

            float first = (minimum - origin) / direction;
            float second = (maximum - origin) / direction;
            float first_normal_x = axis_normal_x;
            float first_normal_y = axis_normal_y;
            if (first > second) {
                std::swap(first, second);
                first_normal_x = -axis_normal_x;
                first_normal_y = -axis_normal_y;
            }

            if (first > t_entry) {
                t_entry = first;
                hit_normal_x = first_normal_x;
                hit_normal_y = first_normal_y;
            }
            t_exit = std::min(t_exit, second);
            return t_entry <= t_exit;
        };

        if (!clip_axis(origin_x, direction_x, body.x, body.x + body.width,
                       -1.0f, 0.0f, entry, exit, normal_x, normal_y))
            missed = true;
        if (!missed && !clip_axis(origin_y, direction_y, body.y, body.y + body.height,
                                  0.0f, -1.0f, entry, exit, normal_x, normal_y))
            missed = true;
        if (missed || exit < 0.0f || entry > maximum_distance ||
            entry >= nearest_distance)
            continue;

        const float distance = std::max(0.0f, entry);
        RaycastHit2D hit;
        hit.id = body.id;
        hit.distance = distance;
        hit.point_x = origin_x + direction_x * distance;
        hit.point_y = origin_y + direction_y * distance;
        hit.normal_x = normal_x;
        hit.normal_y = normal_y;
        nearest_distance = distance;
        nearest = std::move(hit);
    }

    return nearest;
}

void step_physics_2d(std::vector<PhysicsBody2D>& bodies, float gravity, float delta_time) {
    if (!std::isfinite(delta_time) || delta_time <= 0.0f) return;
    if (!std::isfinite(gravity)) gravity = 0.0f;

    for (auto& body : bodies) {
        if (!body.has_rigidbody || !body.dynamic) continue;
        body.grounded = false;
        if (!std::isfinite(body.velocity_x)) body.velocity_x = 0.0f;
        if (!std::isfinite(body.velocity_y)) body.velocity_y = 0.0f;
        body.mass = std::clamp(body.mass, 0.001f, 1000000.0f);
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

    resolve_dynamic_pairs(bodies);
}

} // namespace indivolp
