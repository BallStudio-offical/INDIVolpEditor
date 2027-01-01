#include "tilemap2d.hpp"
#include "physics2d.hpp"

#include <cassert>
#include <iostream>
#include <stdexcept>
#include <vector>

int main() {
    // Two neighbouring rows with identical runs should merge vertically.
    // The third row changes the left run, while the right run stays intact.
    const std::vector<int> cells{
        1, 1, -1, 2, 2,
        1, 1, -1, 2, 2,
        1, -1, -1, 2, 2
    };
    const auto rectangles = indivolp::build_tilemap_solid_rects(
        5, 3, cells, {1, 2});

    assert(rectangles.size() == 3);
    assert(rectangles[0].x == 0 && rectangles[0].y == 0);
    assert(rectangles[0].width == 2 && rectangles[0].height == 2);
    assert(rectangles[1].x == 3 && rectangles[1].y == 0);
    assert(rectangles[1].width == 2 && rectangles[1].height == 3);
    assert(rectangles[2].x == 0 && rectangles[2].y == 2);
    assert(rectangles[2].width == 1 && rectangles[2].height == 1);

    const auto none = indivolp::build_tilemap_solid_rects(
        2, 2, {-1, 0, 0, -1}, {9});
    assert(none.empty());

    bool bad_size = false;
    try {
        (void)indivolp::build_tilemap_solid_rects(2, 2, {1, 2, 3}, {1});
    } catch (const std::runtime_error&) {
        bad_size = true;
    }
    assert(bad_size);

    bool bad_limit = false;
    try {
        (void)indivolp::build_tilemap_solid_rects(2, 2, {1, -1, -1, 1}, {1}, 1);
    } catch (const std::runtime_error&) {
        bad_limit = true;
    }
    assert(bad_limit);

    // Feed the merged tile rectangles into the same solver used by the runtime.
    const std::vector<int> floor_cells{
        -1, -1, -1,
        1, 1, -1
    };
    const auto floor_rects = indivolp::build_tilemap_solid_rects(
        3, 2, floor_cells, {1});
    assert(floor_rects.size() == 1);

    indivolp::PhysicsBody2D player;
    player.x = 8.0f; player.y = 0.0f;
    player.width = 8.0f; player.height = 8.0f;
    player.velocity_y = 40.0f;
    player.has_rigidbody = true;
    player.dynamic = true;
    player.has_collider = true;

    indivolp::PhysicsBody2D tile_floor;
    tile_floor.x = static_cast<float>(floor_rects[0].x * 16);
    tile_floor.y = static_cast<float>(floor_rects[0].y * 16);
    tile_floor.width = static_cast<float>(floor_rects[0].width * 16);
    tile_floor.height = static_cast<float>(floor_rects[0].height * 16);
    tile_floor.has_collider = true;

    std::vector<indivolp::PhysicsBody2D> physics{player, tile_floor};
    indivolp::step_physics_2d(physics, 0.0f, 0.25f);
    assert(physics[0].grounded);
    assert(physics[0].y == 8.0f);

    std::cout << "Tilemap2D geometry tests passed\n";
    return 0;
}
