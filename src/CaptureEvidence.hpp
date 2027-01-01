#pragma once
#include "Frame.hpp"
#include <cstddef>

namespace gothicTest {
// No global black-frame heuristic. Only the known unreliable Windows private
// desktop native DirectDraw front buffer is assessed; unknown is not evidence.
enum class DdrawScope { Outside, Unknown, System };
enum class CaptureAssessment { Normal, Unknown, Problematic };
inline bool uniformRgb(const Frame& frame) {
    if (frame.pixels.size() < 4 || frame.pixels.size() % 4) return false;
    for (std::size_t i = 4; i < frame.pixels.size(); i += 4)
        for (std::size_t channel = 0; channel < 3; ++channel)
            if (frame.pixels[i + channel] != frame.pixels[channel]) return false;
    return true;
}
inline CaptureAssessment assessCapture(DdrawScope scope, bool worldDraw, const Frame& frame) {
    if (scope == DdrawScope::Outside || frame.source == FrameSource::DxgiBack)
        return CaptureAssessment::Normal;
    if (scope != DdrawScope::System || frame.source != FrameSource::NativeFront || !worldDraw)
        return CaptureAssessment::Unknown;
    return uniformRgb(frame) ? CaptureAssessment::Problematic : CaptureAssessment::Normal;
}
}
