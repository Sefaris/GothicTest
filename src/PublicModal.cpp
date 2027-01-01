#include "PublicModal.hpp"

// Optional C ABI for in-process UI providers. No engine objects cross the ABI.
extern "C" __declspec(dllexport) void __cdecl GothicTest_ReportModalV1(unsigned input) noexcept {
    gothicTest::PublicModal::report(input);
}
