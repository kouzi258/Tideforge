#pragma once
#include "game.hpp"
#include <iostream>
namespace forge {
inline void showBattle(Game& g){
    std::cout<<"    at "<<int(g.clock)<<" armies "<<g.sides[0].pop<<"/"<<g.sides[1].pop<<" sites="<<g.holdingCount(0)<<"/"<<g.holdingCount(1);
    for(int side:{0,1}){
        std::cout<<"  p"<<side<<":";
        for(auto& u:g.entities)if(u.alive&&u.side==side&&keepsInPlay(u.kind))
            std::cout<<ix(u.kind)<<"@"<<int(u.p.x)<<","<<int(u.p.z)<<(g.canSee(1-side,u.p)?"*":"")<<" ";
    }
    std::cout<<std::endl;
}
}