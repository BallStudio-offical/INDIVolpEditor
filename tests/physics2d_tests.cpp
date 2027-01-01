#include "physics2d.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

using indivolp::PhysicsBody2D;

static PhysicsBody2D static_box(float x, float y, float width, float height) {
    PhysicsBody2D body;
    body.x = x; body.y = y; body.width = width; body.height = height;
    body.has_collider = true;
    return body;
}

static PhysicsBody2D dynamic_box(float x, float y, float width, float height) {
    PhysicsBody2D body = static_box(x, y, width, height);
    body.has_rigidbody = true;
    body.dynamic = true;
    return body;
}

static void test_landing() {
    auto player = dynamic_box(0, 0, 10, 10);
    player.velocity_y = 100;
    auto floor = static_box(-100, 20, 200, 10);
    std::vector<PhysicsBody2D> bodies{player, floor};
    indivolp::step_physics_2d(bodies, 100, 0.1f);
    assert(std::abs(bodies[0].y - 10.0f) < 0.001f);
    assert(bodies[0].grounded);
    assert(std::abs(bodies[0].velocity_y) < 0.001f);
}

static void test_side_wall() {
    auto player = dynamic_box(0, 0, 10, 10);
    player.velocity_x = 100;
    auto wall = static_box(20, -20, 10, 60);
    std::vector<PhysicsBody2D> bodies{player, wall};
    indivolp::step_physics_2d(bodies, 0, 0.2f);
    assert(std::abs(bodies[0].x - 10.0f) < 0.001f);
    assert(std::abs(bodies[0].velocity_x) < 0.001f);
}

static void test_ceiling() {
    auto player = dynamic_box(0, 20, 10, 10);
    player.velocity_y = -100;
    auto ceiling = static_box(-20, 0, 50, 5);
    std::vector<PhysicsBody2D> bodies{player, ceiling};
    indivolp::step_physics_2d(bodies, 0, 0.2f);
    assert(std::abs(bodies[0].y - 5.0f) < 0.001f);
    assert(std::abs(bodies[0].velocity_y) < 0.001f);
    assert(!bodies[0].grounded);
}

static void test_restitution_and_friction() {
    auto ball = dynamic_box(0, 0, 10, 10);
    ball.velocity_x = 100;
    ball.velocity_y = 100;
    ball.restitution = 1.0f;
    auto floor = static_box(-20, 20, 50, 10);
    floor.friction = 0.5f;
    std::vector<PhysicsBody2D> bodies{ball, floor};
    indivolp::step_physics_2d(bodies, 100, 0.1f);
    assert(bodies[0].grounded);
    assert(bodies[0].velocity_y < 0.0f);
    assert(std::abs(bodies[0].velocity_x - 50.0f) < 0.01f);
}

static void test_collision_layers_and_masks() {
    auto a = dynamic_box(0, 0, 10, 10);
    auto b = static_box(5, 5, 10, 10);
    a.layer = 1u; a.mask = 2u;
    b.layer = 4u; b.mask = 1u;
    assert(!indivolp::collision_filter_allows(a, b));
    b.layer = 2u;
    assert(indivolp::collision_filter_allows(a, b));
    b.mask = 8u;
    assert(!indivolp::collision_filter_allows(a, b));
}

static void test_trigger_does_not_block() {
    auto player = dynamic_box(0, 0, 10, 10);
    player.velocity_y = 100;
    auto trigger = static_box(-20, 20, 50, 10);
    trigger.is_trigger = true;
    std::vector<PhysicsBody2D> bodies{player, trigger};
    indivolp::step_physics_2d(bodies, 0, 0.15f);
    assert(bodies[0].y > 10.0f);
    assert(!bodies[0].grounded);
    assert(indivolp::aabb_overlaps(bodies[0], bodies[1]));
}

static void test_dynamic_bodies_exchange_momentum() {
    auto first = dynamic_box(0, 0, 10, 10);
    first.velocity_x = 10.0f;
    first.mass = 1.0f;
    auto second = dynamic_box(8, 0, 10, 10);
    second.velocity_x = 0.0f;
    second.mass = 1.0f;

    std::vector<PhysicsBody2D> bodies{first, second};
    indivolp::step_physics_2d(bodies, 0.0f, 0.1f);

    assert(!indivolp::aabb_overlaps(bodies[0], bodies[1]));
    assert(std::abs(bodies[0].velocity_x - 5.0f) < 0.01f);
    assert(std::abs(bodies[1].velocity_x - 5.0f) < 0.01f);
}

static void test_dynamic_collision_respects_mass() {
    auto light = dynamic_box(0, 0, 10, 10);
    light.velocity_x = 10.0f;
    light.mass = 1.0f;
    light.restitution = 1.0f;
    auto heavy = dynamic_box(8, 0, 10, 10);
    heavy.velocity_x = 0.0f;
    heavy.mass = 3.0f;
    heavy.restitution = 1.0f;

    std::vector<PhysicsBody2D> bodies{light, heavy};
    indivolp::step_physics_2d(bodies, 0.0f, 0.1f);

    assert(!indivolp::aabb_overlaps(bodies[0], bodies[1]));
    assert(std::abs(bodies[0].velocity_x + 5.0f) < 0.02f);
    assert(std::abs(bodies[1].velocity_x - 5.0f) < 0.02f);
}

static void test_raycast_returns_nearest_hit_and_surface_normal() {
    auto first = static_box(10.0f, 0.0f, 4.0f, 10.0f);
    first.id = "near_wall";
    first.layer = 1u;
    auto second = static_box(20.0f, 0.0f, 4.0f, 10.0f);
    second.id = "far_wall";
    second.layer = 2u;

    const std::vector<PhysicsBody2D> bodies{first, second};
    const auto hit = indivolp::raycast_2d(bodies, 0, 5, 1, 0, 100);
    assert(hit.has_value());
    assert(hit->id == "near_wall");
    assert(std::abs(hit->distance - 10.0f) < 0.001f);
    assert(std::abs(hit->point_x - 10.0f) < 0.001f);
    assert(std::abs(hit->point_y - 5.0f) < 0.001f);
    assert(hit->normal_x == -1.0f);
    assert(hit->normal_y == 0.0f);

    const auto masked = indivolp::raycast_2d(bodies, 0, 5, 1, 0, 100, 2u);
    assert(masked.has_value());
    assert(masked->id == "far_wall");
    assert(std::abs(masked->distance - 20.0f) < 0.001f);
}

static void test_raycast_miss_and_origin_inside() {
    auto box = static_box(10, 10, 10, 10);
    box.id = "target";
    const std::vector<PhysicsBody2D> bodies{box};

    assert(!indivolp::raycast_2d(bodies, 0, 0, 1, 0, 5).has_value());
    assert(!indivolp::raycast_2d(bodies, 0, 0, 0, 0, 50).has_value());

    const auto inside = indivolp::raycast_2d(bodies, 12, 12, 1, 0, 50);
    assert(inside.has_value());
    assert(inside->id == "target");
    assert(inside->distance == 0.0f);
}

static void test_objects_without_rigidbody_do_not_move() {
    auto decoration = static_box(10, 10, 20, 20);
    const auto original_x = decoration.x;
    const auto original_y = decoration.y;
    std::vector<PhysicsBody2D> bodies{decoration};
    indivolp::step_physics_2d(bodies, 980, 1.0f);
    assert(bodies[0].x == original_x);
    assert(bodies[0].y == original_y);
}

int main() {
    test_landing();
    test_side_wall();
    test_ceiling();
    test_restitution_and_friction();
    test_collision_layers_and_masks();
    test_trigger_does_not_block();
    test_dynamic_bodies_exchange_momentum();
    test_dynamic_collision_respects_mass();
    test_raycast_returns_nearest_hit_and_surface_normal();
    test_raycast_miss_and_origin_inside();
    test_objects_without_rigidbody_do_not_move();
    std::cout << "Physics2D tests passed\n";
    return 0;
}
