#pragma once
#include <cstdint>
#include <cstring>
#include <vector>

namespace gothicTest {

// Each PCM frame holds one signed 16-bit sample for each stereo channel.
// WASAPI packets need not end on video frame boundaries.
class AudioBuffer {
public:
    using StereoFrame = std::uint32_t;
    static constexpr unsigned rate = 48000;
    static constexpr unsigned bytesPerFrame = sizeof(StereoFrame);
    static constexpr unsigned perRender(int fps) { return rate / fps; }

    void append(const void* pcm, unsigned frames) {
        const auto offset = samples_.size();
        samples_.resize(offset + frames);
        if (pcm) std::memcpy(samples_.data() + offset, pcm, frames * bytesPerFrame);
    }
    const StereoFrame* data() const { return samples_.data(); }
    bool ready(unsigned frames) const { return samples_.size() >= frames; }
    void consume(unsigned frames) { samples_.erase(samples_.begin(), samples_.begin() + frames); }
    void clear() { samples_.clear(); }

private:
    std::vector<StereoFrame> samples_;
};

} // namespace gothicTest
