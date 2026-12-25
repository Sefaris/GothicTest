#pragma once

namespace gothicTest {
// Called only for a terminal quit request, never on a manual handoff.
void traceShutdown() noexcept;
}
