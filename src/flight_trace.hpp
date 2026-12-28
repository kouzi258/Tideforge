#pragma once
#include "game.hpp"
namespace forge {
inline bool guided(Hit h){return h==Hit::Missile||h==Hit::ATGM||h==Hit::AntiShip;}
// Length of a visible tail, as a fraction of the flight. Used by both
// the player view and the observation interface for indirect fire.
inline float traceSpan(Hit h,float distance){
    if(h==Hit::Bomb)return .12f;
    return std::min(.32f,10.6f/std::max(1.f,distance));
}
// Trajectory geometry and the HUD trails use the same target and height function.
struct Trajectory {
    P start,delta;
    float h1,h2,arc=0;
    Hit h;
    Trajectory(const Effect& f,const Game& g):start(f.a),delta(f.b-f.a),h1(f.h),h2(f.h2),h(f.ammo){
        if((guided(h)||h==Hit::Torpedo||h==Hit::Flak)&&f.value)
            if(auto* target=g.find(f.value);target&&g.shown(*target)){
                delta=target->p-f.a;h2=target->altitude+target->spec().height*.52f;
            }
        if(h==Hit::Drone)arc=20;
        else if(h==Hit::Salvo)arc=26;
        else if(h==Hit::HE||h==Hit::Naval)arc=19;
        else if(guided(h)||h==Hit::Depth)arc=4.65f;
        if(h==Hit::Cannon||h==Hit::Rocket)arc=.89f;
        if(h==Hit::Torpedo)h1=h2=-.23f;
    }
    P at(float t)const{return start+delta*t;}
    float height(float t)const{
        float k=h==Hit::Bomb?t*t:t;
        return h1*(1-k)+h2*k+t*(1-t)*arc;
    }
    float pitch(float t)const{
        float dy=(h2-h1)*(h==Hit::Bomb?2*t:1)+(1-2*t)*arc;
        return std::atan2(dy,std::max(norm(delta),.01f));
    }
};
}
