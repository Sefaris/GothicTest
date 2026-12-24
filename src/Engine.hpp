#pragma once

// Compile the adapter once per SDK. Only the matching hook space is active.
// Addresses follow zInput_Win32.h, oInformationManager.h and oGameManager.h.
#ifdef GOTHICTEST_G1
#define GT_API Gothic_I_Classic
#define GT_VARIANT classic
#define GT_VERSION Engine_G1
#else
#define GT_API Gothic_II_Addon
#define GT_VARIANT raven
#define GT_VERSION Engine_G2A
#endif

namespace GT_API { class CGameManager; class zCMenu; class oCLogScreen; }

namespace gothicTest::GT_VARIANT {
struct HookAddresses {
    unsigned long keyPressed, getState, getToggled, cameraRefresh, getMousePos, menu, video;
};
#ifdef GOTHICTEST_G1
inline constexpr HookAddresses addresses{0x004C87A0, 0x004C8310, 0x004C8630, 0x0072C880, 0x004C8BD0, 0x004279F0, 0x00429B80};
#else
inline constexpr HookAddresses addresses{0x004D51C0, 0x004D4D30, 0x004D5020, 0x00661590, 0x004D5730, 0x004292D0, 0x0042B940};
#endif
} // namespace gothicTest::GT_VARIANT
