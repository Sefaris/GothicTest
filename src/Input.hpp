#pragma once
#include "Engine.hpp"
#include "MobInputTrace.hpp"
#include <string>
#include <vector>

namespace gothicTest::GT_VARIANT {

MobInputTrace& mobInputTrace() noexcept;
bool mobReleaseTraceSupported() noexcept;

struct GameKey {
    // Code zero represents a logical action without a physical key event.
    int code;
    unsigned short action = 0;
    int holdId() const { return code ? code : -int(action); }
};
std::vector<GameKey> gameplayKeys(const std::string& name);
int menuKeyCode(const std::string& name);
unsigned gameCodePage();
std::wstring decodeText(const std::string& utf8);

// Expose one code-page byte only for the tick that delivers this character.
class TextInput {
public:
    explicit TextInput(unsigned point);
    ~TextInput();
    TextInput(const TextInput&) = delete;
    TextInput& operator=(const TextInput&) = delete;
    static int take();
};

class KeyHold {
    std::vector<GameKey> keys_;
public:
    explicit KeyHold(int code);
    explicit KeyHold(std::vector<GameKey> keys);
    ~KeyHold();
    KeyHold(const KeyHold&) = delete;
    KeyHold& operator=(const KeyHold&) = delete;
    void dispatch() const;
    static bool pressed(int code);
    static bool keyEdge(int code);
    static bool actionEdge(unsigned short logicalId);
    static void endFrame();
    static bool active(unsigned short logicalId);
};

class MouseMove {
public:
    MouseMove(int dx, int dy, int wheel = 0);
    ~MouseMove();
    MouseMove(const MouseMove&) = delete;
    MouseMove& operator=(const MouseMove&) = delete;
    static bool read(float& x, float& y, float& wheel);
};

} // namespace gothicTest::GT_VARIANT
