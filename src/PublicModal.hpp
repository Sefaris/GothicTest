#pragma once

namespace gothicTest {

// One-way public evidence from cooperating UI code on the rendering thread.
// No observer is installed between renders or in ordinary play.
class PublicModal {
    inline static thread_local PublicModal* active_ = nullptr;
    unsigned generation_ = 0;
    int tick_ = -1;
    unsigned input_ = 0;
public:
    class Render {
        PublicModal* previous_ = active_;
    public:
        Render(PublicModal& target, unsigned generation, int tick) noexcept {
            target = {};
            target.generation_ = generation;
            target.tick_ = tick;
            active_ = generation ? &target : nullptr;
        }
        Render(const Render&) = delete;
        Render& operator=(const Render&) = delete;
        ~Render() { active_ = previous_; }
    };

    static void report(unsigned input) noexcept {
        if (!active_ || (input != 1 && input != 2)) return;
        // Competing reports prove capture, but cannot select a back key.
        active_->input_ = active_->input_ ? 1u : input;
    }

    unsigned current(unsigned generation, int tick) const noexcept {
        return generation && generation == generation_ && tick == tick_ ? input_ : 0u;
    }
};

} // namespace gothicTest
