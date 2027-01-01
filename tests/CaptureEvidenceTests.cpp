#include "CaptureEvidence.hpp"
#include <cassert>
using namespace gothicTest;
int main() {
    Frame uniform{2, 1, {12, 13, 40, 0, 12, 13, 40, 255}, FrameSource::NativeFront};
    Frame varied{2, 1, {12, 13, 40, 0, 13, 13, 40, 255}, FrameSource::NativeFront};
    assert(uniformRgb(uniform));
    assert(!uniformRgb(varied));
    assert(assessCapture(DdrawScope::System, true, uniform) == CaptureAssessment::Problematic);
    assert(assessCapture(DdrawScope::System, true, varied) == CaptureAssessment::Normal);
    assert(assessCapture(DdrawScope::System, false, uniform) == CaptureAssessment::Unknown);
    assert(assessCapture(DdrawScope::Unknown, true, uniform) == CaptureAssessment::Unknown);
    assert(assessCapture(DdrawScope::Outside, true, uniform) == CaptureAssessment::Normal);
    uniform.source = FrameSource::DxgiBack;
    assert(assessCapture(DdrawScope::System, true, uniform) == CaptureAssessment::Normal);
    uniform.source = FrameSource::Unknown;
    assert(assessCapture(DdrawScope::System, true, uniform) == CaptureAssessment::Unknown);
}
