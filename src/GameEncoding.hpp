#pragma once
#include <string_view>

namespace gothicTest {

// Zero is CP_ACP. Keep the system default for older clients and custom games.
constexpr unsigned codePage(std::string_view language) noexcept {
    if (language == "pl") return 1250;
    if (language == "ru") return 1251;
    if (language == "de" || language == "en") return 1252;
    return 0;
}

} // namespace gothicTest
