#pragma once

#include "indivo.hpp"

#include <filesystem>
#include <string>
#include <unordered_map>

class SaveData {
public:
    explicit SaveData(std::filesystem::path file_path);

    void load();
    IndivoValue get(const std::string& key, const IndivoValue& fallback = 0.0) const;
    bool has(const std::string& key) const;
    void set(const std::string& key, const IndivoValue& value);
    bool erase(const std::string& key);
    void clear();
    void flush();

    bool dirty() const { return dirty_; }
    std::size_t size() const { return values_.size(); }
    const std::filesystem::path& path() const { return file_path_; }

private:
    std::filesystem::path file_path_;
    std::unordered_map<std::string, IndivoValue> values_;
    bool dirty_ = false;
};
