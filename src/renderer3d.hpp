#pragma once

#include <cstdint>
#include <vector>

namespace indivolp::render3d {

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct Color {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;
};

struct Camera {
    Vec3 position{0.0f, 0.0f, -6.0f};
    Vec3 target{0.0f, 0.0f, 0.0f};
    float fov_degrees = 70.0f;
    float near_plane = 0.05f;
    float far_plane = 1000.0f;
};

struct Transform {
    Vec3 position{};
    Vec3 rotation_degrees{};
    Vec3 scale{1.0f, 1.0f, 1.0f};
};

struct Mesh {
    std::vector<Vec3> vertices;
    std::vector<std::uint32_t> indices;
};

struct Material {
    Color color{210, 220, 240, 255};
    float ambient = 0.28f;
    float diffuse = 0.72f;
};

struct Instance {
    Mesh mesh;
    Transform transform;
    Material material;
    bool visible = true;
};

struct Scene {
    Camera camera;
    std::vector<Instance> instances;
};

struct Framebuffer {
    int width = 0;
    int height = 0;
    std::vector<std::uint32_t> pixels;
    std::vector<float> depth;

    void resize(int new_width, int new_height);
    void clear(Color color);
};

Mesh make_cube();
Mesh make_plane();
Mesh make_uv_sphere(int segments = 20, int rings = 12);

// Pixels are packed as 0xAARRGGBB, suitable for SDL_PIXELFORMAT_ARGB8888.
void render(const Scene& scene, Framebuffer& target, Color clear_color);

} // namespace indivolp::render3d
