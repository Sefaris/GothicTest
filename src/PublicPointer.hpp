#pragma once
namespace gothicTest {
// No global foreground spoofing. One cooperating UI can query the exact
// virtual sample scope on the game thread, while native gameplay is unchanged.
class PublicPointer {
    using Predicate = bool (*)();
    inline static thread_local Predicate active_ = nullptr;
public:
    class Render {
        Predicate previous_ = active_;
    public:
        explicit Render(Predicate predicate) noexcept { active_ = predicate; }
        ~Render() { active_ = previous_; }
        Render(const Render&) = delete;
        Render& operator=(const Render&) = delete;
    };
    static bool armed() noexcept { return active_ && active_(); }
};
}
