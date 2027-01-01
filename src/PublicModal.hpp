#pragma once

namespace gothicTest {

// One-way public evidence from cooperating UI code on the rendering thread.
// No observer is installed between renders or in ordinary play.
class PublicModal {
    inline static thread_local PublicModal* active_ = nullptr;
    unsigned generation_ = 0;
    int tick_ = -1;
    unsigned input_ = 0;
    const void* provider_ = nullptr;
public:
    struct Back {
        const void* provider = nullptr;
        unsigned generation = 0;
        int tick = -1;
        bool consumed = false;
    };
private:
    inline static thread_local Back* activeBack_ = nullptr;
public:
    class Render {
        PublicModal* previous_ = active_;
        Back* previousBack_ = activeBack_;
    public:
        Render(PublicModal& target, unsigned generation, int tick, Back* back = nullptr) noexcept {
            target = {};
            target.generation_ = generation;
            target.tick_ = tick;
            active_ = generation ? &target : nullptr;
            activeBack_ = back && active_ && !back->consumed && back->generation == generation &&
                tick > 0 && back->tick == tick - 1 ? back : nullptr;
        }
        Render(const Render&) = delete;
        Render& operator=(const Render&) = delete;
        ~Render() { active_ = previous_; activeBack_ = previousBack_; }
    };

    static void report(unsigned input) noexcept {
        if (!active_ || (input != 1 && input != 2)) return;
        // Competing reports prove capture, but cannot select a back key.
        active_->input_ = active_->input_ ? 1u : input;
        active_->provider_ = nullptr;
    }

    // A provider may advertise its own ordinary Back handler when unfocused.
    // Competing reports invalidate the scoped action, just like ordinary Back.
    static void reportScopedBack(const void* provider) noexcept {
        if (!active_ || !provider) return;
        if (active_->input_) { active_->input_ = 1u; active_->provider_ = nullptr; }
        else { active_->input_ = 3u; active_->provider_ = provider; }
    }
    bool armBack(Back& request, unsigned generation, int tick) const noexcept {
        if (current(generation, tick) != 3 || !provider_) return false;
        request = {provider_, generation, tick, false};
        return true;
    }
    static bool takeBack(const void* provider) noexcept {
        if (!activeBack_ || !provider || activeBack_->provider != provider || activeBack_->consumed)
            return false;
        activeBack_->consumed = true;
        return true;
    }

    unsigned current(unsigned generation, int tick) const noexcept {
        return generation && generation == generation_ && tick == tick_ ? input_ : 0u;
    }
};

} // namespace gothicTest
