#pragma once
#include <cstddef>
#include <string>
#include <string_view>

namespace gothicTest {

inline constexpr std::size_t maxCommandBytes = 128;

// The pipe is a byte stream. One read may hold a partial line or several
// commands. Retain the suffix until the next receive(), including on pause.
class CommandBuffer {
public:
    bool append(std::string_view bytes) {
        if (bytes.size() > maxCommandBytes + 1 || pending_.size() > maxCommandBytes) return false;
        pending_.append(bytes);
        const auto end = pending_.find('\n');
        return (end == std::string::npos ? pending_.size() : end) <= maxCommandBytes;
    }

    bool take(std::string& line) {
        const auto end = pending_.find('\n');
        if (end == std::string::npos || end > maxCommandBytes) return false;
        line.assign(pending_, 0, end);
        pending_.erase(0, end + 1);
        return true;
    }

private:
    std::string pending_;
};

} // namespace gothicTest
