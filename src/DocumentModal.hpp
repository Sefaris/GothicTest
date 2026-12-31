#pragma once
#include <cstdint>

namespace gothicTest {
enum class DocumentKind { None, Manager, Legacy };
struct DocumentObservation {
    bool supported = false;
    bool open = false;
    bool top = false;
    DocumentKind kind = DocumentKind::None;
    // Private comparison identities; never serialized or dereferenced after observation.
    const void* owner = nullptr;
    const void* content = nullptr;
    bool closeable() const noexcept { return supported && open && top && owner && content; }
};
constexpr bool documentSaveBlocked(const DocumentObservation& doc) noexcept {
    return doc.supported && doc.open;
}
class DocumentRevision {
    DocumentObservation previous_{};
    unsigned generation_ = 0;
    unsigned serial_ = 0;
    int observedTick_ = -1;
public:
    unsigned update(const DocumentObservation& current, unsigned generation, int tick) noexcept {
        if (generation_ != generation || previous_.supported != current.supported ||
            previous_.open != current.open || previous_.kind != current.kind ||
            previous_.owner != current.owner || previous_.content != current.content) {
            serial_ = serial_ == 2147483647u ? 1u : serial_ + 1u;
            generation_ = generation;
        }
        previous_ = current;
        observedTick_ = tick;
        return current.supported && current.open && generation ? serial_ : 0u;
    }
    bool accepts(const DocumentObservation& current, unsigned generation, unsigned revision,
        int observedTick, int currentTick) noexcept {
        const bool armed = previous_.closeable() && generation_ == generation && serial_ == revision &&
            revision && observedTick_ == observedTick && observedTick == currentTick &&
            previous_.kind == current.kind && previous_.owner == current.owner && previous_.content == current.content;
        const auto actual = update(current, generation, currentTick);
        return armed && current.closeable() && actual == revision;
    }
};
}