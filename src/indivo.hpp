#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <variant>

using IndivoValue = std::variant<double, bool, std::string>;

struct IndivoRaycastHit {
    bool hit = false;
    std::string object_id;
    float distance = -1.0f;
    float point_x = 0.0f;
    float point_y = 0.0f;
    float normal_x = 0.0f;
    float normal_y = 0.0f;
};

struct IndivoContext {
    float* x = nullptr;
    float* y = nullptr;
    float* width = nullptr;
    float* height = nullptr;
    float* velocity_x = nullptr;
    float* velocity_y = nullptr;
    float* mass = nullptr;
    bool* has_rigidbody = nullptr;
    bool* grounded = nullptr;
    const bool* keys_down = nullptr;
    const bool* keys_previous = nullptr;
    std::function<bool(const std::string&)> action_down;
    std::function<bool(const std::string&)> action_just_pressed;
    std::function<bool(const std::string&)> action_just_released;
    const bool* mouse_down = nullptr;
    const bool* mouse_previous = nullptr;
    float mouse_x = 0.0f;
    float mouse_y = 0.0f;
    float mouse_world_x = 0.0f;
    float mouse_world_y = 0.0f;
    float* camera_x = nullptr;
    float* camera_y = nullptr;
    float* camera_zoom = nullptr;
    std::string object_id;
    std::string object_name;
    std::string object_tag;
    double delta_time = 0.0;
    double elapsed_time = 0.0;
    double real_delta_time = 0.0;
    double real_elapsed_time = 0.0;
    float* time_scale = nullptr;
    std::unordered_map<std::string, IndivoValue>* fields = nullptr;

    std::function<bool(const std::string&)> overlaps_id;
    std::function<bool(const std::string&)> overlaps_tag;
    std::function<std::string(const std::string&)> first_overlap_tag;
    std::function<bool(const std::string&)> entered_id;
    std::function<bool(const std::string&)> entered_tag;
    std::function<bool(const std::string&)> exited_id;
    std::function<bool(const std::string&)> exited_tag;
    std::function<bool(const std::string&)> mouse_button_down;
    std::function<bool(const std::string&)> mouse_button_just_pressed;
    std::function<bool(const std::string&)> mouse_button_just_released;
    float mouse_wheel_x = 0.0f;
    float mouse_wheel_y = 0.0f;
    std::function<int()> overlap_count;
    std::function<IndivoRaycastHit(float, float, float, float, float, std::uint32_t)> raycast;
    std::function<void(float, float)> body_add_force;
    std::function<void(float, float)> body_apply_impulse;
    std::function<void(float, float)> body_set_velocity;
    std::function<bool(const std::string&)> object_exists;
    std::function<std::string(const std::string&)> find_by_tag;
    std::function<std::string(const std::string&)> find_by_name;
    std::function<std::string(const std::string&)> get_object_name;
    std::function<std::string(const std::string&)> get_object_tag;
    std::function<int(const std::string&)> count_tag;
    std::function<int(const std::string&)> destroy_tag;
    std::function<std::string(const std::string&, float, float)> spawn;
    std::function<bool(const std::string&)> destroy;
    std::function<void(const std::string&)> change_scene;
    std::function<bool(const std::string&, double, bool)> timer;
    std::function<void(const std::string&, float)> play_sound;
    std::function<void(float, float, float)> play_tone;
    std::function<void()> stop_sounds;
    std::function<void(float)> set_audio_volume;
    std::function<double(double, double)> random_range;
    std::function<bool(const std::string&)> sprite_play;
    std::function<void()> sprite_stop;
    std::function<bool(int)> sprite_set_frame;
    std::function<void(bool)> sprite_flip_x;
    std::function<void(bool)> sprite_flip_y;
    std::function<void(float)> sprite_set_rotation;
    std::function<void(bool)> sprite_set_visible;
    std::function<void(int)> particles_burst;
    std::function<void(bool)> particles_set_emitting;
    std::function<void(float)> particles_set_rate;
    std::function<void()> particles_clear;
    std::function<IndivoValue(const std::string&, const IndivoValue&)> save_get;
    std::function<void(const std::string&, const IndivoValue&)> save_set;
    std::function<bool(const std::string&)> save_has;
    std::function<bool(const std::string&)> save_delete;
    std::function<void()> save_clear;
    std::function<void()> save_flush;
    std::function<void(const std::string&)> text_set;
    std::function<void(float, float, float, float)> text_set_color;
    std::function<void(int)> text_set_wrap_width;
    std::function<bool()> ui_is_hovered;
    std::function<bool()> ui_is_pressed;
    std::function<bool()> ui_just_clicked;
    std::function<bool()> ui_just_released;
    std::function<void(bool)> ui_set_enabled;

    // 3D transform, camera and rigidbody services. Unavailable on non-3D objects.
    std::function<void(float, float, float)> transform3d_set_position;
    std::function<void(float, float, float)> transform3d_move;
    std::function<void(float, float, float)> transform3d_set_rotation;
    std::function<void(float, float, float)> transform3d_rotate;
    std::function<void(float, float, float)> transform3d_set_scale;
    std::function<void(bool)> mesh3d_set_visible;
    std::function<void(float, float, float)> body3d_add_force;
    std::function<void(float, float, float)> body3d_apply_impulse;
    std::function<void(float, float, float)> body3d_set_velocity;
    std::function<bool(const std::string&)> physics3d_overlaps;
    std::function<int()> physics3d_overlap_count;
    std::function<void(float, float, float)> camera3d_set_position;
    std::function<void(float, float, float)> camera3d_move;
    std::function<void(float, float, float)> camera3d_look_at;
    std::function<void(float)> camera3d_set_fov;
};

class IndivoScript {
public:
    static std::unique_ptr<IndivoScript> load(const std::filesystem::path& path);
    ~IndivoScript();

    IndivoScript(IndivoScript&&) noexcept;
    IndivoScript& operator=(IndivoScript&&) noexcept;
    IndivoScript(const IndivoScript&) = delete;
    IndivoScript& operator=(const IndivoScript&) = delete;

    void start(IndivoContext& context);
    void update(IndivoContext& context, float delta_time);
    const std::filesystem::path& path() const;

private:
    struct Impl;
    explicit IndivoScript(std::unique_ptr<Impl> impl);
    std::unique_ptr<Impl> impl_;
};
