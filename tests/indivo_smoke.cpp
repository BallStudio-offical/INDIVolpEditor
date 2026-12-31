#include "indivo.hpp"
#include <SDL3/SDL.h>
#include <stdexcept>

#include <cassert>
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

int main() {
    test_python_style();
    test_luau_style();
    std::cout << "Indivo smoke tests passed\n";
    return 0;
}
