#include "WorldChange.hpp"
#include <cassert>
#include <vector>

using namespace gothicTest;
using Panel = WorldPanel;

int main() {
    auto run = [](std::vector<Panel> states, std::vector<Panel> expected, int frames) {
        int ticks = 0;
        std::vector<Panel> actions;
        settleWorldPanels([&] {
            auto i = static_cast<std::size_t>(ticks);
            return i < states.size() ? states[i] : Panel::None;
        }, [&](Panel panel) { actions.push_back(panel); }, [&] { ++ticks; });
        assert(actions == expected && ticks == frames);
    };
    run({}, {}, 0);
    run({Panel::Dialogue, Panel::Dialogue}, {Panel::Dialogue}, 4);
    run({Panel::Trade, Panel::Trade, Panel::Dialogue}, {Panel::Trade, Panel::Dialogue}, 5);
    run({Panel::Inventory, Panel::Closing}, {Panel::Inventory}, 41);
    run({Panel::Dialogue, Panel::None, Panel::Inventory}, {Panel::Dialogue, Panel::Inventory}, 42);
    for (auto stuck : {Panel::Dialogue, Panel::Trade, Panel::Inventory, Panel::Closing}) {
        int ticks = 0, attempts = 0;
        try {
            settleWorldPanels([&] { return stuck; }, [&](Panel) { ++attempts; }, [&] { ++ticks; });
            assert(false);
        } catch (const std::runtime_error&) {}
        assert(ticks == 120 && attempts == (stuck == Panel::Closing ? 0 : 1));
    }
    int checks = 0;
    bool interrupted = false;
    try {
        settleWorldPanels([&] {
            if (++checks > 1) throw std::runtime_error("world changed");
            return Panel::Dialogue;
        }, [](Panel) {}, [] {});
    } catch (const std::runtime_error&) { interrupted = true; }
    assert(interrupted && checks == 2);
}
