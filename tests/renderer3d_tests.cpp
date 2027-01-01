#include "renderer3d.hpp"

#include <cassert>
#include <cstdint>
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

int main() {
    test_cube_renders_and_depth_is_order_independent();
    test_primitives_and_framebuffer_limits();
    std::cout << "INDIVolp 3D renderer tests passed\n";
    return 0;
}
