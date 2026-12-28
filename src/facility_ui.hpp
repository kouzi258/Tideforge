#pragma once
#include "app.hpp"

namespace forge {
// The same mark is used by both factions, the production grid and the field.
// Function colours stay separate from the blue / red ownership bar.
constexpr RGB facilityTint(K k){
    switch(k){
        case K::Base:return 0x8ddaff;
        case K::Plant:return 0xffed64;
        case K::Refinery:return 0xffb841;
        case K::Barracks:return 0x93e982;
        case K::Factory:return 0xff9351;
        case K::Depot:return 0x52ecd0;
        case K::Shipyard:return 0x6edaf1;
        case K::Airfield:return 0xe6f6ff;
        case K::Academy:return 0x7fceff;
        case K::Lab:return 0xd7a0ff;
        case K::Orbital:return 0xffac3f;
        case K::Pulse:return 0xff96eb;
        case K::Bastion:return 0xffdc85;
        case K::Citadel:return 0x77f7fb;
        case K::Sam:return 0xaec1ff;
        default:return 0xe1d7c1;
    }
}
inline void facilityMark(Canvas& pen,K kind,XY p,float side){
    float s=side/20.f;
    RGB color=facilityTint(kind);
    auto dot=[&](float x,float y){return p+XY{x*s,y*s};};
    auto line=[&](float x,float y,float x1,float y1,float width=2){
        pen.line(dot(x,y),dot(x1,y1),color,width*s);
    };
    auto poly=[&](XY a,XY b,XY c){pen.triangle(p+a*s,p+b*s,p+c*s,color);};
    auto circle=[&](float x,float y,float radius,float stroke){pen.circle(dot(x,y),s*radius,s*radius,color,s*stroke);};
    pen.fill({p.x-side*.5f,p.y-side*.5f,side,side},0x071924,.97f,3);
    switch(kind){
        case K::Base:
            line(-6,4,6,4);line(-6,4,-6,-5);line(6,4,6,-5);poly({-6,-5},{0,2},{6,-5});break;
        case K::Plant:poly({-6,1},{3,-8},{0,1});poly({6,-1},{-3,8},{-1,-1});break;
        case K::Refinery:poly({-6,-2},{6,-2},{0,6});line(-4,-5,4,-5,2.4f);break;
        case K::Barracks:
            for(float t:{-2.f,3.f}){line(-6,t+1,0,t-2,2.6f);line(0,t-2,6,t+1,2.6f);}break;
        case K::Factory:
            circle(0,0,4.14f,2.3f);
            for(int i=0;i<8;++i){
                float a=i*pi*.25f;
                line(4*std::cos(a),4*std::sin(a),7*std::cos(a),7*std::sin(a),2.27f);
            }break;
        case K::Depot:line(0,-6,0,6,3.3f);line(-6,0,6,0,3.3f);break;
        case K::Shipyard:
            circle(0,-4,2,1.76f);line(0,-2,0,6);line(-6,0,-3,5);line(6,0,3,5);line(-3,5,3,5);break;
        case K::Airfield:
            line(0,-7,0,6,2.4f);poly({-7,2},{0,-4},{7,2});line(-4,6,4,6);break;
        case K::Academy:
            poly({-6,-6},{6,4},{-5,3});line(-1,2,3,-3);circle(4,-4,1.52f,0);line(-5,6,3,6);break;
        case K::Lab:
            line(-3,-6,3,-6);line(-1,-6,-1,-2);line(1,-6,1,-2);
            poly({0,-4},{-7,6},{7,6});break;
        case K::Orbital:
            circle(0,0,4.6f,1.4f);circle(0,0,1.59f,0);
            for(float j:{-1.f,1.f}){line(0,3*j,0,7*j);line(3*j,0,7*j,0);}break;
        case K::Pulse:circle(0,0,1.6f,0);circle(0,0,5.56f,1.5f);line(-5,4,5,-4);break;
        case K::Wall:line(-5,-5,-5,5,3.5f);line(0,-5,0,5,3.5f);line(5,-5,5,5,3.5f);break;
        case K::Sam:poly({0,-7},{-6,4},{0,1});poly({0,-7},{6,4},{0,1});line(-4,6,4,6);break;
        default:{
            int count=kind==K::Citadel?3:kind==K::Bastion?2:1;
            for(int j=0;j<count;++j){float x=(j-(count-1)*.5f)*4;line(x,-6,x,2,2.65f);}
            line(-6,4,6,4,3.5f);break;
        }
    }
}
}
