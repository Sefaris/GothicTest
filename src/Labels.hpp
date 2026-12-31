#pragma once
#include <chrono>
#include <stdexcept>
#include <string>
#include <vector>
#include <algorithm>

namespace gothicTest {
struct Label {
    std::string id, text;
    int x = 0, y = 0, ttl = 0;
    unsigned rgb = 0xffffff;
};

class Labels {
public:
    using Clock = std::chrono::steady_clock;
    struct Entry { Label value; Clock::time_point until; };
    const std::vector<Entry>& visible(Clock::time_point now) {
        entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
            [&](const auto& entry) { return entry.until <= now; }), entries_.end());
        return entries_;
    }
    void update(Label label, Clock::time_point now) {
        visible(now);
        if (label.id.empty()) { entries_.clear(); return; }
        const auto it = std::find_if(entries_.begin(), entries_.end(),
            [&](const auto& e) { return e.value.id == label.id; });
        if (label.text.empty()) {
            if (it != entries_.end()) entries_.erase(it);
            return;
        }
        const auto until = label.ttl ? now + std::chrono::milliseconds(label.ttl) : (Clock::time_point::max)();
        if (it != entries_.end()) *it = {std::move(label), until};
        else if (entries_.size() < 8) entries_.push_back({std::move(label), until});
        else throw std::invalid_argument("At most eight active overlay labels");
    }
private:
    std::vector<Entry> entries_;
};
}
