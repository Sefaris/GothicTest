#include "DxCapture.hpp"
#include <d3d11.h>
#include <wrl/client.h>
#include <stdexcept>
#include <Union/Hook.h>

namespace gothicTest {
namespace {
using Microsoft::WRL::ComPtr;

thread_local bool recording = false;
ComPtr<ID3D11Texture2D> staging;
ComPtr<ID3D11DeviceContext> context;
D3D11_TEXTURE2D_DESC desc{};
bool captured = false;
thread_local bool presented = false;

// A temporary hidden swap chain supplies the public IDXGISwapChain::Present
// entry point of this process. No screen or other application's pixels are read.
void* presentAddress() {
    auto module = GetModuleHandleW(L"d3d11.dll");
    if (!module) return nullptr;
    auto create = reinterpret_cast<decltype(&D3D11CreateDeviceAndSwapChain)>(
        GetProcAddress(module, "D3D11CreateDeviceAndSwapChain"));
    if (!create) return nullptr;
    DXGI_SWAP_CHAIN_DESC config{};
    config.BufferDesc.Width = config.BufferDesc.Height = 8;
    config.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    config.SampleDesc.Count = 1;
    config.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    config.BufferCount = 1;
    config.Windowed = TRUE;
    config.OutputWindow = CreateWindowW(L"STATIC", L"", WS_POPUP, 0, 0, 8, 8,
        nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!config.OutputWindow) return nullptr;
    ComPtr<IDXGISwapChain> chain;
    ComPtr<ID3D11Device> device;
    auto hr = create(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
        D3D11_SDK_VERSION, &config, &chain, &device, nullptr, nullptr);
    void* address = SUCCEEDED(hr) ? (*reinterpret_cast<void***>(chain.Get()))[8] : nullptr;
    chain.Reset();
    DestroyWindow(config.OutputWindow);
    return address;
}

void remember(IDXGISwapChain* chain) {
    ComPtr<ID3D11Texture2D> source;
    if (FAILED(chain->GetBuffer(0, IID_PPV_ARGS(&source)))) return;
    D3D11_TEXTURE2D_DESC next;
    source->GetDesc(&next);
    if (next.SampleDesc.Count != 1 || next.Width > 8192 || next.Height > 8192 ||
        next.Width * next.Height > 16777216) return;
    ComPtr<ID3D11Device> device, previous;
    source->GetDevice(&device);
    if (staging) staging->GetDevice(&previous);
    if (previous != device || desc.Width != next.Width || desc.Height != next.Height ||
        desc.Format != next.Format) {
        staging.Reset();
        next.Usage = D3D11_USAGE_STAGING;
        next.BindFlags = next.MiscFlags = 0;
        next.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        if (FAILED(device->CreateTexture2D(&next, nullptr, &staging))) return;
        device->GetImmediateContext(context.ReleaseAndGetAddressOf());
        desc = next;
    }
    context->CopyResource(staging.Get(), source.Get());
    captured = true;
}

using Present = HRESULT (WINAPI*)(IDXGISwapChain*, UINT, UINT);
Present originalPresent = nullptr;

HRESULT WINAPI present(IDXGISwapChain* chain, UINT sync, UINT flags) {
    if (recording && !(flags & DXGI_PRESENT_TEST)) remember(chain);
    const auto result = originalPresent(chain, sync, flags);
    if (SUCCEEDED(result) && !(flags & DXGI_PRESENT_TEST)) presented = true;
    return result;
}
} // namespace

void initDxCapture() {
    // DXGI is process-wide and discovered after the engine plugins initialize.
    // Keep this late hook independent of Union's shared game hook registry.
    if (originalPresent) return;
    auto* address = presentAddress();
    if (!address || DetourTransactionBegin() != NO_ERROR) return;
    originalPresent = reinterpret_cast<Present>(address);
    if (DetourUpdateThread(GetCurrentThread()) != NO_ERROR ||
        DetourAttach(reinterpret_cast<void**>(&originalPresent), reinterpret_cast<void*>(&present)) != NO_ERROR) {
        DetourTransactionAbort();
        originalPresent = nullptr;
        return;
    }
    if (DetourTransactionCommit() != NO_ERROR) originalPresent = nullptr;
}
FrameCapture::FrameCapture(bool record) { captured = false; presented = false; recording = record; }
FrameCapture::~FrameCapture() { recording = false; }
bool hasDxFrame() { return captured; }

bool dxFrameComplete(bool required) {
    if (required && !presented) return false;
    if (!captured) return true;
    // Check GPU completion without copying the entire image to a second buffer.
    D3D11_MAPPED_SUBRESOURCE mapped{};
    const auto result = context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(result)) throw std::runtime_error("Cannot synchronize the DXGI world frame");
    context->Unmap(staging.Get(), 0);
    return true;
}

Frame captureDxFrame() {
    const bool rgba = desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM || desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    if (!rgba && desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM && desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM_SRGB)
        throw std::runtime_error("Unsupported DXGI screenshot format");
    Frame result{desc.Width, desc.Height, {}};
    const UINT stride = desc.Width * 4;
    result.pixels.resize(stride * desc.Height);
    D3D11_MAPPED_SUBRESOURCE mapped;
    if (FAILED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
        throw std::runtime_error("Failed to map screenshot");
    for (UINT y = 0; y < desc.Height; ++y) {
        auto row = result.pixels.data() + y * stride;
        memcpy(row, static_cast<const BYTE*>(mapped.pData) + y * mapped.RowPitch, stride);
        if (rgba) for (UINT x = 0; x < stride; x += 4) std::swap(row[x], row[x+2]);
    }
    context->Unmap(staging.Get(), 0);
    result.source = FrameSource::DxgiBack;
    return result;
}

} // namespace gothicTest
