#pragma once
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace gothicTest {
inline int regularSlots(int entries, bool classic) {
    if (entries <= 1) throw std::runtime_error("No regular save slots available");
    return (std::min)(entries - 1, classic ? 15 : 20);
}

struct SaveEvidence {
    bool cached = false;
    bool files = false;
    std::string revision;
    bool occupied() const { return cached || files; }
    bool consistent() const { return !occupied() || (cached && !revision.empty()); }
    void requireWrite(bool overwrite) const {
        if (!consistent()) throw std::runtime_error("Save slot and disk disagree or save is incomplete. Reopen the profile");
        if (occupied() && !overwrite) throw std::runtime_error("Choose an empty regular slot or explicitly request overwrite");
    }
};

// The engine's save manager survives external moves. Never infer that a slot
// is empty from a missing directory, or from the cached name alone.
inline SaveEvidence inspectSave(const std::filesystem::path& dir, bool cached, const std::string& title) {
    namespace fs = std::filesystem;
    SaveEvidence result{cached, false, {}};
    const auto kind = fs::symlink_status(dir);
    if (!fs::exists(kind)) return result;
    result.files = true;
    if (!fs::is_directory(kind)) return result;
    if (fs::is_empty(dir)) {
        result.files = false;
        return result;
    }
    if (!cached) return result;
    std::string revision;
    for (const auto* name : {"SAVEINFO.SAV", "SAVEHDR.SAV", "SAVEDAT.SAV"}) {
        const auto path = dir / name;
        if (!fs::is_regular_file(fs::symlink_status(path)) || !fs::file_size(path)) return result;
        if (!revision.empty()) revision += '.';
        revision += std::to_string(fs::last_write_time(path).time_since_epoch().count()) +
            "-" + std::to_string(fs::file_size(path));
    }
    // Both supported engines archive the visible title in the ASCII header.
    std::ifstream input(dir / "SAVEINFO.SAV", std::ios::binary);
    char line[1024];
    for (int i = 0; i < 64 && input.getline(line, sizeof line); ++i) {
        std::string value(line);
        if (!value.empty() && value.back() == '\r') value.pop_back();
        const auto start = value.find_first_not_of(" \t");
        if (start != std::string::npos && value.substr(start) == "Title=string:" + title) {
            result.revision = revision;
            break;
        }
    }
    return result;
}
}
