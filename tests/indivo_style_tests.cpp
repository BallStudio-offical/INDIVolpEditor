#include "indivo_style.hpp"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>
#include <vector>

using nlohmann::json;

static void write_file(const std::filesystem::path& path, const std::string& content) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream output(path, std::ios::binary);
    if (!output) throw std::runtime_error("Cannot write CSS test file");
    output << content;
}

static void test_selectors_cascade_variables_and_visual_properties(
    const std::filesystem::path& root) {
    write_file(root / "styles" / "ui.ivstyle", R"CSS(
/* selectors, variables, and CSS-like declarations */
:root {
    --accent: rgba(40, 120, 240, 0.8);
    --panel: hsl(210, 50%, 20%);
}
* { opacity: 0.95; }
SpriteRenderer { background-color: #112233; }
.score { fill: var(--accent); opacity: 0.5; }
.hud.score { border-color: #00aaff; }
#score-panel {
    width: 140px;
    min-height: 60px;
    max-width: 160px;
    height: 70px;
    left: 12px;
    top: 24px;
    rotation: 15deg;
    z-index: 12;
    visibility: hidden;
    pointer-events: none;
    border: 2px solid rgb(255, 0, 0);
    box-shadow-color: rgba(0, 0, 0, 0.4);
    box-shadow-offset-x: 3px;
    box-shadow-offset-y: 4px;
    box-shadow-blur: 6px;
}
.btn:normal { background-color: #101010; }
.btn:hover { background-color: #00ff00; }
#score-panel:pressed { background-color: #0000ff; }
#score-panel:disabled { background-color: #777777; }
TextRenderer[tag="enemy"] {
    font-size: 32px;
    text-align: center;
    text-color: #ffffff;
    text-offset-x: 5px;
    text-offset-y: 2px;
}
Tilemap2D.map { tilemap-color: #abcdef; }
)CSS");

    SDL_Color fill{1, 2, 3, 255};
    SDL_Color text{4, 5, 6, 255};
    SDL_Color tilemap{7, 8, 9, 255};
    SDL_Color normal{10, 11, 12, 255};
    SDL_Color hover{13, 14, 15, 255};
    SDL_Color pressed{16, 17, 18, 255};
    SDL_Color disabled{19, 20, 21, 255};
    SDL_Color border{22, 23, 24, 255};
    SDL_Color shadow{0, 0, 0, 0};
    float x = 0, y = 0, width = 100, height = 40, rotation = 0;
    float border_width = 0, shadow_x = 0, shadow_y = 0, shadow_blur = 0;
    float font_size = 24, text_offset_x = 0, text_offset_y = 0;
    int order = 0;
    bool visible = true, pointer_events = true;
    std::string text_align = "left";

    IndivoStyleTarget panel;
    panel.id = "score-panel";
    panel.name = "Score Panel";
    panel.tag = "enemy";
    panel.class_name = "hud score btn";
    panel.component_names = {"SpriteRenderer", "TextRenderer", "Button2D"};
    panel.color = &fill;
    panel.text_color = &text;
    panel.button_normal_color = &normal;
    panel.button_hover_color = &hover;
    panel.button_pressed_color = &pressed;
    panel.button_disabled_color = &disabled;
    panel.border_color = &border;
    panel.shadow_color = &shadow;
    panel.x = &x; panel.y = &y; panel.width = &width; panel.height = &height;
    panel.rotation = &rotation; panel.border_width = &border_width;
    panel.shadow_offset_x = &shadow_x; panel.shadow_offset_y = &shadow_y;
    panel.shadow_blur = &shadow_blur;
    panel.font_size = &font_size;
    panel.text_offset_x = &text_offset_x; panel.text_offset_y = &text_offset_y;
    panel.sorting_order = &order; panel.visible = &visible;
    panel.pointer_events = &pointer_events; panel.text_align = &text_align;
    panel.is_button = true; panel.is_text = true;

    SDL_Color score_fill{0, 0, 0, 255};
    IndivoStyleTarget score;
    score.id = "score-value";
    score.name = "Score";
    score.tag = "enemy";
    score.class_name = "score";
    score.component_names = {"SpriteRenderer"};
    score.color = &score_fill;

    SDL_Color map_color{0, 0, 0, 255};
    IndivoStyleTarget map;
    map.id = "map";
    map.name = "Tile Map";
    map.class_name = "map";
    map.component_names = {"Tilemap2D"};
    map.tilemap_color = &map_color;
    map.is_tilemap = true;

    json scene{{"styles", json::array({"styles/ui.ivstyle"})}};
    apply_indivo_styles(root, scene, {panel, score, map});

    // A selector with an ID outranks class and universal selectors.
    assert(fill.r == 119 && fill.g == 119 && fill.b == 119);
    assert(normal.r == 16 && normal.g == 16 && normal.b == 16);
    assert(hover.r == 0 && hover.g == 255 && hover.b == 0);
    assert(pressed.r == 0 && pressed.g == 0 && pressed.b == 255);
    assert(disabled.r == 119 && disabled.g == 119 && disabled.b == 119);
    assert(fill.a == 128 && normal.a == 128 && hover.a == 128);

    // :root variables, rgba(), and opacity compose in the cascade.
    assert(score_fill.r == 40 && score_fill.g == 120 && score_fill.b == 240);
    assert(score_fill.a == 102);

    assert(x == 12 && y == 24);
    assert(width == 140 && height == 70);
    assert(rotation == 15 && order == 12);
    assert(!visible && !pointer_events);
    assert(border_width == 2);
    assert(border.r == 255 && border.g == 0 && border.b == 0);
    assert(shadow.r == 0 && shadow.g == 0 && shadow.b == 0);
    assert(shadow.a == 51);
    assert(shadow_x == 3 && shadow_y == 4 && shadow_blur == 6);

    assert(font_size == 32);
    assert(text_align == "center");
    assert(text.r == 255 && text.g == 255 && text.b == 255 && text.a == 128);
    assert(text_offset_x == 5 && text_offset_y == 2);
    assert(map_color.r == 171 && map_color.g == 205 && map_color.b == 239);
}

static void test_transform_scale_and_group_selectors(const std::filesystem::path& root) {
    write_file(root / "styles" / "layout.ivstyle", R"CSS(
.card, #special { transform: translate(10px, 5px) rotate(30deg) scale(1.5, 2); }
.card { min-width: 80px; max-height: 150px; }
)CSS");

    SDL_Color color{255, 255, 255, 255};
    float x = 1, y = 2, width = 50, height = 60, rotation = 0;
    IndivoStyleTarget target;
    target.id = "special";
    target.class_name = "card";
    target.color = &color;
    target.x = &x; target.y = &y; target.width = &width;
    target.height = &height; target.rotation = &rotation;
    apply_indivo_styles(root, json{{"styles", "styles/layout.ivstyle"}}, {target});

    assert(x == 11 && y == 7);
    assert(width == 80);
    assert(height == 120);
    assert(rotation == 30);
}

static void test_quoted_attribute_values_with_spaces(const std::filesystem::path& root) {
    write_file(root / "attributes.ivstyle", R"CSS(
[name="Big Panel"] { z-index: 4; }
[class="hud score"] { width: 96px; }
)CSS");

    int order = 0;
    float width = 32;
    IndivoStyleTarget target;
    target.name = "Big Panel";
    target.class_name = "hud score";
    target.sorting_order = &order;
    target.width = &width;
    apply_indivo_styles(root, json{{"styles", "attributes.ivstyle"}}, {target});
    assert(order == 4);
    assert(width == 96.0f);
}

static void test_legacy_style_compatibility(const std::filesystem::path& root) {
    write_file(root / "legacy.ivstyle", ".legacy { color: #123456; opacity: 0.5; }");
    SDL_Color color{255, 255, 255, 255};
    IndivoStyleTarget target;
    target.class_name = "legacy";
    target.color = &color;
    apply_indivo_styles(root, json{{"styles", "legacy.ivstyle"}}, {target});
    assert(color.r == 0x12 && color.g == 0x34 && color.b == 0x56);
    assert(color.a == 128);
}

static void test_invalid_property_and_selector_are_reported(
    const std::filesystem::path& root) {
    write_file(root / "bad-property.ivstyle", ".thing { totally-unknown: 4; }");
    SDL_Color color{255, 255, 255, 255};
    IndivoStyleTarget target;
    target.class_name = "thing";
    target.color = &color;

    bool property_error = false;
    try {
        apply_indivo_styles(root, json{{"styles", "bad-property.ivstyle"}}, {target});
    } catch (const std::runtime_error&) {
        property_error = true;
    }
    assert(property_error);

    write_file(root / "bad-selector.ivstyle", ".thing .child { color: red; }");
    bool selector_error = false;
    try {
        apply_indivo_styles(root, json{{"styles", "bad-selector.ivstyle"}}, {target});
    } catch (const std::runtime_error&) {
        selector_error = true;
    }
    assert(selector_error);
}

int main() {
    const auto root = std::filesystem::temp_directory_path() / "indivolp_css_tests";
    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
    std::filesystem::create_directories(root);

    test_selectors_cascade_variables_and_visual_properties(root);
    test_transform_scale_and_group_selectors(root);
    test_quoted_attribute_values_with_spaces(root);
    test_legacy_style_compatibility(root);
    test_invalid_property_and_selector_are_reported(root);

    std::filesystem::remove_all(root, ignored);
    std::cout << "Indivo CSS tests passed\n";
    return 0;
}
