#pragma once
#include "mesh.hpp"
#include "../rules.hpp"

namespace forge::art {
Mesh wallSection(bool wing,int side,int mask);
Mesh bastion(bool wing,int side,bool head);
Mesh citadel(bool wing,int side,bool head);
Mesh bombard(bool wing,int side,bool head);
Mesh swimKit(K k,bool wing,int side);
Mesh pontoon(bool wing,int side);
Mesh offshoreOre(bool rich);
Mesh civilianHouse(int variant,int side);
Mesh fallenSoldier(bool wing,int side,bool hero,int variant);
Mesh parkingPad(int side,bool occupied);
Mesh fieldBunker(int side,int occupied);
Mesh fieldRelay(bool wing,int side);
Mesh alternateTankHead(bool wing,int side);
Mesh assaultRig(bool wing,int side);
Mesh signalProp(int type,int side);
Mesh parachute(int side);
inline Mesh coastModel(K k,bool wing,int side,int pose){
    switch(k){
        case K::Bastion:return bastion(wing,side,pose==5);
        case K::Citadel:return citadel(wing,side,pose==5);
        case K::Bombard:return bombard(wing,side,pose==5);
        case K::Wall:return wallSection(wing,side,0);
        default:return {};
    }
}
}
