#pragma once
#include <stdexcept>

namespace gothicTest {
// The test session owns an initially disabled mouse. Handing off the device
// never releases the IPC clock or grants permission to move the OS pointer.
class PhysicalMouse {
    bool requested_ = false;
public:
    bool requested() const noexcept { return requested_; }

    template<class Set, class Enabled>
    bool change(bool on, bool allowed, Set set, Enabled enabled) {
        if (on && !allowed)
            throw std::runtime_error("Physical mouse requires an idle foreground Live window");
        requested_ = true; // also retry cleanup if the adapter cannot confirm off
        set(on);
        if (enabled() != on) {
            set(false);
            requested_ = enabled();
            throw std::runtime_error("Mouse device change not confirmed");
        }
        requested_ = on;
        return on;
    }

    template<class Set, class Enabled>
    bool poll(bool allowed, Set set, Enabled enabled) {
        if (requested_ && (!allowed || !enabled()))
            return change(false, false, set, enabled);
        return requested_;
    }
};
}
