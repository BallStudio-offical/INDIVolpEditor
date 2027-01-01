#include "save_data.hpp"

#include <fstream>
#include <stdexcept>
#include <utility>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

SaveData::SaveData(std::filesystem::path file_path)
    : file_path_(std::move(file_path)) {}

void SaveData::load() {
    values_.clear();
    dirty_ = false;
    if (!std::filesystem::exists(file_path_)) return;

    std::ifstream input(file_path_, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open save data: " + file_path_.string());

    json document;
    try {
        input >> document;
    } catch (const std::exception& error) {
        throw std::runtime_error("Invalid save data '" + file_path_.string() + "': " + error.what());
    }
    if (!document.is_object())
        throw std::runtime_error("Save data root must be a JSON object: " + file_path_.string());

    for (auto it = document.begin(); it != document.end(); ++it) {
        const auto& value = it.value();
        if (value.is_boolean()) values_.emplace(it.key(), value.get<bool>());
        else if (value.is_number()) values_.emplace(it.key(), value.get<double>());
        else if (value.is_string()) values_.emplace(it.key(), value.get<std::string>());
        else throw std::runtime_error("Unsupported saved value for key '" + it.key() +
                                      "' (only number, boolean and string are supported)");
    }
}

IndivoValue SaveData::get(const std::string& key, const IndivoValue& fallback) const {
    const auto found = values_.find(key);
    return found == values_.end() ? fallback : found->second;
}

bool SaveData::has(const std::string& key) const {
    return values_.contains(key);
}

void SaveData::set(const std::string& key, const IndivoValue& value) {
    if (key.empty() || key.size() > 256)
        throw std::runtime_error("Save key must contain 1–256 characters");
    const auto found = values_.find(key);
    if (found != values_.end() && found->second == value) return;
    values_[key] = value;
    dirty_ = true;
}

bool SaveData::erase(const std::string& key) {
    const bool removed = values_.erase(key) != 0;
    dirty_ = dirty_ || removed;
    return removed;
}

void SaveData::clear() {
    if (values_.empty()) return;
    values_.clear();
    dirty_ = true;
}

void SaveData::flush() {
    if (!dirty_) return;

    if (!file_path_.parent_path().empty())
        std::filesystem::create_directories(file_path_.parent_path());

    json document = json::object();
    for (const auto& [key, value] : values_) {
        std::visit([&](const auto& item) { document[key] = item; }, value);
    }

    auto temporary = file_path_;
    temporary += ".tmp";
    auto backup = file_path_;
    backup += ".bak";

    {
        std::ofstream output(temporary, std::ios::binary | std::ios::trunc);
        if (!output) throw std::runtime_error("Cannot create temporary save file: " + temporary.string());
        output << document.dump(2) << '\n';
        output.flush();
        if (!output) {
            output.close();
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            throw std::runtime_error("Failed writing save data: " + temporary.string());
        }
    }

    std::error_code ec;
    std::filesystem::remove(backup, ec);
    ec.clear();
    const bool had_original = std::filesystem::exists(file_path_);
    if (had_original) {
        std::filesystem::rename(file_path_, backup, ec);
        if (ec) {
            std::filesystem::remove(temporary);
            throw std::runtime_error("Cannot preserve previous save file: " + ec.message());
        }
    }

    std::filesystem::rename(temporary, file_path_, ec);
    if (ec) {
        if (had_original) {
            std::error_code restore_error;
            std::filesystem::rename(backup, file_path_, restore_error);
        }
        std::filesystem::remove(temporary);
        throw std::runtime_error("Cannot replace save file: " + ec.message());
    }

    if (had_original) {
        std::error_code ignored;
        std::filesystem::remove(backup, ignored);
    }
    dirty_ = false;
}
