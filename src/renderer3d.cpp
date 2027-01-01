#include "renderer3d.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace indivolp::render3d {
namespace {

constexpr float kPi = 3.14159265358979323846f;

Vec3 add(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 sub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 mul(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
Vec3 hadamard(Vec3 a, Vec3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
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

Color unpack(std::uint32_t value) {
    return {
        static_cast<std::uint8_t>((value >> 16) & 0xFFu),
        static_cast<std::uint8_t>((value >> 8) & 0xFFu),
        static_cast<std::uint8_t>(value & 0xFFu),
        static_cast<std::uint8_t>((value >> 24) & 0xFFu)
    };
}

std::uint8_t channel(float value) {
    return static_cast<std::uint8_t>(std::clamp(std::lround(value), 0L, 255L));
}

struct CameraBasis { Vec3 right; Vec3 up; Vec3 forward; };

CameraBasis make_basis(const Camera& camera) {
    const Vec3 forward = normalize(sub(camera.target, camera.position));
    Vec3 right = normalize(cross({0.0f, 1.0f, 0.0f}, forward), {1.0f, 0.0f, 0.0f});
    if (std::abs(dot(right, forward)) > 0.999f)
        right = normalize(cross({0.0f, 0.0f, 1.0f}, forward), {1.0f, 0.0f, 0.0f});
    const Vec3 up = normalize(cross(forward, right), {0.0f, 1.0f, 0.0f});
    return {right, up, forward};
}

struct Projected {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float inverse_z = 0.0f;
    float u = 0.0f;
    float v = 0.0f;
    Vec3 world{};
    Vec3 normal{};
};

struct ClipVertex {
    Vec3 world{};
    Vec3 normal{};
    Vec2 uv{};
};

float view_depth(Vec3 point, const Camera& camera, const CameraBasis& basis) {
    return dot(sub(point, camera.position), basis.forward);
}

Projected project(const ClipVertex& vertex, const Camera& camera, const CameraBasis& basis,
                  int width, int height, float focal_length) {
    const Vec3 relative = sub(vertex.world, camera.position);
    const float z = dot(relative, basis.forward);
    const float x = dot(relative, basis.right);
    const float y = dot(relative, basis.up);
    const float inverse_z = 1.0f / z;
    return {
        static_cast<float>(width) * 0.5f + x * focal_length * inverse_z,
        static_cast<float>(height) * 0.5f - y * focal_length * inverse_z,
        z, inverse_z, vertex.uv.x, vertex.uv.y, vertex.world, vertex.normal
    };
}

ClipVertex interpolate(const ClipVertex& a, const ClipVertex& b, float t) {
    return {
        add(a.world, mul(sub(b.world, a.world), t)),
        normalize(add(a.normal, mul(sub(b.normal, a.normal), t)), a.normal),
        {a.uv.x + (b.uv.x - a.uv.x) * t, a.uv.y + (b.uv.y - a.uv.y) * t}
    };
}

std::vector<ClipVertex> clip_polygon(const std::vector<ClipVertex>& input,
                                    const Camera& camera, const CameraBasis& basis,
                                    float plane, bool keep_greater) {
    std::vector<ClipVertex> output;
    if (input.empty()) return output;
    output.reserve(input.size() + 1);
    ClipVertex previous = input.back();
    float previous_depth = view_depth(previous.world, camera, basis);
    float previous_distance = keep_greater ? previous_depth - plane : plane - previous_depth;
    bool previous_inside = previous_distance >= 0.0f;

    for (const ClipVertex& current : input) {
        const float current_depth = view_depth(current.world, camera, basis);
        const float current_distance = keep_greater ? current_depth - plane : plane - current_depth;
        const bool current_inside = current_distance >= 0.0f;
        if (current_inside != previous_inside) {
            const float denominator = previous_distance - current_distance;
            if (std::abs(denominator) > 1.0e-8f) {
                const float t = std::clamp(previous_distance / denominator, 0.0f, 1.0f);
                output.push_back(interpolate(previous, current, t));
            }
        }
        if (current_inside) output.push_back(current);
        previous = current;
        previous_depth = current_depth;
        previous_distance = current_distance;
        previous_inside = current_inside;
    }
    return output;
}

float edge(const Projected& a, const Projected& b, float x, float y) {
    return (x - a.x) * (b.y - a.y) - (y - a.y) * (b.x - a.x);
}

Color sample_texture(const Texture2D& texture, float u, float v) {
    if (!texture.valid()) return {255, 255, 255, 255};
    auto wrap = [&](float value) {
        if (texture.repeat) {
            value -= std::floor(value);
            return value;
        }
        return std::clamp(value, 0.0f, 1.0f);
    };
    u = wrap(u);
    // OBJ UVs have their origin at the lower-left; image memory starts at the top-left.
    v = 1.0f - wrap(v);
    const float x = u * static_cast<float>(std::max(0, texture.width - 1));
    const float y = v * static_cast<float>(std::max(0, texture.height - 1));
    if (!texture.bilinear) {
        const int ix = std::clamp(static_cast<int>(std::lround(x)), 0, texture.width - 1);
        const int iy = std::clamp(static_cast<int>(std::lround(y)), 0, texture.height - 1);
        return texture.pixels[static_cast<std::size_t>(iy) * texture.width + ix];
    }

    const int x0 = std::clamp(static_cast<int>(std::floor(x)), 0, texture.width - 1);
    const int y0 = std::clamp(static_cast<int>(std::floor(y)), 0, texture.height - 1);
    const int x1 = std::min(x0 + 1, texture.width - 1);
    const int y1 = std::min(y0 + 1, texture.height - 1);
    const float tx = x - static_cast<float>(x0);
    const float ty = y - static_cast<float>(y0);
    const Color c00 = texture.pixels[static_cast<std::size_t>(y0) * texture.width + x0];
    const Color c10 = texture.pixels[static_cast<std::size_t>(y0) * texture.width + x1];
    const Color c01 = texture.pixels[static_cast<std::size_t>(y1) * texture.width + x0];
    const Color c11 = texture.pixels[static_cast<std::size_t>(y1) * texture.width + x1];
    auto blend = [&](std::uint8_t a, std::uint8_t b, std::uint8_t c, std::uint8_t d) {
        const float top = static_cast<float>(a) * (1.0f - tx) + static_cast<float>(b) * tx;
        const float bottom = static_cast<float>(c) * (1.0f - tx) + static_cast<float>(d) * tx;
        return channel(top * (1.0f - ty) + bottom * ty);
    };
    return {
        blend(c00.r,c10.r,c01.r,c11.r),
        blend(c00.g,c10.g,c01.g,c11.g),
        blend(c00.b,c10.b,c01.b,c11.b),
        blend(c00.a,c10.a,c01.a,c11.a)
    };
}

float light_channel(std::uint8_t value) { return static_cast<float>(value) / 255.0f; }

Color shade_pixel(const Scene& scene, const Material& material, Color texel,
                  Vec3 world, Vec3 normal) {
    normal = normalize(normal);
    const Vec3 view_direction = normalize(sub(scene.camera.position, world));
    float red = scene.ambient_light * material.ambient;
    float green = red;
    float blue = red;

    auto accumulate_light = [&](const Light& light) {
        if (light.intensity <= 0.0f) return;
        Vec3 to_light{};
        float attenuation = 1.0f;
        if (light.type == LightType::Directional) {
            to_light = normalize(mul(light.direction, -1.0f));
        } else {
            const Vec3 delta = sub(light.position, world);
            const float distance = length(delta);
            if (distance <= 1.0e-5f || distance >= light.range || light.range <= 0.0f) return;
            to_light = mul(delta, 1.0f / distance);
            const float falloff = distance / light.range;
            attenuation = (1.0f - falloff * falloff);
            attenuation *= attenuation;
        }
        const float diffuse = std::max(0.0f, dot(normal, to_light)) *
                              material.diffuse * light.intensity * attenuation;
        const Vec3 half_vector = normalize(add(to_light, view_direction));
        const float specular = material.specular > 0.0f
            ? std::pow(std::max(0.0f, dot(normal, half_vector)),
                       std::clamp(material.shininess, 1.0f, 256.0f)) *
              material.specular * light.intensity * attenuation
            : 0.0f;
        const float lr = light_channel(light.color.r);
        const float lg = light_channel(light.color.g);
        const float lb = light_channel(light.color.b);
        red += (diffuse + specular) * lr;
        green += (diffuse + specular) * lg;
        blue += (diffuse + specular) * lb;
    };

    if (scene.lights.empty()) {
        const Light fallback{};
        accumulate_light(fallback);
    } else {
        for (const Light& light : scene.lights) accumulate_light(light);
    }

    const float tint_r = light_channel(material.color.r) * light_channel(texel.r);
    const float tint_g = light_channel(material.color.g) * light_channel(texel.g);
    const float tint_b = light_channel(material.color.b) * light_channel(texel.b);
    return {
        channel(tint_r * red * 255.0f),
        channel(tint_g * green * 255.0f),
        channel(tint_b * blue * 255.0f),
        static_cast<std::uint8_t>((static_cast<unsigned>(material.color.a) * texel.a) / 255u)
    };
}

void rasterize_triangle(Framebuffer& target, const Scene& scene, const Material& material,
                        const Projected& a, const Projected& b, const Projected& c) {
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
            const std::size_t index = static_cast<std::size_t>(y) *
                                      static_cast<std::size_t>(target.width) +
                                      static_cast<std::size_t>(x);
            if (z >= target.depth[index]) continue;

            const float pa = wa * a.inverse_z / inverse_z;
            const float pb = wb * b.inverse_z / inverse_z;
            const float pc = wc * c.inverse_z / inverse_z;
            const float u = pa * a.u + pb * b.u + pc * c.u;
            const float v = pa * a.v + pb * b.v + pc * c.v;
            const Vec3 world = add(add(mul(a.world, pa), mul(b.world, pb)), mul(c.world, pc));
            const Vec3 normal = normalize(add(add(mul(a.normal, pa), mul(b.normal, pb)), mul(c.normal, pc)));
            const Color texel = material.texture
                ? sample_texture(*material.texture, u, v)
                : Color{255, 255, 255, 255};
            const Color source = shade_pixel(scene, material, texel, world, normal);
            if (source.a == 0) continue;

            if (source.a < 255) {
                const Color destination = unpack(target.pixels[index]);
                const float alpha = static_cast<float>(source.a) / 255.0f;
                const float inverse_alpha = 1.0f - alpha;
                target.pixels[index] = pack({
                    channel(source.r * alpha + destination.r * inverse_alpha),
                    channel(source.g * alpha + destination.g * inverse_alpha),
                    channel(source.b * alpha + destination.b * inverse_alpha),
                    255
                });
            } else {
                target.pixels[index] = pack(source);
            }
            target.depth[index] = z;
        }
    }
}

int resolve_obj_index(int raw, std::size_t count, const std::string& kind,
                      const std::filesystem::path& path, std::size_t line_number) {
    if (raw == 0) throw std::runtime_error("OBJ " + kind + " index 0 at " + path.string() +
                                           ":" + std::to_string(line_number));
    const long long resolved = raw > 0 ? static_cast<long long>(raw - 1)
                                       : static_cast<long long>(count) + raw;
    if (resolved < 0 || resolved >= static_cast<long long>(count))
        throw std::runtime_error("OBJ " + kind + " index out of range at " + path.string() +
                                 ":" + std::to_string(line_number));
    return static_cast<int>(resolved);
}

struct ObjVertexRef { int position = -1; int uv = -1; int normal = -1; };

ObjVertexRef parse_obj_ref(const std::string& token,
                           const std::vector<Vec3>& positions,
                           const std::vector<Vec2>& uvs,
                           const std::vector<Vec3>& normals,
                           const std::filesystem::path& path,
                           std::size_t line_number) {
    std::array<std::string, 3> parts{};
    std::size_t part = 0;
    for (char c : token) {
        if (c == '/') { if (part < 2) ++part; }
        else parts[part].push_back(c);
    }
    auto parse = [&](const std::string& text, std::size_t size, const std::string& kind,
                     bool required) -> int {
        if (text.empty()) {
            if (required) throw std::runtime_error("OBJ face is missing a vertex index at " +
                                                    path.string() + ":" + std::to_string(line_number));
            return -1;
        }
        std::size_t consumed = 0;
        int raw = 0;
        try { raw = std::stoi(text, &consumed); }
        catch (...) {
            throw std::runtime_error("Invalid OBJ " + kind + " index at " + path.string() +
                                     ":" + std::to_string(line_number));
        }
        if (consumed != text.size())
            throw std::runtime_error("Invalid OBJ " + kind + " index at " + path.string() +
                                     ":" + std::to_string(line_number));
        return resolve_obj_index(raw, size, kind, path, line_number);
    };
    return {
        parse(parts[0], positions.size(), "position", true),
        parse(parts[1], uvs.size(), "UV", false),
        parse(parts[2], normals.size(), "normal", false)
    };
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
    const std::array<std::array<Vec3, 4>, 6> faces{{
        {{{-0.5f,-0.5f, 0.5f},{ 0.5f,-0.5f, 0.5f},{ 0.5f, 0.5f, 0.5f},{-0.5f, 0.5f, 0.5f}}},
        {{{ 0.5f,-0.5f,-0.5f},{-0.5f,-0.5f,-0.5f},{-0.5f, 0.5f,-0.5f},{ 0.5f, 0.5f,-0.5f}}},
        {{{ 0.5f,-0.5f, 0.5f},{ 0.5f,-0.5f,-0.5f},{ 0.5f, 0.5f,-0.5f},{ 0.5f, 0.5f, 0.5f}}},
        {{{-0.5f,-0.5f,-0.5f},{-0.5f,-0.5f, 0.5f},{-0.5f, 0.5f, 0.5f},{-0.5f, 0.5f,-0.5f}}},
        {{{-0.5f, 0.5f, 0.5f},{ 0.5f, 0.5f, 0.5f},{ 0.5f, 0.5f,-0.5f},{-0.5f, 0.5f,-0.5f}}},
        {{{-0.5f,-0.5f,-0.5f},{ 0.5f,-0.5f,-0.5f},{ 0.5f,-0.5f, 0.5f},{-0.5f,-0.5f, 0.5f}}}
    }};
    const std::array<Vec3, 6> normals{{
        {0,0,1},{0,0,-1},{1,0,0},{-1,0,0},{0,1,0},{0,-1,0}
    }};
    const std::array<Vec2, 4> face_uvs{{{0,1},{1,1},{1,0},{0,0}}};
    for (std::size_t face = 0; face < faces.size(); ++face) {
        const std::uint32_t base = static_cast<std::uint32_t>(mesh.vertices.size());
        for (std::size_t i = 0; i < 4; ++i) {
            mesh.vertices.push_back(faces[face][i]);
            mesh.normals.push_back(normals[face]);
            mesh.uvs.push_back(face_uvs[i]);
        }
        mesh.indices.insert(mesh.indices.end(), {base, base+1u, base+2u, base, base+2u, base+3u});
    }
    return mesh;
}

Mesh make_plane() {
    Mesh mesh;
    mesh.vertices = {{-0.5f,0.0f,-0.5f},{0.5f,0.0f,-0.5f},
                     {0.5f,0.0f,0.5f},{-0.5f,0.0f,0.5f}};
    mesh.indices = {0,2,1,0,3,2};
    mesh.uvs = {{0,0},{1,0},{1,1},{0,1}};
    mesh.normals = {{0,1,0},{0,1,0},{0,1,0},{0,1,0}};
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
            const Vec3 point{
                std::sin(theta) * std::cos(phi),
                std::cos(theta),
                std::sin(theta) * std::sin(phi)
            };
            mesh.vertices.push_back(point);
            mesh.normals.push_back(normalize(point));
            mesh.uvs.push_back({
                static_cast<float>(segment) / static_cast<float>(segments),
                static_cast<float>(ring) / static_cast<float>(rings)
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

Mesh load_obj(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot open OBJ model: " + path.string());

    std::vector<Vec3> positions;
    std::vector<Vec2> source_uvs;
    std::vector<Vec3> source_normals;
    Mesh mesh;
    std::unordered_map<std::string, std::uint32_t> remap;
    std::string line;
    std::size_t line_number = 0;

    auto append_ref = [&](const ObjVertexRef& ref) {
        const std::string key = std::to_string(ref.position) + "/" +
                                std::to_string(ref.uv) + "/" + std::to_string(ref.normal);
        const auto found = remap.find(key);
        if (found != remap.end()) return found->second;
        if (mesh.vertices.size() >= 200000)
            throw std::runtime_error("OBJ model exceeds 200,000 expanded vertices: " + path.string());
        const auto index = static_cast<std::uint32_t>(mesh.vertices.size());
        mesh.vertices.push_back(positions[static_cast<std::size_t>(ref.position)]);
        mesh.uvs.push_back(ref.uv >= 0 ? source_uvs[static_cast<std::size_t>(ref.uv)] : Vec2{});
        mesh.normals.push_back(ref.normal >= 0 ? normalize(source_normals[static_cast<std::size_t>(ref.normal)]) : Vec3{});
        remap.emplace(key, index);
        return index;
    };

    while (std::getline(input, line)) {
        ++line_number;
        std::istringstream stream(line);
        std::string kind;
        stream >> kind;
        if (kind.empty() || kind[0] == '#') continue;
        if (kind == "v") {
            Vec3 value;
            if (!(stream >> value.x >> value.y >> value.z) ||
                !std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z))
                throw std::runtime_error("Invalid OBJ vertex at " + path.string() + ":" + std::to_string(line_number));
            positions.push_back(value);
        } else if (kind == "vt") {
            Vec2 value;
            if (!(stream >> value.x >> value.y) || !std::isfinite(value.x) || !std::isfinite(value.y))
                throw std::runtime_error("Invalid OBJ UV at " + path.string() + ":" + std::to_string(line_number));
            source_uvs.push_back(value);
        } else if (kind == "vn") {
            Vec3 value;
            if (!(stream >> value.x >> value.y >> value.z) ||
                !std::isfinite(value.x) || !std::isfinite(value.y) || !std::isfinite(value.z))
                throw std::runtime_error("Invalid OBJ normal at " + path.string() + ":" + std::to_string(line_number));
            source_normals.push_back(value);
        } else if (kind == "f") {
            std::vector<std::uint32_t> face;
            std::string token;
            while (stream >> token) {
                if (!token.empty() && token[0] == '#') break;
                face.push_back(append_ref(parse_obj_ref(token, positions, source_uvs,
                                                        source_normals, path, line_number)));
            }
            if (face.size() < 3)
                throw std::runtime_error("OBJ face must contain at least three vertices at " +
                                         path.string() + ":" + std::to_string(line_number));
            for (std::size_t i = 1; i + 1 < face.size(); ++i) {
                mesh.indices.push_back(face[0]);
                mesh.indices.push_back(face[i]);
                mesh.indices.push_back(face[i + 1]);
                if (mesh.indices.size() > 600000)
                    throw std::runtime_error("OBJ model exceeds 600,000 triangle indices: " + path.string());
            }
        }
    }

    if (mesh.vertices.empty() || mesh.indices.empty())
        throw std::runtime_error("OBJ model contains no renderable faces: " + path.string());

    // Fill missing normals from their triangle's geometric normal.
    for (std::size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        const auto ia = mesh.indices[i], ib = mesh.indices[i + 1], ic = mesh.indices[i + 2];
        const Vec3 normal = normalize(cross(sub(mesh.vertices[ib], mesh.vertices[ia]),
                                            sub(mesh.vertices[ic], mesh.vertices[ia])));
        for (const auto index : {ia, ib, ic}) {
            if (length(mesh.normals[index]) < 1.0e-7f) mesh.normals[index] = normal;
        }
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

    for (const auto& instance : scene.instances) {
        const Mesh& mesh = instance.mesh;
        if (!instance.visible || mesh.vertices.empty() || mesh.indices.size() < 3) continue;
        if (mesh.indices.size() % 3 != 0)
            throw std::runtime_error("3D mesh index count must be divisible by 3");
        if ((!mesh.uvs.empty() && mesh.uvs.size() != mesh.vertices.size()) ||
            (!mesh.normals.empty() && mesh.normals.size() != mesh.vertices.size()))
            throw std::runtime_error("3D mesh UV and normal arrays must match the vertex count");

        std::vector<Vec3> world_vertices;
        std::vector<Vec3> world_normals;
        world_vertices.reserve(mesh.vertices.size());
        world_normals.reserve(mesh.vertices.size());
        for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
            const Vec3 local = mesh.vertices[i];
            const Vec3 scaled{local.x * instance.transform.scale.x,
                              local.y * instance.transform.scale.y,
                              local.z * instance.transform.scale.z};
            world_vertices.push_back(add(rotate_euler(scaled, instance.transform.rotation_degrees),
                                          instance.transform.position));
            Vec3 normal = mesh.normals.empty() ? Vec3{} : mesh.normals[i];
            // Normals use the inverse-transpose scale transform.
            if (std::abs(instance.transform.scale.x) > 1.0e-8f &&
                std::abs(instance.transform.scale.y) > 1.0e-8f &&
                std::abs(instance.transform.scale.z) > 1.0e-8f) {
                normal = {normal.x / instance.transform.scale.x,
                          normal.y / instance.transform.scale.y,
                          normal.z / instance.transform.scale.z};
            }
            world_normals.push_back(normalize(rotate_euler(normal, instance.transform.rotation_degrees)));
        }

        for (std::size_t i = 0; i < mesh.indices.size(); i += 3) {
            const std::uint32_t ia = mesh.indices[i];
            const std::uint32_t ib = mesh.indices[i + 1];
            const std::uint32_t ic = mesh.indices[i + 2];
            if (ia >= world_vertices.size() || ib >= world_vertices.size() || ic >= world_vertices.size())
                throw std::runtime_error("3D mesh index references a missing vertex");

            const Vec3 wa = world_vertices[ia], wb = world_vertices[ib], wc = world_vertices[ic];
            const Vec3 face_normal = normalize(cross(sub(wb, wa), sub(wc, wa)));
            if (scene.backface_culling && dot(face_normal, sub(scene.camera.position,
                    mul(add(add(wa, wb), wc), 1.0f / 3.0f))) <= 0.0f) continue;

            const bool has_normals = !mesh.normals.empty();
            const Vec2 uva = mesh.uvs.empty() ? Vec2{} : mesh.uvs[ia];
            const Vec2 uvb = mesh.uvs.empty() ? Vec2{} : mesh.uvs[ib];
            const Vec2 uvc = mesh.uvs.empty() ? Vec2{} : mesh.uvs[ic];
            std::vector<ClipVertex> polygon{
                {wa, has_normals ? world_normals[ia] : face_normal, uva},
                {wb, has_normals ? world_normals[ib] : face_normal, uvb},
                {wc, has_normals ? world_normals[ic] : face_normal, uvc}
            };
            polygon = clip_polygon(polygon, scene.camera, basis, near_plane, true);
            polygon = clip_polygon(polygon, scene.camera, basis, far_plane, false);
            if (polygon.size() < 3) continue;

            const Projected origin = project(polygon[0], scene.camera, basis,
                                             target.width, target.height, focal_length);
            for (std::size_t p = 1; p + 1 < polygon.size(); ++p) {
                const Projected b = project(polygon[p], scene.camera, basis,
                                             target.width, target.height, focal_length);
                const Projected c = project(polygon[p + 1], scene.camera, basis,
                                             target.width, target.height, focal_length);
                rasterize_triangle(target, scene, instance.material, origin, b, c);
            }
        }
    }
}

} // namespace indivolp::render3d
