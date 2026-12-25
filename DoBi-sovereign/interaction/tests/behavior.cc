#include "../main/behavior.h"
#include <cassert>
int main() {
    LocalLimits limits;
    assert(limits.due(899999) == Limit::none);
    assert(limits.due(900000) == Limit::idle);
    limits.activity(900000);
    assert(limits.due(900001) == Limit::idle);
    LocalLimits active;
    for (int i=1;i<6;++i) active.activity(i*600000);
    assert(active.due(3599999) == Limit::none);
    active.activity(3600000);
    assert(active.due(3600000) == Limit::session);
    for (int ms = 0; ms < 2000; ++ms) {
        assert(eyes(false, Activity::idle, ms) == ((ms/250)%2 ? Eyes::dark : Eyes::blue));
        assert(eyes(true, Activity::idle, ms) == Eyes::blue);
        for (int net = 0; net <= 1; ++net) {
            assert(eyes(net, Activity::listening, ms) == Eyes::red);
            assert(eyes(net, Activity::speaking, ms) == Eyes::green);
        }
    }
    ReleaseGate gate;
    assert(!gate.ready(true, 5000));
    assert(!gate.ready(true, 9500));
    assert(!gate.ready(false, 9510));
    assert(!gate.ready(false, 9809));
    assert(!gate.ready(true, 9810));
    assert(!gate.ready(false, 9820));
    assert(!gate.ready(false, 10119));
    assert(gate.ready(false, 10120));
    Hold hold;
    assert(!hold.shutdown(true, 10));
    assert(!hold.shutdown(false, 4800));
    assert(!hold.shutdown(true, 4900));
    assert(!hold.shutdown(true, 9899));
    assert(hold.shutdown(true, 9900));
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
