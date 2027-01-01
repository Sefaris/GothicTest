#pragma once
#include <string_view>

namespace gothicTest {
// The mod pulls an explicitly supported name during the one armed render.
// The bridge never looks up an arbitrary script symbol or calls a provider pointer.
inline bool validFixtureName(std::string_view name) noexcept {
    return !name.empty() && name.size() <= 64 &&
        name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-") == std::string_view::npos;
}
class PublicFixture {
    inline static thread_local PublicFixture* active_ = nullptr;
    std::string_view name_;
public:
    enum class Result { Unclaimed, Claimed, Accepted, Rejected };
private:
    Result result_ = Result::Unclaimed;
public:
    explicit PublicFixture(std::string_view name) noexcept : name_(name) {}
    class Render {
        PublicFixture* previous_ = active_;
    public:
        explicit Render(PublicFixture* target) noexcept { active_ = target; }
        ~Render() { active_ = previous_; }
        Render(const Render&) = delete;
        Render& operator=(const Render&) = delete;
    };
    static bool take(std::string_view name) noexcept {
        if (!active_ || !validFixtureName(name) || name != active_->name_ ||
            active_->result_ != Result::Unclaimed) return false;
        active_->result_ = Result::Claimed;
        return true;
    }
    static bool complete(std::string_view name, unsigned accepted) noexcept {
        if (!active_ || name != active_->name_ || accepted > 1 ||
            active_->result_ != Result::Claimed) return false;
        active_->result_ = accepted ? Result::Accepted : Result::Rejected;
        return true;
    }
    Result result() const noexcept { return result_; }
    const char* status() const noexcept {
        switch (result_) {
        case Result::Accepted: return "accepted";
        case Result::Rejected: return "rejected";
        case Result::Claimed: return "unconfirmed";
        default: return "unsupported";
        }
    }
};
}
