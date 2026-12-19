#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace codex::session {

bool isValidSaveName(std::string_view name);

struct SaveLoadResult {
    std::string data;
    bool found = false;
    std::string error;
};

struct SaveListResult {
    std::vector<std::string> names;
    std::string error;
};

class MatchStore {
public:
    virtual ~MatchStore() = default;
    virtual SaveLoadResult load(std::string_view name) const = 0;
    virtual std::string save(std::string_view name, std::string_view data) = 0;
    virtual std::string remove(std::string_view name) = 0;
    virtual SaveListResult list() const = 0;
};

class MemoryMatchStore final : public MatchStore {
public:
    SaveLoadResult load(std::string_view name) const override;
    std::string save(std::string_view name, std::string_view data) override;
    std::string remove(std::string_view name) override;
    SaveListResult list() const override;

private:
    std::map<std::string, std::string> saves_;
};

class FileMatchStore final : public MatchStore {
public:
    explicit FileMatchStore(std::filesystem::path directory) : directory_(std::move(directory)) {}
    SaveLoadResult load(std::string_view name) const override;
    std::string save(std::string_view name, std::string_view data) override;
    std::string remove(std::string_view name) override;
    SaveListResult list() const override;

private:
    std::filesystem::path directory_;
};

}  // namespace codex::session
