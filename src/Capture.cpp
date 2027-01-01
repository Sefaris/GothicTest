#include "Capture.hpp"
#include "DxCapture.hpp"
#include <memory>
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {

Frame capture() {
    using namespace GT_API;
    if (hasDxFrame()) return captureDxFrame();
    if (!zrenderer) throw std::runtime_error("Renderer unavailable");
    std::unique_ptr<zCTextureConvert> image(zrenderer->CreateTextureConvert());
    if (!image || !zrenderer->Vid_GetFrontBufferCopy(*image))
        throw std::runtime_error("Renderer cannot copy the front buffer");
    auto info = image->GetTextureInfo();
    const int width = info.sizeX, height = info.sizeY;
    if (width < 1 || height < 1 || width > 8192 || height > 8192 || width * height > 16777216)
        throw std::runtime_error("Invalid screenshot dimensions");
    image->ConvertToNewFormat(zRND_TEX_FORMAT_BGRA_8888);
    Frame result{static_cast<unsigned>(width), static_cast<unsigned>(height), {}};
    result.pixels.resize(width * height * 4);
    if (!image->CopyTextureDataTo(0, result.pixels.data(), width * 4))
        throw std::runtime_error("Cannot copy screenshot pixels");
    result.source = FrameSource::NativeFront;
    return result;
}

} // namespace gothicTest::GT_VARIANT
