#pragma once
#include "Frame.hpp"
#include <memory>
#include <string>

namespace gothicTest {

// Keep a fractional render across commands, even when polling one tick at a time.
struct VideoClock {
    const int fps;
    int remainder = 0;
    constexpr int renders(int ticks) {
        const int frames = ticks * fps + remainder;
        remainder = frames % 40;
        return frames / 40;
    }
};

class VideoRecorder {
public:
    VideoRecorder(const std::string& stem, int fps, bool audio, bool video);
    ~VideoRecorder();
    VideoRecorder(const VideoRecorder&) = delete;
    VideoRecorder& operator=(const VideoRecorder&) = delete;
    bool hasAudio() const noexcept;
    bool hasVideo() const noexcept;
    void beginFrame();
    // Audio-only ticks advance the same clock without reading the framebuffer.
    void write(const Frame* frame);
    std::string finish();
    VideoClock clock;
private:
    struct Writer;
    std::unique_ptr<Writer> writer_;
};

} // namespace gothicTest
