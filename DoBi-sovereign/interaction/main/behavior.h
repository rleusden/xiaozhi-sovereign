#pragma once
#include <cstdint>

enum class Eyes { dark, blue, red, green, release_key };
enum class Activity { idle, listening, speaking };
constexpr int right_eye[] = {0, 1};
constexpr int left_eye[] = {2, 3};
constexpr Eyes eyes(bool online, Activity mode, int64_t ms) {
    if (mode == Activity::speaking) return Eyes::green;
    if (mode == Activity::listening) return Eyes::red;
    return online || ms % 500 < 250 ? Eyes::blue : Eyes::dark;
}

// Active low. A held key at startup counts once on release.
struct Button {
    bool stable = false, candidate = false;
    int64_t since = 0;
    bool released(bool down, int64_t ms) {
        if (down != candidate) { candidate = down; since = ms; }
        if (stable == candidate || ms - since < 30) return false;
        stable = candidate;
        return !stable;
    }
};

struct Hold {
    int64_t start = -1;
    bool shutdown(bool down, int64_t ms) {
        if (!down) start = -1;
        else if (start < 0) start = ms;
        return down && ms - start >= 5000;
    }
};

enum class Limit { none, idle, session };
struct LocalLimits {
    static constexpr int64_t idle_ms = 15 * 60000LL;
    static constexpr int64_t max_ms = 60 * 60000LL;
    int64_t last = 0;
    Limit due(int64_t ms) const {
        if (ms >= max_ms) return Limit::session;
        return ms - last >= idle_ms ? Limit::idle : Limit::none;
    }
    void activity(int64_t ms) {
        if (due(ms) == Limit::none) last = ms;
    }
};

// GPIO20 must stay HIGH before the latch is dropped.
struct ReleaseGate {
    int64_t up_since = -1;
    bool ready(bool down, int64_t ms) {
        if (down) up_since = -1;
        else if (up_since < 0) up_since = ms;
        return !down && ms - up_since >= 300;
    }
};
