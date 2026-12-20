#include "Input.hpp"
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;

namespace {
int held = 0;
unsigned short action = 0;
}

int keyCode(const std::string& name) {
    static const struct { const char* name; int code; } keys[] = {
        {"W",KEY_W}, {"A",KEY_A}, {"S",KEY_S}, {"D",KEY_D}, {"E",KEY_E},
        {"Q",KEY_Q}, {"R",KEY_R}, {"I",KEY_I}, {"L",KEY_L}, {"M",KEY_M},
        {"U",KEY_U}, {"J",KEY_J}, {"INSERT",KEY_INSERT},
        {"UP",KEY_UP}, {"DOWN",KEY_DOWN}, {"LEFT",KEY_LEFT}, {"RIGHT",KEY_RIGHT},
        {"ENTER",KEY_RETURN}, {"TAB",KEY_TAB}, {"SPACE",KEY_SPACE},
        {"BACKSPACE",KEY_BACK}, {"CTRL",KEY_LCONTROL}, {"SHIFT",KEY_LSHIFT},
        {"ALT",KEY_LALT}, {"F7",KEY_F7}, {"1",KEY_1}, {"2",KEY_2}, {"3",KEY_3}
    };
    for (auto& key : keys) if (name == key.name) return key.code;
    throw std::invalid_argument("Unsupported key");
}

KeyHold::KeyHold(int code) {
    held = code;
    action = zinput->GetFirstBindedLogicalKey(static_cast<unsigned short>(code));
    if (action) zinput->SetState(action, 1);
}

KeyHold::~KeyHold() {
    if (action) zinput->SetState(action, 0);
    held = 0;
    action = 0;
}

bool KeyHold::pressed(int code) { return held && held == code; }
bool KeyHold::active(unsigned short id) { return action && action == id; }

} // namespace gothicTest::GT_VARIANT
