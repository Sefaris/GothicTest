#define NOMINMAX
#include "GameAudio.hpp"
#include "MediaError.hpp"
#include <audioclientactivationparams.h>
#include <mmdeviceapi.h>
#include <delayimp.h>
#include <wrl/implements.h>

namespace gothicTest {
namespace {
using namespace Microsoft::WRL;

class Activation final : public RuntimeClass<RuntimeClassFlags<ClassicCom>,
    IActivateAudioInterfaceCompletionHandler, FtmBase> {
public:
    Wrappers::Event ready{CreateEventW(nullptr, FALSE, FALSE, nullptr)};
    ComPtr<IAudioClient> client;
    HRESULT result = E_PENDING;

    HRESULT STDMETHODCALLTYPE ActivateCompleted(IActivateAudioInterfaceAsyncOperation* operation) override {
        ComPtr<IUnknown> device;
        HRESULT status = E_FAIL;
        result = operation->GetActivateResult(&status, &device);
        if (SUCCEEDED(result)) result = status;
        if (SUCCEEDED(result)) result = device.As(&client);
        SetEvent(ready.Get());
        return S_OK;
    }
};

ComPtr<IAudioClient> activateGameAudio() {
    constexpr auto unavailable = "Game audio requires Windows build 20348 or later with process loopback";
    check(__HrLoadAllImportsForDll("MMDevAPI.DLL"), unavailable);
    // Never fall back to capturing the default output device (other applications).
    AUDIOCLIENT_ACTIVATION_PARAMS params{};
    params.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
    params.ProcessLoopbackParams = {GetCurrentProcessId(), PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE};
    PROPVARIANT request{};
    request.vt = VT_BLOB;
    request.blob = {sizeof(params), reinterpret_cast<BYTE*>(&params)};
    auto activation = Make<Activation>();
    if (!activation || !activation->ready.IsValid()) throw std::runtime_error("Cannot initialize audio activation");
    ComPtr<IActivateAudioInterfaceAsyncOperation> operation;
    check(ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, __uuidof(IAudioClient),
        &request, activation.Get(), &operation), unavailable);
    if (WaitForSingleObject(activation->ready.Get(), 5000) != WAIT_OBJECT_0)
        throw std::runtime_error("Timed out activating game audio");
    check(activation->result, unavailable);
    return activation->client;
}
} // namespace

GameAudio::GameAudio() : available_(CreateEventW(nullptr, FALSE, FALSE, nullptr)), client_(activateGameAudio()) {
    if (!available_.IsValid()) throw std::runtime_error("Cannot create audio event");
    WAVEFORMATEX pcm{WAVE_FORMAT_PCM, 2, AudioBuffer::rate, AudioBuffer::rate * AudioBuffer::bytesPerFrame,
                     AudioBuffer::bytesPerFrame, 16, 0};
    constexpr REFERENCE_TIME bufferDuration = 200 * 10000; // 200 ms in 100 ns units
    check(client_->Initialize(AUDCLNT_SHAREMODE_SHARED,
        AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM,
        bufferDuration, 0, &pcm, nullptr), "Cannot initialize game audio capture");
    check(client_->SetEventHandle(available_.Get()), "Cannot register audio event");
    check(client_->GetService(IID_PPV_ARGS(&capture_)), "Cannot obtain game audio stream");
}

GameAudio::~GameAudio() {
    if (deadline_ != Clock::time_point{}) client_->Stop();
}

void GameAudio::beginFrame() {
    // Start on the first recorded render. Discard old mixer output after a load, a debug
    // pause or a render stall rather than letting it drift behind the video.
    const auto now = Clock::now();
    if (deadline_ != Clock::time_point{}) {
        if (now <= deadline_ + std::chrono::milliseconds(80)) return;
        // Keep the process loopback stream running. Stop/Reset/Start can
        // leave its event unsignalled after a long pause.
        while (nextPacket(nullptr)) {}
        buffer_.clear();
        consumed_ = 0;
    } else {
        check(client_->Start(), "Cannot start game audio capture");
    }
    deadline_ = Clock::now();
}

bool GameAudio::nextPacket(AudioBuffer* destination) {
    UINT32 count = 0;
    check(capture_->GetNextPacketSize(&count), "Cannot query audio packet");
    if (!count) return false;
    BYTE* pcm = nullptr;
    DWORD flags = 0;
    check(capture_->GetBuffer(&pcm, &count, &flags, nullptr, nullptr), "Cannot read game audio");
    if (!count) return false;
    try {
        if (destination) destination->append(flags & AUDCLNT_BUFFERFLAGS_SILENT ? nullptr : pcm, count);
    } catch (...) {
        capture_->ReleaseBuffer(count);
        throw;
    }
    check(capture_->ReleaseBuffer(count), "Cannot release audio packet");
    return true;
}

const void* GameAudio::read(unsigned frames) {
    if (consumed_) buffer_.consume(consumed_);
    consumed_ = 0;
    const auto timeout = Clock::now() + std::chrono::seconds(2);
    while (!buffer_.ready(frames)) {
        if (nextPacket(&buffer_)) continue;
        if (Clock::now() >= timeout || WaitForSingleObject(available_.Get(), 2000) != WAIT_OBJECT_0)
            throw std::runtime_error("Timed out waiting for game audio");
    }
    consumed_ = frames;
    deadline_ += std::chrono::nanoseconds(1000000000LL * frames / AudioBuffer::rate);
    return buffer_.data();
}

} // namespace gothicTest
