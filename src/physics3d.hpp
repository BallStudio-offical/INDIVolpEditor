#pragma once

#include "renderer3d.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace indivolp::physics3d {

using render3d::Vec3;

enum class ColliderShape { Box, Sphere };

struct Body {
    std::size_t instance_index = 0;
    ColliderShape shape = ColliderShape::Box;
    Vec3 position{};
    Vec3 offset{};
    Vec3 velocity{};
    Vec3 half_extents{0.5f, 0.5f, 0.5f};
    float radius = 0.5f;
    float mass = 1.0f;
    float gravity_scale = 1.0f;
    float restitution = 0.0f;
    float friction = 0.5f;
    bool dynamic = false;
    bool trigger = false;
    bool enabled = true;
    std::uint32_t layer = 1u;
    std::uint32_t mask = 0xFFFFFFFFu;
};

struct Contact {
    std::size_t first = 0;
    std::size_t second = 0;
    Vec3 normal{}; // points from first body toward second body
    float penetration = 0.0f;
    bool trigger = false;
};

bool collision_filter_allows(const Body& a, const Body& b);
bool overlaps(const Body& a, const Body& b);
std::vector<Contact> detect_contacts(const std::vector<Body>& bodies);
void step(std::vector<Body>& bodies, Vec3 gravity, float delta_time,
          int solver_iterations = 5);

} // namespace indivolp::physics3d
