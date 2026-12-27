#pragma once
#include <algorithm>
#include <cstddef>

namespace gothicTest {
struct AttackWindow {
    int index, marker, end;
    bool consumed;
};

inline AttackWindow estimatedWindow(int frames) {
    return {-1, (std::max)(1, int(frames * .40f)), int(frames * .65f), false};
}

// The controller owns the active animation ID. hitAni in the individual
// entries can be zero, and slots beyond comboMax may contain the last clip.
template<class Hit, std::size_t N>
AttackWindow attackWindow(const Hit (&hits)[N], int count, int current, bool canHit,
                          int frames, float frame) {
    const auto estimate = estimatedWindow(frames);
    if (count < 1 || count > int(N) || current < 0 || current >= count) return estimate;
    int index = 0;
    for (int i = 0; i < count; ++i) {
        const auto& hit = hits[i];
        if (hit.hitOptFrame <= 0 || hit.hitOptFrame > frames || hit.hitEndFrame > frames ||
            (hit.hitEndFrame && hit.hitEndFrame < hit.hitOptFrame) ||
            (i && hit.hitOptFrame <= hits[i - 1].hitOptFrame)) {
            if (i <= current) return estimate;
            break;
        }
        // A single channel can advance past several windows between scans.
        // Never skip an impact because the controller queued its successor.
        if (i && (frame <= hits[i - 1].hitOptFrame ||
            (i > current && frame < hit.hitOptFrame &&
             (!hits[i - 1].hitEndFrame || int(frame) <= hits[i - 1].hitEndFrame)))) break;
        index = i;
    }
    const auto& hit = hits[index];
    // Some clips (e.g. T_1HATTACKMOVE) have DEF_OPT_FRAME but no DEF_HIT_END.
    return {index, hit.hitOptFrame, hit.hitEndFrame ? hit.hitEndFrame : frames, index == current && !canHit};
}

struct StrikeCursor {
    unsigned id = 0;
    int animation = -1;
    int index = -1;
    float frame = 0;
    int contactTick = -1;

    const char* update(unsigned& serial, int tick, int clip, float position, AttackWindow window,
                       bool contact = false) {
        const bool start = !id || clip != animation || position + .01f < frame ||
            (index >= 0 && window.index >= 0 && index != window.index);
        if (start) {
            id = ++serial;
            contactTick = -1;
        }
        const bool crossed = !start && frame < window.marker && position >= window.marker;
        animation = clip;
        index = window.index;
        frame = position;
        if (contact || (contactTick < 0 && window.consumed && position >= window.marker &&
                        (crossed || (start && position < window.marker + 1.f))))
            contactTick = tick;
        if (contactTick >= 0) return tick == contactTick ? "active" : "recovery";
        if (frame < window.marker) return "wind-up";
        return !window.consumed && frame <= window.end ? "active" : "recovery";
    }
};
}
