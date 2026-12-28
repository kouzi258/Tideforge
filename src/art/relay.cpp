#include "mesh.hpp"
#include <array>
#include <cmath>

namespace forge::art {
namespace {

constexpr Color black=0x182331, coal=0x223342, iron=0x354756, steel=0x718795;
constexpr Color zinc=0xb3c7ce, white=0xefeede, lamp=0xffed9e, fuel=0xe58428;
constexpr std::array<float,2> signs{-1.f,1.f};

constexpr Paint livery(int side) {
    return side<0 ? Paint{0xf59a1e,0xffd451,0x99502a,0xffdb6a,0x7feafa} : paint(side);
}

void cap(Mesh& m,float x,float z,float low,float high,float radius,Color color,int sides=12) {
    rod(m,{x,low,z},{x,high,z},radius,color,sides);
}

// Two strapped freight containers make the station readable from either shore.
void freight(Mesh& m,const Paint& p,float s) {
    const float z=1.313f*s;
    bevel(m,{0,.886f,z},{2.247f,.275f,1.074f},.116f,black,.055f);
    bevel(m,{0,1.344f,z},{2.129f,.907f,1.003f},.078f,p.team,.078f);
    for(float x : {-.917f,-.456f,0.f,.456f,.917f}) {
        box(m,{x,1.32f,1.827f*s},{.147f,.739f,.082f},p.dark);
        box(m,{x,1.354f,1.871f*s},{.087f,.529f,.032f},p.light);
    }
    bevel(m,{0,1.805f,z},{2.202f,.192f,1.037f},.097f,p.light,.068f);
    box(m,{0,1.903f,z},{1.939f,.033f,.757f},p.team);
    for(float x : {-.681f,.681f}) {
        box(m,{x,1.326f,z},{.168f,1.219f,1.082f},white);
        box(m,{x,1.104f,1.865f*s},{.227f,.21f,.073f},iron);
        box(m,{x,1.095f,1.909f*s},{.103f,.078f,.038f},zinc);
    }
    // Lifting eye between the two white retaining straps.
    bevel(m,{0,1.952f,z},{.782f,.105f,.392f},.085f,coal,.027f);
    box(m,{0,2.012f,z},{.512f,.041f,.132f},lamp);
}

void drums(Mesh& m,const Paint& p,float s) {
    const float x=s*1.373f;
    bevel(m,{x,.888f,0},{1.02f,.268f,2.053f},.12f,coal,.043f);
    for(float z : {-.479f,.479f}) {
        cap(m,x,z,.961f,1.651f,.411f,p.team);
        for(float y : {.976f,1.508f}) cap(m,x,z,y,y+.123f,.444f,iron);
        cap(m,x,z,1.16f,1.278f,.423f,white);
        cone(m,{x,1.612f,z},{x,1.793f,z},.406f,.331f,p.light,12);
        cap(m,x,z,1.779f,1.828f,.305f,p.dark);
        cap(m,x,z,1.816f,1.867f,.213f,steel);
        cap(m,x+.087f*s,z,1.851f,1.923f,.082f,fuel,8);
        box(m,{x-.098f*s,1.868f,z},{.076f,.055f,.205f},zinc);
    }
}

} // namespace

Mesh relayStation(int side) {
    const auto p=livery(side);
    Mesh m;
    m.vertices.reserve(12000);
    // Deep displacement hull. The Y=.28 waterline crosses its rubber band.
    bevel(m,{0,.211f,0},{4.124f,.422f,4.124f},1.01f,black,.036f);
    bevel(m,{0,.492f,0},{4.4f,.223f,4.4f},1.021f,p.dark,.047f);
    bevel(m,{0,.601f,0},{4.355f,.137f,4.355f},1.005f,zinc,.035f);
    bevel(m,{0,.693f,0},{4.247f,.158f,4.247f},.992f,p.team,.039f);
    bevel(m,{0,.753f,0},{4.006f,.12f,4.006f},.945f,iron,.037f);
    for(float s : signs) {
        freight(m,p,s);
        drums(m,p,s);
        for(float d : {-.881f,0.f,.881f}) {
            box(m,{d,.582f,s*2.136f},{.436f,.333f,.128f},coal);
            box(m,{d,.724f,s*2.117f},{.294f,.058f,.128f},lamp);
            box(m,{s*2.136f,.582f,d},{.128f,.333f,.436f},coal);
            box(m,{s*2.117f,.724f,d},{.128f,.058f,.294f},lamp);
        }
        for(float t : signs) {
            const float x=s*1.394f,z=t*1.394f;
            cap(m,x,z,.69f,.944f,.214f,black,8);
            cap(m,x,z,.921f,1.192f,.167f,p.light,8);
            cap(m,x,z,1.155f,1.303f,.176f,steel,8);
            cap(m,x,z,1.279f,1.517f,.119f,p.glass,8);
            cap(m,x,z,1.506f,1.568f,.087f,lamp,8);
            bar(m,{s*.727f,.775f,t*.728f},{s*.468f,2.079f,t*.468f},.177f,.188f,zinc);
        }
    }
    cap(m,0,0,.756f,1.63f,.756f,coal);
    cone(m,{0,1.559f,0},{0,2.486f,0},.69f,.506f,p.team,12);
    cap(m,0,0,2.126f,2.237f,.633f,white);
    cap(m,0,0,2.406f,2.555f,.622f,p.dark);
    cap(m,0,0,2.533f,2.658f,.578f,p.light);
    cap(m,0,0,2.631f,2.744f,.498f,iron);
    return m;
}

Mesh relayRadar(int side) {
    const auto p=livery(side);
    Mesh m;
    m.vertices.reserve(2352);
    // Entire assembly slews about the shared Y axis. The feed and the dish's
    // white liner move with the bearing, not with the stationary supply deck.
    cap(m,0,0,2.716f,2.857f,.416f,black);
    cap(m,0,0,2.831f,2.944f,.369f,zinc);
    bar(m,{0,2.908f,0},{-.19f,3.321f,0},.356f,.282f,p.dark);
    rod(m,{-.157f,3.25f,-.302f},{-.157f,3.25f,.302f},.175f,iron,10);
    for(float s : signs) {
        rod(m,{-.157f,3.25f,s*.284f},{-.157f,3.25f,s*.338f},.099f,p.trim,8);
    }

    constexpr V centre{0,3.414f,0}, axis{.681998f,.731354f,0};
    constexpr V up{-.731354f,.681998f,0}, lateral{0,0,1};
    constexpr int segments=18;
    const auto shell=[&](int i,float radius,float rise){
        const float a=6.2831853f*static_cast<float>(i%segments)/segments;
        return centre+axis*rise+up*(radius*std::cos(a))+lateral*(radius*std::sin(a));
    };
    for(int i=0;i<segments;++i) {
        const int j=i+1;
        const V a=shell(i,.442f,.056f),b=shell(j,.442f,.056f);
        const V c=shell(i,.786f,.216f),d=shell(j,.786f,.216f);
        const V e=shell(i,.887f,.259f),f=shell(j,.887f,.259f);
        const V g=shell(i,.887f,.143f),h=shell(j,.887f,.143f);
        const V k=shell(i,.314f,-.12f),l=shell(j,.314f,-.12f);
        tri(m,centre,a,b,zinc);
        quad(m,a,c,d,b,i%6==1?p.light:white);
        quad(m,c,e,f,d,p.team);
        quad(m,e,g,h,f,p.dark);
        quad(m,g,k,l,h,i%3==0?p.light:p.team);
        tri(m,centre-axis*.12f,l,k,p.dark);
        if(i%6==1) {
            rod(m,shell(i,.694f,.155f),centre+axis*.734f,.032f,iron,6);
            rod(m,shell(i,.263f,-.133f),shell(i,.859f,.132f),.041f,p.dark,6);
        }
    }
    rod(m,centre-axis*.282f,centre-axis*.102f,.282f,p.dark,12);
    rod(m,centre-axis*.052f,centre+axis*.074f,.147f,p.dark,10);
    cone(m,centre+axis*.612f,centre+axis*.811f,.093f,.15f,coal,10);
    rod(m,centre+axis*.796f,centre+axis*.887f,.136f,p.trim,10);
    rod(m,centre+axis*.873f,centre+axis*.93f,.099f,lamp,10);
    return m;
}

} // namespace forge::art
