#pragma once
#include "render.hpp"
#include "flight_trace.hpp"
namespace forge {
inline int projectile(Hit h){
    if(guided(h)||h==Hit::Salvo||h==Hit::Rocket)return Art::missile;
    if(h==Hit::Drone)return Art::drone;
    if(h==Hit::Torpedo)return Art::torpedo;
    if(h==Hit::Depth)return Art::charge;
    return h==Hit::Bomb?Art::bomb:-1;
}
}
