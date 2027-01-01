#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace indivolp {

struct RaycastHit2D {
    std::string id;
    float distance = 0.0f;
    float point_x = 0.0f;
    float point_y = 0.0f;
    float normal_x = 0.0f;
    float normal_y = 0.0f;
};

struct PhysicsBody2D {
    std::string id;
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
    float velocity_x = 0.0f;
    float velocity_y = 0.0f;
    float gravity_scale = 1.0f;
    float mass = 1.0f;
    float restitution = 0.0f;
    float friction = 0.0f;
    std::uint32_t layer = 1u;
    std::uint32_t mask = 0xFFFFFFFFu;
    bool has_rigidbody = false;
    bool dynamic = false;
    bool has_collider = false;
    bool is_trigger = false;
    bool grounded = false;
};

bool aabb_overlaps(const PhysicsBody2D& a, const PhysicsBody2D& b);
bool collision_filter_allows(const PhysicsBody2D& a, const PhysicsBody2D& b);
std::optional<RaycastHit2D> raycast_2d(
    const std::vector<PhysicsBody2D>& bodies,
    float origin_x, float origin_y,
    float direction_x, float direction_y,
    float maximum_distance,
    std::uint32_t layer_mask = 0xFFFFFFFFu);

// Axis-separated 2D solver with static and dynamic AABB contacts.
// Trigger bodies participate in overlap queries but never block movement.
void step_physics_2d(std::vector<PhysicsBody2D>& bodies, float gravity, float delta_time);

} // namespace indivolp
