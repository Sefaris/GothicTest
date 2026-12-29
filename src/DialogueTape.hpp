#pragma once
#include <deque>
#include <string>
#include <utility>

namespace gothicTest {
// Sequence is session-wide, including across world loads and drops.
class DialogueTape {
    unsigned sequence_ = 0;
    std::deque<std::pair<unsigned,std::string>> entries_;
public:
    unsigned cursor() const { return sequence_; }
    void append(int tick, unsigned conversation, const std::string& fields) {
        const auto id = ++sequence_;
        entries_.emplace_back(id, "{\"seq\":" + std::to_string(id) + ",\"tick\":" +
            std::to_string(tick) + ",\"conversation\":" + std::to_string(conversation) + "," + fields + "}");
        if (entries_.size() > 512) entries_.pop_front();
    }
    void clear() { entries_.clear(); }
    void lost() { ++sequence_; entries_.clear(); }
    std::string read(unsigned after, unsigned limit) const {
        const unsigned first = entries_.empty() ? sequence_ + 1 : entries_.front().first;
        const bool gap = after < first - 1 || after > sequence_;
        unsigned cursor = gap ? first - 1 : after;
        std::string result = "{\"events\":[";
        unsigned n = 0;
        for (const auto& entry : entries_) {
            if (entry.first <= cursor) continue;
            if (n++) result += ',';
            result += entry.second;
            cursor = entry.first;
            if (n == limit) break;
        }
        return result + "],\"next\":" + std::to_string(cursor) + ",\"latest\":" +
            std::to_string(sequence_) + ",\"gap\":" + (gap ? "true}" : "false}");
    }
};
}
