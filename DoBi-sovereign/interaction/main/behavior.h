#pragma once
#include <cstdint>

enum class Eyes { dark, blue, red, green };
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
