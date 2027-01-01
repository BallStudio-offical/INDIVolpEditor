#include "renderer3d.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace indivolp::render3d {
namespace {

constexpr float kPi = 3.14159265358979323846f;

Vec3 add(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 sub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 mul(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 cross(Vec3 a, Vec3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
float length(Vec3 v) { return std::sqrt(dot(v, v)); }
Vec3 normalize(Vec3 v, Vec3 fallback = {0.0f, 0.0f, 1.0f}) {
    const float len = length(v);
    return len > 1.0e-8f ? mul(v, 1.0f / len) : fallback;
}

Vec3 rotate_euler(Vec3 v, Vec3 degrees) {
    const float rx = degrees.x * kPi / 180.0f;
    const float ry = degrees.y * kPi / 180.0f;
    const float rz = degrees.z * kPi / 180.0f;
    const float cx = std::cos(rx), sx = std::sin(rx);
    const float cy = std::cos(ry), sy = std::sin(ry);
    const float cz = std::cos(rz), sz = std::sin(rz);
    const Vec3 x_rot{v.x, v.y * cx - v.z * sx, v.y * sx + v.z * cx};
    const Vec3 y_rot{x_rot.x * cy + x_rot.z * sy, x_rot.y, -x_rot.x * sy + x_rot.z * cy};
    return {y_rot.x * cz - y_rot.y * sz, y_rot.x * sz + y_rot.y * cz, y_rot.z};
}

std::uint32_t pack(Color color) {
    return (static_cast<std::uint32_t>(color.a) << 24) |
           (static_cast<std::uint32_t>(color.r) << 16) |
           (static_cast<std::uint32_t>(color.g) << 8) |
           static_cast<std::uint32_t>(color.b);
}

struct Projected {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float inverse_z = 0.0f;
};

struct CameraBasis {
    Vec3 right;
    Vec3 up;
    Vec3 forward;
};

CameraBasis make_basis(const Camera& camera) {
    const Vec3 forward = normalize(sub(camera.target, camera.position));
    Vec3 right = normalize(cross({0.0f, 1.0f, 0.0f}, forward), {1.0f, 0.0f, 0.0f});
    if (std::abs(dot(right, forward)) > 0.999f)
        right = normalize(cross({0.0f, 0.0f, 1.0f}, forward), {1.0f, 0.0f, 0.0f});
    const Vec3 up = normalize(cross(forward, right), {0.0f, 1.0f, 0.0f});
    return {right, up, forward};
}

Projected project(Vec3 point, const Camera& camera, const CameraBasis& basis,
                 int width, int height, float focal_length) {
    const Vec3 relative = sub(point, camera.position);
    const float z = dot(relative, basis.forward);
    const float x = dot(relative, basis.right);
    const float y = dot(relative, basis.up);
    const float inverse_z = 1.0f / z;
    return {
        static_cast<float>(width) * 0.5f + x * focal_length * inverse_z,
        static_cast<float>(height) * 0.5f - y * focal_length * inverse_z,
        z,
        inverse_z
    };
}

float edge(const Projected& a, const Projected& b, float x, float y) {
    return (x - a.x) * (b.y - a.y) - (y - a.y) * (b.x - a.x);
}

std::uint8_t shade_channel(std::uint8_t channel, float illumination) {
    return static_cast<std::uint8_t>(std::clamp(
        std::lround(static_cast<float>(channel) * illumination), 0L, 255L));
}

void rasterize_triangle(Framebuffer& target, Projected a, Projected b, Projected c,
                        Color color, float near_plane, float far_plane) {
    const float area = edge(a, b, c.x, c.y);
    if (std::abs(area) < 1.0e-7f) return;

    const float min_x_f = std::min({a.x, b.x, c.x});
    const float max_x_f = std::max({a.x, b.x, c.x});
    const float min_y_f = std::min({a.y, b.y, c.y});
    const float max_y_f = std::max({a.y, b.y, c.y});
    if (max_x_f < 0.0f || max_y_f < 0.0f ||
        min_x_f >= static_cast<float>(target.width) ||
        min_y_f >= static_cast<float>(target.height)) return;

    const int min_x = std::max(0, static_cast<int>(std::floor(min_x_f)));
    const int max_x = std::min(target.width - 1, static_cast<int>(std::ceil(max_x_f)));
    const int min_y = std::max(0, static_cast<int>(std::floor(min_y_f)));
    const int max_y = std::min(target.height - 1, static_cast<int>(std::ceil(max_y_f)));
    const bool positive_area = area > 0.0f;
    const std::uint32_t packed = pack(color);

    for (int y = min_y; y <= max_y; ++y) {
        for (int x = min_x; x <= max_x; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            const float py = static_cast<float>(y) + 0.5f;
            const float wa_raw = edge(b, c, px, py);
            const float wb_raw = edge(c, a, px, py);
            const float wc_raw = edge(a, b, px, py);
            if (positive_area) {
                if (wa_raw < 0.0f || wb_raw < 0.0f || wc_raw < 0.0f) continue;
            } else if (wa_raw > 0.0f || wb_raw > 0.0f || wc_raw > 0.0f) continue;

            const float wa = wa_raw / area;
            const float wb = wb_raw / area;
            const float wc = wc_raw / area;
            const float inverse_z = wa * a.inverse_z + wb * b.inverse_z + wc * c.inverse_z;
            if (inverse_z <= 0.0f) continue;
            const float z = 1.0f / inverse_z;
            if (z < near_plane || z > far_plane) continue;
            const std::size_t index = static_cast<std::size_t>(y) *
                                      static_cast<std::size_t>(target.width) +
                                      static_cast<std::size_t>(x);
            if (z >= target.depth[index]) continue;
            target.depth[index] = z;
            target.pixels[index] = packed;
        }
    }
}

} // namespace

void Framebuffer::resize(int new_width, int new_height) {
    if (new_width <= 0 || new_height <= 0)
        throw std::runtime_error("3D framebuffer dimensions must be positive");
    const std::uint64_t pixel_count = static_cast<std::uint64_t>(new_width) *
                                      static_cast<std::uint64_t>(new_height);
    if (pixel_count > 8u * 1024u * 1024u)
        throw std::runtime_error("3D framebuffer exceeds the 8,388,608 pixel safety limit");
    width = new_width;
    height = new_height;
    pixels.resize(static_cast<std::size_t>(pixel_count));
    depth.resize(static_cast<std::size_t>(pixel_count));
}

void Framebuffer::clear(Color color) {
    std::fill(pixels.begin(), pixels.end(), pack(color));
    std::fill(depth.begin(), depth.end(), std::numeric_limits<float>::infinity());
}

Mesh make_cube() {
    Mesh mesh;
    mesh.vertices = {
        {-0.5f,-0.5f,-0.5f}, {0.5f,-0.5f,-0.5f},
        {0.5f,0.5f,-0.5f}, {-0.5f,0.5f,-0.5f},
        {-0.5f,-0.5f,0.5f}, {0.5f,-0.5f,0.5f},
        {0.5f,0.5f,0.5f}, {-0.5f,0.5f,0.5f}
    };
    mesh.indices = {
        0,2,1, 0,3,2, 4,5,6, 4,6,7,
        0,4,7, 0,7,3, 1,2,6, 1,6,5,
        0,1,5, 0,5,4, 3,7,6, 3,6,2
    };
    return mesh;
}

Mesh make_plane() {
    Mesh mesh;
    mesh.vertices = {
        {-0.5f,0.0f,-0.5f}, {0.5f,0.0f,-0.5f},
        {0.5f,0.0f,0.5f}, {-0.5f,0.0f,0.5f}
    };
    mesh.indices = {0,2,1, 0,3,2};
    return mesh;
}

Mesh make_uv_sphere(int segments, int rings) {
    segments = std::clamp(segments, 3, 128);
    rings = std::clamp(rings, 2, 128);
    Mesh mesh;
    for (int ring = 0; ring <= rings; ++ring) {
        const float theta = kPi * static_cast<float>(ring) / static_cast<float>(rings);
        for (int segment = 0; segment <= segments; ++segment) {
            const float phi = 2.0f * kPi * static_cast<float>(segment) /
                              static_cast<float>(segments);
            mesh.vertices.push_back({
                std::sin(theta) * std::cos(phi),
                std::cos(theta),
                std::sin(theta) * std::sin(phi)
            });
        }
    }

    const int stride = segments + 1;
    for (int ring = 0; ring < rings; ++ring) {
        for (int segment = 0; segment < segments; ++segment) {
            const std::uint32_t a = static_cast<std::uint32_t>(ring * stride + segment);
            const std::uint32_t b = a + static_cast<std::uint32_t>(stride);
            mesh.indices.insert(mesh.indices.end(), {a, b, a + 1u, a + 1u, b, b + 1u});
        }
    }
    // Ensure every generated triangle faces away from the sphere center.
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const Vec3 a = mesh.vertices[mesh.indices[i]];
        const Vec3 b = mesh.vertices[mesh.indices[i + 1]];
        const Vec3 c = mesh.vertices[mesh.indices[i + 2]];
        const Vec3 normal = cross(sub(b, a), sub(c, a));
        if (dot(normal, add(add(a, b), c)) < 0.0f)
            std::swap(mesh.indices[i + 1], mesh.indices[i + 2]);
    }
    return mesh;
}

void render(const Scene& scene, Framebuffer& target, Color clear_color) {
    if (target.width <= 0 || target.height <= 0)
        throw std::runtime_error("3D framebuffer must be resized before rendering");
    target.clear(clear_color);

    const float fov = std::clamp(scene.camera.fov_degrees, 10.0f, 150.0f);
    const float near_plane = std::clamp(scene.camera.near_plane, 0.001f, 100.0f);
    const float far_plane = std::max(scene.camera.far_plane, near_plane + 0.01f);
    const float focal_length = static_cast<float>(target.height) /
                               (2.0f * std::tan(fov * kPi / 360.0f));
    const CameraBasis basis = make_basis(scene.camera);
    const Vec3 light_direction = normalize({-0.42f, 0.82f, -0.38f});

    for (const auto& instance : scene.instances) {
        if (!instance.visible || instance.mesh.vertices.empty() ||
            instance.mesh.indices.size() < 3) continue;
        if (instance.mesh.indices.size() % 3 != 0)
            throw std::runtime_error("3D mesh index count must be divisible by 3");

        std::vector<Vec3> world_vertices;
        std::vector<Projected> projected_vertices;
        world_vertices.reserve(instance.mesh.vertices.size());
        projected_vertices.reserve(instance.mesh.vertices.size());

        for (const Vec3 local : instance.mesh.vertices) {
            const Vec3 scaled{local.x * instance.transform.scale.x,
                              local.y * instance.transform.scale.y,
                              local.z * instance.transform.scale.z};
            const Vec3 world = add(rotate_euler(scaled, instance.transform.rotation_degrees),
                                   instance.transform.position);
            world_vertices.push_back(world);
            projected_vertices.push_back(project(world, scene.camera, basis,
                                                   target.width, target.height, focal_length));
        }

        for (std::size_t i = 0; i < instance.mesh.indices.size(); i += 3) {
            const std::uint32_t ia = instance.mesh.indices[i];
            const std::uint32_t ib = instance.mesh.indices[i + 1];
            const std::uint32_t ic = instance.mesh.indices[i + 2];
            if (ia >= world_vertices.size() || ib >= world_vertices.size() ||
                ic >= world_vertices.size())
                throw std::runtime_error("3D mesh index references a missing vertex");

            const Projected a = projected_vertices[ia];
            const Projected b = projected_vertices[ib];
            const Projected c = projected_vertices[ic];
            if (a.z < near_plane || b.z < near_plane || c.z < near_plane ||
                a.z > far_plane || b.z > far_plane || c.z > far_plane) continue;

            const Vec3 normal = normalize(cross(sub(world_vertices[ib], world_vertices[ia]),
                                                sub(world_vertices[ic], world_vertices[ia])));
            const float diffuse = std::max(0.0f, dot(normal, light_direction));
            const float illumination = std::clamp(instance.material.ambient +
                instance.material.diffuse * diffuse, 0.0f, 1.0f);
            Color lit = instance.material.color;
            lit.r = shade_channel(lit.r, illumination);
            lit.g = shade_channel(lit.g, illumination);
            lit.b = shade_channel(lit.b, illumination);
            rasterize_triangle(target, a, b, c, lit, near_plane, far_plane);
        }
    }
}

} // namespace indivolp::render3d
