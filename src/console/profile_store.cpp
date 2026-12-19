#include "console/profile_store.hpp"

#include <fstream>

namespace codex::achievements {
namespace fs = std::filesystem;

std::string MemoryProfileStore::save(std::string_view data)
{
    data_ = data;
    hasData_ = true;
    return {};
}

LoadResult FileProfileStore::load() const
{
    std::error_code ec;
    const auto st = fs::symlink_status(path_, ec);
    if (fs::is_symlink(st)) return {{}, false, "profile is a symbolic link"};
    if (st.type() == fs::file_type::not_found) ec.clear();
    if (!fs::exists(st)) return {{}, false, ec ? ec.message() : ""};
    if (!fs::is_regular_file(st)) return {{}, false, "profile is not a regular file"};
    std::ifstream in(path_, std::ios::binary);
    if (!in) return {{}, false, "cannot open profile"};
    std::string data;
    char buffer[4096];
    do {
        in.read(buffer, sizeof buffer);
        data.append(buffer, static_cast<std::size_t>(in.gcount()));
    } while (in);
    if (in.bad() || !in.eof()) return {{}, false, "cannot read profile"};
    return {std::move(data), true, {}};
}

std::string FileProfileStore::save(std::string_view data)
{
    std::error_code ec;
    const auto parent = path_.parent_path();
    if (!parent.empty()) fs::create_directories(parent, ec);
    if (ec) return ec.message();
    if (fs::is_symlink(path_, ec)) return "profile is a symbolic link";
    if (fs::is_directory(path_, ec)) return "profile path is a directory";

    auto tmp = path_;
    tmp += ".tmp";
    // Never truncate another file through a stale temporary link.
    if (fs::is_symlink(tmp, ec)) return "temporary profile is a symbolic link";
    if (fs::exists(tmp, ec) && (!fs::is_regular_file(tmp, ec) || fs::hard_link_count(tmp, ec) != 1))
        return "unsafe temporary profile";
    std::ofstream out(tmp, std::ios::binary);
    if (!out) return "cannot open temporary profile";
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    out.flush();
    out.close();
    std::error_code cleanup;
    if (!out) {
        fs::remove(tmp, cleanup);
        return "cannot write temporary profile";
    }
    fs::rename(tmp, path_, ec);
    if (ec && fs::is_regular_file(fs::symlink_status(path_, cleanup))) {
        fs::remove(path_, cleanup);
        if (!cleanup) fs::rename(tmp, path_, ec);
    }
    if (ec) fs::remove(tmp, cleanup);
    return ec ? ec.message() : "";
}

}  // namespace codex::achievements
