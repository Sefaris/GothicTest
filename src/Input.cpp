#include "Input.hpp"
#include "HeldInput.hpp"
#include "GameEncoding.hpp"
#include <charconv>
#include <stdexcept>
#include <utility>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;

namespace {
HeldInput held;
thread_local int pendingChar = -1;
bool moving = false;
int deltaX = 0, deltaY = 0, deltaWheel = 0;

void release(const GameKey& key) {
    const auto id = held.up(key.holdId());
    if (key.code && id && zinput) zinput->SetState(id, 0);
}
}

MobInputTrace& mobInputTrace() noexcept {
    // Lazily used on the game thread only; no new startup hook or global initializer.
    static thread_local MobInputTrace trace;
    return trace;
}

bool mobReleaseTraceSupported() noexcept {
#ifdef GOTHICTEST_G1
    return false;
#else
    static_assert(GAME_DOWN == 4);
    // The existing adapter uses the known stock G2A absolute addresses.
    // Do not dereference an unrecognized/unmapped callsite; no memory writes.
    auto* image = GetModuleHandleW(nullptr);
    if (reinterpret_cast<std::uintptr_t>(image) != 0x00400000u) return false;
    const auto start = ravenMobDownReturn - sizeof ravenMobDownBytes;
    MEMORY_BASIC_INFORMATION region{};
    if (VirtualQuery(reinterpret_cast<const void*>(start), &region, sizeof region) != sizeof region ||
        region.AllocationBase != image || region.State != MEM_COMMIT ||
        (region.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
    const auto protection = region.Protect & 0xFFu;
    if (protection != PAGE_EXECUTE_READ && protection != PAGE_EXECUTE_READWRITE &&
        protection != PAGE_EXECUTE_WRITECOPY) return false;
    const auto base = reinterpret_cast<std::uintptr_t>(region.BaseAddress);
    if (start < base || region.RegionSize < sizeof ravenMobDownBytes ||
        start - base > region.RegionSize - sizeof ravenMobDownBytes) return false;
    return matchesRavenMobDownBytes(reinterpret_cast<const unsigned char*>(start), sizeof ravenMobDownBytes);
#endif
}

unsigned gameCodePage() {
    char language[3]{};
    if (GetEnvironmentVariableA("GOTHIC_TEST_LANGUAGE", language, sizeof language) != 2) return CP_ACP;
    return codePage(language);
}

std::wstring decodeText(const std::string& utf8) {
    std::wstring chars(utf8.size(), 0);
    const auto length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(),
        int(utf8.size()), chars.data(), int(chars.size()));
    if (!length) throw std::invalid_argument("Invalid UTF-8 input text");
    chars.resize(length);
    for (const auto ch : chars)
        if (ch < 32 || (ch >= 127 && ch <= 159))
            throw std::invalid_argument("Expected printable input text");
    return chars;
}

TextInput::TextInput(unsigned point) {
    if (!hWndApp) throw std::runtime_error("Game window unavailable");
    // Send only to this game's window, even on a hidden desktop. Never put
    // text into the system clipboard or generate bound gameplay actions.
    const bool nativeUnicode = SendMessageW(hWndApp, WM_UNICHAR, UNICODE_NOCHAR, 0) == TRUE;
    wchar_t units[2]{};
    if (point <= 0xffff) units[0] = static_cast<wchar_t>(point);
    else {
        units[0] = static_cast<wchar_t>(0xd800 + ((point - 0x10000) >> 10));
        units[1] = static_cast<wchar_t>(0xdc00 + (point & 1023));
    }
    const auto encoding = gameCodePage();
    const auto page = encoding == CP_ACP ? GetACP() : encoding;
    BOOL lossy = FALSE;
    char byte{};
    const bool single = !units[1] && WideCharToMultiByte(page,
        page == CP_UTF8 ? 0 : WC_NO_BEST_FIT_CHARS, units, 1, &byte, 1, nullptr,
        page == CP_UTF8 ? nullptr : &lossy) == 1 && !lossy;
    if (!single && !nativeUnicode && !IsWindowUnicode(hWndApp))
        throw std::invalid_argument("Character unavailable in the game code page and ANSI window");
    pendingChar = single ? static_cast<unsigned char>(byte) : 0;
    if (nativeUnicode) SendMessageW(hWndApp, WM_UNICHAR, point, 1);
    else if (!IsWindowUnicode(hWndApp)) SendMessageA(hWndApp, WM_CHAR, static_cast<unsigned char>(byte), 1);
    else {
        SendMessageW(hWndApp, WM_CHAR, units[0], 1);
        if (units[1]) SendMessageW(hWndApp, WM_CHAR, units[1], 1);
    }
}

TextInput::~TextInput() { pendingChar = -1; }
int TextInput::take() {
    return pendingChar < 0 ? -1 : std::exchange(pendingChar, 0);
}

static int keyCode(const std::string& name);

int menuKeyCode(const std::string& name) {
    if (name == "advance") return 0;
    if (name == "ESC") return KEY_ESCAPE;
    if (name == "WHEELUP") return MOUSE_WHEELUP;
    if (name == "WHEELDOWN") return MOUSE_WHEELDOWN;
    return keyCode(name);
}

static GameKey boundKey(unsigned short action) {
    if (!zinput) throw std::runtime_error("Input unavailable");
    zCArray<unsigned short> bindings;
    zinput->GetBinding(action, bindings);
    bool shared = false;
    for (int i = 0; i < bindings.GetNumInList(); ++i) {
        const auto key = bindings[i];
        if (!key) continue;
        if (zinput->GetFirstBindedLogicalKey(key) == action) return {key, action};
        shared = true;
    }
    // On a shared key, dispatching the physical event would also trigger
    // the first binding (e.g. strafe during a side attack). Only expose the
    // requested logical state and toggle to the engine in this case.
    if (shared) return {0, action};
    throw std::runtime_error("No usable binding for game action " + std::to_string(action));
}

static int keyCode(const std::string& name) {
    // DirectInput keyboard scan codes occupy their own range below the mouse.
    if (name.compare(0, 3, "SC_") == 0) {
        int code = 0;
        const auto end = name.data() + name.size();
        const auto parsed = std::from_chars(name.data() + 3, end, code);
        if (parsed.ec == std::errc{} && parsed.ptr == end && code >= 1 && code <= 0xed)
            return code;
        throw std::invalid_argument("Invalid keyboard scan code");
    }
    // Preserve the spellings used by protocol 1 clients.
    static const struct { const char* name; int code; } keys[] = {
        {"W",KEY_W}, {"A",KEY_A}, {"S",KEY_S}, {"D",KEY_D}, {"E",KEY_E},
        {"Q",KEY_Q}, {"R",KEY_R}, {"I",KEY_I}, {"L",KEY_L}, {"M",KEY_M},
        {"U",KEY_U}, {"J",KEY_J}, {"X",KEY_X}, {"B",KEY_B}, {"V",KEY_V}, {"N",KEY_N},
        {"C",KEY_C}, {"4",KEY_4}, {"ESCAPE",KEY_ESCAPE}, {"INSERT",KEY_INSERT}, {"F2",KEY_F2},
        {"MOUSE_LEFT",MOUSE_BUTTONLEFT}, {"MOUSE_RIGHT",MOUSE_BUTTONRIGHT}, {"MOUSE_MIDDLE",MOUSE_BUTTONMID},
        {"UP",KEY_UP}, {"DOWN",KEY_DOWN}, {"LEFT",KEY_LEFT}, {"RIGHT",KEY_RIGHT},
        {"ENTER",KEY_RETURN}, {"TAB",KEY_TAB}, {"SPACE",KEY_SPACE},
        {"BACKSPACE",KEY_BACK}, {"CTRL",KEY_LCONTROL}, {"SHIFT",KEY_LSHIFT},
        {"ALT",KEY_LALT}, {"F7",KEY_F7}, {"1",KEY_1}, {"2",KEY_2}, {"3",KEY_3}
    };
    for (auto& key : keys) if (name == key.name) return key.code;
    throw std::invalid_argument("Unsupported key");
}

std::vector<GameKey> gameplayKeys(const std::string& name) {
    if (name == "ACTION_FORWARD") return {boundKey(GAME_UP)};
    if (name == "ACTION_BACK") return {boundKey(GAME_DOWN)};
    if (name == "ACTION_LEFT") return {boundKey(GAME_STRAFELEFT)};
    if (name == "ACTION_RIGHT") return {boundKey(GAME_STRAFERIGHT)};
    if (name == "ACTION_USE") return {boundKey(GAME_ACTION)};
#ifdef GOTHICTEST_G1
    if (name == "ACTION_INTERACT") return {boundKey(GAME_ACTION), boundKey(GAME_UP)};
#else
    if (name == "ACTION_INTERACT") return {boundKey(GAME_ACTION)};
#endif
    if (name == "ACTION_TURN_LEFT") return {boundKey(GAME_LEFT)};
    if (name == "ACTION_TURN_RIGHT") return {boundKey(GAME_RIGHT)};
    if (name == "ACTION_WEAPON") return {boundKey(GAME_WEAPON)};
    if (name == "ACTION_JUMP") return {boundKey(GAME_SMOVE)};
    if (name == "ACTION_SNEAK") return {boundKey(GAME_SNEAK)};
    if (name == "ACTION_JOURNAL") return {boundKey(GAME_SCREEN_LOG)};
    if (name == "ACTION_INVENTORY") return {boundKey(GAME_INVENTORY)};
    // Classic combat holds the action key and a direction together. Resolve
    // both bindings before touching input, even when one has been unbound.
#ifndef GOTHICTEST_G1
    if (!oCGame::s_bUseOldControls) {
        if (name == "ACTION_ATTACK") return {boundKey(GAME_ACTION)};
        if (name == "ACTION_ATTACK_LEFT") return {boundKey(GAME_ACTIONLEFT)};
        if (name == "ACTION_ATTACK_RIGHT") return {boundKey(GAME_ACTIONRIGHT)};
        if (name == "ACTION_BLOCK") return {boundKey(GAME_PARADE)};
    }
#endif
    if (name == "ACTION_ATTACK") return {boundKey(GAME_ACTION), boundKey(GAME_UP)};
    if (name == "ACTION_ATTACK_LEFT") return {boundKey(GAME_ACTION), boundKey(GAME_LEFT)};
    if (name == "ACTION_ATTACK_RIGHT") return {boundKey(GAME_ACTION), boundKey(GAME_RIGHT)};
    if (name == "ACTION_BLOCK") return {boundKey(GAME_ACTION), boundKey(GAME_DOWN)};
    return {{keyCode(name)}};
}

KeyHold::KeyHold(int code) : KeyHold(std::vector<GameKey>{{code}}) {}

KeyHold::KeyHold(std::vector<GameKey> keys) : keys_(std::move(keys)) {
    if (!zinput) throw std::runtime_error("Input unavailable");
    std::size_t added = 0;
    try {
        for (const auto& key : keys_) {
            const auto id = key.action ? key.action :
                zinput->GetFirstBindedLogicalKey(static_cast<unsigned short>(key.code));
            const bool start = held.down(key.holdId(), id);
            ++added;
            if (start && key.code) zinput->SetState(id, 1);
        }
    } catch (...) {
        while (added) release(keys_[--added]);
        throw;
    }
}

void KeyHold::dispatch() const {
    // Even the first event must see all keys down.
    for (const auto& key : keys_) if (key.code) zCInputCallback::DoEvents(key.code);
}

KeyHold::~KeyHold() {
    for (const auto& key : keys_) release(key);
}

bool KeyHold::pressed(int code) { return held.pressed(code); }
bool KeyHold::keyEdge(int code) { return held.keyEdge(code); }
bool KeyHold::active(unsigned short id) { return held.active(id); }
bool KeyHold::actionEdge(unsigned short id) { return held.actionEdge(id); }

void KeyHold::endFrame() {
    held.endFrame();
    moving = false;
}

MouseMove::MouseMove(int dx, int dy, int wheel) {
    deltaX = dx;
    deltaY = dy;
    deltaWheel = wheel;
    moving = true;
}

MouseMove::~MouseMove() { moving = false; }

bool MouseMove::read(float& x, float& y, float& wheel) {
    if (!moving) return false;
    x = static_cast<float>(deltaX);
    y = static_cast<float>(deltaY);
    wheel = static_cast<float>(deltaWheel);
    return true;
}

} // namespace gothicTest::GT_VARIANT
