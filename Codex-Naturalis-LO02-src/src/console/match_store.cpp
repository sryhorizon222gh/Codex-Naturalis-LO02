#include "console/match_store.hpp"

#include <algorithm>
#include <fstream>

namespace codex::session {
namespace fs = std::filesystem;

bool isValidSaveName(std::string_view name)
{
    if (name.empty() || name.size() > 40 ||
        name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") != name.npos)
        return false;
    if (name == "con" || name == "prn" || name == "aux" || name == "nul") return false;
    const auto prefix = name.substr(0, 3);
    return !(name.size() == 4 && (prefix == "com" || prefix == "lpt") &&
             name.back() >= '1' && name.back() <= '9');
}

SaveLoadResult MemoryMatchStore::load(std::string_view name) const
{
    if (!isValidSaveName(name)) return {{}, false, "invalid save name"};
    const auto it = saves_.find(std::string(name));
    if (it == saves_.end()) return {};
    return {it->second, true, {}};
}

std::string MemoryMatchStore::save(std::string_view name, std::string_view data)
{
    if (!isValidSaveName(name)) return "invalid save name";
    saves_[std::string(name)] = data;
    return {};
}

std::string MemoryMatchStore::remove(std::string_view name)
{
    if (!isValidSaveName(name)) return "invalid save name";
    return saves_.erase(std::string(name)) ? "" : "save not found";
}

SaveListResult MemoryMatchStore::list() const
{
    SaveListResult result;
    for (const auto& entry : saves_) result.names.push_back(entry.first);
    return result;
}

std::string FileMatchStore::remove(std::string_view name)
{
    if (!isValidSaveName(name)) return "invalid save name";
    const auto target = directory_ / (std::string(name) + ".txt");
    std::error_code ec;
    const auto st = fs::symlink_status(target, ec);
    if (st.type() == fs::file_type::not_found) return "save not found";
    if (ec) return ec.message();
    if (fs::is_symlink(st)) return "save is a symbolic link";
    if (!fs::is_regular_file(st)) return "save is not a regular file";
    if (!fs::remove(target, ec)) return ec ? ec.message() : "save not found";
    return {};
}

SaveListResult FileMatchStore::list() const
{
    std::error_code ec;
    if (!fs::exists(directory_, ec)) return {{}, ec ? ec.message() : ""};
    if (!fs::is_directory(directory_, ec)) return {{}, "saves path is not a directory"};
    SaveListResult result;
    for (fs::directory_iterator it(directory_, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() != ".txt") continue;
        const auto status = it->symlink_status(ec);
        if (ec) break;
        if (!fs::is_regular_file(status)) continue;
        const auto stem = it->path().stem().string();
        if (isValidSaveName(stem)) result.names.push_back(stem);
    }
    if (ec) return {{}, ec.message()};
    std::sort(result.names.begin(), result.names.end());
    return result;
}

SaveLoadResult FileMatchStore::load(std::string_view name) const
{
    if (!isValidSaveName(name)) return {{}, false, "invalid save name"};
    const auto target = directory_ / (std::string(name) + ".txt");
    std::error_code ec;
    const auto st = fs::symlink_status(target, ec);
    if (st.type() == fs::file_type::not_found) return {};
    if (ec) return {{}, false, ec.message()};
    if (fs::is_symlink(st)) return {{}, false, "save is a symbolic link"};
    if (!fs::is_regular_file(st)) return {{}, false, "save is not a regular file"};
    std::ifstream in(target, std::ios::binary);
    if (!in) return {{}, false, "cannot open save"};
    std::string data;
    char buffer[4096];
    do {
        in.read(buffer, sizeof buffer);
        data.append(buffer, static_cast<std::size_t>(in.gcount()));
    } while (in);
    if (in.bad() || !in.eof()) return {{}, false, "cannot read save"};
    return {std::move(data), true, {}};
}

std::string FileMatchStore::save(std::string_view name, std::string_view data)
{
    if (!isValidSaveName(name)) return "invalid save name";
    const auto target = directory_ / (std::string(name) + ".txt");
    std::error_code ec;
    fs::create_directories(directory_, ec);
    if (ec) return ec.message();
    if (fs::is_symlink(target, ec)) return "save is a symbolic link";
    if (fs::is_directory(target, ec)) return "save path is a directory";

    auto tmp = target;
    tmp += ".tmp";
    // Never truncate another file through a stale temporary link.
    if (fs::is_symlink(tmp, ec)) return "temporary save is a symbolic link";
    if (fs::exists(tmp, ec) && (!fs::is_regular_file(tmp, ec) || fs::hard_link_count(tmp, ec) != 1))
        return "unsafe temporary save";
    std::ofstream out(tmp, std::ios::binary);
    if (!out) return "cannot open temporary save";
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    out.flush();
    out.close();
    std::error_code cleanup;
    if (!out) {
        fs::remove(tmp, cleanup);
        return "cannot write temporary save";
    }
    fs::rename(tmp, target, ec);
#ifdef _WIN32
    if (ec && fs::is_regular_file(fs::symlink_status(target, cleanup))) {
        fs::remove(target, cleanup);
        if (!cleanup) fs::rename(tmp, target, ec);
    }
#endif
    if (ec) fs::remove(tmp, cleanup);
    return ec ? ec.message() : "";
}

}  // namespace codex::session
