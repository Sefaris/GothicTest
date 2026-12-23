#pragma once
#include <windows.h>
#include <stdexcept>
#include <string>

namespace gothicTest {

inline void check(HRESULT hr, const char* operation) {
    if (FAILED(hr)) throw std::runtime_error(std::string(operation) + " (HRESULT " + std::to_string(hr) + ")");
}

} // namespace gothicTest
