#include "indivo.hpp"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace {
using Value = std::variant<double, bool, std::string>;

struct SourceLine {
    int indent = 0;
    int number = 0;
    std::string text;
};

struct Branch {
    std::string condition;
    std::vector<struct Statement> body;
};

struct Statement {
    enum class Kind { Assign, Expression, If, While, ForRange };
    Kind kind = Kind::Expression;
    int line = 0;
    std::string target;
    std::string op;
    std::string expression;
    std::string iterator;
    std::string range_start;
    std::string range_end;
    std::string range_step;
    std::vector<Branch> branches;
    std::vector<Statement> else_body;
};

std::string trim(std::string value) {
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

bool starts_with(const std::string& value, std::string_view prefix) {
    return value.size() >= prefix.size() && value.compare(0, prefix.size(), prefix) == 0;
}

std::string remove_comment(const std::string& input) {
    bool quoted = false;
    char quote = 0;
    bool escaped = false;
    for (std::size_t i = 0; i < input.size(); ++i) {
        const char c = input[i];
        if (quoted) {
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == quote) quoted = false;
            continue;
        }
        if (c == '"' || c == '\'') { quoted = true; quote = c; continue; }
        if (c == '#') return input.substr(0, i);
        if (c == '-' && i + 1 < input.size() && input[i + 1] == '-') return input.substr(0, i);
    }
    return input;
}

int leading_indent(const std::string& line) {
    int count = 0;
    for (char c : line) {
        if (c == ' ') ++count;
        else if (c == '\t') count += 4;
        else break;
    }
    return count;
}

std::string function_name(const std::string& line) {
    const auto text = trim(line);
    std::string_view view(text);
    if (starts_with(text, "local function ")) view.remove_prefix(15);
    else if (starts_with(text, "function ")) view.remove_prefix(9);
    else if (starts_with(text, "def ")) view.remove_prefix(4);
    else return {};
    const auto end = view.find_first_of("( :");
    if (end == std::string_view::npos) return {};
    return std::string(view.substr(0, end));
}

std::vector<SourceLine> extract_python_function(const std::vector<std::string>& lines,
                                                const std::string& callback) {
    std::vector<SourceLine> result;
    int header_indent = -1;
    bool inside = false;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const auto clean = trim(remove_comment(lines[i]));
        if (clean.empty()) continue;
        const auto name = function_name(clean);
        if (!inside) {
            if (name == callback && clean.back() == ':') {
                inside = true;
                header_indent = leading_indent(lines[i]);
            }
            continue;
        }
        const int indent = leading_indent(lines[i]);
        if (indent <= header_indent) break;
        result.push_back({indent - header_indent - 4, static_cast<int>(i + 1), clean});
    }
    return result;
}

std::vector<SourceLine> extract_lua_function(const std::vector<std::string>& lines,
                                             const std::string& callback) {
    std::vector<SourceLine> result;
    bool inside = false;
    int block_depth = 0;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const auto clean = trim(remove_comment(lines[i]));
        if (clean.empty()) continue;
        if (!inside) {
            const auto name = function_name(clean);
            if (name == callback && (starts_with(clean, "function ") || starts_with(clean, "local function "))) {
                inside = true;
                block_depth = 0;
            }
            continue;
        }

        if (clean == "end" || clean == "end;") {
            if (block_depth == 0) break;
            --block_depth;
            continue;
        }

        if (starts_with(clean, "elseif ")) {
            auto condition = trim(clean.substr(7));
            if (condition.size() >= 4 && condition.substr(condition.size() - 4) == "then")
                condition = trim(condition.substr(0, condition.size() - 4));
            result.push_back({std::max(0, block_depth - 1), static_cast<int>(i + 1), "elif " + condition + ":"});
            continue;
        }
        if (clean == "else" || clean == "else;") {
            result.push_back({std::max(0, block_depth - 1), static_cast<int>(i + 1), "else:"});
            continue;
        }

        std::string normalized = clean;
        if (starts_with(normalized, "local ")) normalized = trim(normalized.substr(6));
        if (starts_with(normalized, "if ") && normalized.size() >= 4 &&
            normalized.substr(normalized.size() - 4) == "then") {
            normalized = trim(normalized.substr(0, normalized.size() - 4)) + ":";
            result.push_back({block_depth, static_cast<int>(i + 1), normalized});
            ++block_depth;
            continue;
        }
        if (starts_with(normalized, "while ") && normalized.size() >= 3 &&
            normalized.substr(normalized.size() - 3) == "do") {
            normalized = trim(normalized.substr(0, normalized.size() - 2)) + ":";
            result.push_back({block_depth, static_cast<int>(i + 1), normalized});
            ++block_depth;
            continue;
        }
        if (starts_with(normalized, "for ")) {
            // Numeric Luau loop: for i = first, last [, step] do. The upper bound is inclusive.
            const auto eq = normalized.find('=');
            const auto do_pos = normalized.rfind(" do");
            if (eq == std::string::npos || do_pos == std::string::npos)
                throw std::runtime_error("Unsupported Luau for-loop at line " + std::to_string(i + 1));
            const auto variable = trim(normalized.substr(4, eq - 4));
            const auto bounds = normalized.substr(eq + 1, do_pos - eq - 1);
            std::vector<std::string> parts;
            std::size_t begin = 0;
            int depth = 0;
            for (std::size_t p = 0; p <= bounds.size(); ++p) {
                if (p < bounds.size() && bounds[p] == '(') ++depth;
                else if (p < bounds.size() && bounds[p] == ')') --depth;
                if (p == bounds.size() || (bounds[p] == ',' && depth == 0)) {
                    parts.push_back(trim(bounds.substr(begin, p - begin)));
                    begin = p + 1;
                }
            }
            if (parts.size() < 2 || parts.size() > 3 || variable.empty())
                throw std::runtime_error("Malformed Luau numeric for-loop at line " + std::to_string(i + 1));
            const std::string step = parts.size() == 3 ? parts[2] : "1";
            normalized = "for " + variable + " in range(" + parts[0] + ", (" + parts[1] + ") + ((" + step + ") > 0) * 1 - ((" + step + ") < 0) * 1, " + step + "):";
            result.push_back({block_depth, static_cast<int>(i + 1), normalized});
            ++block_depth;
            continue;
        }
        result.push_back({block_depth, static_cast<int>(i + 1), normalized});
    }
    if (inside && block_depth != 0)
        throw std::runtime_error("Unclosed 'if' block in Luau-style function " + callback);
    return result;
}

std::vector<Statement> parse_block(const std::vector<SourceLine>& lines,
                                   std::size_t& index, int indent);

std::string condition_from_header(const std::string& text, const std::string& keyword) {
    auto condition = trim(text.substr(keyword.size()));
    if (!condition.empty() && condition.back() == ':') condition.pop_back();
    return trim(condition);
}

std::vector<Statement> parse_block(const std::vector<SourceLine>& lines,
                                   std::size_t& index, int indent) {
    std::vector<Statement> statements;
    while (index < lines.size()) {
        const auto& line = lines[index];
        if (line.indent < indent) break;
        if (line.indent > indent)
            throw std::runtime_error("Unexpected indentation at script line " + std::to_string(line.number));

        if (starts_with(line.text, "while ")) {
            Statement statement;
            statement.kind = Statement::Kind::While;
            statement.line = line.number;
            statement.expression = condition_from_header(line.text, "while");
            ++index;
            if (index >= lines.size() || lines[index].indent <= indent)
                throw std::runtime_error("Expected an indented block after while at line " + std::to_string(line.number));
            statement.else_body = parse_block(lines, index, lines[index].indent);
            statements.push_back(std::move(statement));
            continue;
        }

        if (starts_with(line.text, "for ")) {
            Statement statement;
            statement.kind = Statement::Kind::ForRange;
            statement.line = line.number;
            const auto in_pos = line.text.find(" in range(");
            const auto open_pos = in_pos == std::string::npos ? std::string::npos : in_pos + 10;
            const auto close_pos = line.text.rfind("):");
            if (in_pos == std::string::npos || close_pos == std::string::npos || close_pos <= open_pos)
                throw std::runtime_error("Expected 'for name in range(start, stop[, step]):' at line " + std::to_string(line.number));
            statement.iterator = trim(line.text.substr(4, in_pos - 4));
            const auto args_text = line.text.substr(open_pos, close_pos - open_pos);
            std::vector<std::string> args;
            std::size_t begin = 0;
            int depth = 0;
            bool quoted = false;
            char quote = 0;
            for (std::size_t p = 0; p <= args_text.size(); ++p) {
                if (p < args_text.size()) {
                    const char ch = args_text[p];
                    if (quoted) { if (ch == quote && (p == 0 || args_text[p-1] != '\\\\')) quoted = false; }
                    else if (ch == '"' || ch == '\'') { quoted = true; quote = ch; }
                    else if (ch == '(') ++depth;
                    else if (ch == ')') --depth;
                }
                if (p == args_text.size() || (args_text[p] == ',' && depth == 0 && !quoted)) {
                    args.push_back(trim(args_text.substr(begin, p - begin)));
                    begin = p + 1;
                }
            }
            if (statement.iterator.empty() || args.size() < 2 || args.size() > 3)
                throw std::runtime_error("Malformed range loop at line " + std::to_string(line.number));
            statement.range_start = args[0];
            statement.range_end = args[1];
            statement.range_step = args.size() == 3 ? args[2] : "1";
            ++index;
            if (index >= lines.size() || lines[index].indent <= indent)
                throw std::runtime_error("Expected an indented block after for at line " + std::to_string(line.number));
            statement.else_body = parse_block(lines, index, lines[index].indent);
            statements.push_back(std::move(statement));
            continue;
        }

        if (starts_with(line.text, "if ")) {
            Statement statement;
            statement.kind = Statement::Kind::If;
            statement.line = line.number;
            statement.branches.push_back({condition_from_header(line.text, "if"), {}});
            ++index;
            if (index >= lines.size() || lines[index].indent <= indent)
                throw std::runtime_error("Expected an indented block after if at line " + std::to_string(line.number));
            const int child_indent = lines[index].indent;
            statement.branches.back().body = parse_block(lines, index, child_indent);

            while (index < lines.size() && lines[index].indent == indent &&
                   starts_with(lines[index].text, "elif ")) {
                const auto branch_line = lines[index];
                statement.branches.push_back({condition_from_header(branch_line.text, "elif"), {}});
                ++index;
                if (index >= lines.size() || lines[index].indent <= indent)
                    throw std::runtime_error("Expected an indented block after elif at line " +
                                             std::to_string(branch_line.number));
                statement.branches.back().body = parse_block(lines, index, lines[index].indent);
            }
            if (index < lines.size() && lines[index].indent == indent && lines[index].text == "else:") {
                const auto else_line = lines[index];
                ++index;
                if (index >= lines.size() || lines[index].indent <= indent)
                    throw std::runtime_error("Expected an indented block after else at line " +
                                             std::to_string(else_line.number));
                statement.else_body = parse_block(lines, index, lines[index].indent);
            }
            statements.push_back(std::move(statement));
            continue;
        }

        if (line.text == "else:" || starts_with(line.text, "elif "))
            throw std::runtime_error("Unexpected branch at script line " + std::to_string(line.number));

        Statement statement;
        statement.line = line.number;
        if (line.text == "pass") {
            ++index;
            continue;
        }

        // Find an assignment operator outside quotes and parentheses.
        int parens = 0;
        bool quoted = false;
        char quote = 0;
        std::size_t assignment = std::string::npos;
        std::string assignment_op;
        for (std::size_t p = 0; p < line.text.size(); ++p) {
            const char c = line.text[p];
            if (quoted) {
                if (c == quote && (p == 0 || line.text[p - 1] != '\\')) quoted = false;
                continue;
            }
            if (c == '"' || c == '\'') { quoted = true; quote = c; continue; }
            if (c == '(') ++parens;
            else if (c == ')') --parens;
            if (parens != 0) continue;
            if (c == '=' && (p + 1 >= line.text.size() || line.text[p + 1] != '=') &&
                (p == 0 || (line.text[p - 1] != '=' && line.text[p - 1] != '!' &&
                            line.text[p - 1] != '<' && line.text[p - 1] != '>'))) {
                assignment = p;
                assignment_op = (p > 0 && (line.text[p - 1] == '+' || line.text[p - 1] == '-' ||
                                           line.text[p - 1] == '*' || line.text[p - 1] == '/'))
                    ? line.text.substr(p - 1, 2) : "=";
                break;
            }
        }

        if (assignment != std::string::npos) {
            statement.kind = Statement::Kind::Assign;
            const auto op_size = assignment_op.size();
            statement.target = trim(line.text.substr(0, assignment - (op_size == 2 ? 1 : 0)));
            statement.op = assignment_op;
            statement.expression = trim(line.text.substr(assignment + 1));
            if (statement.target.empty() || statement.expression.empty())
                throw std::runtime_error("Invalid assignment at script line " + std::to_string(line.number));
        } else {
            statement.kind = Statement::Kind::Expression;
            statement.expression = line.text;
        }
        statements.push_back(std::move(statement));
        ++index;
    }
    return statements;
}

struct Token {
    enum class Kind { Number, String, Identifier, Symbol, End };
    Kind kind = Kind::End;
    std::string text;
};

std::vector<Token> tokenize(const std::string& source) {
    std::vector<Token> tokens;
    for (std::size_t i = 0; i < source.size();) {
        const char c = source[i];
        if (std::isspace(static_cast<unsigned char>(c))) { ++i; continue; }
        if (std::isdigit(static_cast<unsigned char>(c)) ||
            (c == '.' && i + 1 < source.size() && std::isdigit(static_cast<unsigned char>(source[i + 1])))) {
            const auto start = i++;
            while (i < source.size() && (std::isdigit(static_cast<unsigned char>(source[i])) || source[i] == '.')) ++i;
            tokens.push_back({Token::Kind::Number, source.substr(start, i - start)});
            continue;
        }
        if (c == '"' || c == '\'') {
            const char quote = c;
            ++i;
            std::string value;
            bool closed = false;
            while (i < source.size()) {
                char next = source[i++];
                if (next == quote) { closed = true; break; }
                if (next == '\\' && i < source.size()) {
                    const char escaped = source[i++];
                    value.push_back(escaped == 'n' ? '\n' : escaped == 't' ? '\t' : escaped);
                } else value.push_back(next);
            }
            if (!closed) throw std::runtime_error("Unterminated string literal in expression: " + source);
            tokens.push_back({Token::Kind::String, value});
            continue;
        }
        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            const auto start = i++;
            while (i < source.size() && (std::isalnum(static_cast<unsigned char>(source[i])) || source[i] == '_')) ++i;
            while (i + 1 < source.size() && source[i] == '.' &&
                   (std::isalpha(static_cast<unsigned char>(source[i + 1])) || source[i + 1] == '_')) {
                ++i;
                while (i < source.size() && (std::isalnum(static_cast<unsigned char>(source[i])) || source[i] == '_')) ++i;
            }
            tokens.push_back({Token::Kind::Identifier, source.substr(start, i - start)});
            continue;
        }
        if (i + 1 < source.size()) {
            const std::string pair = source.substr(i, 2);
            if (pair == "==" || pair == "!=" || pair == "<=" || pair == ">=" ||
                pair == "+=" || pair == "-=" || pair == "*=" || pair == "/=" ||
                pair == "&&" || pair == "||" || pair == "~=") {
                tokens.push_back({Token::Kind::Symbol, pair});
                i += 2;
                continue;
            }
        }
        if (std::string("+-*/%()!,<>").find(c) != std::string::npos) {
            tokens.push_back({Token::Kind::Symbol, std::string(1, c)});
            ++i;
            continue;
        }
        throw std::runtime_error("Unsupported character in Indivo expression: " + std::string(1, c));
    }
    tokens.push_back({Token::Kind::End, {}});
    return tokens;
}

double as_number(const Value& value) {
    if (const auto* n = std::get_if<double>(&value)) return *n;
    if (const auto* b = std::get_if<bool>(&value)) return *b ? 1.0 : 0.0;
    throw std::runtime_error("Expected a number in Indivo expression");
}

bool as_bool(const Value& value) {
    if (const auto* b = std::get_if<bool>(&value)) return *b;
    if (const auto* n = std::get_if<double>(&value)) return *n != 0.0;
    if (const auto* s = std::get_if<std::string>(&value)) return !s->empty();
    return false;
}

std::string as_string(const Value& value) {
    if (const auto* s = std::get_if<std::string>(&value)) return *s;
    if (const auto* b = std::get_if<bool>(&value)) return *b ? "true" : "false";
    std::ostringstream stream;
    stream << std::get<double>(value);
    return stream.str();
}

SDL_Scancode key_from_name(const std::string& name) {
    const auto upper = [&] {
        std::string value = name;
        std::transform(value.begin(), value.end(), value.begin(),
                       [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        return value;
    }();
    if (upper.size() == 1 && upper[0] >= 'A' && upper[0] <= 'Z')
        return static_cast<SDL_Scancode>(SDL_SCANCODE_A + (upper[0] - 'A'));
    if (upper == "SPACE") return SDL_SCANCODE_SPACE;
    if (upper == "LEFT") return SDL_SCANCODE_LEFT;
    if (upper == "RIGHT") return SDL_SCANCODE_RIGHT;
    if (upper == "UP") return SDL_SCANCODE_UP;
    if (upper == "DOWN") return SDL_SCANCODE_DOWN;
    if (upper == "SHIFT") return SDL_SCANCODE_LSHIFT;
    if (upper == "CTRL" || upper == "CONTROL") return SDL_SCANCODE_LCTRL;
    if (upper == "ENTER" || upper == "RETURN") return SDL_SCANCODE_RETURN;
    if (upper == "ESCAPE" || upper == "ESC") return SDL_SCANCODE_ESCAPE;
    return SDL_SCANCODE_UNKNOWN;
}

struct EvalEnvironment {
    IndivoContext& context;
    std::unordered_map<std::string, Value> locals;
};

Value get_identifier(const std::string& name, EvalEnvironment& env) {
    auto& c = env.context;
    if (name == "true" || name == "True") return true;
    if (name == "false" || name == "False") return false;
    if (name == "nil" || name == "None") return 0.0;
    if (name == "dt" || name == "delta_time") return static_cast<double>(c.delta_time);
    if (name == "self.name") return c.object_name;
    if (name == "self.id") return c.object_id;
    if (name == "self.tag") return c.object_tag;
    if (name == "Input.mouse_x") return static_cast<double>(c.mouse_x);
    if (name == "Input.mouse_y") return static_cast<double>(c.mouse_y);
    if (name == "Input.mouse_wheel_x") return static_cast<double>(c.mouse_wheel_x);
    if (name == "Input.mouse_wheel_y") return static_cast<double>(c.mouse_wheel_y);
    if (name == "Input.mouse_world_x") return static_cast<double>(c.mouse_world_x);
    if (name == "Input.mouse_world_y") return static_cast<double>(c.mouse_world_y);
    if (name == "Camera.x") return c.camera_x ? static_cast<double>(*c.camera_x) : 0.0;
    if (name == "Camera.y") return c.camera_y ? static_cast<double>(*c.camera_y) : 0.0;
    if (name == "Camera.zoom") return c.camera_zoom ? static_cast<double>(*c.camera_zoom) : 1.0;
    if (name == "Time.elapsed") return c.elapsed_time;
    if (name == "Time.delta") return c.delta_time;
    if (name == "Time.real_elapsed") return c.real_elapsed_time;
    if (name == "Time.real_delta") return c.real_delta_time;
    if (name == "Time.scale") return c.time_scale ? static_cast<double>(*c.time_scale) : 1.0;
    if (name == "Time.is_paused") return c.time_scale && *c.time_scale == 0.0f;
    if (name == "Math.pi" || name == "math.pi") return 3.14159265358979323846;
    if (name == "self.x" || name == "self.position.x" || name == "self.transform.x") return c.x ? *c.x : 0.0;
    if (name == "self.y" || name == "self.position.y" || name == "self.transform.y") return c.y ? *c.y : 0.0;
    if (name == "self.width" || name == "self.size.x") return c.width ? *c.width : 0.0;
    if (name == "self.height" || name == "self.size.y") return c.height ? *c.height : 0.0;
    if (name == "self.velocity_x" || name == "self.velocity.x" || name == "self.linear_velocity.x") return c.velocity_x ? *c.velocity_x : 0.0;
    if (name == "self.velocity_y" || name == "self.velocity.y" || name == "self.linear_velocity.y") return c.velocity_y ? *c.velocity_y : 0.0;
    if (name == "self.mass") return c.mass ? static_cast<double>(*c.mass) : 1.0;
    if (name == "self.has_rigidbody") return c.has_rigidbody ? *c.has_rigidbody : false;
    if (name == "self.grounded" || name == "self.is_grounded" || name == "self.is_on_floor")
        return c.grounded ? *c.grounded : false;
    const auto found = env.locals.find(name);
    if (found != env.locals.end()) return found->second;
    if (name.rfind("self.", 0) == 0 && c.fields) {
        const auto field = c.fields->find(name.substr(5));
        if (field != c.fields->end()) return field->second;
        return 0.0;
    }
    throw std::runtime_error("Unknown Indivo value: " + name);
}

void set_identifier(const std::string& name, const Value& value, EvalEnvironment& env) {
    auto& c = env.context;
    const double n = std::holds_alternative<std::string>(value) ? 0.0 : as_number(value);
    if (name == "self.x" || name == "self.position.x" || name == "self.transform.x") { if (c.x) *c.x = static_cast<float>(n); return; }
    if (name == "self.y" || name == "self.position.y" || name == "self.transform.y") { if (c.y) *c.y = static_cast<float>(n); return; }
    if (name == "self.width" || name == "self.size.x") { if (c.width) *c.width = static_cast<float>(n); return; }
    if (name == "self.height" || name == "self.size.y") { if (c.height) *c.height = static_cast<float>(n); return; }
    if (name == "self.velocity_x" || name == "self.velocity.x" || name == "self.linear_velocity.x") { if (c.velocity_x) *c.velocity_x = static_cast<float>(n); return; }
    if (name == "self.velocity_y" || name == "self.velocity.y" || name == "self.linear_velocity.y") { if (c.velocity_y) *c.velocity_y = static_cast<float>(n); return; }
    if (name == "Camera.x") { if (c.camera_x) *c.camera_x = static_cast<float>(n); return; }
    if (name == "Camera.y") { if (c.camera_y) *c.camera_y = static_cast<float>(n); return; }
    if (name == "Camera.zoom") { if (c.camera_zoom) *c.camera_zoom = static_cast<float>(std::clamp(n, 0.05, 20.0)); return; }
    if (name == "Time.scale") { if (c.time_scale) *c.time_scale = static_cast<float>(std::clamp(n, 0.0, 8.0)); return; }
    if (name == "self.grounded" || name == "self.is_grounded" || name == "self.is_on_floor")
        throw std::runtime_error("Grounded state is read-only");
    if (name.rfind("self.", 0) == 0) {
        if (!c.fields) throw std::runtime_error("Persistent fields are unavailable");
        (*c.fields)[name.substr(5)] = value;
        return;
    }
    env.locals[name] = value;
}

class ExpressionParser {
public:
    ExpressionParser(const std::string& source, EvalEnvironment& environment)
        : tokens_(tokenize(source)), env_(environment) {}

    Value evaluate() {
        auto result = parse_or();
        if (peek().kind != Token::Kind::End)
            throw std::runtime_error("Unexpected token in expression: " + peek().text);
        return result;
    }

private:
    std::vector<Token> tokens_;
    std::size_t position_ = 0;
    EvalEnvironment& env_;

    const Token& peek() const { return tokens_[position_]; }
    bool take(const std::string& text) {
        if (peek().text == text) { ++position_; return true; }
        return false;
    }
    Token consume() {
        Token token = peek();
        if (token.kind != Token::Kind::End) ++position_;
        return token;
    }

    Value parse_or() {
        Value left = parse_and();
        while (take("or") || take("||")) {
            const auto right = parse_and();
            left = as_bool(left) || as_bool(right);
        }
        return left;
    }
    Value parse_and() {
        Value left = parse_compare();
        while (take("and") || take("&&")) {
            const auto right = parse_compare();
            left = as_bool(left) && as_bool(right);
        }
        return left;
    }
    Value parse_compare() {
        Value left = parse_add();
        while (peek().text == "==" || peek().text == "!=" || peek().text == "~=" ||
               peek().text == "<" || peek().text == ">" || peek().text == "<=" || peek().text == ">=") {
            const auto op = consume().text;
            const Value right = parse_add();
            bool result = false;
            if (op == "==" || op == "!=" || op == "~=") {
                const bool equal = left.index() == right.index()
                    ? (std::holds_alternative<double>(left) ? std::get<double>(left) == std::get<double>(right)
                       : std::holds_alternative<bool>(left) ? std::get<bool>(left) == std::get<bool>(right)
                       : std::get<std::string>(left) == std::get<std::string>(right))
                    : (as_number(left) == as_number(right));
                result = op == "==" ? equal : !equal;
            } else if (std::holds_alternative<std::string>(left) && std::holds_alternative<std::string>(right)) {
                const auto a = std::get<std::string>(left), b = std::get<std::string>(right);
                if (op == "<") result = a < b; else if (op == ">") result = a > b;
                else if (op == "<=") result = a <= b; else result = a >= b;
            } else {
                const double a = as_number(left), b = as_number(right);
                if (op == "<") result = a < b; else if (op == ">") result = a > b;
                else if (op == "<=") result = a <= b; else result = a >= b;
            }
            left = result;
        }
        return left;
    }
    Value parse_add() {
        Value left = parse_multiply();
        while (peek().text == "+" || peek().text == "-") {
            const auto op = consume().text;
            Value right = parse_multiply();
            if (op == "+" && (std::holds_alternative<std::string>(left) || std::holds_alternative<std::string>(right)))
                left = as_string(left) + as_string(right);
            else left = op == "+" ? as_number(left) + as_number(right) : as_number(left) - as_number(right);
        }
        return left;
    }
    Value parse_multiply() {
        Value left = parse_unary();
        while (peek().text == "*" || peek().text == "/" || peek().text == "%") {
            const auto op = consume().text;
            const double a = as_number(left), b = as_number(parse_unary());
            if ((op == "/" || op == "%") && b == 0.0) throw std::runtime_error("Division by zero in Indivo script");
            if (op == "*") left = a * b;
            else if (op == "/") left = a / b;
            else left = std::fmod(a, b);
        }
        return left;
    }
    Value parse_unary() {
        if (take("not") || take("!")) return !as_bool(parse_unary());
        if (take("-")) return -as_number(parse_unary());
        if (take("+")) return as_number(parse_unary());
        return parse_primary();
    }

    Value call(const std::string& name, const std::vector<Value>& args) {
        auto arg_string = [&](std::size_t index) -> std::string {
            if (index >= args.size()) throw std::runtime_error("Missing argument for " + name);
            return as_string(args[index]);
        };
        auto arg_number = [&](std::size_t index) -> double {
            if (index >= args.size()) throw std::runtime_error("Missing argument for " + name);
            return as_number(args[index]);
        };
        auto raycast_hit = [&]() -> IndivoRaycastHit {
            if (args.size() != 5 && args.size() != 6)
                throw std::runtime_error("Physics2D.raycast_* expects (origin_x, origin_y, direction_x, direction_y, max_distance[, layer_mask])");
            const double raw_mask = args.size() == 6 ? arg_number(5) : 4294967295.0;
            const auto mask = static_cast<std::uint32_t>(
                std::clamp(raw_mask, 0.0, 4294967295.0));
            if (!env_.context.raycast) return {};
            return env_.context.raycast(
                static_cast<float>(arg_number(0)),
                static_cast<float>(arg_number(1)),
                static_cast<float>(arg_number(2)),
                static_cast<float>(arg_number(3)),
                static_cast<float>(arg_number(4)), mask);
        };
        auto key_state = [&](std::size_t index, bool previous) -> bool {
            const auto code = key_from_name(arg_string(index));
            if (code == SDL_SCANCODE_UNKNOWN) return false;
            const auto* keys = previous ? env_.context.keys_previous : env_.context.keys_down;
            return keys && keys[code];
        };
        if (name == "Input.is_key_down" || name == "Input.key_down" || name == "Input.pressed")
            return key_state(0, false);
        if (name == "Input.just_pressed" || name == "Input.was_pressed")
            return key_state(0, false) && !key_state(0, true);
        if (name == "Input.just_released")
            return !key_state(0, false) && key_state(0, true);
        if (name == "Input.axis" || name == "Input.get_axis") {
            const bool negative = key_state(0, false);
            const bool positive = key_state(1, false);
            return static_cast<double>((positive ? 1 : 0) - (negative ? 1 : 0));
        }
        if (name == "Input.action_down" || name == "Input.action_pressed") {
            if (args.size() != 1) throw std::runtime_error(name + " expects one action name");
            return env_.context.action_down && env_.context.action_down(arg_string(0));
        }
        if (name == "Input.action_just_pressed") {
            if (args.size() != 1) throw std::runtime_error("Input.action_just_pressed expects one action name");
            return env_.context.action_just_pressed && env_.context.action_just_pressed(arg_string(0));
        }
        if (name == "Input.action_just_released") {
            if (args.size() != 1) throw std::runtime_error("Input.action_just_released expects one action name");
            return env_.context.action_just_released && env_.context.action_just_released(arg_string(0));
        }
        if (name == "Input.action_axis") {
            if (args.size() != 2) throw std::runtime_error("Input.action_axis(negative, positive) expects two action names");
            const bool negative = env_.context.action_down && env_.context.action_down(arg_string(0));
            const bool positive = env_.context.action_down && env_.context.action_down(arg_string(1));
            return static_cast<double>((positive ? 1 : 0) - (negative ? 1 : 0));
        }
        if (name == "Time.set_scale") {
            if (args.size() != 1) throw std::runtime_error("Time.set_scale(value) expects 1 argument");
            if (env_.context.time_scale)
                *env_.context.time_scale = static_cast<float>(std::clamp(arg_number(0), 0.0, 8.0));
            return true;
        }
        if (name == "Time.pause") {
            if (!args.empty()) throw std::runtime_error("Time.pause() expects no arguments");
            if (env_.context.time_scale) *env_.context.time_scale = 0.0f;
            return true;
        }
        if (name == "Time.resume") {
            if (!args.empty()) throw std::runtime_error("Time.resume() expects no arguments");
            if (env_.context.time_scale && *env_.context.time_scale == 0.0f)
                *env_.context.time_scale = 1.0f;
            return true;
        }

        if (name == "Math.abs" || name == "math.abs" || name == "abs") return std::abs(arg_number(0));
        if (name == "Math.min" || name == "math.min" || name == "min") return std::min(arg_number(0), arg_number(1));
        if (name == "Math.max" || name == "math.max" || name == "max") return std::max(arg_number(0), arg_number(1));
        if (name == "Math.clamp" || name == "math.clamp" || name == "clamp")
            return std::clamp(arg_number(0), arg_number(1), arg_number(2));
        if (name == "Math.lerp" || name == "math.lerp" || name == "lerp")
            return arg_number(0) + (arg_number(1) - arg_number(0)) * arg_number(2);
        if (name == "Math.floor" || name == "math.floor") return std::floor(arg_number(0));
        if (name == "Math.ceil" || name == "math.ceil") return std::ceil(arg_number(0));
        if (name == "Math.round" || name == "math.round") return std::round(arg_number(0));
        if (name == "Math.sqrt" || name == "math.sqrt") return std::sqrt(std::max(0.0, arg_number(0)));
        if (name == "Math.sin" || name == "math.sin") return std::sin(arg_number(0));
        if (name == "Math.cos" || name == "math.cos") return std::cos(arg_number(0));
        if (name == "Math.tan" || name == "math.tan") return std::tan(arg_number(0));
        if (name == "Math.atan" || name == "math.atan") return std::atan(arg_number(0));
        if (name == "Math.atan2" || name == "math.atan2") return std::atan2(arg_number(0), arg_number(1));
        if (name == "Math.pow" || name == "math.pow") return std::pow(arg_number(0), arg_number(1));
        if (name == "Math.exp" || name == "math.exp") return std::exp(arg_number(0));
        if (name == "Math.log" || name == "math.log") {
            const double value = arg_number(0);
            if (value <= 0.0) throw std::runtime_error("Math.log expects a positive value");
            return std::log(value);
        }
        if (name == "Math.sign" || name == "math.sign") {
            const double value = arg_number(0);
            return value > 0.0 ? 1.0 : value < 0.0 ? -1.0 : 0.0;
        }
        if (name == "Math.distance" || name == "math.distance") {
            const double dx = arg_number(2) - arg_number(0);
            const double dy = arg_number(3) - arg_number(1);
            return std::hypot(dx, dy);
        }
        if (name == "Math.move_towards" || name == "math.move_towards") {
            const double current = arg_number(0);
            const double target = arg_number(1);
            const double max_delta = std::max(0.0, arg_number(2));
            const double difference = target - current;
            return std::abs(difference) <= max_delta
                ? target : current + std::copysign(max_delta, difference);
        }
        if (name == "Math.smoothstep" || name == "math.smoothstep") {
            const double edge0 = arg_number(0), edge1 = arg_number(1), value = arg_number(2);
            if (edge0 == edge1) return value < edge0 ? 0.0 : 1.0;
            const double t = std::clamp((value - edge0) / (edge1 - edge0), 0.0, 1.0);
            return t * t * (3.0 - 2.0 * t);
        }
        if (name == "Math.deg_to_rad" || name == "math.deg_to_rad")
            return arg_number(0) * (3.14159265358979323846 / 180.0);
        if (name == "Math.rad_to_deg" || name == "math.rad_to_deg")
            return arg_number(0) * (180.0 / 3.14159265358979323846);
        if (name == "Math.pi" || name == "math.pi") return 3.14159265358979323846;
        if (name == "Random.range" || name == "random.range" || name == "Random.number") {
            if (env_.context.random_range) return env_.context.random_range(arg_number(0), arg_number(1));
            return arg_number(0);
        }
        if (name == "Random.integer" || name == "random.integer") {
            const double minimum = std::ceil(std::min(arg_number(0), arg_number(1)));
            const double maximum = std::floor(std::max(arg_number(0), arg_number(1)));
            if (minimum > maximum) return minimum;
            const double sample = env_.context.random_range
                ? env_.context.random_range(minimum, maximum + 1.0) : minimum;
            return std::clamp(std::floor(sample), minimum, maximum);
        }
        if (name == "Random.boolean" || name == "random.boolean")
            return env_.context.random_range ? env_.context.random_range(0.0, 1.0) >= 0.5 : false;

        if (name == "Rigidbody2D.add_force" || name == "Physics2D.add_force") {
            if (args.size() != 2) throw std::runtime_error(name + "(x, y) expects 2 arguments");
            if (!env_.context.body_add_force) throw std::runtime_error("Rigidbody2D.add_force requires a Rigidbody2D component");
            env_.context.body_add_force(static_cast<float>(arg_number(0)), static_cast<float>(arg_number(1)));
            return true;
        }
        if (name == "Rigidbody2D.apply_impulse" || name == "Physics2D.apply_impulse") {
            if (args.size() != 2) throw std::runtime_error(name + "(x, y) expects 2 arguments");
            if (!env_.context.body_apply_impulse) throw std::runtime_error("Rigidbody2D.apply_impulse requires a Rigidbody2D component");
            env_.context.body_apply_impulse(static_cast<float>(arg_number(0)), static_cast<float>(arg_number(1)));
            return true;
        }
        if (name == "Rigidbody2D.set_velocity" || name == "Physics2D.set_velocity") {
            if (args.size() != 2) throw std::runtime_error(name + "(x, y) expects 2 arguments");
            if (!env_.context.body_set_velocity) throw std::runtime_error("Rigidbody2D.set_velocity requires a Rigidbody2D component");
            env_.context.body_set_velocity(static_cast<float>(arg_number(0)), static_cast<float>(arg_number(1)));
            return true;
        }

        if (name == "Physics2D.raycast_id") {
            const auto hit = raycast_hit();
            return hit.hit ? hit.object_id : std::string{};
        }
        if (name == "Physics2D.raycast_distance") {
            const auto hit = raycast_hit();
            return hit.hit ? static_cast<double>(hit.distance) : -1.0;
        }
        if (name == "Physics2D.raycast_x") {
            const auto hit = raycast_hit();
            return hit.hit ? static_cast<double>(hit.point_x) : 0.0;
        }
        if (name == "Physics2D.raycast_y") {
            const auto hit = raycast_hit();
            return hit.hit ? static_cast<double>(hit.point_y) : 0.0;
        }
        if (name == "Physics2D.raycast_normal_x") {
            const auto hit = raycast_hit();
            return hit.hit ? static_cast<double>(hit.normal_x) : 0.0;
        }
        if (name == "Physics2D.raycast_normal_y") {
            const auto hit = raycast_hit();
            return hit.hit ? static_cast<double>(hit.normal_y) : 0.0;
        }

        if (name == "Physics2D.overlaps" || name == "Physics2D.is_overlapping")
            return env_.context.overlaps_id && env_.context.overlaps_id(arg_string(0));
        if (name == "Physics2D.overlaps_tag")
            return env_.context.overlaps_tag && env_.context.overlaps_tag(arg_string(0));
        if (name == "Physics2D.first_overlapping_tag")
            return env_.context.first_overlap_tag ? env_.context.first_overlap_tag(arg_string(0)) : std::string{};
        if (name == "Physics2D.just_entered" || name == "Physics2D.entered")
            return env_.context.entered_id && env_.context.entered_id(arg_string(0));
        if (name == "Physics2D.just_entered_tag")
            return env_.context.entered_tag && env_.context.entered_tag(arg_string(0));
        if (name == "Physics2D.just_exited" || name == "Physics2D.exited")
            return env_.context.exited_id && env_.context.exited_id(arg_string(0));
        if (name == "Physics2D.just_exited_tag")
            return env_.context.exited_tag && env_.context.exited_tag(arg_string(0));
        if (name == "Physics2D.overlap_count")
            return env_.context.overlap_count ? static_cast<double>(env_.context.overlap_count()) : 0.0;

        if (name == "Scene.exists" || name == "Scene.has_object")
            return env_.context.object_exists && env_.context.object_exists(arg_string(0));
        if (name == "Scene.find_by_tag" || name == "Scene.find_tag")
            return env_.context.find_by_tag ? env_.context.find_by_tag(arg_string(0)) : std::string{};
        if (name == "Scene.find_by_name")
            return env_.context.find_by_name ? env_.context.find_by_name(arg_string(0)) : std::string{};
        if (name == "Scene.get_name")
            return env_.context.get_object_name ? env_.context.get_object_name(arg_string(0)) : std::string{};
        if (name == "Scene.get_tag")
            return env_.context.get_object_tag ? env_.context.get_object_tag(arg_string(0)) : std::string{};
        if (name == "Scene.count_tag")
            return env_.context.count_tag ? static_cast<double>(env_.context.count_tag(arg_string(0))) : 0.0;
        if (name == "Scene.destroy_tag")
            return env_.context.destroy_tag ? static_cast<double>(env_.context.destroy_tag(arg_string(0))) : 0.0;
        if (name == "Scene.spawn") {
            if (args.size() < 1 || args.size() > 3) throw std::runtime_error("Scene.spawn(prefab[, x, y]) expects 1 to 3 arguments");
            const float x = args.size() > 1 ? static_cast<float>(arg_number(1)) : 0.0f;
            const float y = args.size() > 2 ? static_cast<float>(arg_number(2)) : 0.0f;
            if (!env_.context.spawn) throw std::runtime_error("Scene.spawn is unavailable");
            return env_.context.spawn(arg_string(0), x, y);
        }
        if (name == "Scene.destroy") {
            const std::string id = args.empty() ? env_.context.object_id : arg_string(0);
            return env_.context.destroy && env_.context.destroy(id);
        }
        if (name == "self.destroy")
            return env_.context.destroy && env_.context.destroy(env_.context.object_id);
        if (name == "Scene.change_scene" || name == "Scene.load")
        {
            if (!env_.context.change_scene) throw std::runtime_error("Scene changes are unavailable");
            env_.context.change_scene(arg_string(0));
            return true;
        }

        if (name == "Timer.every" || name == "Timer.after") {
            if (args.size() != 2) throw std::runtime_error(name + " expects (key, seconds)");
            return env_.context.timer && env_.context.timer(arg_string(0), arg_number(1), name == "Timer.after");
        }

        if (name == "Audio.play" || name == "Audio.play_sound") {
            if (args.empty() || args.size() > 2) throw std::runtime_error("Audio.play(path[, volume]) expects 1 or 2 arguments");
            const float volume = args.size() > 1 ? static_cast<float>(arg_number(1)) : 1.0f;
            if (!env_.context.play_sound) throw std::runtime_error("Audio is unavailable");
            env_.context.play_sound(arg_string(0), volume);
            return true;
        }
        if (name == "Audio.tone" || name == "Audio.beep") {
            if (args.size() < 2 || args.size() > 3)
                throw std::runtime_error("Audio.tone(frequency, duration[, volume]) expects 2 or 3 arguments");
            const float volume = args.size() > 2 ? static_cast<float>(arg_number(2)) : 1.0f;
            if (!env_.context.play_tone) throw std::runtime_error("Tone audio is unavailable");
            env_.context.play_tone(static_cast<float>(arg_number(0)), static_cast<float>(arg_number(1)), volume);
            return true;
        }
        if (name == "Audio.stop_all") {
            if (env_.context.stop_sounds) env_.context.stop_sounds();
            return true;
        }
        if (name == "Audio.set_volume") {
            if (env_.context.set_audio_volume) env_.context.set_audio_volume(static_cast<float>(arg_number(0)));
            return true;
        }
        if (name == "Input.mouse_down")
            return env_.context.mouse_down && env_.context.mouse_down[0];
        if (name == "Input.just_mouse_pressed")
            return env_.context.mouse_down && env_.context.mouse_down[0] &&
                   (!env_.context.mouse_previous || !env_.context.mouse_previous[0]);
        if (name == "Input.just_mouse_released")
            return env_.context.mouse_down && env_.context.mouse_previous &&
                   !env_.context.mouse_down[0] && env_.context.mouse_previous[0];
        if (name == "Input.mouse_button_down") {
            if (args.size() != 1) throw std::runtime_error("Input.mouse_button_down(button) expects 1 argument");
            return env_.context.mouse_button_down && env_.context.mouse_button_down(arg_string(0));
        }
        if (name == "Input.just_mouse_button_pressed") {
            if (args.size() != 1) throw std::runtime_error("Input.just_mouse_button_pressed(button) expects 1 argument");
            return env_.context.mouse_button_just_pressed &&
                   env_.context.mouse_button_just_pressed(arg_string(0));
        }
        if (name == "Input.just_mouse_button_released") {
            if (args.size() != 1) throw std::runtime_error("Input.just_mouse_button_released(button) expects 1 argument");
            return env_.context.mouse_button_just_released &&
                   env_.context.mouse_button_just_released(arg_string(0));
        }

        if (name == "Camera.set_position") {
            if (args.size() != 2) throw std::runtime_error("Camera.set_position(x, y) expects 2 arguments");
            if (env_.context.camera_x) *env_.context.camera_x = static_cast<float>(arg_number(0));
            if (env_.context.camera_y) *env_.context.camera_y = static_cast<float>(arg_number(1));
            return true;
        }
        if (name == "Camera.move") {
            if (args.size() != 2) throw std::runtime_error("Camera.move(dx, dy) expects 2 arguments");
            if (env_.context.camera_x) *env_.context.camera_x += static_cast<float>(arg_number(0));
            if (env_.context.camera_y) *env_.context.camera_y += static_cast<float>(arg_number(1));
            return true;
        }
        if (name == "Camera.set_zoom") {
            if (args.size() != 1) throw std::runtime_error("Camera.set_zoom(value) expects 1 argument");
            if (env_.context.camera_zoom)
                *env_.context.camera_zoom = static_cast<float>(std::clamp(arg_number(0), 0.05, 20.0));
            return true;
        }
        if (name == "Transform3D.set_position" || name == "Transform3D.move" ||
            name == "Transform3D.set_rotation" || name == "Transform3D.rotate" ||
            name == "Transform3D.set_scale") {
            if (args.size() != 3)
                throw std::runtime_error(name + "(x, y, z) expects 3 arguments");
            const float x = static_cast<float>(arg_number(0));
            const float y = static_cast<float>(arg_number(1));
            const float z = static_cast<float>(arg_number(2));
            if (name == "Transform3D.set_position" && env_.context.transform3d_set_position)
                env_.context.transform3d_set_position(x, y, z);
            else if (name == "Transform3D.move" && env_.context.transform3d_move)
                env_.context.transform3d_move(x, y, z);
            else if (name == "Transform3D.set_rotation" && env_.context.transform3d_set_rotation)
                env_.context.transform3d_set_rotation(x, y, z);
            else if (name == "Transform3D.rotate" && env_.context.transform3d_rotate)
                env_.context.transform3d_rotate(x, y, z);
            else if (name == "Transform3D.set_scale" && env_.context.transform3d_set_scale)
                env_.context.transform3d_set_scale(x, y, z);
            else
                throw std::runtime_error(name + " requires a 3D MeshRenderer3D object");
            return true;
        }
        if (name == "MeshRenderer3D.set_visible") {
            if (args.size() != 1)
                throw std::runtime_error("MeshRenderer3D.set_visible(value) expects 1 argument");
            if (!env_.context.mesh3d_set_visible)
                throw std::runtime_error("MeshRenderer3D.set_visible requires a 3D mesh object");
            env_.context.mesh3d_set_visible(as_bool(args[0]));
            return true;
        }
        if (name == "Rigidbody3D.add_force" || name == "Rigidbody3D.apply_impulse" ||
            name == "Rigidbody3D.set_velocity") {
            if (args.size() != 3)
                throw std::runtime_error(name + "(x, y, z) expects 3 arguments");
            const float x = static_cast<float>(arg_number(0));
            const float y = static_cast<float>(arg_number(1));
            const float z = static_cast<float>(arg_number(2));
            if (name == "Rigidbody3D.add_force" && env_.context.body3d_add_force)
                env_.context.body3d_add_force(x, y, z);
            else if (name == "Rigidbody3D.apply_impulse" && env_.context.body3d_apply_impulse)
                env_.context.body3d_apply_impulse(x, y, z);
            else if (name == "Rigidbody3D.set_velocity" && env_.context.body3d_set_velocity)
                env_.context.body3d_set_velocity(x, y, z);
            else
                throw std::runtime_error(name + " requires a dynamic Rigidbody3D and collider");
            return true;
        }
        if (name == "Physics3D.overlaps") {
            if (args.size() != 1) throw std::runtime_error("Physics3D.overlaps(object_id) expects 1 argument");
            return env_.context.physics3d_overlaps &&
                   env_.context.physics3d_overlaps(arg_string(0));
        }
        if (name == "Physics3D.overlap_count") {
            if (!args.empty()) throw std::runtime_error("Physics3D.overlap_count() expects no arguments");
            return env_.context.physics3d_overlap_count
                ? static_cast<double>(env_.context.physics3d_overlap_count()) : 0.0;
        }
        if (name == "Camera3D.set_position" || name == "Camera3D.move" ||
            name == "Camera3D.look_at") {
            if (args.size() != 3)
                throw std::runtime_error(name + "(x, y, z) expects 3 arguments");
            const float x = static_cast<float>(arg_number(0));
            const float y = static_cast<float>(arg_number(1));
            const float z = static_cast<float>(arg_number(2));
            if (name == "Camera3D.set_position" && env_.context.camera3d_set_position)
                env_.context.camera3d_set_position(x, y, z);
            else if (name == "Camera3D.move" && env_.context.camera3d_move)
                env_.context.camera3d_move(x, y, z);
            else if (name == "Camera3D.look_at" && env_.context.camera3d_look_at)
                env_.context.camera3d_look_at(x, y, z);
            else
                throw std::runtime_error(name + " requires an active 3D scene");
            return true;
        }
        if (name == "Camera3D.set_fov") {
            if (args.size() != 1) throw std::runtime_error("Camera3D.set_fov(degrees) expects 1 argument");
            if (!env_.context.camera3d_set_fov)
                throw std::runtime_error("Camera3D.set_fov requires an active 3D scene");
            env_.context.camera3d_set_fov(static_cast<float>(arg_number(0)));
            return true;
        }

        if (name == "Sprite.play") {
            if (args.size() != 1) throw std::runtime_error("Sprite.play(animation_name) expects 1 argument");
            return env_.context.sprite_play && env_.context.sprite_play(arg_string(0));
        }
        if (name == "Sprite.stop") {
            if (!args.empty()) throw std::runtime_error("Sprite.stop() expects no arguments");
            if (env_.context.sprite_stop) env_.context.sprite_stop();
            return true;
        }
        if (name == "Sprite.set_frame") {
            if (args.size() != 1) throw std::runtime_error("Sprite.set_frame(index) expects 1 argument");
            return env_.context.sprite_set_frame && env_.context.sprite_set_frame(static_cast<int>(arg_number(0)));
        }
        if (name == "Sprite.flip_x") {
            if (args.size() != 1) throw std::runtime_error("Sprite.flip_x(value) expects 1 argument");
            if (env_.context.sprite_flip_x) env_.context.sprite_flip_x(as_bool(args[0]));
            return true;
        }
        if (name == "Sprite.flip_y") {
            if (args.size() != 1) throw std::runtime_error("Sprite.flip_y(value) expects 1 argument");
            if (env_.context.sprite_flip_y) env_.context.sprite_flip_y(as_bool(args[0]));
            return true;
        }
        if (name == "Sprite.set_rotation") {
            if (args.size() != 1) throw std::runtime_error("Sprite.set_rotation(degrees) expects 1 argument");
            if (env_.context.sprite_set_rotation)
                env_.context.sprite_set_rotation(static_cast<float>(arg_number(0)));
            return true;
        }
        if (name == "Sprite.set_visible") {
            if (args.size() != 1) throw std::runtime_error("Sprite.set_visible(value) expects 1 argument");
            if (env_.context.sprite_set_visible) env_.context.sprite_set_visible(as_bool(args[0]));
            return true;
        }
        if (name == "Particles.burst") {
            if (args.size() != 1) throw std::runtime_error("Particles.burst(count) expects 1 argument");
            if (!env_.context.particles_burst) throw std::runtime_error("Particles.burst requires a ParticleEmitter component");
            const int count = static_cast<int>(std::clamp(arg_number(0), 0.0, 8192.0));
            env_.context.particles_burst(count);
            return true;
        }
        if (name == "Particles.set_emitting") {
            if (args.size() != 1) throw std::runtime_error("Particles.set_emitting(value) expects 1 argument");
            if (!env_.context.particles_set_emitting) throw std::runtime_error("Particles.set_emitting requires a ParticleEmitter component");
            env_.context.particles_set_emitting(as_bool(args[0]));
            return true;
        }
        if (name == "Particles.set_rate") {
            if (args.size() != 1) throw std::runtime_error("Particles.set_rate(rate) expects 1 argument");
            if (!env_.context.particles_set_rate) throw std::runtime_error("Particles.set_rate requires a ParticleEmitter component");
            env_.context.particles_set_rate(static_cast<float>(std::clamp(arg_number(0), 0.0, 10000.0)));
            return true;
        }
        if (name == "Particles.clear") {
            if (!args.empty()) throw std::runtime_error("Particles.clear() expects no arguments");
            if (!env_.context.particles_clear) throw std::runtime_error("Particles.clear requires a ParticleEmitter component");
            env_.context.particles_clear();
            return true;
        }
        if (name == "Save.get") {
            if (args.empty() || args.size() > 2)
                throw std::runtime_error("Save.get(key[, fallback]) expects 1 or 2 arguments");
            if (!env_.context.save_get) throw std::runtime_error("Save data service is unavailable");
            const IndivoValue fallback = args.size() > 1 ? args[1] : IndivoValue{0.0};
            return env_.context.save_get(arg_string(0), fallback);
        }
        if (name == "Save.set") {
            if (args.size() != 2) throw std::runtime_error("Save.set(key, value) expects 2 arguments");
            if (!env_.context.save_set) throw std::runtime_error("Save data service is unavailable");
            env_.context.save_set(arg_string(0), args[1]);
            return true;
        }
        if (name == "Save.has") {
            if (args.size() != 1) throw std::runtime_error("Save.has(key) expects 1 argument");
            if (!env_.context.save_has) throw std::runtime_error("Save data service is unavailable");
            return env_.context.save_has(arg_string(0));
        }
        if (name == "Save.delete") {
            if (args.size() != 1) throw std::runtime_error("Save.delete(key) expects 1 argument");
            if (!env_.context.save_delete) throw std::runtime_error("Save data service is unavailable");
            return env_.context.save_delete(arg_string(0));
        }
        if (name == "Save.clear") {
            if (!args.empty()) throw std::runtime_error("Save.clear() expects no arguments");
            if (!env_.context.save_clear) throw std::runtime_error("Save data service is unavailable");
            env_.context.save_clear();
            return true;
        }
        if (name == "Save.flush") {
            if (!args.empty()) throw std::runtime_error("Save.flush() expects no arguments");
            if (!env_.context.save_flush) throw std::runtime_error("Save data service is unavailable");
            env_.context.save_flush();
            return true;
        }
        if (name == "UI.set_text") {
            if (args.size() != 1) throw std::runtime_error("UI.set_text(text) expects 1 argument");
            if (!env_.context.text_set) throw std::runtime_error("UI.set_text requires a TextRenderer component");
            env_.context.text_set(arg_string(0));
            return true;
        }
        if (name == "UI.set_text_color") {
            if (args.size() < 3 || args.size() > 4)
                throw std::runtime_error("UI.set_text_color(r, g, b[, a]) expects 3 or 4 arguments");
            if (!env_.context.text_set_color) throw std::runtime_error("UI.set_text_color requires a TextRenderer component");
            const float alpha = args.size() == 4 ? static_cast<float>(arg_number(3)) : 255.0f;
            env_.context.text_set_color(
                static_cast<float>(arg_number(0)),
                static_cast<float>(arg_number(1)),
                static_cast<float>(arg_number(2)), alpha);
            return true;
        }
        if (name == "UI.set_wrap_width") {
            if (args.size() != 1) throw std::runtime_error("UI.set_wrap_width(width) expects 1 argument");
            if (!env_.context.text_set_wrap_width) throw std::runtime_error("UI.set_wrap_width requires a TextRenderer component");
            env_.context.text_set_wrap_width(static_cast<int>(std::clamp(arg_number(0), 0.0, 8192.0)));
            return true;
        }
        if (name == "UI.is_hovered") {
            if (!args.empty()) throw std::runtime_error("UI.is_hovered() expects no arguments");
            return env_.context.ui_is_hovered && env_.context.ui_is_hovered();
        }
        if (name == "UI.is_pressed") {
            if (!args.empty()) throw std::runtime_error("UI.is_pressed() expects no arguments");
            return env_.context.ui_is_pressed && env_.context.ui_is_pressed();
        }
        if (name == "UI.just_clicked") {
            if (!args.empty()) throw std::runtime_error("UI.just_clicked() expects no arguments");
            return env_.context.ui_just_clicked && env_.context.ui_just_clicked();
        }
        if (name == "UI.just_released") {
            if (!args.empty()) throw std::runtime_error("UI.just_released() expects no arguments");
            return env_.context.ui_just_released && env_.context.ui_just_released();
        }
        if (name == "UI.set_enabled") {
            if (args.size() != 1) throw std::runtime_error("UI.set_enabled(bool) expects 1 argument");
            if (!env_.context.ui_set_enabled) throw std::runtime_error("UI.set_enabled requires a Button2D component");
            env_.context.ui_set_enabled(as_bool(args[0]));
            return true;
        }
        if (name == "print") {
            for (std::size_t i = 0; i < args.size(); ++i) {
                if (i) std::cout << ' ';
                std::cout << as_string(args[i]);
            }
            std::cout << '\n';
            return 0.0;
        }
        throw std::runtime_error("Unknown Indivo function: " + name);
    }

    Value parse_primary() {
        if (take("(")) {
            Value value = parse_or();
            if (!take(")")) throw std::runtime_error("Expected ')' in Indivo expression");
            return value;
        }
        const Token token = consume();
        if (token.kind == Token::Kind::Number) return std::stod(token.text);
        if (token.kind == Token::Kind::String) return token.text;
        if (token.kind != Token::Kind::Identifier)
            throw std::runtime_error("Expected a value in Indivo expression");

        if (take("(")) {
            std::vector<Value> args;
            if (!take(")")) {
                do { args.push_back(parse_or()); } while (take(","));
                if (!take(")")) throw std::runtime_error("Expected ')' after function arguments");
            }
            return call(token.text, args);
        }
        return get_identifier(token.text, env_);
    }
};

Value evaluate(const std::string& expression, EvalEnvironment& environment) {
    return ExpressionParser(expression, environment).evaluate();
}

void execute(const std::vector<Statement>& statements, EvalEnvironment& environment) {
    for (const auto& statement : statements) {
        if (statement.kind == Statement::Kind::Assign) {
            Value value = evaluate(statement.expression, environment);
            if (statement.op != "=") {
                const Value previous = get_identifier(statement.target, environment);
                const double a = as_number(previous), b = as_number(value);
                if (statement.op == "+=") value = a + b;
                else if (statement.op == "-=") value = a - b;
                else if (statement.op == "*=") value = a * b;
                else if (statement.op == "/=") {
                    if (b == 0.0) throw std::runtime_error("Division by zero in assignment");
                    value = a / b;
                }
            }
            set_identifier(statement.target, value, environment);
        } else if (statement.kind == Statement::Kind::Expression) {
            evaluate(statement.expression, environment);
        } else if (statement.kind == Statement::Kind::While) {
            int iterations = 0;
            while (as_bool(evaluate(statement.expression, environment))) {
                if (++iterations > 10000)
                    throw std::runtime_error("while loop exceeded 10000 iterations at script line " + std::to_string(statement.line));
                execute(statement.else_body, environment);
            }
        } else if (statement.kind == Statement::Kind::ForRange) {
            const double first = as_number(evaluate(statement.range_start, environment));
            const double last = as_number(evaluate(statement.range_end, environment));
            const double step = as_number(evaluate(statement.range_step, environment));
            if (step == 0.0) throw std::runtime_error("range() step cannot be zero");
            int iterations = 0;
            for (double i = first; step > 0.0 ? i < last : i > last; i += step) {
                if (++iterations > 10000)
                    throw std::runtime_error("for loop exceeded 10000 iterations at script line " + std::to_string(statement.line));
                environment.locals[statement.iterator] = i;
                execute(statement.else_body, environment);
            }
        } else {
            bool handled = false;
            for (const auto& branch : statement.branches) {
                if (as_bool(evaluate(branch.condition, environment))) {
                    execute(branch.body, environment);
                    handled = true;
                    break;
                }
            }
            if (!handled) execute(statement.else_body, environment);
        }
    }
}

std::vector<std::string> split_lines(const std::string& source) {
    std::vector<std::string> lines;
    std::istringstream input(source);
    std::string line;
    while (std::getline(input, line)) lines.push_back(line);
    return lines;
}
} // namespace

struct IndivoScript::Impl {
    std::filesystem::path source_path;
    std::vector<Statement> start_nodes;
    std::vector<Statement> update_nodes;
    bool has_start = false;
    bool started = false;
};

IndivoScript::IndivoScript(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
IndivoScript::~IndivoScript() = default;
IndivoScript::IndivoScript(IndivoScript&&) noexcept = default;
IndivoScript& IndivoScript::operator=(IndivoScript&&) noexcept = default;

std::unique_ptr<IndivoScript> IndivoScript::load(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot open Indivo script: " + path.string());
    std::ostringstream buffer;
    buffer << input.rdbuf();
    const auto source_lines = split_lines(buffer.str());

    bool lua_style = false;
    for (const auto& line : source_lines) {
        const auto clean = trim(remove_comment(line));
        if ((starts_with(clean, "function ") || starts_with(clean, "local function ")) &&
            clean.find(':') == std::string::npos) {
            lua_style = true;
            break;
        }
    }

    auto get_body = [&](const std::string& callback) {
        return lua_style ? extract_lua_function(source_lines, callback)
                         : extract_python_function(source_lines, callback);
    };

    auto impl = std::make_unique<Impl>();
    impl->source_path = path;
    auto start_lines = get_body("start");
    if (start_lines.empty()) start_lines = get_body("on_start");
    impl->has_start = !start_lines.empty();
    if (impl->has_start) {
        std::size_t index = 0;
        impl->start_nodes = parse_block(start_lines, index, 0);
    }

    auto update_lines = get_body("update");
    if (update_lines.empty()) update_lines = get_body("on_update");
    if (update_lines.empty())
        throw std::runtime_error("Indivo script must define update(self, dt) or on_update(self, dt): " + path.string());
    std::size_t index = 0;
    impl->update_nodes = parse_block(update_lines, index, 0);
    if (index != update_lines.size())
        throw std::runtime_error("Could not parse all statements in Indivo script: " + path.string());

    return std::unique_ptr<IndivoScript>(new IndivoScript(std::move(impl)));
}

void IndivoScript::start(IndivoContext& context) {
    if (!impl_ || impl_->started) return;
    impl_->started = true;
    if (impl_->has_start) {
        context.delta_time = 0.0f;
        EvalEnvironment environment{context, {}};
        execute(impl_->start_nodes, environment);
    }
}

void IndivoScript::update(IndivoContext& context, float delta_time) {
    if (!impl_) return;
    context.delta_time = delta_time;
    EvalEnvironment environment{context, {}};
    execute(impl_->update_nodes, environment);
}

const std::filesystem::path& IndivoScript::path() const {
    return impl_->source_path;
}
