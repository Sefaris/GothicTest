#pragma once
#include <optional>
#include <ostream>

namespace gothicTest {

// Keep only values from the last gameplay render. A menu can render between
// state queries without advancing the simulation.
struct AlphaStats {
    std::optional<int> numAlphaPolys;
    std::optional<bool> alphaLimitReached;

    void append(std::ostream& out) const {
        out << ",\"numAlphaPolys\":";
        if (numAlphaPolys) out << *numAlphaPolys;
        else out << "null";
        out << ",\"alphaLimitReached\":";
        if (alphaLimitReached) out << (*alphaLimitReached ? "true" : "false");
        else out << "null";
    }
};

} // namespace gothicTest
