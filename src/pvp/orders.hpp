#pragma once
#include "wire.hpp"

namespace forge::pvp {
enum class Verb { Give,Board,Use,Train,Cancel,Place,Wall,Rally,Clear,Undo,Repair,Sell,Learn,Cast,Squad,Link };
struct Action {
    Verb op=Verb::Give;
    int seq=0;
    Id actor=0,target=0;
    int code=0,mine=-1,receipt=0,memory=0;
    P at{},end{};
    bool flag=false;
    Group units;
    explicit Action(Verb v=Verb::Give,Id id=0):op(v),actor(id){}
    template<class IO>void wire(IO& io){
        io(op,seq,actor,target,code,mine,receipt,memory,at,end,flag);
        int n=int(units.size());io(n);require(n>=0&&n<=maxGroup);
        if constexpr(!IO::writing)units.resize(n);
        for(auto& id:units)io(id);
    }
};
struct Applied {
    int accepted=0;
    Group created;
    Applied(int n=0):accepted(n){}
};
Applied apply(Game& g,int side,const Action& a);
}
