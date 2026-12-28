#include "mesh.hpp"

#include <array>
#include <cmath>
#include <initializer_list>

namespace forge::art {
namespace {

// Small in-flight silhouettes. The origin is the centre of the total length;
// the viewer sees the same colour bands at any rotation about local +X.
constexpr Color pearl=0xfff7de, ink=0x203147, steel=0x7b9bac;
constexpr Color blaze=0xff832b, aqua=0x65f8fa, marine=0x185065;

// Each slice supplies the colour of the band to its left. Share the ring
// geometry between adjacent bands instead of inserting hidden end caps.
struct Slice { float x,r; Color band; };

void body(Mesh& m,std::initializer_list<Slice> slices,Color nose) {
    using Ring=std::array<V,8>;
    auto ring=[](Slice s) {
        Ring points{};
        for(int i=0;i<8;++i) {
            const float a=i*.7853981634f;
            points[i]={s.x,s.r*std::cos(a),s.r*std::sin(a)};
        }
        return points;
    };
    auto it=slices.begin();
    const V tail{it->x,0,0};
    Ring prev=ring(*it);
    for(int i=0;i<8;++i)tri(m,tail,prev[(i+1)&7],prev[i],it->band);
    for(++it;it!=slices.end();++it) {
        const Ring next=ring(*it);
        for(int i=0;i<8;++i) {
            const int j=(i+1)&7;
            quad(m,prev[i],prev[j],next[j],next[i],it->band);
        }
        prev=next;
    }
    const V front{prev[0].x,0,0};
    for(int i=0;i<8;++i)tri(m,front,prev[i],prev[(i+1)&7],nose);
}

// Chunky, closed trapezoids keep the silhouette visible at map scale.
struct Edge { float start,end,reach; };
void vane(Mesh& m,V ray,Edge root,Edge tip,float width,Color face,Color edge) {
    const V half={0,-ray.z*width*.5f,ray.y*width*.5f};
    const auto at=[ray](float x,float r){return V{x,0,0}+ray*r;};
    const std::array<V,4> p={at(root.start,root.reach),at(root.end,root.reach),
                             at(tip.end,tip.reach),at(tip.start,tip.reach)};
    quad(m,p[0]+half,p[1]+half,p[2]+half,p[3]+half,face);
    quad(m,p[0]-half,p[3]-half,p[2]-half,p[1]-half,face);
    for(int i=0;i<4;++i) {
        const int j=(i+1)&3;
        quad(m,p[i]-half,p[j]-half,p[j]+half,p[i]+half,edge);
    }
}
constexpr std::array<V,4> crossFins{{{0,0,1},{0,0,-1},{0,1,0},{0,-1,0}}};

} // namespace

Mesh guidedMissile(int side) {
    Mesh m; m.vertices.reserve(648);
    const auto p=paint(side);
    body(m,{{-.575f,.08f,ink},{-.506f,.101f,steel},{-.426f,.111f,p.team},
            {-.294f,.119f,pearl},{-.224f,.119f,ink},{.107f,.119f,pearl},
            {.208f,.118f,p.team},{.367f,.093f,pearl},{.575f,.019f,blaze}},pearl);
    for(V dir : crossFins) {
        vane(m,dir,{-.442f,-.155f,.084f},{-.529f,-.389f,.247f},.046f,p.team,pearl);
    }
    for(float s : {-1.f,1.f}) {
        vane(m,{0,0,s},{.033f,.226f,.083f},{.039f,.101f,.189f},.042f,p.trim,ink);
    }
    return m;
}

Mesh heavyTorpedo(int side) {
    Mesh m; m.vertices.reserve(660);
    const auto p=paint(side);
    body(m,{{-.75f,.087f,ink},{-.698f,.115f,p.trim},{-.581f,.131f,steel},
            {-.407f,.171f,p.team},{-.329f,.171f,pearl},{.259f,.171f,marine},
            {.374f,.174f,aqua},{.559f,.17f,p.team},{.68f,.138f,pearl},
            {.75f,.074f,pearl}},aqua);
    for(V dir : crossFins) {
        vane(m,dir,{-.706f,-.415f,.087f},{-.694f,-.565f,.262f},.069f,p.trim,ink);
    }
    box(m,{-.034f,.166f,0},{.465f,.038f,.091f},p.trim);
    return m;
}

Mesh aerialBomb(int side) {
    Mesh m; m.vertices.reserve(672);
    const auto p=paint(side);
    body(m,{{-.45f,.054f,ink},{-.316f,.073f,steel},{-.149f,.134f,ink},
            {.005f,.188f,p.team},{.167f,.188f,p.trim},{.226f,.176f,ink},
            {.378f,.127f,blaze},{.45f,.053f,pearl}},p.trim);
    for(V dir : crossFins) {
        vane(m,dir,{-.434f,-.121f,.045f},{-.432f,-.346f,.181f},.053f,p.dark,steel);
    }
    // The square pale tail differentiates the bomb from the rounded torpedo.
    for(float s : {-1.f,1.f}) {
        box(m,{-.402f,.177f*s,0},{.096f,.052f,.406f},pearl);
        box(m,{-.402f,0,.177f*s},{.096f,.302f,.052f},pearl);
    }
    return m;
}

Mesh depthCharge(int side) {
    Mesh m; m.vertices.reserve(624);
    const auto p=paint(side);
    body(m,{{-.35f,.164f,p.dark},{-.301f,.225f,p.trim},{-.235f,.225f,pearl},
            {-.183f,.184f,p.trim},{-.087f,.184f,marine},{.087f,.184f,p.team},
            {.183f,.184f,marine},{.235f,.225f,p.trim},{.301f,.225f,pearl},
            {.35f,.164f,p.trim}},p.dark);
    for(float s : {-1.f,1.f})for(float t : {-1.f,1.f}) {
        box(m,{0,.133f*s,.133f*t},{.471f,.065f,.065f},steel);
    }
    return m;
}

} // namespace forge::art
