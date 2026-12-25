#pragma once
#include <cstdint>

enum class NextTurn { wait, record, timeout, cancel, menu };
struct FollowUp {
    int64_t since;
    static constexpr int64_t idle_ms = 30000;
    NextTurn decide(int64_t now, bool available, bool tap, int ch) const {
        if (!available || ch == 27) return NextTurn::cancel;
        if (now - since >= idle_ms) return NextTurn::timeout;
        if (tap || ch == 'v') return NextTurn::record;
        if (ch >= 0 && ch != '\r' && ch != '\n') return NextTurn::menu;
        return NextTurn::wait;
    }
};

// One connection owns all turns. Only a completed reply opens a new window.
template<class Record, class Play, class Wait>
void run_conversation(Record record_turn, Play play_turn, Wait wait_turn) {
    for (;;) {
        if (!record_turn() || !play_turn()) return;
        if (!wait_turn()) return;
    }
}
