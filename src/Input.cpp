#include "Input.hpp"
#include <algorithm>
#include <stdexcept>
#include <utility>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;

namespace {
KeyHold* held = nullptr;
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

KeyHold::KeyHold(int code) : KeyHold(std::vector<int>{code}) {}

KeyHold::KeyHold(std::vector<int> codes) : codes_(std::move(codes)) {
    if (held) throw std::logic_error("Keyboard input already active");
    // Two physical keys may share one binding (e.g. W and UP).
    for (const int code : codes_) {
        const auto id = zinput->GetFirstBindedLogicalKey(static_cast<unsigned short>(code));
        if (id && std::find(actions_.begin(), actions_.end(), id) == actions_.end())
            actions_.push_back(id);
    }
    held = this;
    for (const auto id : actions_) zinput->SetState(id, 1);
}

void KeyHold::dispatch() const {
    // Even the first event must see all keys down.
    for (const int code : codes_) zCInputCallback::DoEvents(code);
}

KeyHold::~KeyHold() {
    held = nullptr;
    for (const auto id : actions_) zinput->SetState(id, 0);
}

bool KeyHold::pressed(int code) {
    return held && std::find(held->codes_.begin(), held->codes_.end(), code) != held->codes_.end();
}

bool KeyHold::combined(unsigned short id) {
    return held && held->codes_.size() > 1 && active(id);
}

bool KeyHold::firstFrame() {
    return held && held->firstFrame_;
}

void KeyHold::endFrame() {
    if (held) held->firstFrame_ = false;
}

bool KeyHold::active(unsigned short id) {
    return held && std::find(held->actions_.begin(), held->actions_.end(), id) != held->actions_.end();
}

} // namespace gothicTest::GT_VARIANT
