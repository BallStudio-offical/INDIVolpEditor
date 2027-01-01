#include "save_data.hpp"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>

int main() {
    const auto root = std::filesystem::temp_directory_path() / "indivolp_save_data_tests";
    std::error_code ignored;
    std::filesystem::remove_all(root, ignored);
    const auto file = root / "user_data" / "save.json";

    {
        SaveData save(file);
        save.load();
        assert(save.size() == 0);
        assert(!save.dirty());

        save.set("high_score", 1250.0);
        save.set("music_enabled", true);
        save.set("player_name", std::string("Test Pilot"));
        assert(save.dirty());
        assert(save.has("high_score"));
        save.flush();
        assert(!save.dirty());
        assert(std::filesystem::is_regular_file(file));
    }

    {
        SaveData loaded(file);
        loaded.load();
        assert(loaded.size() == 3);
        assert(std::abs(std::get<double>(loaded.get("high_score")) - 1250.0) < 0.001);
        assert(std::get<bool>(loaded.get("music_enabled")));
        assert(std::get<std::string>(loaded.get("player_name")) == "Test Pilot");
        assert(std::get<double>(loaded.get("missing", 42.0)) == 42.0);

        assert(loaded.erase("music_enabled"));
        assert(!loaded.has("music_enabled"));
        assert(!loaded.erase("not_found"));
        loaded.set("temporary", std::string("remove me"));
        loaded.clear();
        assert(loaded.size() == 0);
        assert(loaded.dirty());
        loaded.set("high_score", 1500.0);
        loaded.set("player_name", std::string("Test Pilot"));
        loaded.flush();
    }

    {
        SaveData loaded(file);
        loaded.load();
        assert(loaded.size() == 2);
        assert(std::abs(std::get<double>(loaded.get("high_score")) - 1500.0) < 0.001);
        assert(std::get<std::string>(loaded.get("player_name")) == "Test Pilot");
        assert(!loaded.has("music_enabled"));
    }

    std::filesystem::remove_all(root, ignored);
    std::cout << "SaveData tests passed\n";
    return 0;
}
