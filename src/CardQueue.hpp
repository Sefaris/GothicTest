#pragma once
#include <algorithm>
#include <chrono>
#include <deque>
#include <string>

namespace gothicTest {

// Strings and timestamps only. The draw list never retains a zCView.
class CardQueue {
public:
    using Clock = std::chrono::steady_clock;
    struct Card {
        std::string label;
        unsigned number;
        Clock::time_point start;
        bool navigation;
    };
    void push(const std::string& label, Clock::time_point now) {
        const bool start = label.rfind("@nav ", 0) == 0;
        const bool end = label.rfind("@end ", 0) == 0;
        if (start || end) {
            for (auto& card : cards_) {
                if (!card.navigation) continue;
                card.label = label.substr(5);
                card.navigation = start;
                card.start = now - std::chrono::milliseconds(150);
                return;
            }
        }
        if (cards_.size() == 4) {
            // Reserve the running navigation's number even under unrelated inputs.
            const auto first = std::find_if(cards_.begin(), cards_.end(),
                [](const auto& card) { return !card.navigation; });
            if (first != cards_.end()) cards_.erase(first);
        }
        cards_.push_back({start || end ? label.substr(5) : label, ++counter_, now, start});
    }
    const std::deque<Card>& visible(Clock::time_point now) {
        cards_.erase(std::remove_if(cards_.begin(), cards_.end(), [&](const Card& card) {
            // Navigation is bounded to five minutes. Expire a lost final update.
            return now - card.start >= std::chrono::milliseconds(card.navigation ? 305000 : 3200);
        }), cards_.end());
        return cards_;
    }
private:
    std::deque<Card> cards_;
    unsigned counter_ = 0;
};
} // namespace gothicTest
