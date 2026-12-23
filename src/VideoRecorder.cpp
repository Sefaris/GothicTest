#include "VideoRecorder.hpp"
#define NOMINMAX
#include <windows.h>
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

void check(HRESULT hr, const char* operation) {
    if (FAILED(hr)) throw std::runtime_error(std::string(operation) + " (HRESULT " + std::to_string(hr) + ")");
}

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
    return path + L".mp4";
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
} // namespace

struct VideoRecorder::Writer {
    Apartment apartment;
    MediaFoundation media;
    const std::wstring path;
    VideoSize size{};
    ComPtr<IMFSinkWriter> sink;
    DWORD stream = 0;
    LONGLONG frames = 0;
    bool created = false;
    bool complete = false;

    explicit Writer(const std::string& stem) : path(outputPath(stem)) {}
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
        auto output = videoType(MFVideoFormat_H264, size, fps);
        const auto bitrate = std::clamp(size.width * size.height * fps / 6, 3000000u, 60000000u);
        check(output->SetUINT32(MF_MT_AVG_BITRATE, bitrate), "Invalid H.264 bitrate");
        check(sink->AddStream(output.Get(), &stream), "Cannot add H.264 stream");
        auto input = videoType(MFVideoFormat_RGB32, size, fps);
        check(input->SetUINT32(MF_MT_DEFAULT_STRIDE, size.width * 4), "Invalid video row size");
        check(sink->SetInputMediaType(stream, input.Get(), nullptr), "Windows H.264 encoder unavailable for this resolution");
        check(sink->BeginWriting(), "Cannot start H.264 encoder");
    }
};

VideoRecorder::VideoRecorder(const std::string& stem, int fps)
    : clock{fps}, writer_(std::make_unique<Writer>(stem)) {}

VideoRecorder::~VideoRecorder() = default;

void VideoRecorder::write(const Frame& frame) {
    auto& w = *writer_;
    const VideoSize size{frame.width, frame.height};
    if (size.width % 2 || size.height % 2)
        throw std::runtime_error("Choose an even width and height for H.264 recording");
    if (!w.sink) {
        w.size = size;
        w.open(clock.fps);
    }
    if (size.width != w.size.width || size.height != w.size.height)
        throw std::runtime_error("Video resolution changed while recording");

    const DWORD bytes = size.width * size.height * 4;
    if (frame.pixels.size() != bytes) throw std::runtime_error("Invalid video frame size");
    ComPtr<IMFMediaBuffer> buffer;
    check(MFCreateMemoryBuffer(bytes, &buffer), "Cannot allocate video frame");
    BYTE* dest = nullptr;
    check(buffer->Lock(&dest, nullptr, nullptr), "Cannot lock video frame");
    std::memcpy(dest, frame.pixels.data(), bytes);
    check(buffer->Unlock(), "Cannot unlock video frame");
    check(buffer->SetCurrentLength(bytes), "Cannot set video frame length");

    ComPtr<IMFSample> sample;
    check(MFCreateSample(&sample), "Cannot allocate video sample");
    check(sample->AddBuffer(buffer.Get()), "Cannot attach video pixels");
    // Absolute timestamps in 100 ns units prevent drift in long 60 fps clips.
    const auto timestamp = w.frames * 10000000 / clock.fps;
    const auto next = (w.frames + 1) * 10000000 / clock.fps;
    check(sample->SetSampleTime(timestamp), "Invalid video timestamp");
    check(sample->SetSampleDuration(next - timestamp), "Invalid video frame duration");
    check(w.sink->WriteSample(w.stream, sample.Get()), "Cannot encode video frame");
    ++w.frames;
}

std::string VideoRecorder::finish() {
    auto& w = *writer_;
    if (!w.frames) throw std::runtime_error("Video has no frames. Advance the game before stopVideo()");
    check(w.sink->Finalize(), "Cannot finalize MP4");
    w.complete = true;
    return "{\"frames\":" + std::to_string(w.frames) + ",\"width\":" + std::to_string(w.size.width) +
        ",\"height\":" + std::to_string(w.size.height) + ",\"fps\":" + std::to_string(clock.fps) + "}";
}

} // namespace gothicTest
