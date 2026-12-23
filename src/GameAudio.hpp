#pragma once
#include "AudioBuffer.hpp"
#include <audioclient.h>
#include <wrl/client.h>
#include <wrl/wrappers/corewrappers.h>
#include <chrono>

namespace gothicTest {

// Lives on the recorder's COM thread, entirely inside the Gothic process.
class GameAudio {
public:
    GameAudio();
    ~GameAudio();
    GameAudio(const GameAudio&) = delete;
    GameAudio& operator=(const GameAudio&) = delete;
    void beginFrame();
    const void* read(unsigned frames);
private:
    using Clock = std::chrono::steady_clock;
    bool nextPacket(AudioBuffer* destination);
    Microsoft::WRL::Wrappers::Event available_;
    Microsoft::WRL::ComPtr<IAudioClient> client_;
    Microsoft::WRL::ComPtr<IAudioCaptureClient> capture_;
    AudioBuffer buffer_;
    unsigned consumed_ = 0;
    Clock::time_point deadline_{};
};

} // namespace gothicTest
