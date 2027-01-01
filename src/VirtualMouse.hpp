#pragma once
#include "Engine.hpp"
#include "Protocol.hpp"
#include <array>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace gothicTest {
bool testMouseSession();
bool testFixtureSession();

struct PointerSample {
    unsigned id;
    int dx, dy;
    bool left;
    int positionReads = 0, leftReads = 0, deviceReads = 0, inputUpdates = 0;
    bool focused = true;
    void readPosition(float& x, float& y, float& wheel) {
        ++positionReads;
        x = static_cast<float>(dx);
        y = static_cast<float>(dy);
        wheel = 0;
    }
    bool readLeft() { ++leftReads; return left; }
    bool delivered() const { return positionReads > 0 && (!left || leftReads > 0); }
};

inline Reply pointerReceipt(const Command& command, bool before, std::optional<bool> paused,
                            const std::vector<PointerSample>& samples, const Reply& state, bool ownedLive = false) {
    std::ostringstream out;
    out << std::boolalpha << R"({"surface":)" << quote(command.name)
        << R"(,"paused":)" << (!paused.has_value() ? "null" : *paused ? "true" : "false")
        << R"(,"scope":)" << quote(ownedLive ? "owned-live" : "foreground-classic")
        << R"(,"sessionOwned":true,"physicalBefore":)" << before
        << R"(,"restored":true,"released":true,"polls":[)";
    for (const auto& sample : samples) {
        if (&sample != &samples.front()) out << ',';
        out << R"({"id":)" << sample.id << R"(,"dx":)" << sample.dx << R"(,"dy":)" << sample.dy
            << R"(,"left":)" << sample.left << R"(,"leftReads":)" << sample.leftReads
            << R"(,"positionReads":)" << sample.positionReads << R"(,"deviceReads":)" << sample.deviceReads
            << R"(,"inputUpdates":)" << sample.inputUpdates
            << R"(,"focused":)" << sample.focused << R"(,"isolated":true,"inputProcessed":true})";
    }
    out << R"(],"state":)" << state.json << '}';
    return {out.str()};
}

// Only one render owns a particular sample. A drag starts and ends at rest.
// Stop sending motion after the first missing read, but still render button-up
// when the window and surface remain valid.
template<class Render>
std::vector<PointerSample> pointerGesture(unsigned& id, bool button,
                                        const std::vector<std::array<int, 2>>& moves, Render render) {
    std::vector<PointerSample> samples;
    samples.reserve(moves.size() + 2);
    auto step = [&](int x, int y, bool left) {
        samples.push_back({++id, x, y, left});
        render(samples.back());
        return samples.back().delivered();
    };
    if (!button || step(0, 0, true))
        for (auto delta : moves) if (!step(delta[0], delta[1], button)) break;
    if (button) step(0, 0, false);
    return samples;
}

// Keep the real device off, even if a load reapplied user settings. Restore
// the exact previous state only on the same input object, including exceptions.
template<class Same, class Enabled, class Set, class Run>
bool isolatedMouse(Same same, Enabled enabled, Set set, Run run) {
    const bool before = enabled();
    auto restore = [&] {
        if (!same()) throw std::runtime_error("Mouse input object changed");
        if (enabled() != before) set(before);
        if (!same() || enabled() != before) throw std::runtime_error("Mouse restoration failed");
    };
    try {
        if (before) set(false);
        if (!same() || enabled()) throw std::runtime_error("Physical mouse isolation failed");
        run();
        if (!same() || enabled()) throw std::runtime_error("Physical mouse isolation lost");
    } catch (...) {
        restore();
        throw;
    }
    restore();
    return before;
}

namespace GT_VARIANT {
struct PointerSource {
    const void* input;
    void* window;
    PointerSample* sample = nullptr;
    PointerSample* refreshing = nullptr;
    bool cancelled = false;
    bool deviceChecked = false;
    bool allowBackground = false;
    static inline thread_local PointerSource* current = nullptr;
    static PointerSource* active(const void* device) {
        return current && current->input == device ? current : nullptr;
    }
    // Never call a getter to test whether a consumer read the sample.
    template<class Focus>
    static PointerSample* observe(const void* device, Focus focused) {
        auto* source = active(device);
        if (!source || !source->sample) return nullptr;
        if (!focused(source->window)) source->cancelled = true;
        return source->cancelled ? nullptr : source->sample;
    }
    static PointerSample* renderSample(const void* device);
    static bool authorized();
    struct Bind {
        explicit Bind(PointerSource& source) {
            if (current) throw std::runtime_error("Nested virtual mouse");
            current = &source;
        }
        ~Bind() { current->sample = current->refreshing = nullptr; current = nullptr; }
        Bind(const Bind&) = delete;
        Bind& operator=(const Bind&) = delete;
    };
};
}
}
