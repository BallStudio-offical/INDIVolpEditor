#pragma once

#include <cstddef>
#include <vector>

namespace indivolp {

struct TilemapSolidRect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;
};

// Merge row-major tile IDs into larger axis-aligned solid rectangles.
// Empty/non-solid tile IDs are ignored. max_rectangles protects against
// pathological maps that would create excessive physics bodies.
std::vector<TilemapSolidRect> build_tilemap_solid_rects(
    int map_width,
    int map_height,
    const std::vector<int>& cells,
    const std::vector<int>& solid_tile_ids,
    std::size_t max_rectangles = 65536);

} // namespace indivolp
