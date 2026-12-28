#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <span>
#include <vector>
#include <functional>

namespace forge {
constexpr float pi=std::numbers::pi_v<float>;
template<class T> constexpr T bound(T x,T low,T high){return std::clamp(x,low,high);}
struct P {
    float x=0,z=0;
    constexpr P operator+(P b) const{return {x+b.x,z+b.z};}
    constexpr P operator-(P b) const{return {x-b.x,z-b.z};}
    constexpr P operator*(float s) const{return {x*s,z*s};}
    constexpr P operator/(float s) const{return {x/s,z/s};}
    constexpr P& operator+=(P b){x+=b.x;z+=b.z;return *this;}
    constexpr bool operator==(const P&) const=default;
};
inline float norm2(P a){return a.x*a.x+a.z*a.z;}
inline float norm(P a){return std::sqrt(norm2(a));}
inline float dist(P a,P b){return norm(a-b);}
inline bool close(P a,P b,float r){return norm2(a-b)<=r*r;}
inline P unit(P a){float l=norm(a);return l<.0001f?P{}:a/l;}
inline P snapped(P a){return {std::round(a.x),std::round(a.z)};}
inline float angle(P d){return std::atan2(-d.z,d.x);}
inline P aim(float yaw){return {std::cos(yaw),-std::sin(yaw)};}
inline float turn(float a,float b,float speed){return a+bound(std::remainder(b-a,2*pi),-speed,speed);}
inline float rectDistance(P d,float w,float h){return norm({std::max(std::abs(d.x)-w*.5f,0.f),std::max(std::abs(d.z)-h*.5f,0.f)});}
struct Rock{P p;float w,h;};
// North and south container quays. Width and depth are half extents.
inline constexpr Rock northPiers[]={
    {{-23,-108},2.2f,8},{{-2,-109},2.2f,8},
    {{2,142},2.2f,8},{{22,142},2.2f,8}
};
// All deposits have the same physical loading lane, mirrored with their pad.
struct Ore{
    P p,pad;
    static constexpr float r=2.28f;
    static constexpr int value=250;
    constexpr P loadPoint()const{return p+(pad-p)/3.f;}
    constexpr P unloadPoint()const{return pad+(p-pad)/3.f;}
};
enum class Service { Supply,Hospital,Workshop };
inline constexpr P start[2]={{-36,11},{36,-11}};
inline constexpr std::array<Ore,7> ore{{
    {{-40,-10},{-40,2}},{{40,10},{40,-2}},
    {{-19,24},{-19,12}},{{19,-24},{19,-12}},
    {{-48,-50},{-60,-50}},{{48,50},{60,50}},{{0,0},{0,12}}
}};
extern const std::array<Rock,20> rocks;
float inland(P p);
inline constexpr P relaySites[]={{0,-46},{0,46}};
inline constexpr P portSites[]={{-63,11},{63,-11}};
inline constexpr Rock reefs[]={
    {{-35,-45},4.4f,2.95f},{{35,45},4.4f,2.95f},{{-24,48},3.75f,2.9f},{{24,-48},3.75f,2.9f},
    {{-67,-18},3.3f,4.5f},{{67,18},3.3f,4.5f},{{-57,37},3.2f,2.7f},{{57,-37},3.2f,2.7f}
};
// Every simulation owns independent navigation grids over an immutable map.
// Both layouts share the same backing texture dimensions, centred at (0,0).
struct Arena {
    int halfX=82,halfZ=59;
    std::array<P,2> bases{},ports{};
    std::vector<Ore> mines;
    std::vector<Rock> ridges,shoals;
    std::vector<P> stations;
    bool large=false;
    std::vector<P> towns;
    std::vector<Rock> islands;
    bool north=false;
    Service facility(int n)const{
        int remaining=int(stations.size())-n;
        return remaining<=2?Service::Workshop:remaining<=4?Service::Hospital:Service::Supply;
    }
    float spanX()const{return 2.f*halfX;}
    float spanZ()const{return 2.f*halfZ;}
    bool inside(P p)const{return std::abs(p.x)<=halfX&&std::abs(p.z)<=halfZ;}
    P confine(P p,float m=2.f)const{return {bound(p.x,m-halfX,halfX-m),bound(p.z,m-halfZ,halfZ-m)};}
    float shore(P p)const;
    bool beach(P p)const;
    const std::vector<std::uint8_t>& overview()const;
    P home(int side,P local)const{return local+bases[side]-start[side];}
};
const Arena& battlefield(bool large=false);
// The campaign owns a distinct layout. Match and replay flags stay binary.
const Arena& northTheater();
struct Footprint {P p;float w,h;};
struct Blocker {P p;float radius;};
struct SeaIndex;
// Heap-backed maps keep the simulation and transient search state off the stack.
struct ByteMap : std::vector<std::uint8_t> {
    explicit ByteMap(int n):std::vector<std::uint8_t>(n){}
    void fill(std::uint8_t value){std::fill(begin(),end(),value);}
};
struct World {
    static constexpr int halfX=300,halfZ=208,width=halfX*2+1,height=halfZ*2+1,cells=width*height;
    static constexpr float X=float(halfX), Z=float(halfZ), spanX=X*2, spanZ=Z*2;
    static bool within(P p){return std::abs(p.x)<=X&&std::abs(p.z)<=Z;}
    static P clamp(P p,float margin=2.f){return {bound(p.x,margin-X,X-margin),bound(p.z,margin-Z,Z-margin)};}
    static constexpr P invalid{900,900};
    int revision=0;
    struct Metrics {int plans=0,expansions=0,fallback=0;};
    Metrics metrics;
    ByteMap land{cells},walk{cells};
    const Arena& arena;
    explicit World(bool ocean=false,bool large=false,bool amphibious=false,const Arena* theater=nullptr);
    static constexpr int id(int x,int z){return (z+halfZ)*width+x+halfX;}
    static int id(P p){return id(int(std::round(p.x)),int(std::round(p.z)));}
    static P pos(int i){return {float(i%width-halfX),float(i/width-halfZ)};}
    bool pass(P p) const {return std::abs(p.x)<X-1 && std::abs(p.z)<Z-1 && walk[id(p)];}
    bool onLand(P p) const {return std::abs(p.x)<X-1 && std::abs(p.z)<Z-1 && land[id(p)];}
    void rebuild(std::span<const Footprint> buildings);
    P nearest(P p,int maxRadius=16,const std::function<bool(P)>& blocked={}) const;
    bool line(P a,P b) const;
    // Only rejects known terrain breaks. Buildings may still require a detour.
    unsigned landRegion(P p)const;
    bool separateIslands(P a,P b)const;
    std::vector<P> route(P a,P b);
    std::vector<P> routeAround(P a,P b,std::span<const Blocker> dynamic);
private:
    // Only exact, static, disconnected route requests can be reused.
    // Eight entries cover multiple isolated mine lanes without persisting
    // any path cache in a save or replay. A grid rebuild clears all entries.
    struct Miss {P from,to;std::vector<P> path;};
    std::array<Miss,8> misses{};
    unsigned nextMiss=0;
    bool groundOnly=false;
    const SeaIndex* seaIndex=nullptr;
    std::vector<int> costs,parent;
    ByteMap visited{cells};
    std::uint8_t openTag=0,closedTag=0;
};
}
