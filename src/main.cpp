#include "project.hpp"
#include "indivo.hpp"
#include "indivo_style.hpp"
#include "audio.hpp"
#include "physics2d.hpp"
#include "physics3d.hpp"
#include "particles2d.hpp"
#include "save_data.hpp"
#include "tilemap2d.hpp"
#include "input_actions.hpp"
#include "renderer3d.hpp"

#include <SDL3_ttf/SDL_ttf.h>

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using json = nlohmann::json;

struct SpriteAnimation {
    std::string name;
    std::vector<SDL_FRect> frames;
    float fps = 8.0f;
    bool loop = true;
};

struct Camera3DControls {
    bool enabled = false;
    float move_speed = 5.0f;
    float fast_multiplier = 3.0f;
    float look_speed = 1.8f;
    float yaw = 0.0f;
    float pitch = 0.0f;
};

struct GameObject {
    std::string id;
    std::string name;
    std::string tag;
    std::string style_class;
    std::vector<std::string> style_components;
    SDL_FRect rect{0, 0, 64, 64};
    SDL_Color color{220, 220, 230, 255};
    SDL_Texture* texture = nullptr;
    SDL_Texture* tilemap_texture = nullptr;
    int tile_width = 16;
    int tile_height = 16;
    int tile_columns = 1;
    int tilemap_width = 0;
    int tilemap_height = 0;
    float tile_scale = 1.0f;
    SDL_Color tilemap_color{255, 255, 255, 255};
    std::vector<int> tilemap_cells;
    bool has_tilemap = false;
    bool has_tilemap_collider = false;
    std::uint32_t tilemap_collision_layer = 1u;
    std::uint32_t tilemap_collision_mask = 0xFFFFFFFFu;
    std::vector<indivolp::TilemapSolidRect> tilemap_solid_rects;
    SDL_FRect source_rect{0, 0, 0, 0};
    bool has_source_rect = false;
    float rotation_degrees = 0.0f;
    bool flip_x = false;
    bool flip_y = false;
    int sorting_order = 0;
    std::vector<SpriteAnimation> animations;
    std::string active_animation;
    std::size_t animation_frame = 0;
    double animation_accumulator = 0.0;
    bool animation_playing = false;
    std::unique_ptr<IndivoScript> script;

    bool visible = true;
    bool draw_rect = true;
    bool screen_space = false;
    bool pointer_events = true;
    float border_width = 0.0f;
    SDL_Color border_color{255, 255, 255, 255};
    SDL_Color shadow_color{0, 0, 0, 0};
    float shadow_offset_x = 0.0f;
    float shadow_offset_y = 0.0f;
    float shadow_blur = 0.0f;
    bool has_rigidbody = false;
    bool dynamic = false;
    bool has_collider = false;
    bool is_trigger = false;
    bool grounded = false;
    std::uint32_t collision_layer = 1u;
    std::uint32_t collision_mask = 0xFFFFFFFFu;
    float vx = 0.0f;
    float vy = 0.0f;
    float gravity_scale = 1.0f;
    float mass = 1.0f;
    float restitution = 0.0f;
    float friction = 0.0f;
    bool has_particle_emitter = false;
    indivolp::ParticleEmitter2D particle_emitter;

    TTF_Font* font = nullptr;
    SDL_Texture* text_texture = nullptr;
    std::string font_path;
    float font_size = 24.0f;
    std::string text_align = "left";
    float text_offset_x = 0.0f;
    float text_offset_y = 0.0f;
    std::string text;
    int text_width = 0;
    int text_height = 0;
    int text_wrap_width = 0;
    SDL_Color text_color{255, 255, 255, 255};
    bool has_text_renderer = false;
    bool text_dirty = true;

    bool has_button = false;
    bool button_enabled = true;
    bool button_hovered = false;
    bool button_pressed = false;
    bool button_just_clicked = false;
    bool button_just_released = false;
    SDL_Color button_normal_color{220, 220, 230, 255};
    SDL_Color button_hover_color{245, 245, 255, 255};
    SDL_Color button_pressed_color{180, 190, 210, 255};
    SDL_Color button_disabled_color{100, 105, 115, 180};

    std::unordered_map<std::string, IndivoValue> fields;
    std::unordered_map<std::string, double> timer_deadlines;
    std::unordered_set<std::string> fired_timers;
    std::vector<std::string> overlaps;
    std::vector<std::string> previous_overlaps;
    std::unordered_map<std::string, std::string> overlap_tags;
    std::unordered_map<std::string, std::string> previous_overlap_tags;
};

struct SpawnRequest {
    json data;
};

static SDL_Scancode key_from_config_name(std::string name) {
    std::transform(name.begin(), name.end(), name.begin(),
        [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
    if (name.size() == 1 && name[0] >= 'A' && name[0] <= 'Z')
        return static_cast<SDL_Scancode>(SDL_SCANCODE_A + (name[0] - 'A'));
    if (name == "SPACE") return SDL_SCANCODE_SPACE;
    if (name == "LEFT") return SDL_SCANCODE_LEFT;
    if (name == "RIGHT") return SDL_SCANCODE_RIGHT;
    if (name == "UP") return SDL_SCANCODE_UP;
    if (name == "DOWN") return SDL_SCANCODE_DOWN;
    if (name == "SHIFT") return SDL_SCANCODE_LSHIFT;
    if (name == "CTRL" || name == "CONTROL") return SDL_SCANCODE_LCTRL;
    if (name == "ENTER" || name == "RETURN") return SDL_SCANCODE_RETURN;
    if (name == "ESCAPE" || name == "ESC") return SDL_SCANCODE_ESCAPE;
    return SDL_SCANCODE_UNKNOWN;
}

static int mouse_button_index(std::string name) {
    std::transform(name.begin(), name.end(), name.begin(),
        [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
    if (name == "LEFT" || name == "LMB") return 0;
    if (name == "RIGHT" || name == "RMB") return 1;
    if (name == "MIDDLE" || name == "MMB") return 2;
    if (name == "X1" || name == "BACK") return 3;
    if (name == "X2" || name == "FORWARD") return 4;
    return -1;
}

static SDL_Color read_color(const json& value, SDL_Color fallback) {
    if (!value.is_array() || value.size() < 3) return fallback;
    return {
        static_cast<Uint8>(std::clamp(value[0].get<int>(), 0, 255)),
        static_cast<Uint8>(std::clamp(value[1].get<int>(), 0, 255)),
        static_cast<Uint8>(std::clamp(value[2].get<int>(), 0, 255)),
        static_cast<Uint8>(value.size() > 3 ? std::clamp(value[3].get<int>(), 0, 255) : 255)
    };
}

static indivolp::render3d::Vec3 read_vec3_array(
    const json& parent, const std::string& key,
    indivolp::render3d::Vec3 fallback, const std::string& owner) {
    if (!parent.contains(key)) return fallback;
    const auto& value = parent[key];
    if (!value.is_array() || value.size() < 3)
        throw std::runtime_error(owner + "." + key + " must be an array of three numbers");
    for (std::size_t i = 0; i < 3; ++i)
        if (!value[i].is_number())
            throw std::runtime_error(owner + "." + key + " must contain only numbers");
    const indivolp::render3d::Vec3 result{
        value[0].get<float>(), value[1].get<float>(), value[2].get<float>()
    };
    if (!std::isfinite(result.x) || !std::isfinite(result.y) || !std::isfinite(result.z))
        throw std::runtime_error(owner + "." + key + " contains a non-finite value");
    return result;
}

static std::filesystem::path safe_project_path(const std::filesystem::path& root,
                                                const std::string& value,
                                                const std::string& resource_type);

static std::shared_ptr<indivolp::render3d::Texture2D> load_3d_texture_pixels(
    const std::filesystem::path& path);

static indivolp::render3d::Scene load_scene_3d(
    const json& scene, const std::filesystem::path& project_root,
    std::unordered_map<std::string, std::shared_ptr<indivolp::render3d::Texture2D>>& texture_cache,
    Camera3DControls& controls,
    std::vector<indivolp::physics3d::Body>& physics_bodies) {
    using namespace indivolp::render3d;
    Scene result;
    controls = Camera3DControls{};
    physics_bodies.clear();
    result.gravity = read_vec3_array(scene, "gravity3d", {0.0f, -9.81f, 0.0f}, "scene");

    if (scene.contains("camera3d")) {
        const auto& camera = scene["camera3d"];
        if (!camera.is_object())
            throw std::runtime_error("Scene camera3d must be a JSON object");
        result.camera.position = read_vec3_array(camera, "position", result.camera.position, "camera3d");
        result.camera.target = read_vec3_array(camera, "target", result.camera.target, "camera3d");
        result.camera.fov_degrees = camera.value("fov", 70.0f);
        result.camera.near_plane = camera.value("near", 0.05f);
        result.camera.far_plane = camera.value("far", 1000.0f);
        if (!std::isfinite(result.camera.fov_degrees) ||
            !std::isfinite(result.camera.near_plane) || !std::isfinite(result.camera.far_plane) ||
            result.camera.near_plane <= 0.0f || result.camera.far_plane <= result.camera.near_plane)
            throw std::runtime_error("camera3d requires finite fov, near > 0 and far > near");
        if (camera.contains("controls")) {
            const auto& controller = camera["controls"];
            if (!controller.is_object())
                throw std::runtime_error("camera3d.controls must be an object");
            controls.enabled = controller.value("enabled", false);
            controls.move_speed = std::clamp(controller.value("move_speed", 5.0f), 0.1f, 1000.0f);
            controls.fast_multiplier = std::clamp(controller.value("fast_multiplier", 3.0f), 1.0f, 20.0f);
            controls.look_speed = std::clamp(controller.value("look_speed", 1.8f), 0.1f, 10.0f);
        }
        const Vec3 direction{
            result.camera.target.x - result.camera.position.x,
            result.camera.target.y - result.camera.position.y,
            result.camera.target.z - result.camera.position.z
        };
        const float direction_length = std::sqrt(direction.x * direction.x +
            direction.y * direction.y + direction.z * direction.z);
        if (direction_length > 1.0e-5f) {
            controls.yaw = std::atan2(direction.x, direction.z);
            controls.pitch = std::asin(std::clamp(direction.y / direction_length, -0.999f, 0.999f));
        }
    }

    result.ambient_light = std::clamp(scene.value("ambient_light", 0.45f), 0.0f, 2.0f);
    result.backface_culling = scene.value("backface_culling", false);

    if (scene.contains("lights")) {
        if (!scene["lights"].is_array())
            throw std::runtime_error("Scene 'lights' must be an array");
        if (scene["lights"].size() > 128)
            throw std::runtime_error("Scene cannot contain more than 128 3D lights");
        for (const auto& source : scene["lights"]) {
            if (!source.is_object())
                throw std::runtime_error("Every scene 3D light must be an object");
            Light light;
            const std::string type = source.value("type", std::string("directional"));
            if (type == "directional") light.type = LightType::Directional;
            else if (type == "point") light.type = LightType::Point;
            else throw std::runtime_error("Unknown 3D light type '" + type + "' (use directional or point)");
            light.position = read_vec3_array(source, "position", light.position, "Light3D");
            light.direction = read_vec3_array(source, "direction", light.direction, "Light3D");
            const SDL_Color light_color = read_color(
                source.value("color", json::array({255,255,255,255})), SDL_Color{255,255,255,255});
            light.color = {light_color.r, light_color.g, light_color.b, light_color.a};
            light.intensity = std::clamp(source.value("intensity", 1.0f), 0.0f, 16.0f);
            light.range = std::clamp(source.value("range", 12.0f), 0.01f, 100000.0f);
            result.lights.push_back(light);
        }
    }

    if (!scene.contains("objects")) return result;
    if (!scene["objects"].is_array())
        throw std::runtime_error("Scene 'objects' must be an array");

    for (const auto& source : scene["objects"]) {
        if (!source.is_object() || !source.contains("components") ||
            !source["components"].is_object()) continue;
        const auto& components = source["components"];
        if (!components.contains("MeshRenderer3D")) continue;

        const std::string object_name = source.value("name", std::string("3D object"));
        const auto& mesh_component = components["MeshRenderer3D"];
        if (!mesh_component.is_object())
            throw std::runtime_error("MeshRenderer3D must be an object on '" + object_name + "'");

        Instance instance;
        instance.id = source.value("id", std::string{});
        instance.name = object_name;
        const std::string mesh_name = mesh_component.value("mesh", std::string("cube"));
        if (mesh_name == "cube") instance.mesh = make_cube();
        else if (mesh_name == "plane") instance.mesh = make_plane();
        else if (mesh_name == "sphere")
            instance.mesh = make_uv_sphere(
                mesh_component.value("segments", 20),
                mesh_component.value("rings", 12));
        else if (mesh_name == "obj") {
            const std::string source_path = mesh_component.value("source", std::string{});
            if (source_path.empty())
                throw std::runtime_error("MeshRenderer3D.mesh='obj' requires a project-relative 'source' on '" + object_name + "'");
            instance.mesh = load_obj(safe_project_path(project_root, source_path, "3D model"));
        } else if (mesh_name == "custom") {
            if (!mesh_component.contains("vertices") || !mesh_component["vertices"].is_array() ||
                !mesh_component.contains("indices") || !mesh_component["indices"].is_array())
                throw std::runtime_error("Custom MeshRenderer3D requires 'vertices' and 'indices' arrays on '" + object_name + "'");
            const auto& vertices = mesh_component["vertices"];
            const auto& indices = mesh_component["indices"];
            if (vertices.empty() || vertices.size() > 200000 ||
                indices.size() < 3 || indices.size() > 600000 || indices.size() % 3 != 0)
                throw std::runtime_error("Custom 3D mesh exceeds geometry limits or has invalid triangle indices on '" + object_name + "'");
            instance.mesh.vertices.reserve(vertices.size());
            for (const auto& vertex : vertices) {
                if (!vertex.is_array() || vertex.size() < 3 ||
                    !vertex[0].is_number() || !vertex[1].is_number() || !vertex[2].is_number())
                    throw std::runtime_error("Every custom 3D vertex must be [x, y, z] on '" + object_name + "'");
                Vec3 point{vertex[0].get<float>(), vertex[1].get<float>(), vertex[2].get<float>()};
                if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z))
                    throw std::runtime_error("Custom 3D mesh contains a non-finite vertex on '" + object_name + "'");
                instance.mesh.vertices.push_back(point);
            }
            instance.mesh.indices.reserve(indices.size());
            for (const auto& index : indices) {
                if (!index.is_number_unsigned() && !index.is_number_integer())
                    throw std::runtime_error("Custom 3D mesh indices must be integers on '" + object_name + "'");
                const auto value = index.get<std::int64_t>();
                if (value < 0 || static_cast<std::uint64_t>(value) >= instance.mesh.vertices.size())
                    throw std::runtime_error("Custom 3D mesh index is outside the vertex array on '" + object_name + "'");
                instance.mesh.indices.push_back(static_cast<std::uint32_t>(value));
            }
            if (mesh_component.contains("uvs")) {
                if (!mesh_component["uvs"].is_array() ||
                    mesh_component["uvs"].size() != instance.mesh.vertices.size())
                    throw std::runtime_error("Custom mesh 'uvs' must match the vertex count on '" + object_name + "'");
                for (const auto& uv : mesh_component["uvs"]) {
                    if (!uv.is_array() || uv.size() < 2 || !uv[0].is_number() || !uv[1].is_number())
                        throw std::runtime_error("Each custom mesh UV must be [u, v] on '" + object_name + "'");
                    instance.mesh.uvs.push_back({uv[0].get<float>(), uv[1].get<float>()});
                }
            }
            if (mesh_component.contains("normals")) {
                if (!mesh_component["normals"].is_array() ||
                    mesh_component["normals"].size() != instance.mesh.vertices.size())
                    throw std::runtime_error("Custom mesh 'normals' must match the vertex count on '" + object_name + "'");
                for (const auto& normal : mesh_component["normals"]) {
                    if (!normal.is_array() || normal.size() < 3 ||
                        !normal[0].is_number() || !normal[1].is_number() || !normal[2].is_number())
                        throw std::runtime_error("Each custom mesh normal must be [x, y, z] on '" + object_name + "'");
                    instance.mesh.normals.push_back({normal[0].get<float>(), normal[1].get<float>(), normal[2].get<float>()});
                }
            }
        } else {
            throw std::runtime_error("Unknown MeshRenderer3D.mesh '" + mesh_name +
                                     "' on '" + object_name + "' (use cube, plane, sphere, obj, or custom)");
        }

        const json empty = json::object();
        const auto& transform = components.contains("Transform3D") &&
                                components["Transform3D"].is_object()
            ? components["Transform3D"] : empty;
        instance.transform.position = read_vec3_array(transform, "position", {}, object_name + ".Transform3D");
        instance.transform.rotation_degrees = read_vec3_array(transform, "rotation", {}, object_name + ".Transform3D");
        instance.transform.scale = read_vec3_array(transform, "scale", {1.0f, 1.0f, 1.0f}, object_name + ".Transform3D");
        const auto valid_scale = [](float value) {
            return std::isfinite(value) && std::abs(value) <= 10000.0f;
        };
        if (!valid_scale(instance.transform.scale.x) ||
            !valid_scale(instance.transform.scale.y) ||
            !valid_scale(instance.transform.scale.z))
            throw std::runtime_error("Transform3D.scale must contain finite values within +/-10000 on '" + object_name + "'");

        const SDL_Color material_color = read_color(
            mesh_component.value("color", json::array({210, 220, 240, 255})),
            SDL_Color{210, 220, 240, 255});
        instance.material.color = {material_color.r, material_color.g, material_color.b, material_color.a};
        instance.material.ambient = std::clamp(mesh_component.value("ambient", 0.22f), 0.0f, 1.0f);
        instance.material.diffuse = std::clamp(mesh_component.value("diffuse", 0.78f), 0.0f, 2.0f);
        instance.material.specular = std::clamp(mesh_component.value("specular", 0.0f), 0.0f, 2.0f);
        instance.material.shininess = std::clamp(mesh_component.value("shininess", 32.0f), 1.0f, 256.0f);
        const std::string texture_path = mesh_component.value("texture", std::string{});
        if (!texture_path.empty()) {
            const auto resolved = safe_project_path(project_root, texture_path, "3D texture");
            const std::string cache_key = resolved.generic_string();
            auto found = texture_cache.find(cache_key);
            if (found == texture_cache.end()) {
                found = texture_cache.emplace(cache_key, load_3d_texture_pixels(resolved)).first;
            }
            auto material_texture = std::make_shared<Texture2D>(*found->second);
            material_texture->repeat = mesh_component.value("texture_wrap", std::string("repeat")) != "clamp";
            material_texture->bilinear = mesh_component.value("texture_filter", std::string("nearest")) == "linear";
            instance.material.texture = std::move(material_texture);
        }
        instance.visible = mesh_component.value("visible", true);

        const bool has_box_collider = components.contains("BoxCollider3D");
        const bool has_sphere_collider = components.contains("SphereCollider3D");
        if (has_box_collider && has_sphere_collider)
            throw std::runtime_error("A 3D object cannot have both BoxCollider3D and SphereCollider3D: " + object_name);
        const bool has_rigidbody = components.contains("Rigidbody3D");
        if (has_rigidbody && !has_box_collider && !has_sphere_collider)
            throw std::runtime_error("Rigidbody3D requires BoxCollider3D or SphereCollider3D on '" + object_name + "'");

        const std::size_t instance_index = result.instances.size();
        if (has_box_collider || has_sphere_collider) {
            using indivolp::physics3d::Body;
            using indivolp::physics3d::ColliderShape;
            const auto& collider = components[has_box_collider ? "BoxCollider3D" : "SphereCollider3D"];
            if (!collider.is_object())
                throw std::runtime_error("3D collider component must be a JSON object on '" + object_name + "'");
            const json empty_body = json::object();
            const auto& rigidbody = has_rigidbody && components["Rigidbody3D"].is_object()
                ? components["Rigidbody3D"] : empty_body;
            if (has_rigidbody && !components["Rigidbody3D"].is_object())
                throw std::runtime_error("Rigidbody3D must be a JSON object on '" + object_name + "'");

            Body body;
            body.instance_index = instance_index;
            const Vec3 local_offset = read_vec3_array(
                collider, "offset", {}, object_name + ".Collider3D");
            body.offset = {
                local_offset.x * instance.transform.scale.x,
                local_offset.y * instance.transform.scale.y,
                local_offset.z * instance.transform.scale.z
            };
            body.position = {
                instance.transform.position.x + body.offset.x,
                instance.transform.position.y + body.offset.y,
                instance.transform.position.z + body.offset.z
            };
            body.shape = has_box_collider ? ColliderShape::Box : ColliderShape::Sphere;
            if (has_box_collider) {
                const Vec3 size = read_vec3_array(collider, "size", {1.0f, 1.0f, 1.0f},
                                                   object_name + ".BoxCollider3D");
                body.half_extents = {
                    std::max(0.001f, std::abs(size.x) * 0.5f * std::abs(instance.transform.scale.x)),
                    std::max(0.001f, std::abs(size.y) * 0.5f * std::abs(instance.transform.scale.y)),
                    std::max(0.001f, std::abs(size.z) * 0.5f * std::abs(instance.transform.scale.z))
                };
            } else {
                const float radius = std::clamp(collider.value("radius", 0.5f), 0.001f, 100000.0f);
                const float scale = std::max({
                    std::abs(instance.transform.scale.x),
                    std::abs(instance.transform.scale.y),
                    std::abs(instance.transform.scale.z)
                });
                body.radius = std::max(0.001f, radius * scale);
            }
            const std::string body_type = rigidbody.value("body_type", std::string("dynamic"));
            if (body_type != "dynamic" && body_type != "static" && body_type != "kinematic")
                throw std::runtime_error("Rigidbody3D.body_type must be dynamic, static, or kinematic on '" + object_name + "'");
            body.dynamic = has_rigidbody && body_type == "dynamic";
            body.velocity = read_vec3_array(rigidbody, "velocity", {}, object_name + ".Rigidbody3D");
            body.mass = std::clamp(rigidbody.value("mass", 1.0f), 0.001f, 1000000.0f);
            body.gravity_scale = std::clamp(rigidbody.value("gravity_scale", 1.0f), -100.0f, 100.0f);
            body.restitution = std::clamp(rigidbody.value("restitution", 0.0f), 0.0f, 1.0f);
            body.friction = std::clamp(rigidbody.value("friction", 0.5f), 0.0f, 1.0f);
            body.trigger = collider.value("is_trigger", false);
            body.layer = collider.value("layer", 1u);
            body.mask = collider.value("mask", 0xFFFFFFFFu);
            physics_bodies.push_back(std::move(body));
        }
        result.instances.push_back(std::move(instance));
    }
    return result;
}

static std::filesystem::path safe_project_path(const std::filesystem::path& root,
                                                const std::string& value,
                                                const std::string& resource_type) {
    const std::filesystem::path relative(value);
    if (relative.empty() || relative.is_absolute())
        throw std::runtime_error(resource_type + " path must be relative to the project: " + value);
    const auto full = (root / relative).lexically_normal();
    const auto check = full.lexically_relative(root);
    if (check.empty() || *check.begin() == "..")
        throw std::runtime_error(resource_type + " path escapes project folder: " + value);
    return full;
}

static std::shared_ptr<indivolp::render3d::Texture2D> load_3d_texture_pixels(
    const std::filesystem::path& path) {
    SDL_Surface* loaded = IMG_Load(path.string().c_str());
    if (!loaded)
        throw std::runtime_error("Cannot load 3D texture '" + path.string() + "': " + SDL_GetError());
    SDL_Surface* converted = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(loaded);
    if (!converted)
        throw std::runtime_error("Cannot convert 3D texture '" + path.string() + "': " + SDL_GetError());
    auto texture = std::make_shared<indivolp::render3d::Texture2D>();
    texture->width = converted->w;
    texture->height = converted->h;
    const std::uint64_t pixel_count = static_cast<std::uint64_t>(texture->width) *
                                      static_cast<std::uint64_t>(texture->height);
    if (texture->width <= 0 || texture->height <= 0 || pixel_count > 16777216u) {
        SDL_DestroySurface(converted);
        throw std::runtime_error("3D texture exceeds the 16,777,216 pixel limit: " + path.string());
    }
    texture->pixels.resize(static_cast<std::size_t>(pixel_count));
    const auto* base = static_cast<const std::uint8_t*>(converted->pixels);
    for (int y = 0; y < converted->h; ++y) {
        const auto* row = base + static_cast<std::size_t>(y) * static_cast<std::size_t>(converted->pitch);
        for (int x = 0; x < converted->w; ++x) {
            const auto* pixel = row + static_cast<std::size_t>(x) * 4u;
            texture->pixels[static_cast<std::size_t>(y) * converted->w + x] =
                {pixel[0], pixel[1], pixel[2], pixel[3]};
        }
    }
    SDL_DestroySurface(converted);
    return texture;
}

class TextureCache {
public:
    ~TextureCache() { clear(); }

    SDL_Texture* load(SDL_Renderer* renderer,
                      const std::filesystem::path& root,
                      const std::string& relative_path,
                      const std::string& object_name) {
        const auto path = safe_project_path(root, relative_path, "Texture");
        if (!std::filesystem::is_regular_file(path))
            throw std::runtime_error("Texture not found for object '" + object_name + "': " + path.string());

        const auto key = path.generic_string();
        const auto found = textures_.find(key);
        if (found != textures_.end()) return found->second;

        SDL_Texture* texture = IMG_LoadTexture(renderer, path.string().c_str());
        if (!texture)
            throw std::runtime_error("Cannot load texture for object '" + object_name + "': " + SDL_GetError());
        textures_.emplace(key, texture);
        return texture;
    }

    void clear() {
        for (auto& entry : textures_)
            if (entry.second) SDL_DestroyTexture(entry.second);
        textures_.clear();
    }

    std::size_t size() const { return textures_.size(); }

private:
    std::unordered_map<std::string, SDL_Texture*> textures_;
};

class FontCache {
public:
    ~FontCache() { clear(); }

    TTF_Font* load(const std::filesystem::path& root,
                   const std::string& relative_path,
                   float point_size,
                   const std::string& object_name) {
        const auto path = safe_project_path(root, relative_path, "Font");
        if (!std::filesystem::is_regular_file(path))
            throw std::runtime_error("Font not found for object '" + object_name + "': " + path.string());

        const int normalized_size = std::clamp(static_cast<int>(std::lround(point_size)), 6, 192);
        const std::string key = path.generic_string() + "#" + std::to_string(normalized_size);
        const auto found = fonts_.find(key);
        if (found != fonts_.end()) return found->second;

        if (!initialized_) {
            if (!TTF_Init())
                throw std::runtime_error("Cannot initialize SDL_ttf: " + std::string(SDL_GetError()));
            initialized_ = true;
        }

        TTF_Font* font = TTF_OpenFont(path.string().c_str(), static_cast<float>(normalized_size));
        if (!font)
            throw std::runtime_error("Cannot load font for object '" + object_name + "': " +
                                     path.string() + " (" + SDL_GetError() + ")");
        fonts_.emplace(key, font);
        return font;
    }

    void clear() {
        for (auto& [key, font] : fonts_) {
            (void)key;
            if (font) TTF_CloseFont(font);
        }
        fonts_.clear();
        if (initialized_) {
            TTF_Quit();
            initialized_ = false;
        }
    }

    std::size_t size() const { return fonts_.size(); }

private:
    std::unordered_map<std::string, TTF_Font*> fonts_;
    bool initialized_ = false;
};

static void destroy_object_text(GameObject& object) {
    if (object.text_texture) {
        SDL_DestroyTexture(object.text_texture);
        object.text_texture = nullptr;
    }
}

static void rebuild_text_texture(GameObject& object, SDL_Renderer* renderer) {
    if (!object.has_text_renderer || !object.text_dirty) return;
    destroy_object_text(object);
    object.text_width = 0;
    object.text_height = 0;

    if (!object.text.empty()) {
        if (!object.font) throw std::runtime_error("TextRenderer has no loaded font on object '" + object.name + "'");
        SDL_Surface* surface = object.text_wrap_width > 0
            ? TTF_RenderText_Blended_Wrapped(object.font, object.text.c_str(), 0,
                                             object.text_color, static_cast<int>(object.text_wrap_width))
            : TTF_RenderText_Blended(object.font, object.text.c_str(), 0, object.text_color);
        if (!surface)
            throw std::runtime_error("Cannot render text for object '" + object.name + "': " + SDL_GetError());

        object.text_width = surface->w;
        object.text_height = surface->h;
        object.text_texture = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_DestroySurface(surface);
        if (!object.text_texture)
            throw std::runtime_error("Cannot create text texture for object '" + object.name + "': " + SDL_GetError());
        SDL_SetTextureBlendMode(object.text_texture, SDL_BLENDMODE_BLEND);
    }
    object.text_dirty = false;
}

static GameObject load_object(const json& source,
                              const std::filesystem::path& root,
                              SDL_Renderer* renderer,
                              TextureCache& texture_cache,
                              FontCache& font_cache,
                              std::uint64_t& next_id) {
    if (!source.is_object()) throw std::runtime_error("Scene objects must be JSON objects");

    GameObject object;
    object.id = source.value("id", "object_" + std::to_string(next_id++));
    object.name = source.value("name", std::string("Object"));
    object.tag = source.value("tag", std::string{});
    object.style_class = source.value("class", std::string{});

    if (source.contains("position") && source["position"].is_array() && source["position"].size() >= 2) {
        object.rect.x = source["position"][0].get<float>();
        object.rect.y = source["position"][1].get<float>();
    }
    if (source.contains("size") && source["size"].is_array() && source["size"].size() >= 2) {
        object.rect.w = source["size"][0].get<float>();
        object.rect.h = source["size"][1].get<float>();
    }
    object.color = read_color(source.value("color", json::array({220, 220, 230})), object.color);
    if (source.value("body", std::string("none")) != "none") {
        object.has_rigidbody = true;
        object.dynamic = source.value("body", std::string("dynamic")) == "dynamic";
        object.has_collider = true;
        object.vx = source.value("velocity_x", 0.0f);
        object.vy = source.value("velocity_y", 0.0f);
    }

    const json empty = json::object();
    const json& components = source.contains("components") && source["components"].is_object()
        ? source["components"] : empty;
    for (auto it = components.begin(); it != components.end(); ++it)
        object.style_components.push_back(it.key());

    if (components.contains("MeshRenderer3D")) object.draw_rect = false;

    if (components.contains("Canvas2D")) {
        const auto& component = components["Canvas2D"];
        const std::string mode = component.value("mode", std::string("world"));
        if (mode != "world" && mode != "screen")
            throw std::runtime_error("Canvas2D.mode must be 'world' or 'screen' on object '" + object.name + "'");
        object.screen_space = mode == "screen";
    }

    if (components.contains("Transform")) {
        const auto& component = components["Transform"];
        if (component.contains("position")) {
            object.rect.x = component["position"].at(0).get<float>();
            object.rect.y = component["position"].at(1).get<float>();
        }
        if (component.contains("size")) {
            object.rect.w = component["size"].at(0).get<float>();
            object.rect.h = component["size"].at(1).get<float>();
        }
    }

    if (components.contains("SpriteRenderer")) {
        const auto& component = components["SpriteRenderer"];
        object.color = read_color(component.value("color", json::array({255, 255, 255, 255})), object.color);
        object.visible = component.value("visible", true);
        object.rotation_degrees = component.value("rotation", 0.0f);
        object.flip_x = component.value("flip_x", false);
        object.flip_y = component.value("flip_y", false);
        object.sorting_order = component.value("sorting_order", 0);
        if (component.contains("source_rect") && component["source_rect"].is_array() &&
            component["source_rect"].size() >= 4) {
            object.source_rect = {
                component["source_rect"][0].get<float>(),
                component["source_rect"][1].get<float>(),
                component["source_rect"][2].get<float>(),
                component["source_rect"][3].get<float>()
            };
            if (object.source_rect.w <= 0.0f || object.source_rect.h <= 0.0f)
                throw std::runtime_error("SpriteRenderer.source_rect width and height must be positive on object '" + object.name + "'");
            object.has_source_rect = true;
        }
        if (component.contains("texture") && component["texture"].is_string()) {
            object.texture = texture_cache.load(renderer, root,
                component["texture"].get<std::string>(), object.name);
        }
    }

    if (components.contains("Tilemap2D")) {
        const auto& component = components["Tilemap2D"];
        const std::string texture_path = component.value("texture", std::string{});
        if (texture_path.empty())
            throw std::runtime_error("Tilemap2D requires a project-relative 'texture' path on object '" + object.name + "'");
        object.tilemap_texture = texture_cache.load(renderer, root, texture_path, object.name);
        object.tile_width = component.value("tile_width", 16);
        object.tile_height = component.value("tile_height", 16);
        object.tile_columns = component.value("columns", 1);
        object.tilemap_width = component.value("map_width", 0);
        object.tilemap_height = component.value("map_height", 0);
        object.tile_scale = std::clamp(component.value("scale", 1.0f), 0.1f, 16.0f);
        object.tilemap_color = read_color(component.value("color", json::array({255, 255, 255, 255})),
                                           SDL_Color{255, 255, 255, 255});
        object.sorting_order = component.value("sorting_order", object.sorting_order);

        if (object.tile_width <= 0 || object.tile_height <= 0 ||
            object.tile_width > 4096 || object.tile_height > 4096 ||
            object.tile_columns <= 0 || object.tile_columns > 4096 ||
            object.tilemap_width <= 0 || object.tilemap_height <= 0 ||
            object.tilemap_width > 4096 || object.tilemap_height > 4096)
            throw std::runtime_error("Tilemap2D has invalid tile or map dimensions on object '" + object.name + "'");
        float atlas_width = 0.0f;
        float atlas_height = 0.0f;
        if (!SDL_GetTextureSize(object.tilemap_texture, &atlas_width, &atlas_height))
            throw std::runtime_error("Cannot inspect Tilemap2D atlas texture: " + std::string(SDL_GetError()));
        const int atlas_columns = static_cast<int>(atlas_width) / object.tile_width;
        const int atlas_rows = static_cast<int>(atlas_height) / object.tile_height;
        if (object.tile_columns > atlas_columns || atlas_rows <= 0)
            throw std::runtime_error("Tilemap2D atlas columns or tile dimensions exceed the texture bounds on object '" + object.name + "'");
        const std::size_t maximum_tile_id =
            static_cast<std::size_t>(object.tile_columns) * static_cast<std::size_t>(atlas_rows);

        const std::size_t cell_count =
            static_cast<std::size_t>(object.tilemap_width) *
            static_cast<std::size_t>(object.tilemap_height);
        if (cell_count > 2u * 1024u * 1024u)
            throw std::runtime_error("Tilemap2D exceeds the 2,097,152 cell safety limit on object '" + object.name + "'");
        if (!component.contains("tiles") || !component["tiles"].is_array() ||
            component["tiles"].size() != cell_count)
            throw std::runtime_error("Tilemap2D.tiles must contain exactly map_width * map_height integers on object '" + object.name + "'");

        object.tilemap_cells.reserve(cell_count);
        for (const auto& value : component["tiles"]) {
            if (!value.is_number_integer())
                throw std::runtime_error("Tilemap2D tile IDs must be integers (-1 for empty)");
            const int tile_id = value.get<int>();
            if (tile_id < -1)
                throw std::runtime_error("Tilemap2D tile IDs must be -1 or greater");
            if (tile_id >= 0 && static_cast<std::size_t>(tile_id) >= maximum_tile_id)
                throw std::runtime_error("Tilemap2D tile ID exceeds the atlas grid dimensions");
            object.tilemap_cells.push_back(tile_id);
        }
        object.has_tilemap = true;
        if (!components.contains("SpriteRenderer") && !components.contains("Button2D"))
            object.draw_rect = false;
    }

    if (components.contains("TilemapCollider2D")) {
        const auto& component = components["TilemapCollider2D"];
        if (!object.has_tilemap)
            throw std::runtime_error("TilemapCollider2D requires Tilemap2D on object '" + object.name + "'");
        if (!component.contains("solid_tiles") || !component["solid_tiles"].is_array())
            throw std::runtime_error("TilemapCollider2D requires a 'solid_tiles' array on object '" + object.name + "'");
        std::vector<int> solid_tiles;
        for (const auto& value : component["solid_tiles"]) {
            if (!value.is_number_integer() || value.get<int>() < 0)
                throw std::runtime_error("TilemapCollider2D.solid_tiles must contain non-negative tile IDs");
            solid_tiles.push_back(value.get<int>());
        }
        object.tilemap_collision_layer = component.value("layer", 1u);
        object.tilemap_collision_mask = component.value("mask", 0xFFFFFFFFu);
        object.tilemap_solid_rects = indivolp::build_tilemap_solid_rects(
            object.tilemap_width, object.tilemap_height, object.tilemap_cells, solid_tiles);
        object.has_tilemap_collider = true;
    }

    if (components.contains("SpriteAnimator")) {
        const auto& animator = components["SpriteAnimator"];
        if (!object.texture)
            throw std::runtime_error("SpriteAnimator requires SpriteRenderer.texture on object '" + object.name + "'");
        if (!animator.contains("animations") || !animator["animations"].is_object())
            throw std::runtime_error("SpriteAnimator requires an 'animations' object on object '" + object.name + "'");

        for (auto it = animator["animations"].begin(); it != animator["animations"].end(); ++it) {
            if (!it.value().is_object())
                throw std::runtime_error("Sprite animation '" + it.key() + "' must be an object");
            const auto& definition = it.value();
            SpriteAnimation animation;
            animation.name = it.key();
            animation.fps = definition.value("fps", 8.0f);
            animation.loop = definition.value("loop", true);
            if (!(animation.fps > 0.0f) || animation.fps > 240.0f)
                throw std::runtime_error("Sprite animation FPS must be in range (0, 240] for '" + animation.name + "'");

            if (definition.contains("frames") && definition["frames"].is_array()) {
                for (const auto& frame : definition["frames"]) {
                    if (!frame.is_array() || frame.size() < 4)
                        throw std::runtime_error("Each frame in animation '" + animation.name + "' must be [x, y, width, height]");
                    SDL_FRect rect{
                        frame[0].get<float>(), frame[1].get<float>(),
                        frame[2].get<float>(), frame[3].get<float>()
                    };
                    if (rect.w <= 0.0f || rect.h <= 0.0f)
                        throw std::runtime_error("Sprite animation frames must have positive dimensions");
                    animation.frames.push_back(rect);
                }
            } else {
                const int frame_width = definition.value("frame_width", 0);
                const int frame_height = definition.value("frame_height", 0);
                const int frame_count = definition.value("frame_count", 0);
                const int columns = definition.value("columns", frame_count);
                const int start_x = definition.value("start_x", 0);
                const int start_y = definition.value("start_y", 0);
                if (frame_width <= 0 || frame_height <= 0 || frame_count <= 0 ||
                    frame_count > 4096 || columns <= 0)
                    throw std::runtime_error("Animation '" + animation.name + "' needs valid frame_width, frame_height, frame_count and columns");
                for (int index = 0; index < frame_count; ++index) {
                    const int column = index % columns;
                    const int row = index / columns;
                    animation.frames.push_back({
                        static_cast<float>(start_x + column * frame_width),
                        static_cast<float>(start_y + row * frame_height),
                        static_cast<float>(frame_width),
                        static_cast<float>(frame_height)
                    });
                }
            }

            if (animation.frames.empty())
                throw std::runtime_error("Sprite animation '" + animation.name + "' has no frames");
            object.animations.push_back(std::move(animation));
        }

        object.active_animation = animator.value("default", object.animations.front().name);
        const auto selected = std::find_if(object.animations.begin(), object.animations.end(),
            [&](const SpriteAnimation& item) { return item.name == object.active_animation; });
        if (selected == object.animations.end())
            throw std::runtime_error("SpriteAnimator default animation not found: " + object.active_animation);
        object.animation_playing = animator.value("play_on_start", true);
        object.animation_frame = 0;
        object.source_rect = selected->frames.front();
        object.has_source_rect = true;
    }

    if (components.contains("Rigidbody2D")) {
        const auto& component = components["Rigidbody2D"];
        object.has_rigidbody = true;
        const auto body_type = component.value("body_type", std::string("dynamic"));
        object.dynamic = body_type == "dynamic";
        object.gravity_scale = component.value("gravity_scale", 1.0f);
        object.mass = std::clamp(component.value("mass", 1.0f), 0.001f, 1000000.0f);
        object.vx = component.value("velocity_x", object.vx);
        object.vy = component.value("velocity_y", object.vy);
        object.restitution = std::clamp(component.value("restitution", 0.0f), 0.0f, 1.0f);
        object.friction = std::clamp(component.value("friction", 0.0f), 0.0f, 1.0f);
    }
    if (components.contains("BoxCollider2D")) {
        const auto& component = components["BoxCollider2D"];
        object.has_collider = true;
        object.is_trigger = component.value("is_trigger", false);
        object.collision_layer = component.value("layer", 1u);
        object.collision_mask = component.value("mask", 0xFFFFFFFFu);
    }

    if (components.contains("ParticleEmitter")) {
        const auto& component = components["ParticleEmitter"];
        object.has_particle_emitter = true;
        auto& emitter = object.particle_emitter;
        emitter.emitting = component.value("emitting", true);
        emitter.emission_rate = std::clamp(component.value("rate", 10.0f), 0.0f, 10000.0f);
        emitter.lifetime = std::clamp(component.value("lifetime", 1.0f), 0.01f, 120.0f);
        emitter.speed_min = std::max(0.0f, component.value("speed_min", 30.0f));
        emitter.speed_max = std::max(0.0f, component.value("speed_max", 80.0f));
        emitter.angle_degrees = component.value("angle", -90.0f);
        emitter.spread_degrees = std::clamp(component.value("spread", 360.0f), 0.0f, 360.0f);
        emitter.gravity_scale = component.value("gravity_scale", 0.0f);
        emitter.particle_size = std::clamp(component.value("size", 4.0f), 0.1f, 512.0f);
        const int max_particles = component.value("max_particles", 256);
        emitter.max_particles = static_cast<std::size_t>(std::clamp(max_particles, 1, 8192));
        const auto color = read_color(component.value("color", json::array({255, 255, 255, 255})),
                                      SDL_Color{255, 255, 255, 255});
        emitter.color = {color.r, color.g, color.b, color.a};
    }

    if (components.contains("Button2D")) {
        const auto& component = components["Button2D"];
        object.has_button = true;
        object.button_enabled = component.value("enabled", true);
        object.button_normal_color = read_color(
            component.value("normal_color", json::array({object.color.r, object.color.g, object.color.b, object.color.a})),
            object.color);
        const SDL_Color automatic_hover{
            static_cast<Uint8>(std::min(255, static_cast<int>(object.button_normal_color.r) + 24)),
            static_cast<Uint8>(std::min(255, static_cast<int>(object.button_normal_color.g) + 24)),
            static_cast<Uint8>(std::min(255, static_cast<int>(object.button_normal_color.b) + 24)),
            object.button_normal_color.a
        };
        const SDL_Color automatic_pressed{
            static_cast<Uint8>(static_cast<float>(object.button_normal_color.r) * 0.78f),
            static_cast<Uint8>(static_cast<float>(object.button_normal_color.g) * 0.78f),
            static_cast<Uint8>(static_cast<float>(object.button_normal_color.b) * 0.78f),
            object.button_normal_color.a
        };
        object.button_hover_color = read_color(component.value("hover_color",
            json::array({automatic_hover.r, automatic_hover.g, automatic_hover.b, automatic_hover.a})),
            automatic_hover);
        object.button_pressed_color = read_color(component.value("pressed_color",
            json::array({automatic_pressed.r, automatic_pressed.g, automatic_pressed.b, automatic_pressed.a})),
            automatic_pressed);
        object.button_disabled_color = read_color(component.value("disabled_color",
            json::array({100, 105, 115, 180})), SDL_Color{100, 105, 115, 180});
    }

    if (components.contains("TextRenderer")) {
        const auto& component = components["TextRenderer"];
        object.font_path = component.value("font", std::string{});
        if (object.font_path.empty())
            throw std::runtime_error("TextRenderer requires a project-relative 'font' path on object '" + object.name + "'");
        object.has_text_renderer = true;
        object.text = component.value("text", std::string{});
        object.text_wrap_width = std::clamp(component.value("wrap_width", 0), 0, 8192);
        object.text_color = read_color(component.value("color", json::array({255, 255, 255, 255})),
                                       SDL_Color{255, 255, 255, 255});
        object.font_size = std::clamp(component.value("font_size", 24.0f), 6.0f, 192.0f);
        object.font = font_cache.load(root, object.font_path, object.font_size, object.name);
        object.text_dirty = true;
        if (!components.contains("SpriteRenderer") && !components.contains("Button2D") &&
            !source.contains("color") && !source.contains("type"))
            object.draw_rect = false;
    }

    if (components.contains("IndivoScript")) {
        const auto& component = components["IndivoScript"];
        if (!component.contains("source") || !component["source"].is_string())
            throw std::runtime_error("IndivoScript component requires a string 'source' path on object '" + object.name + "'");
        const auto path = safe_project_path(root, component["source"].get<std::string>(), "Indivo script");
        if (!std::filesystem::is_regular_file(path))
            throw std::runtime_error("Indivo script not found for object '" + object.name + "': " + path.string());
        object.script = IndivoScript::load(path);
    }

    return object;
}

static bool overlaps(const GameObject& a, const GameObject& b) {
    return a.rect.x < b.rect.x + b.rect.w &&
           a.rect.x + a.rect.w > b.rect.x &&
           a.rect.y < b.rect.y + b.rect.h &&
           a.rect.y + a.rect.h > b.rect.y;
}

static SpriteAnimation* find_animation(GameObject& object, const std::string& name) {
    const auto found = std::find_if(object.animations.begin(), object.animations.end(),
        [&](const SpriteAnimation& animation) { return animation.name == name; });
    return found == object.animations.end() ? nullptr : &*found;
}

static bool set_sprite_frame(GameObject& object, int index) {
    auto* animation = find_animation(object, object.active_animation);
    if (!animation || index < 0 || static_cast<std::size_t>(index) >= animation->frames.size())
        return false;
    object.animation_frame = static_cast<std::size_t>(index);
    object.source_rect = animation->frames[object.animation_frame];
    object.has_source_rect = true;
    object.animation_accumulator = 0.0;
    object.animation_playing = false;
    return true;
}

static bool play_sprite_animation(GameObject& object, const std::string& name) {
    auto* animation = find_animation(object, name);
    if (!animation) return false;
    if (object.active_animation != name) {
        object.active_animation = name;
        object.animation_frame = 0;
        object.animation_accumulator = 0.0;
        object.source_rect = animation->frames.front();
        object.has_source_rect = true;
    }
    object.animation_playing = true;
    return true;
}

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: indivolp-runtime.exe <project-folder>\n";
        return 2;
    }

    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* scene_3d_texture = nullptr;
    int scene_3d_texture_width = 0;
    int scene_3d_texture_height = 0;
    indivolp::render3d::Framebuffer scene_3d_framebuffer;
    indivolp::render3d::Scene scene_3d;
    std::vector<indivolp::physics3d::Body> scene_3d_physics_bodies;
    Camera3DControls camera_3d_controls;
    std::unordered_map<std::string, std::shared_ptr<indivolp::render3d::Texture2D>> texture_3d_cache;
    std::vector<GameObject> objects;
    AudioEngine audio;
    TextureCache texture_cache;
    FontCache font_cache;
    std::unique_ptr<SaveData> save_data;

    try {
        const auto project = indivolp::load_project(argv[1]);
        const auto save_path = safe_project_path(project.root, "user_data/save.json", "Save data");
        save_data = std::make_unique<SaveData>(save_path);
        save_data->load();

        std::ifstream scene_file(project.root / project.entry_scene);
        if (!scene_file) throw std::runtime_error("Cannot open entry scene");
        json scene;
        scene_file >> scene;
        if (!scene.is_object()) throw std::runtime_error("Scene root must be a JSON object");

        int width = 1280;
        int height = 720;
        indivolp::InputActionMap input_actions;
        auto settings_path = project.root / "settings.json";
        if (!std::filesystem::is_regular_file(settings_path))
            settings_path = project.root / "exprsettigs.json";
        if (std::filesystem::is_regular_file(settings_path)) {
            std::ifstream settings_file(settings_path);
            if (!settings_file) throw std::runtime_error("Cannot open project settings: " + settings_path.string());
            json settings;
            settings_file >> settings;
            width = std::clamp(settings.value("width", width), 320, 7680);
            height = std::clamp(settings.value("height", height), 240, 4320);
            if (settings.contains("input_actions") && settings["input_actions"].is_object()) {
                for (auto it = settings["input_actions"].begin(); it != settings["input_actions"].end(); ++it) {
                    if (it.key().empty() || it.key().size() > 128)
                        throw std::runtime_error("Input action names must contain 1–128 characters");
                    std::vector<std::string> configured_keys;
                    if (it.value().is_string()) configured_keys.push_back(it.value().get<std::string>());
                    else if (it.value().is_array()) {
                        for (const auto& value : it.value()) {
                            if (!value.is_string())
                                throw std::runtime_error("Input action '" + it.key() + "' keys must be strings");
                            configured_keys.push_back(value.get<std::string>());
                        }
                    } else {
                        throw std::runtime_error("Input action '" + it.key() + "' must be a key string or an array of key strings");
                    }

                    auto& bindings = input_actions[it.key()];
                    for (const auto& key_name : configured_keys) {
                        const auto code = key_from_config_name(key_name);
                        if (code == SDL_SCANCODE_UNKNOWN)
                            throw std::runtime_error("Unsupported key '" + key_name + "' in input action '" + it.key() + "'");
                        if (std::find(bindings.begin(), bindings.end(), code) == bindings.end())
                            bindings.push_back(code);
                    }
                    if (bindings.empty())
                        throw std::runtime_error("Input action '" + it.key() + "' must have at least one key binding");
                }
            }
        }

        float camera_x = width * 0.5f;
        float camera_y = height * 0.5f;
        float camera_zoom = 1.0f;
        auto apply_camera_settings = [&]() {
            const json camera = scene.value("camera", json::object());
            if (!camera.is_object()) throw std::runtime_error("Scene camera must be a JSON object");
            camera_x = camera.value("x", width * 0.5f);
            camera_y = camera.value("y", height * 0.5f);
            camera_zoom = std::clamp(camera.value("zoom", 1.0f), 0.05f, 20.0f);
        };
        apply_camera_settings();

        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS))
            throw std::runtime_error(SDL_GetError());

        window = SDL_CreateWindow(project.name.c_str(), width, height, SDL_WINDOW_RESIZABLE);
        if (!window) throw std::runtime_error(SDL_GetError());
        renderer = SDL_CreateRenderer(window, nullptr);
        if (!renderer) throw std::runtime_error(SDL_GetError());
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderVSync(renderer, 1);

        // WAV audio is optional: projects without an audio device can still run silently.
        audio.initialize();

        std::uint64_t next_id = 1;
        auto load_current_scene_objects = [&]() {
            if (!scene.contains("objects")) return;
            if (!scene["objects"].is_array())
                throw std::runtime_error("Scene 'objects' must be an array");
            std::unordered_set<std::string> ids;
            for (const auto& source : scene["objects"]) {
                auto object = load_object(source, project.root, renderer, texture_cache, font_cache, next_id);
                if (object.id.empty() || !ids.insert(object.id).second)
                    throw std::runtime_error("Scene contains an empty or duplicate object id: " + object.id);
                objects.push_back(std::move(object));
            }
        };

        auto apply_object_styles = [&](std::vector<GameObject*> style_objects) {
            std::vector<IndivoStyleTarget> targets;
            targets.reserve(style_objects.size());
            for (auto* object_ptr : style_objects) {
                auto& object = *object_ptr;
                IndivoStyleTarget target;
                target.id = object.id;
                target.name = object.name;
                target.tag = object.tag;
                target.class_name = object.style_class;
                target.component_names = object.style_components;
                target.color = &object.color;
                target.text_color = object.has_text_renderer ? &object.text_color : nullptr;
                target.tilemap_color = object.has_tilemap ? &object.tilemap_color : nullptr;
                target.button_normal_color = object.has_button ? &object.button_normal_color : nullptr;
                target.button_hover_color = object.has_button ? &object.button_hover_color : nullptr;
                target.button_pressed_color = object.has_button ? &object.button_pressed_color : nullptr;
                target.button_disabled_color = object.has_button ? &object.button_disabled_color : nullptr;
                target.border_color = &object.border_color;
                target.shadow_color = &object.shadow_color;
                target.x = &object.rect.x;
                target.y = &object.rect.y;
                target.width = &object.rect.w;
                target.height = &object.rect.h;
                target.rotation = &object.rotation_degrees;
                target.border_width = &object.border_width;
                target.shadow_offset_x = &object.shadow_offset_x;
                target.shadow_offset_y = &object.shadow_offset_y;
                target.shadow_blur = &object.shadow_blur;
                target.font_size = object.has_text_renderer ? &object.font_size : nullptr;
                target.text_offset_x = &object.text_offset_x;
                target.text_offset_y = &object.text_offset_y;
                target.sorting_order = &object.sorting_order;
                target.visible = &object.visible;
                target.pointer_events = &object.pointer_events;
                target.text_align = object.has_text_renderer ? &object.text_align : nullptr;
                target.is_button = object.has_button;
                target.is_text = object.has_text_renderer;
                target.is_tilemap = object.has_tilemap;
                target.screen_space = object.screen_space;
                targets.push_back(std::move(target));
            }
            apply_indivo_styles(project.root, scene, std::move(targets));
            for (auto* object_ptr : style_objects) {
                auto& object = *object_ptr;
                if (!object.has_text_renderer) continue;
                object.font = font_cache.load(project.root, object.font_path,
                                              object.font_size, object.name);
                object.text_dirty = true;
            }
        };

        auto apply_scene_styles = [&]() {
            std::vector<GameObject*> style_objects;
            style_objects.reserve(objects.size());
            for (auto& object : objects) style_objects.push_back(&object);
            apply_object_styles(std::move(style_objects));
        };

        auto destroy_all_objects = [&]() {
            // TextureCache and FontCache own shared resources; object text textures are per-instance.
            for (auto& object : objects) destroy_object_text(object);
            objects.clear();
        };

        auto load_3d_scene = [&]() {
            scene_3d = load_scene_3d(scene, project.root, texture_3d_cache,
                                     camera_3d_controls, scene_3d_physics_bodies);
        };

        auto load_scene_by_path = [&](const std::string& relative_path) {
            const auto path = safe_project_path(project.root, relative_path, "Scene");
            if (!std::filesystem::is_regular_file(path))
                throw std::runtime_error("Scene not found: " + path.string());
            std::ifstream input(path);
            if (!input) throw std::runtime_error("Cannot open scene: " + path.string());
            json next_scene;
            input >> next_scene;
            if (!next_scene.is_object())
                throw std::runtime_error("Scene root must be a JSON object: " + path.string());

            destroy_all_objects();
            scene = std::move(next_scene);
            apply_camera_settings();
            load_current_scene_objects();
            apply_scene_styles();
            load_3d_scene();
        };

        load_current_scene_objects();
        apply_scene_styles();
        load_3d_scene();

        SDL_Color background = read_color(scene.value("background", json::array({20, 24, 34})),
                                           SDL_Color{20, 24, 34, 255});
        float gravity = scene.value("gravity", 900.0f);

        std::array<bool, SDL_SCANCODE_COUNT> previous_keys{};
        bool previous_mouse_down = false;
        std::array<bool, 5> previous_mouse_buttons{};
        std::string ui_capture_id;
        bool running = true;
        float time_scale = 1.0f;
        double elapsed_time = 0.0;
        double real_elapsed_time = 0.0;
        Uint64 previous_tick = SDL_GetTicks();
        std::mt19937 random_engine(std::random_device{}());
        std::vector<indivolp::PhysicsBody2D> physics_bodies;
        physics_bodies.reserve(objects.size());

        while (running) {
            float mouse_wheel_x = 0.0f;
            float mouse_wheel_y = 0.0f;
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                if (event.type == SDL_EVENT_QUIT ||
                    (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE))
                    running = false;
                else if (event.type == SDL_EVENT_MOUSE_WHEEL) {
                    mouse_wheel_x += event.wheel.x;
                    mouse_wheel_y += event.wheel.y;
                }
            }
            if (!running) break;

            const Uint64 now = SDL_GetTicks();
            const float real_dt = std::min(static_cast<float>(now - previous_tick) / 1000.0f, 0.033f);
            previous_tick = now;
            real_elapsed_time += real_dt;
            const float dt = real_dt * time_scale;
            elapsed_time += dt;

            indivolp::physics3d::step(scene_3d_physics_bodies, scene_3d.gravity, dt);
            for (const auto& body : scene_3d_physics_bodies) {
                if (!body.dynamic || body.instance_index >= scene_3d.instances.size()) continue;
                auto& instance = scene_3d.instances[body.instance_index];
                instance.transform.position = {
                    body.position.x - body.offset.x,
                    body.position.y - body.offset.y,
                    body.position.z - body.offset.z
                };
            }

            const bool* keys = SDL_GetKeyboardState(nullptr);
            if (camera_3d_controls.enabled && !scene_3d.instances.empty()) {
                const float turn = camera_3d_controls.look_speed * dt;
                if (keys[SDL_SCANCODE_LEFT]) camera_3d_controls.yaw -= turn;
                if (keys[SDL_SCANCODE_RIGHT]) camera_3d_controls.yaw += turn;
                if (keys[SDL_SCANCODE_UP]) camera_3d_controls.pitch += turn;
                if (keys[SDL_SCANCODE_DOWN]) camera_3d_controls.pitch -= turn;
                camera_3d_controls.pitch = std::clamp(camera_3d_controls.pitch, -1.52f, 1.52f);

                const float cp = std::cos(camera_3d_controls.pitch);
                const indivolp::render3d::Vec3 forward{
                    std::sin(camera_3d_controls.yaw) * cp,
                    std::sin(camera_3d_controls.pitch),
                    std::cos(camera_3d_controls.yaw) * cp
                };
                const indivolp::render3d::Vec3 right{
                    std::cos(camera_3d_controls.yaw), 0.0f,
                    -std::sin(camera_3d_controls.yaw)
                };
                float forward_input = (keys[SDL_SCANCODE_W] ? 1.0f : 0.0f) -
                                      (keys[SDL_SCANCODE_S] ? 1.0f : 0.0f);
                float right_input = (keys[SDL_SCANCODE_D] ? 1.0f : 0.0f) -
                                    (keys[SDL_SCANCODE_A] ? 1.0f : 0.0f);
                float vertical_input = (keys[SDL_SCANCODE_SPACE] ? 1.0f : 0.0f) -
                                       (keys[SDL_SCANCODE_LCTRL] ? 1.0f : 0.0f);
                const float input_length = std::sqrt(forward_input * forward_input +
                    right_input * right_input + vertical_input * vertical_input);
                if (input_length > 1.0f) {
                    forward_input /= input_length;
                    right_input /= input_length;
                    vertical_input /= input_length;
                }
                const float speed = camera_3d_controls.move_speed *
                    (keys[SDL_SCANCODE_LSHIFT] ? camera_3d_controls.fast_multiplier : 1.0f) * dt;
                scene_3d.camera.position.x += (forward.x * forward_input + right.x * right_input) * speed;
                scene_3d.camera.position.y += (forward.y * forward_input + vertical_input) * speed;
                scene_3d.camera.position.z += (forward.z * forward_input + right.z * right_input) * speed;
                scene_3d.camera.target = {
                    scene_3d.camera.position.x + forward.x,
                    scene_3d.camera.position.y + forward.y,
                    scene_3d.camera.position.z + forward.z
                };
            }
            float mouse_x = 0.0f;
            float mouse_y = 0.0f;
            const Uint32 mouse_state = SDL_GetMouseState(&mouse_x, &mouse_y);
            const bool mouse_down = (mouse_state & SDL_BUTTON_MASK(SDL_BUTTON_LEFT)) != 0;
            const std::array<bool, 5> mouse_buttons{
                mouse_down,
                (mouse_state & SDL_BUTTON_MASK(SDL_BUTTON_RIGHT)) != 0,
                (mouse_state & SDL_BUTTON_MASK(SDL_BUTTON_MIDDLE)) != 0,
                (mouse_state & SDL_BUTTON_MASK(SDL_BUTTON_X1)) != 0,
                (mouse_state & SDL_BUTTON_MASK(SDL_BUTTON_X2)) != 0
            };
            int viewport_width = width;
            int viewport_height = height;
            SDL_GetRenderOutputSize(renderer, &viewport_width, &viewport_height);
            const float mouse_world_x =
                (mouse_x - static_cast<float>(viewport_width) * 0.5f) / camera_zoom + camera_x;
            const float mouse_world_y =
                (mouse_y - static_cast<float>(viewport_height) * 0.5f) / camera_zoom + camera_y;

            // Choose the topmost enabled world-space button under the pointer.
            std::string hovered_button_id;
            int hovered_button_order = std::numeric_limits<int>::min();
            for (const auto& object : objects) {
                if (!object.has_button || !object.button_enabled || !object.visible ||
                    !object.pointer_events) continue;
                const float pointer_x = object.screen_space ? mouse_x : mouse_world_x;
                const float pointer_y = object.screen_space ? mouse_y : mouse_world_y;
                const bool contains_pointer =
                    pointer_x >= object.rect.x && pointer_x <= object.rect.x + object.rect.w &&
                    pointer_y >= object.rect.y && pointer_y <= object.rect.y + object.rect.h;
                if (contains_pointer && object.sorting_order >= hovered_button_order) {
                    hovered_button_order = object.sorting_order;
                    hovered_button_id = object.id;
                }
            }
            if (!previous_mouse_down && mouse_down)
                ui_capture_id = hovered_button_id;

            for (auto& object : objects) {
                if (!object.has_button) continue;
                object.button_hovered = object.button_enabled && object.id == hovered_button_id;
                object.button_pressed = object.button_enabled && object.id == ui_capture_id && mouse_down;
                object.button_just_clicked = object.button_enabled && object.id == ui_capture_id &&
                                             !previous_mouse_down && mouse_down;
                object.button_just_released = object.id == ui_capture_id &&
                                              previous_mouse_down && !mouse_down;
            }

            // Run the reusable axis-separated 2D rigidbody solver.
            physics_bodies.clear();
            std::size_t physics_body_count = objects.size();
            for (const auto& object : objects) {
                if (object.has_tilemap_collider)
                    physics_body_count += object.tilemap_solid_rects.size();
            }
            physics_bodies.reserve(physics_body_count);
            for (const auto& object : objects) {
                indivolp::PhysicsBody2D body;
                body.id = object.id;
                body.x = object.rect.x; body.y = object.rect.y;
                body.width = object.rect.w; body.height = object.rect.h;
                body.velocity_x = object.vx; body.velocity_y = object.vy;
                body.gravity_scale = object.gravity_scale;
                body.mass = object.mass;
                body.restitution = object.restitution; body.friction = object.friction;
                body.layer = object.collision_layer; body.mask = object.collision_mask;
                body.has_rigidbody = object.has_rigidbody; body.dynamic = object.dynamic;
                body.has_collider = object.has_collider; body.is_trigger = object.is_trigger;
                body.grounded = object.grounded;
                physics_bodies.push_back(std::move(body));
            }
            for (const auto& object : objects) {
                if (!object.has_tilemap_collider) continue;
                const float world_tile_width = static_cast<float>(object.tile_width) * object.tile_scale;
                const float world_tile_height = static_cast<float>(object.tile_height) * object.tile_scale;
                for (std::size_t index = 0; index < object.tilemap_solid_rects.size(); ++index) {
                    const auto& solid = object.tilemap_solid_rects[index];
                    indivolp::PhysicsBody2D body;
                    body.id = object.id;
                    body.x = object.rect.x + static_cast<float>(solid.x) * world_tile_width;
                    body.y = object.rect.y + static_cast<float>(solid.y) * world_tile_height;
                    body.width = static_cast<float>(solid.width) * world_tile_width;
                    body.height = static_cast<float>(solid.height) * world_tile_height;
                    body.layer = object.tilemap_collision_layer;
                    body.mask = object.tilemap_collision_mask;
                    body.has_collider = true;
                    physics_bodies.push_back(std::move(body));
                }
            }
            indivolp::step_physics_2d(physics_bodies, gravity, dt);
            for (std::size_t i = 0; i < objects.size(); ++i) {
                objects[i].rect.x = physics_bodies[i].x;
                objects[i].rect.y = physics_bodies[i].y;
                objects[i].vx = physics_bodies[i].velocity_x;
                objects[i].vy = physics_bodies[i].velocity_y;
                objects[i].grounded = physics_bodies[i].grounded;
            }

            // Trigger and solid overlap pairs are calculated for every collider pair.
            for (auto& object : objects) {
                object.previous_overlaps = object.overlaps;
                object.previous_overlap_tags = object.overlap_tags;
                object.overlaps.clear();
                object.overlap_tags.clear();
            }
            for (std::size_t i = 0; i < objects.size(); ++i) {
                if (!objects[i].has_collider) continue;
                for (std::size_t j = i + 1; j < objects.size(); ++j) {
                    if (!objects[j].has_collider) continue;
                    if (!indivolp::collision_filter_allows(physics_bodies[i], physics_bodies[j]) ||
                        !indivolp::aabb_overlaps(physics_bodies[i], physics_bodies[j])) continue;
                    objects[i].overlaps.push_back(objects[j].id);
                    objects[j].overlaps.push_back(objects[i].id);
                    objects[i].overlap_tags[objects[j].id] = objects[j].tag;
                    objects[j].overlap_tags[objects[i].id] = objects[i].tag;
                }
            }

            std::vector<SpawnRequest> spawn_requests;
            std::unordered_set<std::string> pending_destroy;
            std::string pending_scene;

            // Each script receives services bound to its own object and the active scene.
            for (auto& object : objects) {
                if (!object.script || pending_destroy.contains(object.id)) continue;

                indivolp::render3d::Instance* object3d = nullptr;
                indivolp::physics3d::Body* body3d = nullptr;
                std::size_t object3d_index = 0;
                std::size_t body3d_index = std::numeric_limits<std::size_t>::max();
                const bool has_mesh3d = std::find(object.style_components.begin(),
                    object.style_components.end(), "MeshRenderer3D") != object.style_components.end();
                if (has_mesh3d) {
                    auto found3d = std::find_if(scene_3d.instances.begin(), scene_3d.instances.end(),
                        [&](const auto& candidate) {
                            return !candidate.id.empty() && candidate.id == object.id;
                        });
                    if (found3d == scene_3d.instances.end()) {
                        found3d = std::find_if(scene_3d.instances.begin(), scene_3d.instances.end(),
                            [&](const auto& candidate) { return candidate.name == object.name; });
                    }
                    if (found3d != scene_3d.instances.end()) {
                        object3d_index = static_cast<std::size_t>(
                            std::distance(scene_3d.instances.begin(), found3d));
                        object3d = &*found3d;
                        const auto found_body = std::find_if(scene_3d_physics_bodies.begin(),
                            scene_3d_physics_bodies.end(), [&](const auto& body) {
                                return body.instance_index == object3d_index;
                            });
                        if (found_body != scene_3d_physics_bodies.end()) {
                            body3d_index = static_cast<std::size_t>(
                                std::distance(scene_3d_physics_bodies.begin(), found_body));
                            body3d = &*found_body;
                        }
                    }
                }

                IndivoContext context;
                context.x = &object.rect.x;
                context.y = &object.rect.y;
                context.width = &object.rect.w;
                context.height = &object.rect.h;
                context.velocity_x = &object.vx;
                context.velocity_y = &object.vy;
                context.mass = &object.mass;
                context.has_rigidbody = &object.has_rigidbody;
                context.grounded = &object.grounded;
                if (object3d) {
                    auto sync_body3d_position = [&]() {
                        if (!body3d) return;
                        body3d->position = {
                            object3d->transform.position.x + body3d->offset.x,
                            object3d->transform.position.y + body3d->offset.y,
                            object3d->transform.position.z + body3d->offset.z
                        };
                    };
                    context.transform3d_set_position = [&](float x, float y, float z) {
                        object3d->transform.position = {x, y, z};
                        sync_body3d_position();
                    };
                    context.transform3d_move = [&](float x, float y, float z) {
                        object3d->transform.position.x += x;
                        object3d->transform.position.y += y;
                        object3d->transform.position.z += z;
                        sync_body3d_position();
                    };
                    context.transform3d_set_rotation = [&](float x, float y, float z) {
                        object3d->transform.rotation_degrees = {x, y, z};
                    };
                    context.transform3d_rotate = [&](float x, float y, float z) {
                        object3d->transform.rotation_degrees.x += x;
                        object3d->transform.rotation_degrees.y += y;
                        object3d->transform.rotation_degrees.z += z;
                    };
                    context.transform3d_set_scale = [&](float x, float y, float z) {
                        const auto old_scale = object3d->transform.scale;
                        object3d->transform.scale = {x, y, z};
                        if (body3d) {
                            const float rx = std::abs(x) / std::max(0.0001f, std::abs(old_scale.x));
                            const float ry = std::abs(y) / std::max(0.0001f, std::abs(old_scale.y));
                            const float rz = std::abs(z) / std::max(0.0001f, std::abs(old_scale.z));
                            if (body3d->shape == indivolp::physics3d::ColliderShape::Box) {
                                body3d->half_extents.x *= rx;
                                body3d->half_extents.y *= ry;
                                body3d->half_extents.z *= rz;
                            } else {
                                body3d->radius *= std::max({rx, ry, rz});
                            }
                            sync_body3d_position();
                        }
                    };
                    context.mesh3d_set_visible = [&](bool visible) {
                        object3d->visible = visible;
                    };
                }
                if (body3d) {
                    context.physics3d_overlaps = [&](const std::string& id) {
                        auto other = std::find_if(scene_3d.instances.begin(), scene_3d.instances.end(),
                            [&](const auto& candidate) {
                                return (!candidate.id.empty() && candidate.id == id) || candidate.name == id;
                            });
                        if (other == scene_3d.instances.end()) return false;
                        const auto other_index = static_cast<std::size_t>(
                            std::distance(scene_3d.instances.begin(), other));
                        const auto other_body = std::find_if(scene_3d_physics_bodies.begin(),
                            scene_3d_physics_bodies.end(), [&](const auto& candidate) {
                                return candidate.instance_index == other_index;
                            });
                        return other_body != scene_3d_physics_bodies.end() &&
                               indivolp::physics3d::overlaps(*body3d, *other_body);
                    };
                    context.physics3d_overlap_count = [&]() {
                        if (body3d_index >= scene_3d_physics_bodies.size()) return 0;
                        const auto contacts = indivolp::physics3d::detect_contacts(scene_3d_physics_bodies);
                        return static_cast<int>(std::count_if(contacts.begin(), contacts.end(),
                            [&](const auto& contact) {
                                return contact.first == body3d_index || contact.second == body3d_index;
                            }));
                    };
                }
                if (body3d && body3d->dynamic) {
                    context.body3d_add_force = [&](float x, float y, float z) {
                        const float inverse_mass = 1.0f / std::max(0.001f, body3d->mass);
                        body3d->velocity.x += x * dt * inverse_mass;
                        body3d->velocity.y += y * dt * inverse_mass;
                        body3d->velocity.z += z * dt * inverse_mass;
                    };
                    context.body3d_apply_impulse = [&](float x, float y, float z) {
                        const float inverse_mass = 1.0f / std::max(0.001f, body3d->mass);
                        body3d->velocity.x += x * inverse_mass;
                        body3d->velocity.y += y * inverse_mass;
                        body3d->velocity.z += z * inverse_mass;
                    };
                    context.body3d_set_velocity = [&](float x, float y, float z) {
                        body3d->velocity = {x, y, z};
                    };
                }

                auto refresh_camera3d_angles = [&]() {
                    const auto direction = indivolp::render3d::Vec3{
                        scene_3d.camera.target.x - scene_3d.camera.position.x,
                        scene_3d.camera.target.y - scene_3d.camera.position.y,
                        scene_3d.camera.target.z - scene_3d.camera.position.z
                    };
                    const float distance = std::sqrt(direction.x * direction.x +
                        direction.y * direction.y + direction.z * direction.z);
                    if (distance > 1.0e-5f) {
                        camera_3d_controls.yaw = std::atan2(direction.x, direction.z);
                        camera_3d_controls.pitch = std::asin(std::clamp(
                            direction.y / distance, -0.999f, 0.999f));
                    }
                };
                if (!scene_3d.instances.empty()) {
                    context.camera3d_set_position = [&](float x, float y, float z) {
                        const float dx = x - scene_3d.camera.position.x;
                        const float dy = y - scene_3d.camera.position.y;
                        const float dz = z - scene_3d.camera.position.z;
                        scene_3d.camera.position = {x, y, z};
                        scene_3d.camera.target.x += dx;
                        scene_3d.camera.target.y += dy;
                        scene_3d.camera.target.z += dz;
                        refresh_camera3d_angles();
                    };
                    context.camera3d_move = [&](float x, float y, float z) {
                        scene_3d.camera.position.x += x;
                        scene_3d.camera.position.y += y;
                        scene_3d.camera.position.z += z;
                        scene_3d.camera.target.x += x;
                        scene_3d.camera.target.y += y;
                        scene_3d.camera.target.z += z;
                    };
                    context.camera3d_look_at = [&](float x, float y, float z) {
                        scene_3d.camera.target = {x, y, z};
                        refresh_camera3d_angles();
                    };
                    context.camera3d_set_fov = [&](float fov) {
                        scene_3d.camera.fov_degrees = std::clamp(fov, 10.0f, 150.0f);
                    };
                }


                if (object.has_rigidbody && object.dynamic) {
                    context.body_add_force = [&](float force_x, float force_y) {
                        const float inverse_mass = 1.0f / std::max(0.001f, object.mass);
                        object.vx += force_x * dt * inverse_mass;
                        object.vy += force_y * dt * inverse_mass;
                    };
                    context.body_apply_impulse = [&](float impulse_x, float impulse_y) {
                        const float inverse_mass = 1.0f / std::max(0.001f, object.mass);
                        object.vx += impulse_x * inverse_mass;
                        object.vy += impulse_y * inverse_mass;
                    };
                    context.body_set_velocity = [&](float velocity_x, float velocity_y) {
                        object.vx = velocity_x;
                        object.vy = velocity_y;
                    };
                }
                context.keys_down = keys;
                context.keys_previous = previous_keys.data();
                context.mouse_down = &mouse_down;
                context.mouse_previous = &previous_mouse_down;
                context.mouse_x = mouse_x;
                context.mouse_y = mouse_y;
                context.mouse_wheel_x = mouse_wheel_x;
                context.mouse_wheel_y = mouse_wheel_y;
                context.mouse_button_down = [&](const std::string& name) {
                    const int index = mouse_button_index(name);
                    return index >= 0 && mouse_buttons[static_cast<std::size_t>(index)];
                };
                context.mouse_button_just_pressed = [&](const std::string& name) {
                    const int index = mouse_button_index(name);
                    return index >= 0 && mouse_buttons[static_cast<std::size_t>(index)] &&
                           !previous_mouse_buttons[static_cast<std::size_t>(index)];
                };
                context.mouse_button_just_released = [&](const std::string& name) {
                    const int index = mouse_button_index(name);
                    return index >= 0 && !mouse_buttons[static_cast<std::size_t>(index)] &&
                           previous_mouse_buttons[static_cast<std::size_t>(index)];
                };
                context.mouse_world_x = mouse_world_x;
                context.mouse_world_y = mouse_world_y;
                context.camera_x = &camera_x;
                context.camera_y = &camera_y;
                context.camera_zoom = &camera_zoom;
                context.sprite_play = [&](const std::string& name) {
                    return play_sprite_animation(object, name);
                };
                context.sprite_stop = [&]() { object.animation_playing = false; };
                context.sprite_set_frame = [&](int index) { return set_sprite_frame(object, index); };
                context.sprite_flip_x = [&](bool value) { object.flip_x = value; };
                context.sprite_flip_y = [&](bool value) { object.flip_y = value; };
                context.sprite_set_rotation = [&](float value) { object.rotation_degrees = value; };
                context.sprite_set_visible = [&](bool value) { object.visible = value; };
                if (object.has_particle_emitter) {
                    context.particles_burst = [&](int count) {
                        indivolp::burst_particles(object.particle_emitter,
                            object.rect.x + object.rect.w * 0.5f,
                            object.rect.y + object.rect.h * 0.5f,
                            count, random_engine);
                    };
                    context.particles_set_emitting = [&](bool value) {
                        object.particle_emitter.emitting = value;
                    };
                    context.particles_set_rate = [&](float value) {
                        object.particle_emitter.emission_rate = std::clamp(value, 0.0f, 10000.0f);
                    };
                    context.particles_clear = [&]() {
                        object.particle_emitter.particles.clear();
                        object.particle_emitter.emission_accumulator = 0.0f;
                    };
                }
                context.action_down = [&](const std::string& action) {
                    return indivolp::input_action_down(input_actions, keys, action);
                };
                context.action_just_pressed = [&](const std::string& action) {
                    return indivolp::input_action_just_pressed(input_actions, keys, previous_keys.data(), action);
                };
                context.action_just_released = [&](const std::string& action) {
                    return indivolp::input_action_just_released(input_actions, keys, previous_keys.data(), action);
                };
                context.object_id = object.id;
                context.object_name = object.name;
                context.object_tag = object.tag;
                context.delta_time = dt;
                context.elapsed_time = elapsed_time;
                context.real_delta_time = real_dt;
                context.real_elapsed_time = real_elapsed_time;
                context.time_scale = &time_scale;
                context.fields = &object.fields;
                context.save_get = [&](const std::string& key, const IndivoValue& fallback) {
                    return save_data->get(key, fallback);
                };
                context.save_set = [&](const std::string& key, const IndivoValue& value) {
                    save_data->set(key, value);
                };
                context.save_has = [&](const std::string& key) { return save_data->has(key); };
                context.save_delete = [&](const std::string& key) { return save_data->erase(key); };
                context.save_clear = [&]() { save_data->clear(); };
                context.save_flush = [&]() { save_data->flush(); };
                if (object.has_button) {
                    context.ui_is_hovered = [&]() { return object.button_hovered; };
                    context.ui_is_pressed = [&]() { return object.button_pressed; };
                    context.ui_just_clicked = [&]() { return object.button_just_clicked; };
                    context.ui_just_released = [&]() { return object.button_just_released; };
                    context.ui_set_enabled = [&](bool enabled) { object.button_enabled = enabled; };
                }
                if (object.has_text_renderer) {
                    context.text_set = [&](const std::string& value) {
                        object.text = value;
                        object.text_dirty = true;
                    };
                    context.text_set_color = [&](float red, float green, float blue, float alpha) {
                        object.text_color = {
                            static_cast<Uint8>(std::clamp(static_cast<int>(red), 0, 255)),
                            static_cast<Uint8>(std::clamp(static_cast<int>(green), 0, 255)),
                            static_cast<Uint8>(std::clamp(static_cast<int>(blue), 0, 255)),
                            static_cast<Uint8>(std::clamp(static_cast<int>(alpha), 0, 255))
                        };
                        object.text_dirty = true;
                    };
                    context.text_set_wrap_width = [&](int value) {
                        object.text_wrap_width = std::clamp(value, 0, 8192);
                        object.text_dirty = true;
                    };
                }

                context.overlaps_id = [&](const std::string& id) {
                    return std::find(object.overlaps.begin(), object.overlaps.end(), id) != object.overlaps.end();
                };
                context.overlaps_tag = [&](const std::string& tag) {
                    return std::any_of(object.overlaps.begin(), object.overlaps.end(), [&](const std::string& id) {
                        const auto found = std::find_if(objects.begin(), objects.end(), [&](const GameObject& candidate) {
                            return candidate.id == id;
                        });
                        return found != objects.end() && found->tag == tag;
                    });
                };
                context.first_overlap_tag = [&](const std::string& tag) -> std::string {
                    for (const auto& id : object.overlaps) {
                        const auto found = std::find_if(objects.begin(), objects.end(), [&](const GameObject& candidate) {
                            return candidate.id == id;
                        });
                        if (found != objects.end() && found->tag == tag) return id;
                    }
                    return {};
                };
                context.entered_id = [&](const std::string& id) {
                    const bool current = std::find(object.overlaps.begin(), object.overlaps.end(), id) != object.overlaps.end();
                    const bool previous = std::find(object.previous_overlaps.begin(), object.previous_overlaps.end(), id) != object.previous_overlaps.end();
                    return current && !previous;
                };
                context.entered_tag = [&](const std::string& tag) {
                    for (const auto& [id, current_tag] : object.overlap_tags) {
                        if (current_tag == tag &&
                            std::find(object.previous_overlaps.begin(), object.previous_overlaps.end(), id) == object.previous_overlaps.end())
                            return true;
                    }
                    return false;
                };
                context.exited_id = [&](const std::string& id) {
                    const bool was_there = std::find(object.previous_overlaps.begin(), object.previous_overlaps.end(), id) != object.previous_overlaps.end();
                    const bool still_here = std::find(object.overlaps.begin(), object.overlaps.end(), id) != object.overlaps.end();
                    return was_there && !still_here;
                };
                context.exited_tag = [&](const std::string& tag) {
                    for (const auto& [id, previous_tag] : object.previous_overlap_tags) {
                        if (previous_tag == tag &&
                            std::find(object.overlaps.begin(), object.overlaps.end(), id) == object.overlaps.end())
                            return true;
                    }
                    return false;
                };
                context.overlap_count = [&]() { return static_cast<int>(object.overlaps.size()); };
                context.raycast = [&](float origin_x, float origin_y, float direction_x,
                                      float direction_y, float maximum_distance,
                                      std::uint32_t layer_mask) {
                    const auto hit = indivolp::raycast_2d(
                        physics_bodies, origin_x, origin_y, direction_x, direction_y,
                        maximum_distance, layer_mask);
                    if (!hit) return IndivoRaycastHit{};
                    return IndivoRaycastHit{
                        true, hit->id, hit->distance, hit->point_x, hit->point_y,
                        hit->normal_x, hit->normal_y
                    };
                };
                context.object_exists = [&](const std::string& id) {
                    return std::any_of(objects.begin(), objects.end(), [&](const GameObject& candidate) {
                        return candidate.id == id && !pending_destroy.contains(id);
                    });
                };
                context.find_by_tag = [&](const std::string& tag) -> std::string {
                    const auto found = std::find_if(objects.begin(), objects.end(), [&](const GameObject& candidate) {
                        return candidate.tag == tag && !pending_destroy.contains(candidate.id);
                    });
                    return found == objects.end() ? std::string{} : found->id;
                };
                context.find_by_name = [&](const std::string& name) -> std::string {
                    const auto found = std::find_if(objects.begin(), objects.end(), [&](const GameObject& candidate) {
                        return candidate.name == name && !pending_destroy.contains(candidate.id);
                    });
                    return found == objects.end() ? std::string{} : found->id;
                };
                context.get_object_name = [&](const std::string& id) -> std::string {
                    const auto found = std::find_if(objects.begin(), objects.end(), [&](const GameObject& candidate) {
                        return candidate.id == id && !pending_destroy.contains(id);
                    });
                    return found == objects.end() ? std::string{} : found->name;
                };
                context.get_object_tag = [&](const std::string& id) -> std::string {
                    const auto found = std::find_if(objects.begin(), objects.end(), [&](const GameObject& candidate) {
                        return candidate.id == id && !pending_destroy.contains(id);
                    });
                    return found == objects.end() ? std::string{} : found->tag;
                };
                context.count_tag = [&](const std::string& tag) {
                    return static_cast<int>(std::count_if(objects.begin(), objects.end(), [&](const GameObject& candidate) {
                        return candidate.tag == tag && !pending_destroy.contains(candidate.id);
                    }));
                };
                context.destroy_tag = [&](const std::string& tag) {
                    int destroyed = 0;
                    for (const auto& candidate : objects) {
                        if (candidate.tag == tag && !pending_destroy.contains(candidate.id)) {
                            pending_destroy.insert(candidate.id);
                            ++destroyed;
                        }
                    }
                    return destroyed;
                };
                context.spawn = [&](const std::string& prefab_id, float x, float y) {
                    if (!scene.contains("prefabs") || !scene["prefabs"].is_object() ||
                        !scene["prefabs"].contains(prefab_id))
                        throw std::runtime_error("Unknown prefab id: " + prefab_id);
                    json instance = scene["prefabs"][prefab_id];
                    if (!instance.is_object()) throw std::runtime_error("Prefab must be a JSON object: " + prefab_id);
                    const std::string new_id = "runtime_" + std::to_string(next_id++);
                    instance["id"] = new_id;
                    if (!instance.contains("name")) instance["name"] = prefab_id;
                    if (!instance.contains("components") || !instance["components"].is_object())
                        instance["components"] = json::object();
                    if (!instance["components"].contains("Transform"))
                        instance["components"]["Transform"] = json::object();
                    instance["components"]["Transform"]["position"] = json::array({x, y});
                    spawn_requests.push_back({std::move(instance)});
                    return new_id;
                };
                context.destroy = [&](const std::string& id) {
                    const bool exists = std::any_of(objects.begin(), objects.end(), [&](const GameObject& candidate) {
                        return candidate.id == id;
                    });
                    if (exists) pending_destroy.insert(id);
                    return exists;
                };
                context.change_scene = [&](const std::string& path) {
                    safe_project_path(project.root, path, "Scene");
                    pending_scene = path;
                };
                context.timer = [&](const std::string& key, double seconds, bool once) {
                    if (seconds < 0.0) throw std::runtime_error("Timer duration cannot be negative");
                    if (once && object.fired_timers.contains(key)) return false;
                    auto found = object.timer_deadlines.find(key);
                    if (found == object.timer_deadlines.end()) {
                        object.timer_deadlines[key] = elapsed_time + seconds;
                        return false;
                    }
                    if (elapsed_time < found->second) return false;
                    if (once) object.fired_timers.insert(key);
                    else object.timer_deadlines[key] = elapsed_time + std::max(seconds, 0.001);
                    return true;
                };
                context.play_sound = [&](const std::string& path, float volume) {
                    const auto resolved = safe_project_path(project.root, path, "Audio");
                    if (!std::filesystem::is_regular_file(resolved))
                        throw std::runtime_error("Audio file not found: " + resolved.string());
                    audio.play(resolved, volume);
                };
                context.play_tone = [&](float frequency, float duration, float volume) {
                    audio.tone(frequency, duration, volume);
                };
                context.stop_sounds = [&]() { audio.stop_all(); };
                context.set_audio_volume = [&](float volume) { audio.set_master_volume(volume); };
                context.random_range = [&](double minimum, double maximum) {
                    if (minimum > maximum) std::swap(minimum, maximum);
                    std::uniform_real_distribution<double> distribution(minimum, maximum);
                    return distribution(random_engine);
                };

                try {
                    object.script->start(context);
                    object.script->update(context, dt);
                } catch (const std::exception& error) {
                    throw std::runtime_error("Indivo script error on '" + object.name + "' (" +
                                             object.script->path().string() + "): " + error.what());
                }
            }

            if (previous_mouse_down && !mouse_down)
                ui_capture_id.clear();

            // Deferred scene mutations avoid invalidating object/script references mid-update.
            // Textures are shared and owned by TextureCache; deleting an object must not free them.
            for (auto& object : objects) {
                if (pending_destroy.contains(object.id)) destroy_object_text(object);
            }
            std::erase_if(objects, [&](const GameObject& object) {
                return pending_destroy.contains(object.id);
            });

            for (auto& request : spawn_requests) {
                auto instance = load_object(request.data, project.root, renderer, texture_cache, font_cache, next_id);
                if (std::any_of(objects.begin(), objects.end(), [&](const GameObject& object) {
                    return object.id == instance.id;
                })) throw std::runtime_error("Spawn generated a duplicate object id: " + instance.id);
                apply_object_styles({&instance});
                objects.push_back(std::move(instance));
            }

            if (!pending_scene.empty()) {
                audio.stop_all();
                load_scene_by_path(pending_scene);
                pending_scene.clear();
            }

            background = read_color(scene.value("background", json::array({20, 24, 34})),
                                    SDL_Color{20, 24, 34, 255});
            gravity = scene.value("gravity", 900.0f);

            for (auto& object : objects) {
                if (object.has_particle_emitter) {
                    indivolp::update_particles(object.particle_emitter,
                        object.rect.x + object.rect.w * 0.5f,
                        object.rect.y + object.rect.h * 0.5f,
                        gravity, dt, random_engine);
                }
                if (!object.animation_playing) continue;
                auto* animation = find_animation(object, object.active_animation);
                if (!animation || animation->frames.empty()) {
                    object.animation_playing = false;
                    continue;
                }
                const double frame_duration = 1.0 / animation->fps;
                object.animation_accumulator += dt;
                const auto advance = static_cast<std::size_t>(object.animation_accumulator / frame_duration);
                if (advance == 0) continue;
                object.animation_accumulator -= static_cast<double>(advance) * frame_duration;
                if (animation->loop) {
                    object.animation_frame = (object.animation_frame + advance) % animation->frames.size();
                } else {
                    const std::size_t last = animation->frames.size() - 1;
                    if (advance >= last - std::min(last, object.animation_frame)) {
                        object.animation_frame = last;
                        object.animation_playing = false;
                    } else {
                        object.animation_frame += advance;
                    }
                }
                object.source_rect = animation->frames[object.animation_frame];
                object.has_source_rect = true;
            }

            SDL_SetRenderDrawColor(renderer, background.r, background.g, background.b, background.a);
            SDL_RenderClear(renderer);

            if (!scene_3d.instances.empty()) {
                if (!scene_3d_texture || scene_3d_texture_width != viewport_width ||
                    scene_3d_texture_height != viewport_height) {
                    if (scene_3d_texture) SDL_DestroyTexture(scene_3d_texture);
                    scene_3d_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                        SDL_TEXTUREACCESS_STREAMING, viewport_width, viewport_height);
                    if (!scene_3d_texture)
                        throw std::runtime_error("Cannot create 3D scene texture: " + std::string(SDL_GetError()));
                    SDL_SetTextureBlendMode(scene_3d_texture, SDL_BLENDMODE_NONE);
                    scene_3d_texture_width = viewport_width;
                    scene_3d_texture_height = viewport_height;
                    scene_3d_framebuffer.resize(viewport_width, viewport_height);
                }
                indivolp::render3d::render(scene_3d, scene_3d_framebuffer,
                    {background.r, background.g, background.b, background.a});
                if (!SDL_UpdateTexture(scene_3d_texture, nullptr,
                    scene_3d_framebuffer.pixels.data(), viewport_width * static_cast<int>(sizeof(std::uint32_t))))
                    throw std::runtime_error("Cannot upload 3D frame: " + std::string(SDL_GetError()));
                SDL_FRect destination{0.0f, 0.0f,
                    static_cast<float>(viewport_width), static_cast<float>(viewport_height)};
                SDL_RenderTexture(renderer, scene_3d_texture, nullptr, &destination);
            }

            std::vector<GameObject*> render_objects;
            render_objects.reserve(objects.size());
            for (auto& object : objects) render_objects.push_back(&object);
            std::stable_sort(render_objects.begin(), render_objects.end(),
                [](const GameObject* left, const GameObject* right) {
                    return left->sorting_order < right->sorting_order;
                });
            for (auto* object_ptr : render_objects) {
                auto& object = *object_ptr;
                rebuild_text_texture(object, renderer);
                if (!object.visible) continue;
                SDL_FRect screen_rect = object.screen_space
                    ? SDL_FRect{object.rect.x, object.rect.y, object.rect.w, object.rect.h}
                    : SDL_FRect{
                        (object.rect.x - camera_x) * camera_zoom + viewport_width * 0.5f,
                        (object.rect.y - camera_y) * camera_zoom + viewport_height * 0.5f,
                        object.rect.w * camera_zoom,
                        object.rect.h * camera_zoom
                    };
                SDL_Color render_color = object.color;
                if (object.has_button) {
                    if (!object.button_enabled) render_color = object.button_disabled_color;
                    else if (object.button_pressed) render_color = object.button_pressed_color;
                    else if (object.button_hovered) render_color = object.button_hover_color;
                    else render_color = object.button_normal_color;
                }
                const float visual_scale = object.screen_space ? 1.0f : camera_zoom;

                // CSS-like box-shadow: several translucent expanded rectangles approximate blur.
                if (object.shadow_color.a > 0) {
                    const float offset_x = object.shadow_offset_x * visual_scale;
                    const float offset_y = object.shadow_offset_y * visual_scale;
                    const float blur = object.shadow_blur * visual_scale;
                    const int layers = blur > 0.0f
                        ? std::clamp(static_cast<int>(std::ceil(blur / 3.0f)), 1, 8) : 0;
                    for (int layer = layers; layer >= 0; --layer) {
                        const float spread = layers == 0 ? 0.0f :
                            blur * static_cast<float>(layer + 1) / static_cast<float>(layers + 1);
                        SDL_FRect shadow_rect{
                            screen_rect.x + offset_x - spread * 0.5f,
                            screen_rect.y + offset_y - spread * 0.5f,
                            screen_rect.w + spread,
                            screen_rect.h + spread
                        };
                        const Uint8 alpha = static_cast<Uint8>(
                            static_cast<unsigned>(object.shadow_color.a) /
                            static_cast<unsigned>(layers + 1));
                        SDL_SetRenderDrawColor(renderer, object.shadow_color.r,
                            object.shadow_color.g, object.shadow_color.b, alpha);
                        SDL_RenderFillRect(renderer, &shadow_rect);
                    }
                }

                if (object.has_tilemap && object.tilemap_texture) {
                    SDL_SetTextureColorMod(object.tilemap_texture,
                        object.tilemap_color.r, object.tilemap_color.g, object.tilemap_color.b);
                    SDL_SetTextureAlphaMod(object.tilemap_texture, object.tilemap_color.a);

                    const float world_tile_width = static_cast<float>(object.tile_width) * object.tile_scale;
                    const float world_tile_height = static_cast<float>(object.tile_height) * object.tile_scale;
                    SDL_FRect source_rect{
                        0.0f, 0.0f,
                        static_cast<float>(object.tile_width),
                        static_cast<float>(object.tile_height)
                    };
                    SDL_FRect tile_rect{};
                    const float visible_left = object.screen_space ? 0.0f :
                        camera_x - static_cast<float>(viewport_width) / (2.0f * camera_zoom);
                    const float visible_right = object.screen_space ? static_cast<float>(viewport_width) :
                        camera_x + static_cast<float>(viewport_width) / (2.0f * camera_zoom);
                    const float visible_top = object.screen_space ? 0.0f :
                        camera_y - static_cast<float>(viewport_height) / (2.0f * camera_zoom);
                    const float visible_bottom = object.screen_space ? static_cast<float>(viewport_height) :
                        camera_y + static_cast<float>(viewport_height) / (2.0f * camera_zoom);
                    const int first_column = std::clamp(
                        static_cast<int>(std::floor((visible_left - object.rect.x) / world_tile_width)),
                        0, object.tilemap_width);
                    const int end_column = std::clamp(
                        static_cast<int>(std::ceil((visible_right - object.rect.x) / world_tile_width)),
                        0, object.tilemap_width);
                    const int first_row = std::clamp(
                        static_cast<int>(std::floor((visible_top - object.rect.y) / world_tile_height)),
                        0, object.tilemap_height);
                    const int end_row = std::clamp(
                        static_cast<int>(std::ceil((visible_bottom - object.rect.y) / world_tile_height)),
                        0, object.tilemap_height);
                    for (int row = first_row; row < end_row; ++row) {
                        for (int column = first_column; column < end_column; ++column) {
                            const int tile_id = object.tilemap_cells[
                                static_cast<std::size_t>(row) * static_cast<std::size_t>(object.tilemap_width) +
                                static_cast<std::size_t>(column)];
                            if (tile_id < 0) continue;

                            const int atlas_column = tile_id % object.tile_columns;
                            const int atlas_row = tile_id / object.tile_columns;
                            source_rect.x = static_cast<float>(atlas_column * object.tile_width);
                            source_rect.y = static_cast<float>(atlas_row * object.tile_height);

                            if (object.screen_space) {
                                tile_rect.x = object.rect.x + static_cast<float>(column) * world_tile_width;
                                tile_rect.y = object.rect.y + static_cast<float>(row) * world_tile_height;
                                tile_rect.w = world_tile_width;
                                tile_rect.h = world_tile_height;
                            } else {
                                tile_rect.x = (object.rect.x + static_cast<float>(column) * world_tile_width - camera_x) *
                                              camera_zoom + viewport_width * 0.5f;
                                tile_rect.y = (object.rect.y + static_cast<float>(row) * world_tile_height - camera_y) *
                                              camera_zoom + viewport_height * 0.5f;
                                tile_rect.w = world_tile_width * camera_zoom;
                                tile_rect.h = world_tile_height * camera_zoom;
                            }
                            SDL_RenderTexture(renderer, object.tilemap_texture, &source_rect, &tile_rect);
                        }
                    }
                }

                if (object.texture) {
                    SDL_SetTextureColorMod(object.texture, render_color.r, render_color.g, render_color.b);
                    SDL_SetTextureAlphaMod(object.texture, render_color.a);
                    const SDL_FlipMode flip =
                        static_cast<SDL_FlipMode>((object.flip_x ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE) |
                                                  (object.flip_y ? SDL_FLIP_VERTICAL : SDL_FLIP_NONE));
                    SDL_RenderTextureRotated(renderer, object.texture,
                        object.has_source_rect ? &object.source_rect : nullptr,
                        &screen_rect, object.rotation_degrees, nullptr, flip);
                } else if (object.draw_rect || object.has_button) {
                    SDL_SetRenderDrawColor(renderer, render_color.r, render_color.g, render_color.b, render_color.a);
                    SDL_RenderFillRect(renderer, &screen_rect);
                }

                if (object.border_width > 0.0f && object.border_color.a > 0) {
                    const float thickness = std::min(object.border_width * visual_scale,
                                                      std::min(screen_rect.w, screen_rect.h) * 0.5f);
                    SDL_SetRenderDrawColor(renderer, object.border_color.r,
                        object.border_color.g, object.border_color.b, object.border_color.a);
                    SDL_FRect border_top{screen_rect.x, screen_rect.y, screen_rect.w, thickness};
                    SDL_FRect border_bottom{screen_rect.x, screen_rect.y + screen_rect.h - thickness,
                                            screen_rect.w, thickness};
                    SDL_FRect border_left{screen_rect.x, screen_rect.y, thickness, screen_rect.h};
                    SDL_FRect border_right{screen_rect.x + screen_rect.w - thickness, screen_rect.y,
                                           thickness, screen_rect.h};
                    SDL_RenderFillRect(renderer, &border_top);
                    SDL_RenderFillRect(renderer, &border_bottom);
                    SDL_RenderFillRect(renderer, &border_left);
                    SDL_RenderFillRect(renderer, &border_right);
                }

                if (object.text_texture) {
                    const float text_width = static_cast<float>(object.text_width) * visual_scale;
                    const float text_height = static_cast<float>(object.text_height) * visual_scale;
                    float text_x = screen_rect.x;
                    if (object.text_align == "center")
                        text_x += (screen_rect.w - text_width) * 0.5f;
                    else if (object.text_align == "right")
                        text_x += screen_rect.w - text_width;
                    SDL_FRect text_rect{
                        text_x + object.text_offset_x * visual_scale,
                        screen_rect.y + object.text_offset_y * visual_scale,
                        text_width,
                        text_height
                    };
                    SDL_RenderTexture(renderer, object.text_texture, nullptr, &text_rect);
                }

                if (object.has_particle_emitter) {
                    for (const auto& particle : object.particle_emitter.particles) {
                        const float life_fraction = std::clamp(
                            1.0f - particle.age / std::max(0.01f, particle.lifetime), 0.0f, 1.0f);
                        const auto alpha = static_cast<Uint8>(
                            static_cast<float>(particle.color.a) * life_fraction);
                        const float size = particle.size * (object.screen_space ? 1.0f : camera_zoom);
                        SDL_FRect particle_rect = object.screen_space
                            ? SDL_FRect{particle.x - size * 0.5f, particle.y - size * 0.5f, size, size}
                            : SDL_FRect{
                                (particle.x - camera_x) * camera_zoom + viewport_width * 0.5f - size * 0.5f,
                                (particle.y - camera_y) * camera_zoom + viewport_height * 0.5f - size * 0.5f,
                                size, size
                            };
                        SDL_SetRenderDrawColor(renderer, particle.color.r, particle.color.g,
                                               particle.color.b, alpha);
                        SDL_RenderFillRect(renderer, &particle_rect);
                    }
                }
            }
            SDL_RenderPresent(renderer);

            audio.update(real_dt);
            for (std::size_t i = 0; i < previous_keys.size(); ++i)
                previous_keys[i] = keys[i];
            previous_mouse_down = mouse_down;
            previous_mouse_buttons = mouse_buttons;
        }

        if (save_data) save_data->flush();
        destroy_all_objects();
        texture_cache.clear();
        font_cache.clear();
        audio.shutdown();
        if (scene_3d_texture) SDL_DestroyTexture(scene_3d_texture);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Runtime error: " << error.what() << "\n";
        if (save_data && save_data->dirty()) {
            try { save_data->flush(); }
            catch (const std::exception& save_error) {
                std::cerr << "Save warning: " << save_error.what() << "\n";
            }
        }
        for (auto& object : objects) destroy_object_text(object);
        objects.clear();
        texture_cache.clear();
        font_cache.clear();
        audio.shutdown();
        if (scene_3d_texture) SDL_DestroyTexture(scene_3d_texture);
        if (renderer) SDL_DestroyRenderer(renderer);
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
}
