#include "../main/conversation.h"
#include <cassert>
int main() {
    FollowUp f{5000};
    assert(f.decide(34999,true,false,-1)==NextTurn::wait);
    assert(f.decide(34999,true,true,-1)==NextTurn::record);
    assert(f.decide(35000,true,false,-1)==NextTurn::timeout);
    assert(f.decide(5100,true,false,'v')==NextTurn::record);
    assert(f.decide(5100,true,false,'\n')==NextTurn::wait);
    assert(f.decide(5100,true,false,'w')==NextTurn::menu);
    assert(f.decide(5100,true,false,27)==NextTurn::cancel);
    assert(f.decide(5100,false,true,'v')==NextTurn::cancel);
    int rec=0,play=0,wait=0;
    int64_t clock=0;
    run_conversation([&]{++rec;return true;},[&]{++play;clock+=45000;return true;},
        [&]{ FollowUp w{clock}; ++wait; clock+=wait==3?30000:29000;
             return w.decide(clock,true,wait==1,wait==2?'v':-1)==NextTurn::record; });
    assert(rec==3 && play==3 && wait==3);
    run_conversation([]{return false;},[&]{++play;return true;},[]{return false;});
    run_conversation([]{return true;},[]{return false;},[&]{++wait;return false;});
    assert(play==3 && wait==3);
}
