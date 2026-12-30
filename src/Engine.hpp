#pragma once

// Compile the adapter once per SDK. Only the matching hook space is active.
// Addresses follow zInput_Win32.h, oInformationManager.h, oGameManager.h, zMenu.h and zViewProgressbar.h.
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
int escapeMenuMode(GT_API::CGameManager& manager);

struct HookAddresses {
    // zCWorld::Render in zWorld.h
    unsigned long damage, parade; // oCNpc::OnDamage(descriptor), oCAniCtrl_Human::StartParadeEffects
    unsigned long worldRender;
    unsigned long keyPressed, getState, getToggled, cameraRefresh, getMousePos, menu, video;
    unsigned long keyToggled, mouseLeft, mouseMiddle, mouseRight, menuRun, progressDraw, getChar;
    unsigned long setDeviceEnabled, getDeviceEnabled;
};
#ifdef GOTHICTEST_G1
inline constexpr HookAddresses addresses{0x00730FE0, 0x00628580, 0x005F3EC0, 0x004C87A0, 0x004C8310, 0x004C8630, 0x0072C880, 0x004C8BD0, 0x004279F0, 0x00429B80,
    0x004C87B0, 0x004C8C30, 0x004C8C40, 0x004C8C50, 0x004CEC30, 0x00469F30, 0x004C8A40,
    0x004C8710, 0x004C8760};
#else
inline constexpr HookAddresses addresses{0x006660E0, 0x006B16F0, 0x00621700, 0x004D51C0, 0x004D4D30, 0x004D5020, 0x00661590, 0x004D5730, 0x004292D0, 0x0042B940,
    0x004D51D0, 0x004D5790, 0x004D57A0, 0x004D57B0, 0x004DB9A0, 0x0046F300, 0x004D5510,
    0x004D5100, 0x004D5160};
#endif
} // namespace gothicTest::GT_VARIANT
