#include "Input.hpp"
#include "HeldInput.hpp"
#include <charconv>
#include <stdexcept>
#include <utility>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;

namespace {
HeldInput held;
bool moving = false;
int deltaX = 0, deltaY = 0, deltaWheel = 0;

void release(int code) {
    const auto id = held.up(code);
    if (id && zinput) zinput->SetState(id, 0);
}
}

// A wheel notch is a single menu event. It has no held or release state.
int menuWheelCode(const std::string& name) {
    if (name == "WHEELUP") return MOUSE_WHEELUP;
    if (name == "WHEELDOWN") return MOUSE_WHEELDOWN;
    return 0;
}

int keyCode(const std::string& name) {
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

KeyHold::KeyHold(int code) : KeyHold(std::vector<int>{code}) {}

KeyHold::KeyHold(std::vector<int> codes) : codes_(std::move(codes)) {
    if (!zinput) throw std::runtime_error("Input unavailable");
    std::size_t added = 0;
    try {
        for (const int code : codes_) {
            const auto id = zinput->GetFirstBindedLogicalKey(static_cast<unsigned short>(code));
            const bool start = held.down(code, id);
            ++added;
            if (start) zinput->SetState(id, 1);
        }
    } catch (...) {
        while (added) release(codes_[--added]);
        throw;
    }
}

void KeyHold::dispatch() const {
    // Even the first event must see all keys down.
    for (const int code : codes_) zCInputCallback::DoEvents(code);
}

KeyHold::~KeyHold() {
    for (const int code : codes_) release(code);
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
