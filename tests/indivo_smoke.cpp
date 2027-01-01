#include "indivo.hpp"
#include <SDL3/SDL.h>
#include <stdexcept>

#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <unordered_map>

static std::filesystem::path write_temp_script(const std::string& name, const std::string& source) {
    const auto path = std::filesystem::temp_directory_path() / name;
    std::ofstream output(path, std::ios::binary);
    if (!output) throw std::runtime_error("Unable to create temporary Indivo test script");
    output << source;
    return path;
}

static double field_number(const std::unordered_map<std::string, IndivoValue>& fields,
                           const std::string& name) {
    const auto found = fields.find(name);
    assert(found != fields.end());
    assert(std::holds_alternative<double>(found->second));
    return std::get<double>(found->second);
}

static void test_python_style() {
    const auto path = write_temp_script("indivo_python_smoke.indivo", R"INDIVO(
def start(self):
    self.score = 0
    self.health = 3
    for i in range(0, 4):
        self.score += i
    while self.health > 1:
        self.health -= 1

def update(self, dt):
    self.score += Math.floor(dt * 10)
    self.velocity_x += 2
    if Physics2D.overlaps_tag("coin"):
        self.caught = 1
    if Timer.every("test-timer", 0.5):
        self.timer_hit = 1
    spawned = Scene.spawn("coin", 10, 20)
    if spawned != "":
        self.spawned = 1
    Audio.tone(440, 0.1, 0.25)
)INDIVO");

    float x = 0, y = 0, width = 32, height = 32, vx = 5, vy = 0;
    bool grounded = false;
    bool keys[SDL_SCANCODE_COUNT]{};
    bool previous[SDL_SCANCODE_COUNT]{};
    bool mouse = false, previous_mouse = false;
    std::unordered_map<std::string, IndivoValue> fields;
    int spawn_calls = 0, tone_calls = 0;

    IndivoContext context;
    context.x = &x; context.y = &y; context.width = &width; context.height = &height;
    context.velocity_x = &vx; context.velocity_y = &vy; context.grounded = &grounded;
    context.keys_down = keys; context.keys_previous = previous;
    context.mouse_down = &mouse; context.mouse_previous = &previous_mouse;
    context.object_id = "test_object"; context.object_name = "Test Object";
    context.fields = &fields; context.elapsed_time = 1.0;
    context.overlaps_tag = [](const std::string& tag) { return tag == "coin"; };
    context.timer = [](const std::string&, double, bool) { return true; };
    context.spawn = [&](const std::string& prefab, float sx, float sy) {
        assert(prefab == "coin"); assert(sx == 10); assert(sy == 20);
        ++spawn_calls; return std::string("coin_runtime_1");
    };
    context.play_tone = [&](float frequency, float duration, float volume) {
        assert(frequency == 440); assert(duration == 0.1f); assert(volume == 0.25f);
        ++tone_calls;
    };

    auto script = IndivoScript::load(path);
    script->start(context);
    script->update(context, 0.5f);

    assert(field_number(fields, "score") == 11.0);
    assert(field_number(fields, "health") == 1.0);
    assert(field_number(fields, "caught") == 1.0);
    assert(field_number(fields, "timer_hit") == 1.0);
    assert(field_number(fields, "spawned") == 1.0);
    assert(vx == 7.0f);
    assert(spawn_calls == 1);
    assert(tone_calls == 1);
    std::filesystem::remove(path);
}

static void test_luau_style() {
    const auto path = write_temp_script("indivo_luau_smoke.indivo", R"INDIVO(
function start(self)
    self.count = 0
    for i = 1, 3 do
        self.count += i
    end
end

function update(self, dt)
    self.velocity.x = -12
end
)INDIVO");

    float x = 0, y = 0, width = 20, height = 20, vx = 0, vy = 0;
    bool grounded = false;
    std::unordered_map<std::string, IndivoValue> fields;
    IndivoContext context;
    context.x = &x; context.y = &y; context.width = &width; context.height = &height;
    context.velocity_x = &vx; context.velocity_y = &vy; context.grounded = &grounded;
    context.object_id = "luau_test"; context.fields = &fields;

    auto script = IndivoScript::load(path);
    script->start(context);
    script->update(context, 1.0f);

    assert(field_number(fields, "count") == 6.0);
    assert(vx == -12.0f);
    std::filesystem::remove(path);
}

static void test_release_input_events() {
    const auto path = write_temp_script("indivo_release_input_smoke.indivo", R"INDIVO(
def update(self, dt):
    if Input.just_released("A"):
        self.key_released = 1
    if Input.just_mouse_released():
        self.mouse_released = 1
    if Input.mouse_button_down("RIGHT"):
        self.right_down = 1
    if Input.just_mouse_button_pressed("MIDDLE"):
        self.middle_pressed = 1
    if Input.just_mouse_button_released("X1"):
        self.x1_released = 1
    self.wheel_y = Input.mouse_wheel_y
)INDIVO");

    bool keys[SDL_SCANCODE_COUNT]{};
    bool previous[SDL_SCANCODE_COUNT]{};
    keys[SDL_SCANCODE_A] = false;
    previous[SDL_SCANCODE_A] = true;
    bool mouse_down = false;
    bool previous_mouse_down = true;
    std::unordered_map<std::string, IndivoValue> fields;
    IndivoContext context;
    context.keys_down = keys;
    context.keys_previous = previous;
    context.mouse_down = &mouse_down;
    context.mouse_previous = &previous_mouse_down;
    context.mouse_wheel_y = -2.0f;
    context.mouse_button_down = [](const std::string& button) { return button == "RIGHT"; };
    context.mouse_button_just_pressed = [](const std::string& button) { return button == "MIDDLE"; };
    context.mouse_button_just_released = [](const std::string& button) { return button == "X1"; };
    context.fields = &fields;
    auto script = IndivoScript::load(path);
    script->update(context, 0.016f);
    assert(field_number(fields, "key_released") == 1.0);
    assert(field_number(fields, "mouse_released") == 1.0);
    assert(field_number(fields, "right_down") == 1.0);
    assert(field_number(fields, "middle_pressed") == 1.0);
    assert(field_number(fields, "x1_released") == 1.0);
    assert(field_number(fields, "wheel_y") == -2.0);
    std::filesystem::remove(path);
}

static void test_particle_api() {
    const auto path = write_temp_script("indivo_particle_smoke.indivo", R"INDIVO(
def update(self, dt):
    Particles.burst(4)
    Particles.set_emitting(false)
    Particles.set_rate(25)
    Particles.clear()
)INDIVO");

    int burst_count = 0;
    bool emitting = true;
    float rate = 0.0f;
    int clear_count = 0;
    IndivoContext context;
    context.particles_burst = [&](int count) { burst_count += count; };
    context.particles_set_emitting = [&](bool value) { emitting = value; };
    context.particles_set_rate = [&](float value) { rate = value; };
    context.particles_clear = [&]() { ++clear_count; };

    auto script = IndivoScript::load(path);
    script->update(context, 0.016f);
    assert(burst_count == 4);
    assert(!emitting);
    assert(std::abs(rate - 25.0f) < 0.001f);
    assert(clear_count == 1);
    std::filesystem::remove(path);
}

static void test_raycast_indivo_api() {
    const auto path = write_temp_script("indivo_raycast_smoke.indivo", R"INDIVO(
def update(self, dt):
    self.hit_id = Physics2D.raycast_id(1, 2, 1, 0, 100)
    self.hit_distance = Physics2D.raycast_distance(1, 2, 1, 0, 100, 2)
    self.hit_x = Physics2D.raycast_x(1, 2, 1, 0, 100)
    self.hit_y = Physics2D.raycast_y(1, 2, 1, 0, 100)
    self.normal_x = Physics2D.raycast_normal_x(1, 2, 1, 0, 100)
    self.normal_y = Physics2D.raycast_normal_y(1, 2, 1, 0, 100)
    self.missing = Physics2D.raycast_id(1, 2, 1, 0, 1)
)INDIVO");

    std::unordered_map<std::string, IndivoValue> fields;
    IndivoContext context;
    context.fields = &fields;
    context.raycast = [](float x, float y, float dx, float dy, float distance, std::uint32_t mask) {
        assert(x == 1.0f && y == 2.0f && dx == 1.0f && dy == 0.0f);
        if (distance < 10.0f) return IndivoRaycastHit{};
        assert(mask == 2u || mask == 0xFFFFFFFFu);
        return IndivoRaycastHit{true, "wall_1", 9.0f, 10.0f, 2.0f, -1.0f, 0.0f};
    };

    auto script = IndivoScript::load(path);
    script->update(context, 0.016f);
    assert(std::get<std::string>(fields.at("hit_id")) == "wall_1");
    assert(field_number(fields, "hit_distance") == 9.0);
    assert(field_number(fields, "hit_x") == 10.0);
    assert(field_number(fields, "hit_y") == 2.0);
    assert(field_number(fields, "normal_x") == -1.0);
    assert(field_number(fields, "normal_y") == 0.0);
    assert(std::get<std::string>(fields.at("missing")).empty());
    std::filesystem::remove(path);
}

static void test_rigidbody_force_api() {
    const auto path = write_temp_script("indivo_rigidbody_force_smoke.indivo", R"INDIVO(
def update(self, dt):
    self.mass_value = self.mass
    if self.has_rigidbody:
        self.body_present = 1
    Rigidbody2D.add_force(10, 0)
    self.after_force = self.velocity_x
    Rigidbody2D.apply_impulse(4, 2)
    self.after_impulse = self.velocity_x
    Rigidbody2D.set_velocity(7, 8)
    self.final_x = self.velocity_x
    self.final_y = self.velocity_y
)INDIVO");

    float velocity_x = 0.0f;
    float velocity_y = 0.0f;
    float mass = 2.0f;
    bool has_rigidbody = true;
    std::unordered_map<std::string, IndivoValue> fields;
    IndivoContext context;
    context.fields = &fields;
    context.velocity_x = &velocity_x;
    context.velocity_y = &velocity_y;
    context.mass = &mass;
    context.has_rigidbody = &has_rigidbody;
    context.body_add_force = [&](float force_x, float force_y) {
        velocity_x += force_x * static_cast<float>(context.delta_time) / mass;
        velocity_y += force_y * static_cast<float>(context.delta_time) / mass;
    };
    context.body_apply_impulse = [&](float impulse_x, float impulse_y) {
        velocity_x += impulse_x / mass;
        velocity_y += impulse_y / mass;
    };
    context.body_set_velocity = [&](float x, float y) {
        velocity_x = x;
        velocity_y = y;
    };

    auto script = IndivoScript::load(path);
    script->update(context, 0.1f);
    assert(field_number(fields, "mass_value") == 2.0);
    assert(field_number(fields, "body_present") == 1.0);
    assert(std::abs(field_number(fields, "after_force") - 0.5) < 0.001);
    assert(std::abs(field_number(fields, "after_impulse") - 2.5) < 0.001);
    assert(field_number(fields, "final_x") == 7.0);
    assert(field_number(fields, "final_y") == 8.0);
    std::filesystem::remove(path);
}

static void test_input_action_map_api() {
    const auto path = write_temp_script("indivo_action_map_smoke.indivo", R"INDIVO(
def update(self, dt):
    if Input.action_down("move_right"):
        self.moving = 1
    if Input.action_just_pressed("jump"):
        self.jumped = 1
    if Input.action_just_released("jump"):
        self.jump_released = 1
    self.axis = Input.action_axis("move_left", "move_right")
)INDIVO");

    std::unordered_map<std::string, IndivoValue> fields;
    IndivoContext context;
    context.fields = &fields;
    context.action_down = [](const std::string& action) {
        return action == "move_right";
    };
    context.action_just_pressed = [](const std::string& action) {
        return action == "jump";
    };
    context.action_just_released = [](const std::string& action) {
        return action == "jump";
    };

    auto script = IndivoScript::load(path);
    script->update(context, 0.016f);
    assert(field_number(fields, "moving") == 1.0);
    assert(field_number(fields, "jumped") == 1.0);
    assert(field_number(fields, "jump_released") == 1.0);
    assert(field_number(fields, "axis") == 1.0);
    std::filesystem::remove(path);
}

static void test_expanded_math_api() {
    const auto path = write_temp_script("indivo_math_api_smoke.indivo", R"INDIVO(
def update(self, dt):
    self.power = Math.pow(2, 3)
    self.atan = Math.atan2(1, 0)
    self.logarithm = Math.log(2.718281828459045)
    self.distance = Math.distance(0, 0, 3, 4)
    self.approach = Math.move_towards(0, 5, 2)
    self.smooth = Math.smoothstep(0, 1, 0.5)
    self.radians = Math.deg_to_rad(180)
    self.degrees = Math.rad_to_deg(Math.pi)
    self.random_integer = Random.integer(1, 6)
    if Random.boolean():
        self.random_bool = 1
)INDIVO");

    std::unordered_map<std::string, IndivoValue> fields;
    IndivoContext context;
    context.fields = &fields;
    context.random_range = [](double minimum, double maximum) {
        if (minimum == 1.0 && maximum == 7.0) return 3.8;
        return 0.75;
    };

    auto script = IndivoScript::load(path);
    script->update(context, 0.016f);
    assert(field_number(fields, "power") == 8.0);
    assert(std::abs(field_number(fields, "atan") - 1.57079632679) < 0.0001);
    assert(std::abs(field_number(fields, "logarithm") - 1.0) < 0.0001);
    assert(field_number(fields, "distance") == 5.0);
    assert(field_number(fields, "approach") == 2.0);
    assert(field_number(fields, "smooth") == 0.5);
    assert(std::abs(field_number(fields, "radians") - 3.14159265359) < 0.0001);
    assert(std::abs(field_number(fields, "degrees") - 180.0) < 0.0001);
    assert(field_number(fields, "random_integer") == 3.0);
    assert(field_number(fields, "random_bool") == 1.0);
    std::filesystem::remove(path);
}

static void test_time_scale_and_pause_api() {
    const auto path = write_temp_script("indivo_time_scale_smoke.indivo", R"INDIVO(
def update(self, dt):
    self.scale_start = Time.scale
    self.delta = Time.delta
    self.real_delta = Time.real_delta
    self.real_elapsed = Time.real_elapsed
    Time.pause()
    self.paused = Time.is_paused
    Time.resume()
    self.resumed = Time.scale
    Time.set_scale(0.5)
    self.slow = Time.scale
    Time.scale = 2
    self.fast = Time.scale
)INDIVO");

    float scale = 1.0f;
    std::unordered_map<std::string, IndivoValue> fields;
    IndivoContext context;
    context.fields = &fields;
    context.time_scale = &scale;
    context.delta_time = 0.016;
    context.elapsed_time = 3.0;
    context.real_delta_time = 0.025;
    context.real_elapsed_time = 5.5;

    auto script = IndivoScript::load(path);
    script->update(context, 0.016f);
    assert(field_number(fields, "scale_start") == 1.0);
    assert(std::abs(field_number(fields, "delta") - 0.016) < 0.0001);
    assert(std::abs(field_number(fields, "real_delta") - 0.025) < 0.0001);
    assert(std::abs(field_number(fields, "real_elapsed") - 5.5) < 0.0001);
    assert(std::get<bool>(fields.at("paused")));
    assert(field_number(fields, "resumed") == 1.0);
    assert(field_number(fields, "slow") == 0.5);
    assert(field_number(fields, "fast") == 2.0);
    assert(scale == 2.0f);
    std::filesystem::remove(path);
}

static void test_text_and_button_ui_api() {
    const auto path = write_temp_script("indivo_text_button_smoke.indivo", R"INDIVO(
def update(self, dt):
    if UI.is_hovered():
        self.hovered = 1
    if UI.is_pressed():
        self.pressed = 1
    if UI.just_clicked():
        self.clicked = 1
        UI.set_text("Loading...")
    if UI.just_released():
        self.released = 1
    UI.set_text_color(255, 220, 90, 255)
    UI.set_wrap_width(240)
    UI.set_enabled(false)
)INDIVO");

    bool hovered = true, pressed = true, clicked = true, released = true;
    bool enabled = true;
    std::string text_value;
    float red = 0, green = 0, blue = 0, alpha = 0;
    int wrap_width = 0;

    std::unordered_map<std::string, IndivoValue> fields;
    IndivoContext context;
    context.fields = &fields;
    context.ui_is_hovered = [&]() { return hovered; };
    context.ui_is_pressed = [&]() { return pressed; };
    context.ui_just_clicked = [&]() { return clicked; };
    context.ui_just_released = [&]() { return released; };
    context.ui_set_enabled = [&](bool value) { enabled = value; };
    context.text_set = [&](const std::string& value) { text_value = value; };
    context.text_set_color = [&](float r, float g, float b, float a) {
        red = r; green = g; blue = b; alpha = a;
    };
    context.text_set_wrap_width = [&](int value) { wrap_width = value; };

    auto script = IndivoScript::load(path);
    script->update(context, 0.016f);
    assert(field_number(fields, "hovered") == 1.0);
    assert(field_number(fields, "pressed") == 1.0);
    assert(field_number(fields, "clicked") == 1.0);
    assert(field_number(fields, "released") == 1.0);
    assert(!enabled);
    assert(text_value == "Loading...");
    assert(red == 255 && green == 220 && blue == 90 && alpha == 255);
    assert(wrap_width == 240);
    std::filesystem::remove(path);
}

static void test_scene_query_api() {
    const auto path = write_temp_script("indivo_scene_query_smoke.indivo", R"INDIVO(
def update(self, dt):
    self.enemy = Scene.find_by_tag("enemy")
    self.named = Scene.find_by_name("Boss")
    self.enemy_name = Scene.get_name("enemy_1")
    self.enemy_tag = Scene.get_tag("enemy_1")
    self.enemy_count = Scene.count_tag("enemy")
    self.destroyed_count = Scene.destroy_tag("enemy")
)INDIVO");

    std::unordered_map<std::string, IndivoValue> fields;
    IndivoContext context;
    context.fields = &fields;
    context.find_by_tag = [](const std::string& tag) {
        return tag == "enemy" ? std::string("enemy_1") : std::string{};
    };
    context.find_by_name = [](const std::string& name) {
        return name == "Boss" ? std::string("boss_1") : std::string{};
    };
    context.get_object_name = [](const std::string& id) {
        return id == "enemy_1" ? std::string("Slime") : std::string{};
    };
    context.get_object_tag = [](const std::string& id) {
        return id == "enemy_1" ? std::string("enemy") : std::string{};
    };
    context.count_tag = [](const std::string& tag) { return tag == "enemy" ? 3 : 0; };
    context.destroy_tag = [](const std::string& tag) { return tag == "enemy" ? 3 : 0; };

    auto script = IndivoScript::load(path);
    script->update(context, 0.016f);
    assert(std::get<std::string>(fields.at("enemy")) == "enemy_1");
    assert(std::get<std::string>(fields.at("named")) == "boss_1");
    assert(std::get<std::string>(fields.at("enemy_name")) == "Slime");
    assert(std::get<std::string>(fields.at("enemy_tag")) == "enemy");
    assert(field_number(fields, "enemy_count") == 3.0);
    assert(field_number(fields, "destroyed_count") == 3.0);
    std::filesystem::remove(path);
}

static void test_collision_exit_events() {
    const auto path = write_temp_script("indivo_collision_exit_smoke.indivo", R"INDIVO(
def update(self, dt):
    if Physics2D.just_exited("wall_1"):
        self.left_wall = 1
    if Physics2D.just_exited_tag("hazard"):
        self.left_hazard = 1
)INDIVO");

    std::unordered_map<std::string, IndivoValue> fields;
    IndivoContext context;
    context.fields = &fields;
    context.exited_id = [](const std::string& id) { return id == "wall_1"; };
    context.exited_tag = [](const std::string& tag) { return tag == "hazard"; };

    auto script = IndivoScript::load(path);
    script->update(context, 0.016f);
    assert(field_number(fields, "left_wall") == 1.0);
    assert(field_number(fields, "left_hazard") == 1.0);
    std::filesystem::remove(path);
}

static void test_save_api() {
    const auto path = write_temp_script("indivo_save_smoke.indivo", R"INDIVO(
def update(self, dt):
    Save.set("coins", 25)
    Save.set("nickname", "Pilot")
    Save.set("music_enabled", true)
    if Save.has("coins"):
        self.coins = Save.get("coins", 0)
        self.nickname = Save.get("nickname", "")
        self.music_enabled = Save.get("music_enabled", false)
    if Save.delete("temporary"):
        self.deleted = 1
    Save.clear()
    Save.flush()
)INDIVO");

    std::unordered_map<std::string, IndivoValue> saved;
    saved["temporary"] = 1.0;
    int flush_count = 0;
    int clear_count = 0;
    std::unordered_map<std::string, IndivoValue> fields;
    IndivoContext context;
    context.fields = &fields;
    context.save_get = [&](const std::string& key, const IndivoValue& fallback) {
        const auto found = saved.find(key);
        return found == saved.end() ? fallback : found->second;
    };
    context.save_set = [&](const std::string& key, const IndivoValue& value) {
        saved[key] = value;
    };
    context.save_has = [&](const std::string& key) { return saved.contains(key); };
    context.save_delete = [&](const std::string& key) { return saved.erase(key) != 0; };
    context.save_clear = [&]() { saved.clear(); ++clear_count; };
    context.save_flush = [&]() { ++flush_count; };

    auto script = IndivoScript::load(path);
    script->update(context, 0.016f);
    assert(field_number(fields, "coins") == 25.0);
    assert(std::get<std::string>(fields.at("nickname")) == "Pilot");
    assert(std::get<bool>(fields.at("music_enabled")));
    assert(field_number(fields, "deleted") == 1.0);
    assert(saved.empty());
    assert(clear_count == 1);
    assert(flush_count == 1);
    std::filesystem::remove(path);
}

static void test_sprite_and_camera_api() {
    const auto path = write_temp_script("indivo_sprite_camera_smoke.indivo", R"INDIVO(
def start(self):
    Sprite.play("run")
    Camera.set_position(150, 90)
    Camera.set_zoom(2)
    Camera.x = Camera.x + 5

def update(self, dt):
    Sprite.set_frame(1)
    Sprite.flip_x(true)
    Sprite.flip_y(false)
    Sprite.set_rotation(45)
    Sprite.set_visible(false)
    Camera.move(10, -5)
    self.mouse_world = Input.mouse_world_x
)INDIVO");

    float camera_x = 0.0f, camera_y = 0.0f, camera_zoom = 1.0f;
    bool played = false, flipped_x = false, flipped_y = true, visible = true;
    bool stopped = false;
    int selected_frame = -1;
    float rotation = 0.0f;
    std::unordered_map<std::string, IndivoValue> fields;

    IndivoContext context;
    context.object_id = "sprite_test";
    context.fields = &fields;
    context.camera_x = &camera_x;
    context.camera_y = &camera_y;
    context.camera_zoom = &camera_zoom;
    context.mouse_world_x = 123.0f;
    context.sprite_play = [&](const std::string& name) { played = name == "run"; return played; };
    context.sprite_stop = [&]() { stopped = true; };
    context.sprite_set_frame = [&](int frame) { selected_frame = frame; return frame == 1; };
    context.sprite_flip_x = [&](bool value) { flipped_x = value; };
    context.sprite_flip_y = [&](bool value) { flipped_y = value; };
    context.sprite_set_rotation = [&](float value) { rotation = value; };
    context.sprite_set_visible = [&](bool value) { visible = value; };

    auto script = IndivoScript::load(path);
    script->start(context);
    script->update(context, 1.0f);

    assert(played);
    assert(camera_x == 165.0f);
    assert(camera_y == 85.0f);
    assert(camera_zoom == 2.0f);
    assert(selected_frame == 1);
    assert(flipped_x && !flipped_y);
    assert(rotation == 45.0f);
    assert(!visible);
    assert(field_number(fields, "mouse_world") == 123.0);
    assert(!stopped);
    std::filesystem::remove(path);
}


static void test_3d_gameplay_api() {
    const auto path = write_temp_script("indivo_3d_api_smoke.indivo", R"INDIVO(
def update(self, dt):
    Transform3D.set_position(1, 2, 3)
    Transform3D.move(1, 0, -1)
    Transform3D.set_rotation(0, 90, 0)
    Transform3D.rotate(0, 15, 0)
    Transform3D.set_scale(2, 2, 2)
    MeshRenderer3D.set_visible(false)
    Rigidbody3D.add_force(10, 0, 0)
    Rigidbody3D.apply_impulse(1, 2, 3)
    Rigidbody3D.set_velocity(4, 5, 6)
    if Physics3D.overlaps("wall"):
        self.touching = 1
    else:
        self.touching = 0
    self.contacts = Physics3D.overlap_count()
    Camera3D.set_position(0, 5, -10)
    Camera3D.move(1, 0, 0)
    Camera3D.look_at(0, 0, 0)
    Camera3D.set_fov(60)
)INDIVO");

    int transform_calls = 0, camera_calls = 0, physics_calls = 0;
    bool mesh_visible = true;
    std::unordered_map<std::string, IndivoValue> fields;
    IndivoContext context;
    context.fields = &fields;
    context.transform3d_set_position = [&](float x,float y,float z) {
        assert(x==1 && y==2 && z==3); ++transform_calls;
    };
    context.transform3d_move = [&](float x,float y,float z) {
        assert(x==1 && y==0 && z==-1); ++transform_calls;
    };
    context.transform3d_set_rotation = [&](float x,float y,float z) {
        assert(x==0 && y==90 && z==0); ++transform_calls;
    };
    context.transform3d_rotate = [&](float x,float y,float z) {
        assert(x==0 && y==15 && z==0); ++transform_calls;
    };
    context.transform3d_set_scale = [&](float x,float y,float z) {
        assert(x==2 && y==2 && z==2); ++transform_calls;
    };
    context.mesh3d_set_visible = [&](bool visible) { mesh_visible=visible; };
    context.body3d_add_force = [&](float x,float y,float z) {
        assert(x==10 && y==0 && z==0); ++physics_calls;
    };
    context.body3d_apply_impulse = [&](float x,float y,float z) {
        assert(x==1 && y==2 && z==3); ++physics_calls;
    };
    context.body3d_set_velocity = [&](float x,float y,float z) {
        assert(x==4 && y==5 && z==6); ++physics_calls;
    };
    context.physics3d_overlaps = [&](const std::string& id) { return id=="wall"; };
    context.physics3d_overlap_count = [&]() { return 2; };
    context.camera3d_set_position = [&](float x,float y,float z) {
        assert(x==0 && y==5 && z==-10); ++camera_calls;
    };
    context.camera3d_move = [&](float x,float y,float z) {
        assert(x==1 && y==0 && z==0); ++camera_calls;
    };
    context.camera3d_look_at = [&](float x,float y,float z) {
        assert(x==0 && y==0 && z==0); ++camera_calls;
    };
    context.camera3d_set_fov = [&](float fov) { assert(fov==60); ++camera_calls; };

    auto script = IndivoScript::load(path);
    script->update(context,0.016f);
    assert(transform_calls==5);
    assert(!mesh_visible);
    assert(physics_calls==3);
    assert(camera_calls==4);
    assert(field_number(fields,"touching")==1.0);
    assert(field_number(fields,"contacts")==2.0);
    std::filesystem::remove(path);
}

int main() {
    test_python_style();
    test_luau_style();
    test_release_input_events();
    test_particle_api();
    test_raycast_indivo_api();
    test_rigidbody_force_api();
    test_3d_gameplay_api();
    test_input_action_map_api();
    test_expanded_math_api();
    test_time_scale_and_pause_api();
    test_text_and_button_ui_api();
    test_scene_query_api();
    test_collision_exit_events();
    test_save_api();
    test_sprite_and_camera_api();
    std::cout << "Indivo smoke tests passed\n";
    return 0;
}
