#pragma once
#include <stdexcept>

namespace gothicTest {

enum class WorldPanel { None, Trade, Dialogue, EndingScript, Inventory, Closing };

// Close each layer once, on the old world. Re-read all engine state after
// every tick. A mod may keep a window open or start a new conversation.
template<class Read, class Close, class Tick>
void settleWorldPanels(Read read, Close close, Tick tick) {
    auto panel = read();
    if (panel == WorldPanel::None) return;
    bool trade = false, dialogue = false, inventory = false;
    int idle = 0;
    // Exit can wait for an actor to finish a routine or a script. Only the
    // engine-confirmed wait gets extra time. Neither budget resets on flicker.
    int ordinary = 120, script = 600;
    for (;;) {
        if (panel == WorldPanel::EndingScript) {
            if (script-- == 0) throw std::runtime_error("Cannot change world: dialogue script did not finish");
            dialogue = true; // Exit is already pending.
        } else if (ordinary-- == 0) {
            throw std::runtime_error("Cannot change world: dialogue, trade or inventory did not close");
        }
        if (panel == WorldPanel::Trade && !trade) {
            trade = true;
            close(panel);
        } else if (panel == WorldPanel::Dialogue && !dialogue) {
            dialogue = true;
            close(panel);
        } else if (panel == WorldPanel::Inventory && !inventory) {
            inventory = true;
            close(panel);
        }
        tick();
        panel = read();
        idle = panel == WorldPanel::None ? idle + 1 : 0;
        // Allow container and loot animations to release their old-world references.
        if (idle >= (inventory ? 40 : 3)) return;
    }
}
} // namespace gothicTest
