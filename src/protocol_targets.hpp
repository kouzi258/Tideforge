#pragma once
#include "game.hpp"

namespace forge {
inline bool rushingUnit(const Entity& e){
    return e.ready()&&militaryUnit(e.kind)&&!flying(e.kind)&&!support(e.kind)&&!transport(e.kind);
}
inline bool mechanical(const Entity& e){
    return !infantry(e.kind)&&e.kind!=K::Wall;
}
inline bool empTarget(const Entity& e){
    return mechanical(e)&&(!building(e.kind)||tower(e.kind)||superweapon(e.kind));
}

// Compare against the scripted impact frame, never the rendering time.
// A bomb resolved on this tick must already be gone from the warning.
inline constexpr int impactStrideTicks=4;
inline int strikeTick(int n){return protocolSpec(ProtocolId::Run).delay+n*impactStrideTicks;}
inline P strikePoint(const Arena& arena,const ProtocolField& a,int i){
    return a.p+corridorOffset(arena.bases[a.side],a.p,i,a.side);
}
struct StrikeFootprint {
    std::array<P,corridorCount> points{};
    int count=0,first=0;
    StrikeFootprint(const Arena& arena,const ProtocolField& a,int frame){
        for(int i=0;i<corridorCount;++i){
            if(frame-a.begin>=strikeTick(i))continue;
            P p=strikePoint(arena,a,i);
            if(!arena.inside(p))continue;
            if(count==0)first=i;
            points[count++]=p;
        }
    }
    bool hits(const Entity& u)const{
        if(!u.alive||damageTable[int(Hit::Bomb)][int(u.protection(Hit::Bomb))]==0)return false;
        for(int i=0;i<count;++i)
            if(u.gap(points[i])<=protocolSpec(ProtocolId::Run).radius)return true;
        return false;
    }
};
}
