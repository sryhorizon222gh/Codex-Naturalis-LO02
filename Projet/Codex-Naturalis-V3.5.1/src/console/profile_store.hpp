#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

namespace codex::achievements {

struct LoadResult {
    std::string data;
    bool found = false;
    std::string error;
};

class ProfileStore {
public:
    virtual ~ProfileStore() = default;
    virtual LoadResult load() const = 0;
    virtual std::string save(std::string_view data) = 0;
};

class MemoryProfileStore final : public ProfileStore {
public:
    LoadResult load() const override { return {data_, hasData_, {}}; }
    std::string save(std::string_view data) override;

private:
    std::string data_;
    bool hasData_ = false;
};

class FileProfileStore final : public ProfileStore {
public:
    explicit FileProfileStore(std::filesystem::path path) : path_(std::move(path)) {}
    LoadResult load() const override;
    std::string save(std::string_view data) override;

private:
    std::filesystem::path path_;
};

}  // namespace codex::achievements
