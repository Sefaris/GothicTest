#pragma once
#include "Protocol.hpp"
#include "CommandBuffer.hpp"
#include <windows.h>

namespace gothicTest {

bool pumpMessages();

class Channel {
public:
    explicit Channel(const char* id);
    ~Channel();
    Channel(const Channel&) = delete;
    Channel& operator=(const Channel&) = delete;
    bool receive(std::string& line, bool live = false);
    bool connected() const noexcept;
    void send(const Reply& reply);
private:
    HANDLE pipe_;
    CommandBuffer commands_;
    void write(const void* bytes, DWORD size);
};

} // namespace gothicTest
