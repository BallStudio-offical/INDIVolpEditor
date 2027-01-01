#include "indivo_style.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <fstream>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {

struct Declaration {
    std::string name;
    std::string value;
};

struct AttributeSelector {
    std::string name;
    std::string operation;
    std::string value;
};

struct ParsedSelector {
    std::string type;
    std::string id;
    std::vector<std::string> classes;
    std::vector<AttributeSelector> attributes;
    std::string pseudo;
    int specificity = 0;
};

struct StyleRule {
    std::vector<ParsedSelector> selectors;
    std::vector<Declaration> declarations;
    std::size_t order = 0;
};

struct Constraints {
    float min_width = 0.0f;
    float min_height = 0.0f;
    float max_width = std::numeric_limits<float>::max();
    float max_height = std::numeric_limits<float>::max();
    float scale_x = 1.0f;
    float scale_y = 1.0f;
    float opacity = 1.0f;
};

std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

bool starts_with(const std::string& value, const std::string& prefix) {
    return value.size() >= prefix.size() &&
           value.compare(0, prefix.size(), prefix) == 0;
}

std::filesystem::path checked_path(const std::filesystem::path& root, const std::string& value) {
    const std::filesystem::path relative(value);
    if (relative.empty() || relative.is_absolute())
        throw std::runtime_error("Style sheet path must be relative to the project: " + value);
    const auto full = (root / relative).lexically_normal();
    const auto check = full.lexically_relative(root);
    if (check.empty() || *check.begin() == "..")
        throw std::runtime_error("Style sheet path escapes project folder: " + value);
    return full;
}

std::string strip_comments(const std::string& input, const std::string& filename) {
    std::string output;
    output.reserve(input.size());
    char quote = 0;
    for (std::size_t i = 0; i < input.size();) {
        const char ch = input[i];
        if (quote) {
            output.push_back(ch);
            if (ch == '\\' && i + 1 < input.size()) {
                output.push_back(input[i + 1]);
                i += 2;
                continue;
            }
            if (ch == quote) quote = 0;
            ++i;
            continue;
        }
        if (ch == '"' || ch == '\'') {
            quote = ch;
            output.push_back(ch);
            ++i;
            continue;
        }
        if (ch == '/' && i + 1 < input.size() && input[i + 1] == '*') {
            const auto end = input.find("*/", i + 2);
            if (end == std::string::npos)
                throw std::runtime_error("Unclosed CSS comment in " + filename);
            output.append(end + 2 - i, ' ');
            i = end + 2;
            continue;
        }
        output.push_back(ch);
        ++i;
    }
    return output;
}

std::vector<std::string> split_top_level(const std::string& input, char separator) {
    std::vector<std::string> result;
    std::size_t start = 0;
    int parentheses = 0;
    int brackets = 0;
    char quote = 0;
    for (std::size_t i = 0; i < input.size(); ++i) {
        const char ch = input[i];
        if (quote) {
            if (ch == '\\') { ++i; continue; }
            if (ch == quote) quote = 0;
            continue;
        }
        if (ch == '"' || ch == '\'') { quote = ch; continue; }
        if (ch == '(') ++parentheses;
        else if (ch == ')') --parentheses;
        else if (ch == '[') ++brackets;
        else if (ch == ']') --brackets;
        else if (ch == separator && parentheses == 0 && brackets == 0) {
            result.push_back(trim(input.substr(start, i - start)));
            start = i + 1;
        }
    }
    result.push_back(trim(input.substr(start)));
    return result;
}

std::vector<std::string> split_whitespace_top_level(const std::string& input) {
    std::vector<std::string> result;
    std::size_t start = std::string::npos;
    int parentheses = 0;
    int brackets = 0;
    char quote = 0;
    for (std::size_t i = 0; i < input.size(); ++i) {
        const char ch = input[i];
        if (quote) {
            if (ch == '\\') { ++i; continue; }
            if (ch == quote) quote = 0;
            continue;
        }
        if (ch == '"' || ch == '\'') { quote = ch; if (start == std::string::npos) start = i; continue; }
        if (ch == '(') ++parentheses;
        else if (ch == ')') --parentheses;
        else if (ch == '[') ++brackets;
        else if (ch == ']') --brackets;
        if (std::isspace(static_cast<unsigned char>(ch)) && parentheses == 0 && brackets == 0) {
            if (start != std::string::npos) {
                result.push_back(trim(input.substr(start, i - start)));
                start = std::string::npos;
            }
        } else if (start == std::string::npos) {
            start = i;
        }
    }
    if (start != std::string::npos)
        result.push_back(trim(input.substr(start)));
    return result;
}

std::vector<Declaration> parse_declarations(const std::string& block,
                                            const std::string& filename) {
    std::vector<Declaration> result;
    for (const auto& entry : split_top_level(block, ';')) {
        if (entry.empty()) continue;
        const auto parts = split_top_level(entry, ':');
        if (parts.size() < 2)
            throw std::runtime_error("Invalid CSS declaration '" + entry + "' in " + filename);
        const auto colon = entry.find(':');
        const auto name = lower(trim(entry.substr(0, colon)));
        const auto value = trim(entry.substr(colon + 1));
        if (name.empty() || value.empty())
            throw std::runtime_error("Empty CSS property or value in " + filename);
        result.push_back({name, value});
    }
    return result;
}

std::string unquote(std::string value) {
    value = trim(std::move(value));
    if (value.size() >= 2 &&
        ((value.front() == '"' && value.back() == '"') ||
         (value.front() == '\'' && value.back() == '\'')))
        return value.substr(1, value.size() - 2);
    return value;
}

std::string read_identifier(const std::string& text, std::size_t& cursor) {
    const std::size_t start = cursor;
    while (cursor < text.size()) {
        const unsigned char ch = static_cast<unsigned char>(text[cursor]);
        if (std::isalnum(ch) || ch == '_' || ch == '-') ++cursor;
        else break;
    }
    if (cursor == start)
        throw std::runtime_error("Expected a CSS identifier in selector: " + text);
    return text.substr(start, cursor - start);
}

ParsedSelector parse_selector(const std::string& raw) {
    const std::string text = trim(raw);
    if (text.empty()) throw std::runtime_error("Empty CSS selector");
    int bracket_depth = 0;
    char selector_quote = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char ch = text[i];
        if (selector_quote) {
            if (ch == '\\') ++i;
            else if (ch == selector_quote) selector_quote = 0;
            continue;
        }
        if (ch == '"' || ch == '\'') selector_quote = ch;
        else if (ch == '[') ++bracket_depth;
        else if (ch == ']') --bracket_depth;
        else if (bracket_depth == 0 &&
                 (std::isspace(static_cast<unsigned char>(ch)) ||
                  ch == '>' || ch == '+' || ch == '~'))
            throw std::runtime_error("CSS combinators are not supported; use a compound selector instead: " + text);
    }

    ParsedSelector selector;
    std::size_t cursor = 0;

    // Universal selector can also be combined with a class, ID, or pseudo-class.
    if (text[cursor] == '*') {
        selector.type = "*";
        ++cursor;
    } else if (text[cursor] != '.' && text[cursor] != '#' &&
               text[cursor] != '[' && text[cursor] != ':') {
        // A type selector names a component (SpriteRenderer, Button2D, TextRenderer, ...)
        // or the generic 'object' type.
        selector.type = read_identifier(text, cursor);
        selector.specificity += 1;
    }

    while (cursor < text.size()) {
        const char marker = text[cursor++];
        if (marker == '.') {
            selector.classes.push_back(read_identifier(text, cursor));
            selector.specificity += 10;
        } else if (marker == '#') {
            if (!selector.id.empty())
                throw std::runtime_error("Only one ID selector is allowed: " + text);
            selector.id = read_identifier(text, cursor);
            selector.specificity += 100;
        } else if (marker == '[') {
            const auto close = text.find(']', cursor);
            if (close == std::string::npos)
                throw std::runtime_error("Unclosed CSS attribute selector: " + text);
            const std::string expression = trim(text.substr(cursor, close - cursor));
            const auto contains = expression.find("~=");
            const auto equals = expression.find('=');
            AttributeSelector attribute;
            if (contains != std::string::npos) {
                attribute.name = lower(trim(expression.substr(0, contains)));
                attribute.operation = "~=";
                attribute.value = unquote(expression.substr(contains + 2));
            } else if (equals != std::string::npos) {
                attribute.name = lower(trim(expression.substr(0, equals)));
                attribute.operation = "=";
                attribute.value = unquote(expression.substr(equals + 1));
            } else {
                throw std::runtime_error("CSS attributes require '=' or '~=': " + text);
            }
            static const std::set<std::string> allowed{
                "id", "name", "tag", "class", "component", "visible", "screen-space"
            };
            if (!allowed.contains(attribute.name))
                throw std::runtime_error("Unsupported CSS attribute selector: [" + attribute.name + "]");
            selector.attributes.push_back(std::move(attribute));
            selector.specificity += 10;
            cursor = close + 1;
        } else if (marker == ':') {
            if (!selector.pseudo.empty())
                throw std::runtime_error("Only one CSS pseudo-class is currently supported: " + text);
            selector.pseudo = lower(read_identifier(text, cursor));
            static const std::set<std::string> supported{
                "hover", "active", "pressed", "disabled", "enabled", "normal",
                "visible", "hidden", "screen", "world"
            };
            if (!supported.contains(selector.pseudo))
                throw std::runtime_error("Unsupported CSS pseudo-class: :" + selector.pseudo);
            selector.specificity += 10;
        } else {
            throw std::runtime_error("Unexpected character in CSS selector: " + text);
        }
    }
    return selector;
}

std::vector<std::string> class_tokens(const std::string& classes) {
    std::istringstream input(classes);
    std::vector<std::string> result;
    std::string item;
    while (input >> item) result.push_back(item);
    return result;
}

bool has_component(const IndivoStyleTarget& target, const std::string& component) {
    const std::string wanted = lower(component);
    static const std::map<std::string, std::string> aliases{
        {"sprite", "spriterenderer"}, {"text", "textrenderer"},
        {"button", "button2d"}, {"tilemap", "tilemap2d"},
        {"canvas", "canvas2d"}, {"particles", "particleemitter"},
        {"particle-emitter", "particleemitter"}, {"rigidbody", "rigidbody2d"}
    };
    const auto alias = aliases.find(wanted);
    const std::string lookup = alias == aliases.end() ? wanted : alias->second;
    if (lookup == "object") return true;
    return std::any_of(target.component_names.begin(), target.component_names.end(),
        [&](const std::string& name) { return lower(name) == lookup; });
}

bool attribute_matches(const IndivoStyleTarget& target, const AttributeSelector& attribute) {
    std::string actual;
    if (attribute.name == "id") actual = target.id;
    else if (attribute.name == "name") actual = target.name;
    else if (attribute.name == "tag") actual = target.tag;
    else if (attribute.name == "class") actual = target.class_name;
    else if (attribute.name == "visible")
        actual = target.visible && *target.visible ? "true" : "false";
    else if (attribute.name == "screen-space")
        actual = target.screen_space ? "true" : "false";
    else if (attribute.name == "component") {
        const bool present = std::any_of(target.component_names.begin(), target.component_names.end(),
            [&](const std::string& name) { return name == attribute.value; });
        if (attribute.operation == "=") return present;
        return false;
    }

    if (attribute.operation == "=") return actual == attribute.value;
    if (attribute.name != "class") return false;
    const auto tokens = class_tokens(actual);
    return std::find(tokens.begin(), tokens.end(), attribute.value) != tokens.end();
}

bool matches(const ParsedSelector& selector, const IndivoStyleTarget& target) {
    if (!selector.type.empty() && selector.type != "*" &&
        !has_component(target, selector.type)) return false;
    if (!selector.id.empty() && target.id != selector.id) return false;

    const auto tokens = class_tokens(target.class_name);
    for (const auto& name : selector.classes)
        if (std::find(tokens.begin(), tokens.end(), name) == tokens.end()) return false;

    for (const auto& attribute : selector.attributes)
        if (!attribute_matches(target, attribute)) return false;

    if (!selector.pseudo.empty()) {
        if (selector.pseudo == "hover" || selector.pseudo == "active" ||
            selector.pseudo == "pressed" || selector.pseudo == "disabled" ||
            selector.pseudo == "enabled" || selector.pseudo == "normal") {
            if (!target.is_button) return false;
        } else if (selector.pseudo == "visible") {
            if (!target.visible || !*target.visible) return false;
        } else if (selector.pseudo == "hidden") {
            if (!target.visible || *target.visible) return false;
        } else if (selector.pseudo == "screen") {
            if (!target.screen_space) return false;
        } else if (selector.pseudo == "world") {
            if (target.screen_space) return false;
        }
    }
    return true;
}

double parse_number(const std::string& raw, const std::string& property,
                    bool allow_percent = false) {
    const std::string value = trim(raw);
    std::size_t consumed = 0;
    double number = 0.0;
    try {
        number = std::stod(value, &consumed);
    } catch (...) {
        throw std::runtime_error("Invalid numeric value for CSS property '" + property + "': " + value);
    }
    if (!std::isfinite(number))
        throw std::runtime_error("Non-finite numeric value for CSS property '" + property + "'");
    const std::string unit = lower(trim(value.substr(consumed)));
    if (unit.empty() || unit == "px" || unit == "deg") return number;
    if (unit == "%" && allow_percent) return number / 100.0;
    throw std::runtime_error("Unsupported unit '" + unit + "' for CSS property '" + property + "'");
}

int hex_digit(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    return -1;
}

Uint8 parse_rgb_channel(std::string value) {
    value = trim(std::move(value));
    if (!value.empty() && value.back() == '%') {
        const double percent = parse_number(value, "color", true);
        return static_cast<Uint8>(std::lround(std::clamp(percent, 0.0, 1.0) * 255.0));
    }
    return static_cast<Uint8>(std::lround(std::clamp(parse_number(value, "color"), 0.0, 255.0)));
}

Uint8 parse_alpha_channel(std::string value) {
    value = trim(std::move(value));
    if (!value.empty() && value.back() == '%') {
        const double percent = parse_number(value, "color", true);
        return static_cast<Uint8>(std::lround(std::clamp(percent, 0.0, 1.0) * 255.0));
    }
    double alpha = parse_number(value, "color");
    if (alpha > 1.0) alpha /= 255.0; // Accept byte alpha as a convenient extension.
    return static_cast<Uint8>(std::lround(std::clamp(alpha, 0.0, 1.0) * 255.0));
}

SDL_Color hsl_to_rgb(double h, double s, double l, Uint8 alpha) {
    h = std::fmod(h, 360.0);
    if (h < 0.0) h += 360.0;
    s = std::clamp(s, 0.0, 1.0);
    l = std::clamp(l, 0.0, 1.0);
    const double chroma = (1.0 - std::abs(2.0 * l - 1.0)) * s;
    const double section = h / 60.0;
    const double x = chroma * (1.0 - std::abs(std::fmod(section, 2.0) - 1.0));
    double r = 0.0, g = 0.0, b = 0.0;
    if (section < 1.0) { r = chroma; g = x; }
    else if (section < 2.0) { r = x; g = chroma; }
    else if (section < 3.0) { g = chroma; b = x; }
    else if (section < 4.0) { g = x; b = chroma; }
    else if (section < 5.0) { r = x; b = chroma; }
    else { r = chroma; b = x; }
    const double m = l - chroma / 2.0;
    return {
        static_cast<Uint8>(std::lround((r + m) * 255.0)),
        static_cast<Uint8>(std::lround((g + m) * 255.0)),
        static_cast<Uint8>(std::lround((b + m) * 255.0)),
        alpha
    };
}

SDL_Color parse_color(const std::string& raw) {
    const std::string value = lower(trim(raw));
    if (value == "transparent") return {0, 0, 0, 0};

    static const std::map<std::string, SDL_Color> named{
        {"black", {0, 0, 0, 255}}, {"white", {255, 255, 255, 255}},
        {"red", {255, 0, 0, 255}}, {"green", {0, 128, 0, 255}},
        {"blue", {0, 0, 255, 255}}, {"yellow", {255, 255, 0, 255}},
        {"orange", {255, 165, 0, 255}}, {"purple", {128, 0, 128, 255}},
        {"pink", {255, 192, 203, 255}}, {"gray", {128, 128, 128, 255}},
        {"grey", {128, 128, 128, 255}}, {"silver", {192, 192, 192, 255}},
        {"maroon", {128, 0, 0, 255}}, {"olive", {128, 128, 0, 255}},
        {"lime", {0, 255, 0, 255}}, {"teal", {0, 128, 128, 255}},
        {"navy", {0, 0, 128, 255}}, {"aqua", {0, 255, 255, 255}},
        {"cyan", {0, 255, 255, 255}}, {"magenta", {255, 0, 255, 255}},
        {"fuchsia", {255, 0, 255, 255}}, {"rebeccapurple", {102, 51, 153, 255}}
    };
    const auto named_color = named.find(value);
    if (named_color != named.end()) return named_color->second;

    if (!value.empty() && value.front() == '#') {
        const std::string hex = value.substr(1);
        if (hex.size() == 3 || hex.size() == 4) {
            std::array<int, 4> channels{0, 0, 0, 255};
            for (std::size_t i = 0; i < hex.size(); ++i) {
                const int digit = hex_digit(hex[i]);
                if (digit < 0) throw std::runtime_error("Invalid CSS hex color: " + raw);
                channels[i] = digit * 17;
            }
            return {static_cast<Uint8>(channels[0]), static_cast<Uint8>(channels[1]),
                    static_cast<Uint8>(channels[2]), static_cast<Uint8>(channels[3])};
        }
        if (hex.size() == 6 || hex.size() == 8) {
            std::array<int, 4> channels{0, 0, 0, 255};
            for (std::size_t i = 0; i < hex.size() / 2; ++i) {
                const int high = hex_digit(hex[i * 2]);
                const int low = hex_digit(hex[i * 2 + 1]);
                if (high < 0 || low < 0)
                    throw std::runtime_error("Invalid CSS hex color: " + raw);
                channels[i] = high * 16 + low;
            }
            return {static_cast<Uint8>(channels[0]), static_cast<Uint8>(channels[1]),
                    static_cast<Uint8>(channels[2]), static_cast<Uint8>(channels[3])};
        }
        throw std::runtime_error("CSS hex colors must use #RGB, #RGBA, #RRGGBB, or #RRGGBBAA: " + raw);
    }

    const auto open = value.find('(');
    const auto close = value.rfind(')');
    if (open != std::string::npos && close == value.size() - 1) {
        const std::string function = trim(value.substr(0, open));
        const auto args = split_top_level(value.substr(open + 1, close - open - 1), ',');
        if ((function == "rgb" || function == "rgba") && (args.size() == 3 || args.size() == 4)) {
            return {parse_rgb_channel(args[0]), parse_rgb_channel(args[1]),
                    parse_rgb_channel(args[2]), args.size() == 4 ? parse_alpha_channel(args[3]) : Uint8{255}};
        }
        if ((function == "hsl" || function == "hsla") && (args.size() == 3 || args.size() == 4)) {
            const double hue = parse_number(args[0], "color");
            const double saturation = parse_number(args[1], "color", true);
            const double lightness = parse_number(args[2], "color", true);
            return hsl_to_rgb(hue, saturation, lightness,
                              args.size() == 4 ? parse_alpha_channel(args[3]) : Uint8{255});
        }
    }
    throw std::runtime_error("Unsupported CSS color: " + raw);
}

std::string resolve_variables(std::string value,
                              const std::map<std::string, std::string>& variables) {
    for (int pass = 0; pass < 16; ++pass) {
        const auto start = value.find("var(");
        if (start == std::string::npos) return value;
        std::size_t close = start + 4;
        int depth = 1;
        char quote = 0;
        for (; close < value.size() && depth > 0; ++close) {
            const char ch = value[close];
            if (quote) {
                if (ch == '\\') ++close;
                else if (ch == quote) quote = 0;
                continue;
            }
            if (ch == '"' || ch == '\'') quote = ch;
            else if (ch == '(') ++depth;
            else if (ch == ')') --depth;
        }
        if (depth != 0) throw std::runtime_error("Unclosed var() in CSS value: " + value);
        const std::string inside = value.substr(start + 4, close - start - 5);
        const auto parts = split_top_level(inside, ',');
        const std::string name = trim(parts.front());
        if (!starts_with(name, "--"))
            throw std::runtime_error("CSS var() name must begin with --: " + name);
        const auto found = variables.find(name);
        std::string replacement;
        if (found != variables.end()) replacement = found->second;
        else if (parts.size() > 1) replacement = trim(inside.substr(inside.find(',') + 1));
        else throw std::runtime_error("Undefined CSS variable: " + name);
        value.replace(start, close - start, replacement);
    }
    if (value.find("var(") != std::string::npos)
        throw std::runtime_error("CSS variable expansion exceeded its nesting limit");
    return value;
}

void parse_transform(const std::string& value, IndivoStyleTarget& target,
                     Constraints& constraints) {
    std::size_t cursor = 0;
    while (cursor < value.size()) {
        while (cursor < value.size() && std::isspace(static_cast<unsigned char>(value[cursor]))) ++cursor;
        if (cursor >= value.size()) break;
        const auto open = value.find('(', cursor);
        if (open == std::string::npos)
            throw std::runtime_error("Invalid CSS transform: " + value);
        const std::string function = lower(trim(value.substr(cursor, open - cursor)));
        const auto close = value.find(')', open + 1);
        if (close == std::string::npos) throw std::runtime_error("Unclosed CSS transform: " + value);
        const auto args = split_top_level(value.substr(open + 1, close - open - 1), ',');
        if (function == "rotate" && args.size() == 1) {
            if (target.rotation) *target.rotation = static_cast<float>(parse_number(args[0], "transform"));
        } else if (function == "scale" && (args.size() == 1 || args.size() == 2)) {
            constraints.scale_x *= static_cast<float>(parse_number(args[0], "transform"));
            constraints.scale_y *= static_cast<float>(parse_number(args.size() == 2 ? args[1] : args[0], "transform"));
        } else if (function == "scalex" && args.size() == 1) {
            constraints.scale_x *= static_cast<float>(parse_number(args[0], "transform"));
        } else if (function == "scaley" && args.size() == 1) {
            constraints.scale_y *= static_cast<float>(parse_number(args[0], "transform"));
        } else if (function == "translate" && (args.size() == 1 || args.size() == 2)) {
            if (target.x) *target.x += static_cast<float>(parse_number(args[0], "transform"));
            if (args.size() == 2 && target.y)
                *target.y += static_cast<float>(parse_number(args[1], "transform"));
        } else {
            throw std::runtime_error("Unsupported CSS transform function: " + function);
        }
        cursor = close + 1;
    }
}

void set_button_state_color(IndivoStyleTarget& target, const std::string& pseudo,
                            const SDL_Color& color) {
    SDL_Color* destination = nullptr;
    if (pseudo == "hover") destination = target.button_hover_color;
    else if (pseudo == "active" || pseudo == "pressed") destination = target.button_pressed_color;
    else if (pseudo == "disabled") destination = target.button_disabled_color;
    else if (pseudo == "normal" || pseudo == "enabled" || pseudo.empty())
        destination = target.button_normal_color;
    if (destination) *destination = color;
}

void apply_property(const Declaration& declaration, const ParsedSelector& selector,
                    IndivoStyleTarget& target, Constraints& constraints,
                    const std::map<std::string, std::string>& variables) {
    const std::string value = trim(resolve_variables(declaration.value, variables));
    const std::string& name = declaration.name;

    if (name == "color") {
        const auto color = parse_color(value);
        if (target.color) *target.color = color; // Keep v0.1 fill-color behavior.
        if (target.text_color) *target.text_color = color;
    } else if (name == "fill" || name == "background" || name == "background-color") {
        const auto color = parse_color(value);
        if (target.color) *target.color = color;
        if (target.is_button) set_button_state_color(target, selector.pseudo, color);
    } else if (name == "text-color" || name == "font-color") {
        if (target.text_color) *target.text_color = parse_color(value);
    } else if (name == "tilemap-color" || name == "tilemap-tint") {
        if (target.tilemap_color) *target.tilemap_color = parse_color(value);
    } else if (name == "button-color" || name == "button-normal-color") {
        if (target.button_normal_color) *target.button_normal_color = parse_color(value);
    } else if (name == "button-hover-color") {
        if (target.button_hover_color) *target.button_hover_color = parse_color(value);
    } else if (name == "button-pressed-color") {
        if (target.button_pressed_color) *target.button_pressed_color = parse_color(value);
    } else if (name == "button-disabled-color") {
        if (target.button_disabled_color) *target.button_disabled_color = parse_color(value);
    } else if (name == "opacity") {
        constraints.opacity = static_cast<float>(std::clamp(parse_number(value, name, true), 0.0, 1.0));
    } else if (name == "x" || name == "left") {
        if (target.x) *target.x = static_cast<float>(parse_number(value, name));
    } else if (name == "y" || name == "top") {
        if (target.y) *target.y = static_cast<float>(parse_number(value, name));
    } else if (name == "width") {
        if (target.width) *target.width = static_cast<float>(std::max(0.0, parse_number(value, name)));
    } else if (name == "height") {
        if (target.height) *target.height = static_cast<float>(std::max(0.0, parse_number(value, name)));
    } else if (name == "min-width") {
        constraints.min_width = static_cast<float>(std::max(0.0, parse_number(value, name)));
    } else if (name == "max-width") {
        constraints.max_width = static_cast<float>(std::max(0.0, parse_number(value, name)));
    } else if (name == "min-height") {
        constraints.min_height = static_cast<float>(std::max(0.0, parse_number(value, name)));
    } else if (name == "max-height") {
        constraints.max_height = static_cast<float>(std::max(0.0, parse_number(value, name)));
    } else if (name == "rotation") {
        if (target.rotation) *target.rotation = static_cast<float>(parse_number(value, name));
    } else if (name == "transform") {
        parse_transform(value, target, constraints);
    } else if (name == "z-index" || name == "sorting-order") {
        if (target.sorting_order)
            *target.sorting_order = static_cast<int>(std::clamp(
                std::lround(parse_number(value, name)), -1000000L, 1000000L));
    } else if (name == "display") {
        if (target.visible) *target.visible = lower(value) != "none";
    } else if (name == "visibility") {
        if (target.visible) {
            const auto normalized = lower(value);
            if (normalized != "visible" && normalized != "hidden" && normalized != "collapse")
                throw std::runtime_error("CSS visibility must be visible, hidden, or collapse");
            *target.visible = normalized == "visible";
        }
    } else if (name == "pointer-events") {
        const auto normalized = lower(value);
        if (normalized != "auto" && normalized != "none")
            throw std::runtime_error("CSS pointer-events currently accepts auto or none");
        if (target.pointer_events) *target.pointer_events = normalized == "auto";
    } else if (name == "border-color" || name == "outline-color") {
        if (target.border_color) *target.border_color = parse_color(value);
    } else if (name == "border-width" || name == "outline-width") {
        if (target.border_width) *target.border_width =
            static_cast<float>(std::clamp(parse_number(value, name), 0.0, 128.0));
    } else if (name == "border-style" || name == "outline-style") {
        if (lower(value) == "none" && target.border_width) *target.border_width = 0.0f;
        else if (lower(value) != "solid")
            throw std::runtime_error("CSS border-style currently supports solid or none");
    } else if (name == "border" || name == "outline") {
        if (lower(value) == "none") {
            if (target.border_width) *target.border_width = 0.0f;
        } else {
            for (const auto& token : split_whitespace_top_level(value)) {
                if (lower(token) == "solid") continue;
                bool parsed_as_color = false;
                try {
                    const auto color = parse_color(token);
                    if (target.border_color) *target.border_color = color;
                    parsed_as_color = true;
                } catch (const std::runtime_error&) {
                    // Non-color tokens are parsed as the border width below.
                }
                if (!parsed_as_color && target.border_width) {
                    *target.border_width = static_cast<float>(
                        std::clamp(parse_number(token, name), 0.0, 128.0));
                }
            }
        }
    } else if (name == "box-shadow-color") {
        if (target.shadow_color) *target.shadow_color = parse_color(value);
    } else if (name == "box-shadow-offset-x") {
        if (target.shadow_offset_x) *target.shadow_offset_x = static_cast<float>(parse_number(value, name));
    } else if (name == "box-shadow-offset-y") {
        if (target.shadow_offset_y) *target.shadow_offset_y = static_cast<float>(parse_number(value, name));
    } else if (name == "box-shadow-blur") {
        if (target.shadow_blur) *target.shadow_blur =
            static_cast<float>(std::clamp(parse_number(value, name), 0.0, 64.0));
    } else if (name == "font-size") {
        if (target.font_size) *target.font_size =
            static_cast<float>(std::clamp(parse_number(value, name), 6.0, 192.0));
    } else if (name == "text-align") {
        const auto normalized = lower(value);
        if (normalized != "left" && normalized != "center" && normalized != "right")
            throw std::runtime_error("CSS text-align currently supports left, center, or right");
        if (target.text_align) *target.text_align = normalized;
    } else if (name == "text-offset-x") {
        if (target.text_offset_x) *target.text_offset_x = static_cast<float>(parse_number(value, name));
    } else if (name == "text-offset-y") {
        if (target.text_offset_y) *target.text_offset_y = static_cast<float>(parse_number(value, name));
    } else if (starts_with(name, "--")) {
        // Custom properties are collected from :root and expanded through var().
    } else {
        throw std::runtime_error("Unknown CSS property: " + name);
    }
}

void apply_opacity(SDL_Color* color, float opacity) {
    if (!color) return;
    color->a = static_cast<Uint8>(std::lround(
        static_cast<float>(color->a) * std::clamp(opacity, 0.0f, 1.0f)));
}

} // namespace

void apply_indivo_styles(const std::filesystem::path& project_root,
                         const nlohmann::json& scene,
                         std::vector<IndivoStyleTarget> targets) {
    nlohmann::json files = scene.value("styles", nlohmann::json::array());
    if (scene.contains("style_sheets")) files = scene["style_sheets"];
    if (files.is_string()) files = nlohmann::json::array({files});
    if (!files.is_array())
        throw std::runtime_error("Scene 'styles' must be a string or an array of style sheet paths");

    std::vector<StyleRule> rules;
    std::map<std::string, std::string> variables;
    std::size_t order = 0;

    for (const auto& entry : files) {
        if (!entry.is_string())
            throw std::runtime_error("Every scene style sheet path must be a string");
        const auto path = checked_path(project_root, entry.get<std::string>());
        if (!std::filesystem::is_regular_file(path))
            throw std::runtime_error("Indivo style sheet not found: " + path.string());
        std::ifstream input(path, std::ios::binary);
        if (!input) throw std::runtime_error("Cannot open Indivo style sheet: " + path.string());
        std::ostringstream buffer;
        buffer << input.rdbuf();
        const std::string content = strip_comments(buffer.str(), path.string());

        std::size_t cursor = 0;
        while (cursor < content.size()) {
            while (cursor < content.size() &&
                   std::isspace(static_cast<unsigned char>(content[cursor]))) ++cursor;
            if (cursor >= content.size()) break;

            const auto open = content.find('{', cursor);
            if (open == std::string::npos)
                throw std::runtime_error("Unexpected text outside a CSS rule in " + path.string());

            char quote = 0;
            std::size_t close = open + 1;
            for (; close < content.size(); ++close) {
                const char ch = content[close];
                if (quote) {
                    if (ch == '\\') ++close;
                    else if (ch == quote) quote = 0;
                } else if (ch == '"' || ch == '\'') quote = ch;
                else if (ch == '}') break;
            }
            if (close >= content.size())
                throw std::runtime_error("Unclosed CSS rule in " + path.string());

            const std::string selector_text = trim(content.substr(cursor, open - cursor));
            if (selector_text.empty())
                throw std::runtime_error("Empty CSS selector in " + path.string());
            const auto declarations = parse_declarations(
                content.substr(open + 1, close - open - 1), path.string());

            if (selector_text == ":root") {
                for (const auto& declaration : declarations) {
                    if (!starts_with(declaration.name, "--"))
                        throw std::runtime_error(":root rules may only contain CSS custom properties");
                    variables[declaration.name] = declaration.value;
                }
            } else {
                if (!selector_text.empty() && selector_text.front() == '@')
                    throw std::runtime_error("CSS at-rules such as @media and @import are not supported yet");
                StyleRule rule;
                for (const auto& selector_part : split_top_level(selector_text, ','))
                    rule.selectors.push_back(parse_selector(selector_part));
                rule.declarations = declarations;
                rule.order = order++;
                rules.push_back(std::move(rule));
            }
            cursor = close + 1;
        }
    }

    for (auto& target : targets) {
        struct MatchedRule {
            const StyleRule* rule = nullptr;
            const ParsedSelector* selector = nullptr;
            int specificity = 0;
        };
        std::vector<MatchedRule> matched_rules;
        for (const auto& rule : rules) {
            const ParsedSelector* best_selector = nullptr;
            for (const auto& selector : rule.selectors) {
                if (matches(selector, target) &&
                    (!best_selector || selector.specificity > best_selector->specificity))
                    best_selector = &selector;
            }
            if (best_selector)
                matched_rules.push_back({&rule, best_selector, best_selector->specificity});
        }
        std::stable_sort(matched_rules.begin(), matched_rules.end(),
            [](const MatchedRule& a, const MatchedRule& b) {
                if (a.specificity != b.specificity) return a.specificity < b.specificity;
                return a.rule->order < b.rule->order;
            });

        Constraints constraints;
        for (const auto& matched : matched_rules) {
            for (const auto& declaration : matched.rule->declarations)
                apply_property(declaration, *matched.selector, target, constraints, variables);
        }

        if (target.width) {
            const float scaled = *target.width * constraints.scale_x;
            *target.width = std::clamp(scaled, constraints.min_width, constraints.max_width);
        }
        if (target.height) {
            const float scaled = *target.height * constraints.scale_y;
            *target.height = std::clamp(scaled, constraints.min_height, constraints.max_height);
        }

        const std::array<SDL_Color*, 9> colors{
            target.color, target.text_color, target.tilemap_color,
            target.button_normal_color, target.button_hover_color,
            target.button_pressed_color, target.button_disabled_color,
            target.border_color, target.shadow_color
        };
        std::set<SDL_Color*> applied;
        for (auto* color : colors)
            if (color && applied.insert(color).second) apply_opacity(color, constraints.opacity);
    }
}
