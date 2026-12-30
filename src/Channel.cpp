#include "Channel.hpp"
#include <stdexcept>

namespace gothicTest {

Channel::Channel(const char* id) {
    const auto path = std::string(R"(\\.\pipe\GothicTest-)") + id;
    pipe_ = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
        OPEN_EXISTING, SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, nullptr);
    if (pipe_ == INVALID_HANDLE_VALUE) throw std::runtime_error("Cannot connect to runner");
}

Channel::~Channel() {
    CloseHandle(pipe_);
}

bool Channel::connected() const noexcept {
    DWORD available = 0;
    return PeekNamedPipe(pipe_, nullptr, 0, nullptr, &available, nullptr) != FALSE;
}

bool pumpMessages() {
    MSG msg;
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) return false;
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return true;
}

// Keep the window responsive at a breakpoint without simulating more frames.
bool Channel::receive(std::string& line, bool live) {
    while (!commands_.take(line)) {
        DWORD available = 0;
        if (!PeekNamedPipe(pipe_, nullptr, 0, nullptr, &available, nullptr)) return false;
        if (!available) {
            if (!pumpMessages()) return false;
            Sleep(live ? 1 : 4);
            continue;
        }
        char bytes[maxCommandBytes + 1];
        const DWORD count = available < sizeof bytes ? available : static_cast<DWORD>(sizeof bytes);
        DWORD read = 0;
        if (!ReadFile(pipe_, bytes, count, &read, nullptr) || !read ||
            !commands_.append({bytes, read})) return false;
    }
    return true;
}

void Channel::write(const void* bytes, DWORD size) {
    DWORD written = 0;
    if (size && (!WriteFile(pipe_, bytes, size, &written, nullptr) || written != size))
        throw std::runtime_error("Runner disconnected");
}

void Channel::send(const Reply& reply) {
    const DWORD sizes[] = {DWORD(reply.json.size()), DWORD(reply.pixels.size())};
    write(sizes, sizeof sizes);
    write(reply.json.data(), sizes[0]);
    write(reply.pixels.data(), sizes[1]);
}

} // namespace gothicTest
