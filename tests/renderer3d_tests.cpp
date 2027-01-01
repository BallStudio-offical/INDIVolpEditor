#include "renderer3d.hpp"

#include <cassert>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>

using namespace indivolp::render3d;

static std::size_t count_non_background(const Framebuffer& frame, std::uint32_t background) {
    std::size_t count = 0;
    for (const auto pixel : frame.pixels) if (pixel != background) ++count;
    return count;
}

static void test_cube_renders_and_depth_is_order_independent() {
    Framebuffer frame;
    frame.resize(96, 96);
    Scene scene;
    scene.camera.position = {0.0f, 0.0f, -5.0f};
    scene.camera.target = {0.0f, 0.0f, 0.0f};
    scene.camera.fov_degrees = 65.0f;

    Instance far_cube;
    far_cube.mesh = make_cube();
    far_cube.transform.position = {0.0f, 0.0f, 0.8f};
    far_cube.material.color = {20, 200, 30, 255};

    Instance near_cube;
    near_cube.mesh = make_cube();
    near_cube.transform.position = {0.0f, 0.0f, -0.6f};
    near_cube.material.color = {220, 30, 20, 255};

    scene.instances = {far_cube, near_cube};
    render(scene, frame, {5, 7, 9, 255});
    const std::uint32_t background = 0xFF050709u;
    assert(count_non_background(frame, background) > 300);
    const std::uint32_t center_front = frame.pixels[48u * 96u + 48u];
    assert(((center_front >> 16) & 0xFFu) > ((center_front >> 8) & 0xFFu));

    std::swap(scene.instances[0], scene.instances[1]);
    render(scene, frame, {5, 7, 9, 255});
    assert(frame.pixels[48u * 96u + 48u] == center_front);
}

static void test_primitives_and_framebuffer_limits() {
    assert(make_cube().indices.size() == 36);
    assert(make_plane().indices.size() == 6);
    const Mesh sphere = make_uv_sphere(12, 8);
    assert(!sphere.vertices.empty());
    assert(sphere.indices.size() == 12u * 8u * 6u);

    Framebuffer frame;
    bool rejected = false;
    try { frame.resize(5000, 5000); }
    catch (...) { rejected = true; }
    assert(rejected);
}


static void test_obj_loader_triangulates_and_resolves_negative_indices() {
    const auto path = std::filesystem::temp_directory_path() / "indivolp_renderer3d_test.obj";
    {
        std::ofstream out(path);
        out << "v -1 -1 0\n"
               "v 1 -1 0\n"
               "v 1 1 0\n"
               "v -1 1 0\n"
               "vt 0 0\n"
               "vt 1 0\n"
               "vt 1 1\n"
               "vt 0 1\n"
               "vn 0 0 1\n"
               "f -4/1/1 -3/2/1 -2/3/1 -1/4/1\n";
    }
    const Mesh mesh = load_obj(path);
    std::filesystem::remove(path);
    assert(mesh.vertices.size() == 4);
    assert(mesh.indices.size() == 6);
    assert(mesh.uvs.size() == mesh.vertices.size());
    assert(mesh.normals.size() == mesh.vertices.size());
    assert(mesh.uvs[2].x == 1.0f && mesh.uvs[2].y == 1.0f);
}

static void test_near_plane_clips_crossing_triangles() {
    Framebuffer frame;
    frame.resize(96, 96);
    Scene scene;
    scene.camera.position = {0.0f, 0.0f, 0.0f};
    scene.camera.target = {0.0f, 0.0f, 1.0f};
    scene.camera.near_plane = 0.1f;
    scene.camera.far_plane = 30.0f;
    scene.ambient_light = 1.0f;

    Instance triangle;
    triangle.mesh.vertices = {
        {-0.9f, -0.7f, 0.04f},
        { 0.9f, -0.7f, 2.0f},
        { 0.0f,  0.9f, 2.0f}
    };
    triangle.mesh.indices = {0, 1, 2};
    triangle.material.ambient = 1.0f;
    triangle.material.diffuse = 0.0f;
    triangle.material.color = {220, 80, 40, 255};
    scene.instances.push_back(triangle);
    render(scene, frame, {3, 5, 7, 255});
    assert(count_non_background(frame, 0xFF030507u) > 100);
}

static void test_uv_texture_is_sampled_and_alpha_blended() {
    Framebuffer frame;
    frame.resize(96, 96);
    Scene scene;
    scene.camera.position = {0.0f, 0.0f, -3.0f};
    scene.camera.target = {0.0f, 0.0f, 0.0f};
    scene.ambient_light = 1.0f;

    auto texture = std::make_shared<Texture2D>();
    texture->width = 2;
    texture->height = 2;
    texture->pixels = {
        Color{255,0,0,255}, Color{0,255,0,255},
        Color{0,0,255,255}, Color{255,255,255,255}
    };
    texture->repeat = false;

    Instance quad;
    quad.mesh.vertices = {
        {-1.0f,-1.0f,0.0f}, {1.0f,-1.0f,0.0f},
        {1.0f,1.0f,0.0f}, {-1.0f,1.0f,0.0f}
    };
    quad.mesh.indices = {0,1,2,0,2,3};
    quad.mesh.uvs = {{0,0},{1,0},{1,1},{0,1}};
    quad.mesh.normals = {{0,0,-1},{0,0,-1},{0,0,-1},{0,0,-1}};
    quad.material.ambient = 1.0f;
    quad.material.diffuse = 0.0f;
    quad.material.texture = texture;
    scene.instances.push_back(quad);

    render(scene, frame, {0,0,0,255});
    const std::uint32_t center = frame.pixels[48u * 96u + 48u];
    assert(center != 0xFF000000u);
    const auto red = (center >> 16) & 0xFFu;
    const auto green = (center >> 8) & 0xFFu;
    const auto blue = center & 0xFFu;
    assert(red > 20u && green > 20u && blue > 20u);
}

static void test_point_light_falls_off_with_distance() {
    Framebuffer near_frame;
    Framebuffer far_frame;
    near_frame.resize(64, 64);
    far_frame.resize(64, 64);
    Scene near_scene;
    near_scene.camera.position = {0,0,-4};
    near_scene.camera.target = {0,0,0};
    near_scene.ambient_light = 0.0f;
    Light point;
    point.type = LightType::Point;
    point.position = {0,0,-1};
    point.range = 12.0f;
    point.intensity = 1.0f;
    near_scene.lights.push_back(point);

    Instance surface;
    surface.mesh = make_plane();
    surface.transform.rotation_degrees = {-90,0,0};
    surface.material.ambient = 0.0f;
    surface.material.diffuse = 1.0f;
    surface.material.color = {255,255,255,255};
    near_scene.instances.push_back(surface);
    render(near_scene, near_frame, {0,0,0,255});

    near_scene.lights[0].position = {0,0,-3.5f};
    render(near_scene, far_frame, {0,0,0,255});
    const auto near_value = near_frame.pixels[32u * 64u + 32u] & 0xFFu;
    const auto far_value = far_frame.pixels[32u * 64u + 32u] & 0xFFu;
    assert(near_value > far_value);
}

int main() {
    test_cube_renders_and_depth_is_order_independent();
    test_primitives_and_framebuffer_limits();
    test_obj_loader_triangulates_and_resolves_negative_indices();
    test_near_plane_clips_crossing_triangles();
    test_uv_texture_is_sampled_and_alpha_blended();
    test_point_light_falls_off_with_distance();
    std::cout << "INDIVolp 3D renderer tests passed\n";
    return 0;
}
