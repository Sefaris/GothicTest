#include "PhysicalMouse.hpp"
#include <cassert>

int main() {
    gothicTest::PhysicalMouse gate;
    bool device = false;
    int writes = 0;
    auto set = [&](bool on){ device = on; ++writes; };
    auto enabled = [&]{ return device; };
    auto rejects = [](auto action) {
        bool error = false;
        try { action(); } catch (const std::runtime_error&) { error = true; }
        assert(error);
    };
    rejects([&]{ gate.change(true, false, set, enabled); });
    assert(!device && !gate.requested() && !writes);
    assert(gate.change(true, true, set, enabled));
    assert(gate.poll(true, set, enabled) && writes == 1);
    assert(!gate.poll(false, set, enabled) && !device && writes == 2);
    assert(!gate.poll(true, set, enabled) && writes == 2);
    rejects([&]{ gate.change(true, true, [](bool){}, enabled); });
    assert(!gate.requested() && !device);
    gate.change(true, true, set, enabled);
    rejects([&]{ gate.change(false, false, [](bool){}, enabled); });
    assert(gate.requested());
    assert(!gate.change(false, false, set, enabled) && !device);
    gate.change(true, true, set, enabled);
    device = false;
    assert(!gate.poll(true, set, enabled));
}
