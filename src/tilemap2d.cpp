#include "tilemap2d.hpp"

#include <map>
#include <set>
#include <stdexcept>
#include <utility>

namespace indivolp {

std::vector<TilemapSolidRect> build_tilemap_solid_rects(
    int map_width,
    int map_height,
    const std::vector<int>& cells,
    const std::vector<int>& solid_tile_ids,
    std::size_t max_rectangles) {

    if (map_width <= 0 || map_height <= 0)
        throw std::runtime_error("Tilemap dimensions must be positive");

    const std::size_t expected =
        static_cast<std::size_t>(map_width) * static_cast<std::size_t>(map_height);
    if (cells.size() != expected)
        throw std::runtime_error("Tilemap cell count does not match map dimensions");

    std::set<int> solid_ids;
    for (const int id : solid_tile_ids) {
        if (id < 0) throw std::runtime_error("Solid tile IDs must be zero or greater");
        solid_ids.insert(id);
    }
    if (solid_ids.empty()) return {};

    using Run = std::pair<int, int>; // [first column, end column)
    std::map<Run, std::size_t> active_runs;
    std::map<Run, std::size_t> next_runs;
    std::vector<TilemapSolidRect> rectangles;

    for (int row = 0; row < map_height; ++row) {
        next_runs.clear();
        int column = 0;
        while (column < map_width) {
            const auto is_solid = [&](int x) {
                const auto index = static_cast<std::size_t>(row) *
                                   static_cast<std::size_t>(map_width) +
                                   static_cast<std::size_t>(x);
                return solid_ids.contains(cells[index]);
            };

            while (column < map_width && !is_solid(column)) ++column;
            if (column >= map_width) break;

            const int start = column;
            while (column < map_width && is_solid(column)) ++column;
            const Run run{start, column};

            const auto previous = active_runs.find(run);
            if (previous != active_runs.end()) {
                const std::size_t index = previous->second;
                ++rectangles[index].height;
                next_runs.emplace(run, index);
            } else {
                if (rectangles.size() >= max_rectangles)
                    throw std::runtime_error("TilemapCollider2D exceeds the solid rectangle limit");
                const std::size_t index = rectangles.size();
                rectangles.push_back({start, row, column - start, 1});
                next_runs.emplace(run, index);
            }
        }
        active_runs.swap(next_runs);
    }

    return rectangles;
}

} // namespace indivolp
