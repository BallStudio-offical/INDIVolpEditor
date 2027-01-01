#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace indivolp::render3d {

struct Vec2 { float x = 0.0f; float y = 0.0f; };
struct Vec3 { float x = 0.0f; float y = 0.0f; float z = 0.0f; };

struct Color {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;
};

struct Texture2D {
    int width = 0;
    int height = 0;
    std::vector<Color> pixels;
    bool repeat = true;
    bool bilinear = false;
    bool valid() const {
        return width > 0 && height > 0 &&
            pixels.size() == static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    }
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
    // Optional per-vertex attributes. When present, each array matches vertices.size().
    std::vector<Vec2> uvs;
    std::vector<Vec3> normals;
};

struct Material {
    Color color{210, 220, 240, 255};
    float ambient = 0.22f;
    float diffuse = 0.78f;
    float specular = 0.0f;
    float shininess = 32.0f;
    std::shared_ptr<const Texture2D> texture;
};

struct Instance {
    std::string id;
    std::string name;
    Mesh mesh;
    Transform transform;
    Material material;
    bool visible = true;
};

enum class LightType { Directional, Point };

struct Light {
    LightType type = LightType::Directional;
    Vec3 position{0.0f, 4.0f, 0.0f};
    // Direction is the direction in which light rays travel.
    Vec3 direction{-0.4f, -1.0f, 0.3f};
    Color color{255, 255, 255, 255};
    float intensity = 1.0f;
    float range = 12.0f;
};

struct Scene {
    Camera camera;
    Vec3 gravity{0.0f, -9.81f, 0.0f};
    std::vector<Instance> instances;
    std::vector<Light> lights;
    float ambient_light = 0.18f;
    bool backface_culling = false;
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
Mesh load_obj(const std::filesystem::path& path);

// Pixels are packed as 0xAARRGGBB, suitable for SDL_PIXELFORMAT_ARGB8888.
void render(const Scene& scene, Framebuffer& target, Color clear_color);

} // namespace indivolp::render3d
