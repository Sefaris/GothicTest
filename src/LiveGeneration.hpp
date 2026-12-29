#pragma once
#include <stdexcept>
#include <string>

namespace gothicTest {
// The engine loop and Live requests share the same thread. A nested load
// invalidates the old state immediately. Never issue observations mid-load.
class LiveGeneration {
    unsigned serial_ = 1;
    unsigned depth_ = 0;
public:
    void invalidate() noexcept {
        if (serial_ && ++serial_ > 2147483647u) serial_ = 0;
    }
    class Transition {
        LiveGeneration& owner_;
    public:
        explicit Transition(LiveGeneration& owner) noexcept : owner_(owner) {
            if (!owner_.depth_++) owner_.invalidate();
        }
        Transition(const Transition&) = delete;
        Transition& operator=(const Transition&) = delete;
        ~Transition() { --owner_.depth_; }
    };
    unsigned current() const {
        if (!serial_ || depth_) throw std::runtime_error("Live generation unavailable");
        return serial_;
    }
};

// Only the latest complete sample may be consumed. Compare the entire view
// again, including generation, menu, tick, cursor, journal and balance.
class DialogueGuard {
    std::string sample_;
public:
    void clear() { sample_.clear(); }
    void arm(const std::string& sample) { sample_ = sample; }
    void consume(const std::string& current, const std::string& receipt) {
        const bool same = !sample_.empty() && sample_ == current;
        clear();
        if (!same || receipt.size() != 36) throw std::runtime_error("Dialogue context expired");
        for (size_t i = 0; i < receipt.size(); ++i) {
            const char c = receipt[i];
            const bool dash = i == 8 || i == 13 || i == 18 || i == 23;
            if (dash ? c != '-' : !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f')))
                throw std::invalid_argument("Invalid dialogue receipt");
        }
    }
};
}
