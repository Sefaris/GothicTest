#pragma once
#include "Engine.hpp"
#include "Frame.hpp"
#include "Protocol.hpp"
#include "VideoRecorder.hpp"
#include <cstdlib>
#include <exception>
#include <memory>
#include <vector>

namespace gothicTest {

// The bar can skip percentages or disappear before 100. The two endpoints
// designate actual first and last draws. On a tie keep the earlier frame.
inline bool preferLoadingFrame(int target, int previous, int value) {
    if (previous < 0 || target == 100) return true;
    return target != 0 && std::abs(target - value) < std::abs(target - previous);
}

namespace GT_VARIANT {

class LoadingCapture {
    struct Sample {
        int target;
        int percent = -1;
        std::shared_ptr<Frame> frame;
        bool accepts(int value) const { return preferLoadingFrame(target, percent, value); }
    };
    std::vector<Sample> samples_;
    VideoRecorder* video_ = nullptr;
    std::exception_ptr error_;
    int draws_ = 0;
public:
    LoadingCapture(const std::vector<int>& targets, VideoRecorder* video);
    ~LoadingCapture();
    LoadingCapture(const LoadingCapture&) = delete;
    LoadingCapture& operator=(const LoadingCapture&) = delete;
    static LoadingCapture* active();
    bool needsImage() const { return !samples_.empty() || (video_ && video_->hasVideo()); }
    void record(int percent) noexcept;
    Reply finish(Reply state);
    Frame take(int index);
};

} // namespace GT_VARIANT
} // namespace gothicTest
