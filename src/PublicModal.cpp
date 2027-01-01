#include "PublicModal.hpp"
#include "PublicFixture.hpp"
#include "PublicPointer.hpp"

// Optional C ABI for in-process UI providers. No engine objects cross the ABI.
extern "C" __declspec(dllexport) void __cdecl GothicTest_ReportModalV1(unsigned input) noexcept {
    gothicTest::PublicModal::report(input);
}
extern "C" __declspec(dllexport) void __cdecl GothicTest_ReportModalBackV1(const void* provider) noexcept {
    gothicTest::PublicModal::reportScopedBack(provider);
}
extern "C" __declspec(dllexport) unsigned __cdecl GothicTest_TakeModalBackV1(const void* provider) noexcept {
    return gothicTest::PublicModal::takeBack(provider) ? 1u : 0u;
}
extern "C" __declspec(dllexport) unsigned __cdecl GothicTest_HasVirtualPointerV1() noexcept {
    return gothicTest::PublicPointer::armed() ? 1u : 0u;
}
extern "C" __declspec(dllexport) unsigned __cdecl GothicTest_TakeFixtureV1(const char* name) noexcept {
    return name && gothicTest::PublicFixture::take(name) ? 1u : 0u;
}
extern "C" __declspec(dllexport) unsigned __cdecl GothicTest_CompleteFixtureV1(const char* name, unsigned accepted) noexcept {
    return name && gothicTest::PublicFixture::complete(name, accepted) ? 1u : 0u;
}
