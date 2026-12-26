#include "VideoRecorder.hpp"
#define NOMINMAX
#include <windows.h>
#include "GameAudio.hpp"
#include "MediaError.hpp"
#include <delayimp.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <cstring>
#include <stdexcept>

namespace gothicTest {
namespace {
using Microsoft::WRL::ComPtr;

struct VideoSize {
    unsigned width, height;
};

struct Apartment {
    HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    Apartment() {
        // Union or another plugin may have initialized this thread as STA.
        if (result != RPC_E_CHANGED_MODE) check(result, "Cannot initialize COM for video");
    }
    ~Apartment() { if (SUCCEEDED(result)) CoUninitialize(); }
};

struct MediaFoundation {
    MediaFoundation() {
        // Keep ordinary sessions usable on Windows editions without the Media Feature Pack.
        check(__HrLoadAllImportsForDll("MFPlat.DLL"), "Windows Media Foundation unavailable");
        check(__HrLoadAllImportsForDll("MFReadWrite.dll"), "Windows Media Foundation writer unavailable");
        check(MFStartup(MF_VERSION, MFSTARTUP_LITE), "Cannot start Media Foundation");
    }
    ~MediaFoundation() { MFShutdown(); }
};

std::wstring outputPath(const std::string& stem) {
    constexpr auto variable = L"GOTHIC_TEST_VIDEO_DIR";
    const auto length = GetEnvironmentVariableW(variable, nullptr, 0);
    if (!length) throw std::runtime_error("Missing video report directory");
    std::wstring path(length, L'\0');
    if (GetEnvironmentVariableW(variable, path.data(), length) != length - 1)
        throw std::runtime_error("Invalid video report directory");
    path.back() = L'\\';
    path.append(stem.begin(), stem.end());
    return path;
}

ComPtr<IMFMediaType> videoType(const GUID& format, VideoSize size, int fps) {
    ComPtr<IMFMediaType> type;
    check(MFCreateMediaType(&type), "Cannot create video format");
    check(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video), "Invalid video type");
    check(type->SetGUID(MF_MT_SUBTYPE, format), "Invalid video subtype");
    check(type->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive), "Invalid scan mode");
    check(MFSetAttributeSize(type.Get(), MF_MT_FRAME_SIZE, size.width, size.height), "Invalid video size");
    check(MFSetAttributeRatio(type.Get(), MF_MT_FRAME_RATE, fps, 1), "Invalid video rate");
    check(MFSetAttributeRatio(type.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1), "Invalid pixel ratio");
    return type;
}

ComPtr<IMFMediaType> audioType(bool encoded) {
    ComPtr<IMFMediaType> type;
    check(MFCreateMediaType(&type), "Cannot create audio format");
    check(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio), "Invalid audio type");
    check(type->SetGUID(MF_MT_SUBTYPE, encoded ? MFAudioFormat_AAC : MFAudioFormat_PCM), "Invalid audio subtype");
    check(type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2), "Invalid channel count");
    check(type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16), "Invalid audio sample size");
    check(type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, AudioBuffer::rate), "Invalid audio rate");
    const auto bytesPerSecond = encoded ? 24000u : AudioBuffer::rate * AudioBuffer::bytesPerFrame;
    check(type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, bytesPerSecond), "Invalid audio bitrate");
    if (!encoded)
        check(type->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, AudioBuffer::bytesPerFrame), "Invalid PCM block size");
    return type;
}

void writeSample(IMFSinkWriter& sink, DWORD stream, const void* data, DWORD bytes,
                 LONGLONG timestamp, LONGLONG duration) {
    ComPtr<IMFMediaBuffer> buffer;
    check(MFCreateMemoryBuffer(bytes, &buffer), "Cannot allocate media buffer");
    BYTE* dest = nullptr;
    check(buffer->Lock(&dest, nullptr, nullptr), "Cannot lock media buffer");
    std::memcpy(dest, data, bytes);
    check(buffer->Unlock(), "Cannot unlock media buffer");
    check(buffer->SetCurrentLength(bytes), "Cannot set media buffer length");
    ComPtr<IMFSample> sample;
    check(MFCreateSample(&sample), "Cannot allocate media sample");
    check(sample->AddBuffer(buffer.Get()), "Cannot attach media data");
    check(sample->SetSampleTime(timestamp), "Invalid sample timestamp");
    check(sample->SetSampleDuration(duration), "Invalid sample duration");
    check(sink.WriteSample(stream, sample.Get()), "Cannot encode MP4 sample");
}
} // namespace

struct VideoRecorder::Writer {
    Apartment apartment;
    MediaFoundation media;
    const std::wstring path;
    const bool video;
    VideoSize size{};
    ComPtr<IMFSinkWriter> sink;
    DWORD stream = 0;
    DWORD audioStream = 0;
    std::unique_ptr<GameAudio> audio;
    LONGLONG frames = 0;
    bool created = false;
    bool complete = false;

    Writer(const std::string& stem, bool withVideo)
        : path(outputPath(stem) + (withVideo ? L".mp4" : L".m4a")), video(withVideo) {}
    ~Writer() {
        sink.Reset();
        if (created && !complete) DeleteFileW(path.c_str());
    }

    void open(int fps) {
        ComPtr<IMFByteStream> file;
        check(MFCreateFile(MF_ACCESSMODE_WRITE, MF_OPENMODE_FAIL_IF_EXIST, MF_FILEFLAGS_NONE,
                           path.c_str(), &file), "Cannot create MP4 in report directory");
        created = true;
        check(MFCreateSinkWriterFromURL(path.c_str(), file.Get(), nullptr, &sink), "Cannot open MP4 writer");
        if (video) {
            auto output = videoType(MFVideoFormat_H264, size, fps);
            const auto bitrate = std::clamp(size.width * size.height * fps / 6, 3000000u, 60000000u);
            check(output->SetUINT32(MF_MT_AVG_BITRATE, bitrate), "Invalid H.264 bitrate");
            check(sink->AddStream(output.Get(), &stream), "Cannot add H.264 stream");
        }
        if (audio) {
            check(sink->AddStream(audioType(true).Get(), &audioStream), "Cannot add AAC stream");
            check(sink->SetInputMediaType(audioStream, audioType(false).Get(), nullptr), "Windows AAC encoder unavailable");
        }
        if (video) {
            auto input = videoType(MFVideoFormat_RGB32, size, fps);
            check(input->SetUINT32(MF_MT_DEFAULT_STRIDE, size.width * 4), "Invalid video row size");
            check(sink->SetInputMediaType(stream, input.Get(), nullptr), "Windows H.264 encoder unavailable for this resolution");
        }
        check(sink->BeginWriting(), "Cannot start MP4 encoding");
    }
};

VideoRecorder::VideoRecorder(const std::string& stem, int fps, bool audio, bool video)
    : clock{fps}, writer_(std::make_unique<Writer>(stem, video)) {
    if (audio) writer_->audio = std::make_unique<GameAudio>();
}

VideoRecorder::~VideoRecorder() = default;

bool VideoRecorder::hasAudio() const noexcept { return writer_->audio != nullptr; }
bool VideoRecorder::hasVideo() const noexcept { return writer_->video; }

void VideoRecorder::beginFrame() {
    if (writer_->audio) writer_->audio->beginFrame();
}

void VideoRecorder::write(const Frame* frame) {
    auto& w = *writer_;
    if (w.video && !frame) throw std::runtime_error("Missing video frame");
    const VideoSize size = w.video ? VideoSize{frame->width, frame->height} : VideoSize{};
    if (size.width % 2 || size.height % 2)
        throw std::runtime_error("Choose an even width and height for H.264 recording");
    if (!w.sink) {
        w.size = size;
        w.open(clock.fps);
    }
    if (size.width != w.size.width || size.height != w.size.height)
        throw std::runtime_error("Video resolution changed while recording");

    const DWORD bytes = size.width * size.height * 4;
    if (w.video && frame->pixels.size() != bytes) throw std::runtime_error("Invalid video frame size");
    // Absolute timestamps in 100 ns units prevent drift in long 60 fps clips.
    const auto timestamp = w.frames * 10000000 / clock.fps;
    const auto next = (w.frames + 1) * 10000000 / clock.fps;
    if (w.audio) {
        const auto count = AudioBuffer::perRender(clock.fps);
        writeSample(*w.sink.Get(), w.audioStream, w.audio->read(count),
                    count * AudioBuffer::bytesPerFrame, timestamp, next - timestamp);
    }
    if (w.video) writeSample(*w.sink.Get(), w.stream, frame->pixels.data(), bytes, timestamp, next - timestamp);
    ++w.frames;
}

std::string VideoRecorder::finish() {
    auto& w = *writer_;
    if (!w.frames) throw std::runtime_error("Video has no frames. Advance the game or menu before stopVideo()");
    check(w.sink->Finalize(), "Cannot finalize MP4");
    w.complete = true;
    return "{\"frames\":" + std::to_string(w.frames) + ",\"width\":" + std::to_string(w.size.width) +
        ",\"height\":" + std::to_string(w.size.height) + ",\"fps\":" + std::to_string(clock.fps) +
        (w.video ? "" : ",\"video\":false") + (w.audio ? ",\"audio\":true}" : "}");
}

} // namespace gothicTest
