#include "LoadingCapture.hpp"
#include "Capture.hpp"
#include <algorithm>
#include <stdexcept>

namespace gothicTest::GT_VARIANT {
namespace {
thread_local LoadingCapture* current = nullptr;
}

LoadingCapture::LoadingCapture(const std::vector<int>& targets, VideoRecorder* video)
    : video_(video) {
    for (const int target : targets) samples_.push_back({target});
    current = this;
}

LoadingCapture::~LoadingCapture() {
    if (current == this) current = nullptr;
}

LoadingCapture* LoadingCapture::active() { return current; }

void LoadingCapture::record(int percent) noexcept {
    if (error_) return;
    try {
        percent = std::clamp(percent, 0, 100);
        ++draws_;
        const bool screenshot = std::any_of(samples_.begin(), samples_.end(),
                [percent](const auto& sample) { return sample.accepts(percent); });
        if (!video_ && !screenshot) return;
        if (video_) video_->beginFrame();
        std::shared_ptr<Frame> frame;
        if (screenshot || (video_ && video_->hasVideo())) frame = std::make_shared<Frame>(capture());
        if (video_) video_->write(frame.get());
        for (auto& sample : samples_) {
            if (!sample.accepts(percent)) continue;
            sample.percent = percent;
            sample.frame = frame;
        }
    } catch (...) {
        // Never unwind through the engine's world loader.
        error_ = std::current_exception();
    }
}

Reply LoadingCapture::finish(Reply state) {
    current = nullptr;
    video_ = nullptr;
    if (error_) std::rethrow_exception(error_);
    if (!draws_) throw std::runtime_error("No loading screen frames rendered");
    std::string progress;
    for (const auto& sample : samples_) {
        if (!progress.empty()) progress += ',';
        progress += std::to_string(sample.percent);
    }
    return {"{\"state\":" + state.json + ",\"percentages\":[" + progress +
        "],\"draws\":" + std::to_string(draws_) + "}"};
}

Frame LoadingCapture::take(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= samples_.size() || !samples_[index].frame)
        throw std::invalid_argument("Loading screenshot unavailable");
    auto frame = std::move(samples_[index].frame);
    if (frame.use_count() == 1) return std::move(*frame);
    return *frame;
}

} // namespace gothicTest::GT_VARIANT
