#pragma once

#include <filesystem>
#include <memory>
#include <string>

struct IndivoContext {
    float* x = nullptr;
    float* y = nullptr;
    float* width = nullptr;
    float* height = nullptr;
    float* velocity_x = nullptr;
    float* velocity_y = nullptr;
    bool* grounded = nullptr;
    const bool* keys_down = nullptr;
    const bool* keys_previous = nullptr;
    std::string object_name;
    float delta_time = 0.0f;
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
