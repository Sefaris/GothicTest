#pragma once
#include <algorithm>
#include <stdexcept>
#include <vector>

namespace gothicTest {

// Logical actions can have several bindings, e.g. Ctrl and the left mouse button.
class HeldInput {
    struct Binding {
        int code;
        unsigned short action;
        bool newKey;
        bool newAction;
    };
    std::vector<Binding> bindings_;
public:
    bool pressed(int code) const {
        return std::any_of(bindings_.begin(), bindings_.end(), [=](const auto& b) { return b.code == code; });
    }
    bool active(unsigned short id) const {
        return id && std::any_of(bindings_.begin(), bindings_.end(), [=](const auto& b) { return b.action == id; });
    }
    bool keyEdge(int code) const {
        return std::any_of(bindings_.begin(), bindings_.end(), [=](const auto& b) { return b.code == code && b.newKey; });
    }
    bool actionEdge(unsigned short id) const {
        return std::any_of(bindings_.begin(), bindings_.end(), [=](const auto& b) { return b.action == id && b.newAction; });
    }
    bool down(int code, unsigned short action) {
        if (pressed(code)) throw std::invalid_argument("Input already held");
        const bool start = action && !active(action);
        bindings_.push_back({code, action, true, start});
        return start;
    }
    unsigned short up(int code) {
        const auto it = std::find_if(bindings_.begin(), bindings_.end(), [=](const auto& b) { return b.code == code; });
        if (it == bindings_.end()) return 0;
        const auto action = it->action;
        bindings_.erase(it);
        return active(action) ? 0 : action;
    }
    void endFrame() {
        for (auto& b : bindings_) b.newKey = b.newAction = false;
    }
};

} // namespace gothicTest
