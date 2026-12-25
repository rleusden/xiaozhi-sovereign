#include "../main/behavior.h"
#include <cassert>
int main() {
    for (int ms = 0; ms < 2000; ++ms) {
        assert(eyes(false, Activity::idle, ms) == ((ms/250)%2 ? Eyes::dark : Eyes::blue));
        assert(eyes(true, Activity::idle, ms) == Eyes::blue);
        for (int net = 0; net <= 1; ++net) {
            assert(eyes(net, Activity::listening, ms) == Eyes::red);
            assert(eyes(net, Activity::speaking, ms) == Eyes::green);
        }
    }
    Button b;
    assert(!b.released(true, 0));
    assert(!b.released(false, 10));
    assert(!b.released(true, 15));
    assert(!b.released(true, 50));
    assert(!b.released(false, 120));
    assert(!b.released(true, 125));
    assert(!b.released(false, 130));
    assert(b.released(false, 160));
    assert(!b.released(false, 190));
}
