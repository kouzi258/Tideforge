#pragma once
#include "mesh.hpp"
#include "coast.hpp"
#include "../rules.hpp"

namespace forge::art {
// Side selects the player paint only. Body=0, laden=4, articulated weapon=5.
Mesh wingBase(K k,int side,int pose);
Mesh wingVehicle(K k,int side,int pose);
Mesh wingAircraft(K k,int side,int pose);
Mesh wingShip(K k,int side,int pose);
Mesh wingDrone(int side);
Mesh wingInfantry(K k,int side,int stride,bool kneel);
Mesh wingMine(int side);
Mesh hero(bool wing,int side,int stride,bool kneel);
// The native renderer and the GLB exporter use the same dispatch.
inline Mesh galeModel(K k,int side,int pose=0){
    if(k>=K::Wall&&k<K::Count)return coastModel(k,true,side,pose);
    if(forge::building(k))return wingBase(k,side,pose);
    if(forge::ship(k))return wingShip(k,side,pose);
    if(forge::vehicle(k))return wingVehicle(k,side,pose);
    if(flying(k))return wingAircraft(k,side,pose);
    int stride=pose==1?1:pose==2?-1:0;
    if(k==K::Hero)return hero(true,side,stride,pose==3);
    return wingInfantry(k,side,stride,pose==3);
}
}
