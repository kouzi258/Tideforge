#include "mesh.hpp"

#include <array>
#include <cmath>

namespace forge::art {
namespace {

// The same ceramics, wheel forgings and hydraulic components appear across the fleet.
constexpr Color tyre = 0x182331, cleat = 0x344453, carbon = 0x223342;
constexpr Color iron = 0x475e72, steel = 0x889eae, piston = 0xc5d4d7;
constexpr Color porcelain = 0xf2f1df, pearl = 0xbcc9c5;
constexpr Color visor = 0x133341, glass = 0x17677c, headlamp = 0xffecac;
constexpr Color lamp = 0xff8527, brake = 0xe75226;
constexpr std::array<float,2> both{-1.f, 1.f};

// A clipped cross section viewed from above. Stations can be offset to form
// sloped windshields, glacis, breech housings and the open mineral hopper.
struct Station { float y, back, nose, half, clip; };
using Rim = std::array<V,8>;
Rim rim(Station v, float z=0.f) {
    const auto [y, back, nose, half, cut] = v;
    const float a=z-half, b=z+half;
    return {{{back,y,a+cut}, {back,y,b-cut}, {back+cut,y,b}, {nose-cut,y,b},
             {nose,y,b-cut}, {nose,y,a+cut}, {nose-cut,y,a}, {back+cut,y,a}}};
}

void join(Mesh& m, const Rim& a, const Rim& b, Color c) {
    for(int i=0;i<8;++i) {
        const int j=(i+1)&7;
        quad(m,a[i],a[j],b[j],b[i],c);
    }
}

void cast(Mesh& m, Station low, Station high, Color sides, Color lid, float z=0.f) {
    const auto a=rim(low,z), b=rim(high,z);
    join(m,a,b,sides);
    for(int i=1;i<7;++i) {
        tri(m,a[0],a[i+1],a[i],sides);
        tri(m,b[0],b[i],b[i+1],lid);
    }
}

// Raised direction stripe on the engine cover and turret roof.
void stripe(Mesh& m, V c, float width, float depth, Color color) {
    const float r=width*.5f;
    const V a{c.x+depth*.5f,c.y,c.z}, b{c.x-depth*.5f,c.y,c.z};
    const V v{depth*.54f,0,0};
    const V left=b-V{0,0,r}, right=b+V{0,0,r}, base{0,.015f,0};
    quad(m,a,left,left-v,a-v,color);
    quad(m,a-v,right-v,right,a,color);
    const std::array<V,6> edge{a,left,left-v,a-v,right-v,right};
    for(int i=0;i<6;++i) {
        const V x=edge[i], y=edge[(i+1)%6];
        quad(m,x-base,y-base,y,x,color);
    }
    quad(m,a-base,a-v-base,left-v-base,left-base,color);
    quad(m,a-base,right-base,right-v-base,a-v-base,color);
}

void vent(Mesh& m, V pos, float length, float width, int count) {
    box(m,pos,{length,.034f,width},tyre);
    const float pitch=length/float(count);
    for(int i=0;i<count;++i) {
        const float x=pos.x-length*.5f+pitch*(i+.5f);
        box(m,{x,pos.y+.022f,pos.z},{pitch*.44f,.026f,width*.88f},iron);
    }
}

void headlight(Mesh& m, V pos, float width) {
    box(m,pos,{.085f,.137f,width},carbon);
    box(m,pos+V{.046f,.001f,0},{.035f,.079f,width*.76f},headlamp);
}

void strobe(Mesh& m, V pos, float r) {
    rod(m,pos,pos+V{0,r*.55f,0},r*1.28f,carbon,8);
    cone(m,pos+V{0,r*.54f,0},pos+V{0,r*1.76f,0},r,r*.77f,lamp,8);
    rod(m,pos+V{0,r*1.70f,0},pos+V{0,r*1.94f,0},r*.71f,headlamp,8);
}

void wheel(Mesh& m, float s, float x, float edge, float width, float r, Color hub) {
    auto z=[=](float d) -> V { return {x,r,s*(edge+d)}; };
    rod(m,z(-width),z(-.06f),r,tyre,12);
    cone(m,z(-.074f),z(-.009f),r*.99f,r*.84f,cleat,12);
    rod(m,z(-.012f),z(.002f),r*.694f,carbon,10);
    cone(m,z(-.006f),z(.026f),r*.54f,r*.43f,hub,8);
    rod(m,z(.020f),z(.048f),r*.204f,steel,6);
    // The outer tread blocks sit just inside the rolling radius.
    for(int i=0;i<8;++i) {
        float a=.39269908f+i*.78539816f;
        const V radial{std::cos(a),std::sin(a),0};
        const V half{-radial.y*r*.175f,radial.x*r*.175f,0};
        const V center=z(-width*.516f)+radial*(r*.928f);
        bar(m,center-half,center+half,width*.78f,r*.15f,cleat);
    }
}

void track(Mesh& m, float s, float edge, float width, float length, Color hub) {
    const float r=length*.5f;
    const std::array<V,8> contour{{
        {-r+.26f,0,0},{r-.31f,0,0},{r,.27f,0},{r,.52f,0},
        {r-.16f,.69f,0},{-r+.18f,.69f,0},{-r,.53f,0},{-r,.218f,0}
    }};
    const float z=s*(edge-.5f*width);
    const V a{0,0,z-width*.5f}, b{0,0,z+width*.5f};
    for(int i=0;i<8;++i) {
        const V p=contour[i], q=contour[(i+1)&7];
        quad(m,p+a,q+a,q+b,p+b,tyre);
        if(i>0&&i<7) {
            tri(m,contour[0]+a,q+a,p+a,carbon);
            tri(m,contour[0]+b,p+b,q+b,carbon);
        }
    }
    for(float dir:both) {
        for(int k=0;k<3;++k) {
            const float cx=dir*(r-.28f+.104f*k);
            bar(m,{cx-dir*.053f,.027f+k*.094f,z},{cx+dir*.036f,.099f+k*.094f,z},
                width+.014f,.043f,cleat);
        }
        box(m,{dir*r,.409f,z},{.035f,.092f,width*.96f},iron);
    }
    for(int i=-2;i<=2;++i) {
        const float x=i*(r-.338f)*.5f;
        const bool drive=i==-2||i==2;
        const float y=drive?.369f:.303f;
        auto axle=[=](float d) -> V {return {x,y,s*(edge+d)};};
        rod(m,axle(-.024f),axle(.021f),.246f,cleat,10);
        rod(m,axle(.018f),axle(.039f),.189f,drive?hub:iron,8);
        rod(m,axle(.031f),axle(.055f),.082f,drive?steel:carbon,6);
    }
    // Armoured return run with a self-shadowing gap above the road wheels.
    bevel(m,{0,.705f,z},{length+.028f,.18f,width+.065f},.085f,iron,.033f);
}

void mount(Mesh& m, float y, float r) {
    cone(m,{0,y-.032f,0},{0,y+.053f,0},r,r*.937f,carbon,16);
    rod(m,{0,y+.049f,0},{0,y+.094f,0},r*.857f,steel,16);
}


// 沙鸥 — open wheel arches, an aft-set cabin and a low twin gun.
void scoutBody(Mesh& m, Paint p) {
    bevel(m,{-.028f,.325f,0},{2.13f,.254f,.948f},.127f,carbon,.064f);
    for(float x:{-.737f,.751f}) {
        rod(m,{x,.344f,-.63f},{x,.344f,.63f},.095f,iron,8);
        for(float s:both) wheel(m,s,x,.742f,.321f,.348f,p.team);
    }
    cast(m,{.398f,-1.06f,1.085f,.434f,.115f},
           {.565f,-1.165f,1.177f,.536f,.165f},p.dark,p.team);
    cast(m,{.562f,-1.168f,1.163f,.537f,.17f},
           {.738f,-1.031f,.902f,.51f,.143f},p.team,p.team);
    // Wraparound glazing with a reinforced short roof.
    cast(m,{.733f,-.632f,.831f,.465f,.127f},
           {.936f,-.477f,.482f,.394f,.126f},glass,visor);
    bevel(m,{0,.943f,0},{1.077f,.079f,.865f},.137f,porcelain,.025f);
    mount(m,.977f,.34f);
    vent(m,{-.824f,.743f,0},.305f,.59f,4);
    for(float s:both) {
        bar(m,{.766f,.724f,s*.401f},{.425f,.938f,s*.339f},.068f,.049f,p.dark);
        bar(m,{-.616f,.723f,s*.409f},{-.407f,.94f,s*.359f},.058f,.061f,pearl);
        // Floating mudguards connect to the chassis at their inner edges.
        for(float x:{-.736f,.747f}) {
            bevel(m,{x,.728f,s*.578f},{.615f,.106f,.331f},.085f,p.team,.044f);
            box(m,{x-.102f,.783f,s*.588f},{.087f,.019f,.265f},porcelain);
        }
        bevel(m,{-.013f,.46f,s*.534f},{.65f,.272f,.139f},.057f,p.dark,.053f);
        box(m,{0,.512f,s*.601f},{.502f,.078f,.031f},p.light);
        bar(m,{-.31f,.294f,s*.563f},{.319f,.294f,s*.563f},.083f,.071f,steel);
        headlight(m,{1.125f,.559f,s*.316f},.205f);
        box(m,{-1.149f,.56f,s*.303f},{.069f,.097f,.155f},brake);
    }
    bar(m,{.843f,.738f,0},{.47f,.944f,0},.033f,.021f,piston);
    bevel(m,{1.12f,.352f,0},{.183f,.131f,.883f},.051f,iron,.028f);
    box(m,{1.179f,.444f,0},{.067f,.067f,.345f},p.trim);
    box(m,{-1.141f,.541f,0},{.069f,.165f,.382f},carbon);
    box(m,{-1.174f,.579f,0},{.038f,.045f,.301f},steel);
}

void twinMount(Mesh& m, Paint p) {
    cast(m,{1.04f,-.38f,.318f,.306f,.118f},
           {1.267f,-.329f,.255f,.301f,.096f},p.team,p.team);
    bevel(m,{-.06f,1.285f,0},{.581f,.074f,.508f},.087f,p.light,.028f);
    for(float s:both) {
        const float z=s*.16f;
        bevel(m,{.275f,1.167f,z},{.379f,.212f,.201f},.042f,iron,.041f);
        rod(m,{.411f,1.17f,z},{1.157f,1.189f,z},.063f,carbon,8);
        rod(m,{.479f,1.174f,z},{.687f,1.18f,z},.084f,steel,8);
        rod(m,{1.057f,1.186f,z},{1.213f,1.19f,z},.086f,iron,8);
        rod(m,{1.093f,1.186f,z},{1.13f,1.187f,z},.092f,p.trim,8);
        rod(m,{1.205f,1.19f,z},{1.22f,1.19f,z},.055f,tyre,8);
        box(m,{-.099f,1.186f,s*.308f},{.216f,.12f,.046f},porcelain);
    }
    bevel(m,{-.13f,1.337f,0},{.208f,.097f,.255f},.026f,p.dark,.017f);
    box(m,{-.029f,1.346f,0},{.027f,.052f,.192f},p.glass);
    stripe(m,{.091f,1.328f,0},.331f,.122f,porcelain);
    strobe(m,{-.285f,1.306f,-.154f},.058f);
    // Stubby scanner mast, fixed to the rear of the rotating head.
    box(m,{-.275f,1.352f,.158f},{.082f,.117f,.072f},iron);
    box(m,{-.261f,1.405f,.147f},{.083f,.084f,.202f},p.dark);
    box(m,{-.217f,1.407f,.148f},{.021f,.037f,.159f},p.glass);
}

// 砺石 — shallow prow over two wide, almost full length tracks.
void tankBody(Mesh& m, Paint p) {
    bevel(m,{0,.439f,0},{2.892f,.495f,1.422f},.224f,carbon,.071f);
    for(float s:both) track(m,s,.943f,.445f,2.978f,p.dark);
    cast(m,{.657f,-1.519f,1.56f,.722f,.184f},
           {.792f,-1.478f,1.496f,.791f,.199f},p.dark,p.dark);
    cast(m,{.782f,-1.481f,1.499f,.748f,.196f},
           {.971f,-1.322f,1.052f,.648f,.144f},p.team,p.team);
    for(float s:both) {
        // Individually suspended skirt plates with pearl leading shoulders.
        for(int i=0;i<3;++i) {
            const float x=(i-1)*.952f;
            const float z=s*.842f;
            bevel(m,{x,.779f,z},{.922f,.258f,.349f},.071f,p.team,.039f);
            box(m,{x-.256f,.77f,s*1.016f},{.077f,.107f,.022f},p.light);
            box(m,{x+.249f,.77f,s*1.016f},{.077f,.107f,.022f},p.light);
        }
        bevel(m,{1.081f,.899f,s*.814f},{.288f,.058f,.346f},.055f,porcelain,.017f);
        headlight(m,{1.438f,.742f,s*.749f},.244f);
        box(m,{-1.469f,.795f,s*.7f},{.072f,.105f,.194f},brake);
        bar(m,{1.425f,.828f,s*.411f},{1.053f,.984f,s*.411f},.164f,.029f,porcelain);
        vent(m,{-1.014f,.979f,s*.347f},.48f,.326f,6);
    }
    bevel(m,{.942f,.985f,0},{.295f,.073f,.457f},.057f,iron,.024f);
    box(m,{1.084f,.993f,0},{.021f,.048f,.342f},p.glass);
    bevel(m,{-1.469f,.517f,0},{.173f,.216f,1.23f},.049f,iron,.032f);
    for(int i=-2;i<=2;++i)
        box(m,{-1.555f,.518f,i*.178f},{.044f,.104f,.104f},carbon);
    mount(m,.967f,.63f);
}

void tankGun(Mesh& m, Paint p) {
    cast(m,{1.043f,-.805f,.626f,.579f,.194f},
           {1.196f,-.859f,.704f,.631f,.195f},p.dark,p.dark);
    cast(m,{1.191f,-.863f,.712f,.635f,.202f},
           {1.517f,-.677f,.459f,.495f,.188f},p.team,p.team);
    for(float s:both) {
        // Armour cheeks sweep into a flat, independently rotating mantle.
        cast(m,{1.166f,.062f,.693f,.17f,.073f},
               {1.425f,.046f,.566f,.124f,.059f},p.light,porcelain,s*.426f);
        box(m,{-.317f,1.236f,s*.61f},{.364f,.104f,.107f},porcelain);
        for(int i=0;i<3;++i) {
            const V start{-.46f+i*.138f,1.268f,s*.556f};
            const V end=start+V{.053f,.146f,s*.132f};
            rod(m,start,end,.059f,carbon,6);
            rod(m,end-V{.004f,.012f,s*.012f},end+V{.009f,.023f,s*.018f},.057f,steel,6);
        }
    }
    // Sight and maintenance hatch are asymmetrical to indicate facing.
    rod(m,{-.213f,1.499f,.211f},{-.213f,1.562f,.211f},.201f,carbon,12);
    cone(m,{-.213f,1.554f,.211f},{-.213f,1.609f,.211f},.186f,.157f,p.light,12);
    box(m,{-.216f,1.61f,.226f},{.066f,.035f,.19f},steel);
    bevel(m,{-.145f,1.571f,-.227f},{.374f,.169f,.236f},.051f,iron,.031f);
    box(m,{.034f,1.592f,-.227f},{.045f,.081f,.167f},p.glass);
    vent(m,{-.516f,1.52f,0},.19f,.594f,4);
    stripe(m,{.261f,1.524f,0},.668f,.217f,porcelain);
    strobe(m,{-.524f,1.511f,-.37f},.079f);

    auto axis=[](float x)->V{return {x,1.44f+(x-2.5f)*.056f,0};};
    bevel(m,{.592f,1.311f,0},{.415f,.354f,.483f},.075f,p.dark,.043f);
    cone(m,axis(.738f),axis(.938f),.186f,.129f,steel,10);
    rod(m,axis(.916f),axis(2.309f),.095f,carbon,10);
    rod(m,axis(1.068f),axis(1.294f),.129f,iron,10);
    rod(m,axis(1.091f),axis(1.149f),.133f,porcelain,10);
    rod(m,axis(2.022f),axis(2.117f),.107f,p.trim,10);
    bar(m,axis(2.215f),axis(2.465f),.289f,.269f,iron);
    rod(m,axis(2.45f),axis(2.5f),.091f,tyre,8);
}

// 滚雷 — a low recovery chassis, exposed stabilisers and a long, elevated gun.
void artilleryBody(Mesh& m, Paint p) {
    bevel(m,{-.038f,.481f,0},{2.924f,.537f,1.246f},.173f,p.dark,.09f);
    for(float s:both) {
        track(m,s,.884f,.391f,2.944f,p.team);
        // The folded heel of each earth spade projects a little beyond the rear deck.
        bar(m,{-.789f,.759f,s*.785f},{-1.454f,.447f,s*.867f},.104f,.155f,iron);
        bar(m,{-1.439f,.248f,s*.841f},{-1.566f,.816f,s*.841f},.254f,.125f,p.trim);
        rod(m,{-1.356f,.504f,s*.729f},{-1.356f,.504f,s*.959f},.106f,steel,8);
        for(float x:{-1.108f,.953f}) {
            bevel(m,{x,.796f,s*.716f},{.65f,.132f,.424f},.07f,p.team,.026f);
            box(m,{x+.128f,.866f,s*.739f},{.099f,.023f,.283f},porcelain);
        }
        headlight(m,{1.31f,.834f,s*.692f},.256f);
        box(m,{-1.439f,.731f,s*.554f},{.078f,.075f,.129f},brake);
    }
    cast(m,{.659f,-1.461f,1.552f,.618f,.124f},
           {.897f,-1.342f,1.329f,.556f,.109f},p.team,p.team);
    vent(m,{-1.016f,.902f,0},.492f,.811f,5);
    bevel(m,{-1.443f,.634f,0},{.127f,.27f,.861f},.054f,iron,.027f);
    for(int i=-1;i<=1;++i)
        box(m,{-1.504f,.654f,i*.224f},{.036f,.11f,.156f},carbon);
    bevel(m,{1.054f,.925f,0},{.593f,.125f,.869f},.108f,p.dark,.043f);
    box(m,{1.348f,.928f,0},{.044f,.078f,.504f},glass);
    stripe(m,{1.108f,.994f,0},.606f,.152f,porcelain);
    mount(m,.894f,.686f);
}

void artilleryGun(Mesh& m, Paint p) {
    // The circular underside clears the driver's hatch through a complete revolution.
    rod(m,{0,.971f,0},{0,1.019f,0},.578f,iron,16);
    bevel(m,{-.079f,1.078f,0},{1.523f,.136f,1.209f},.144f,iron,.057f);
    auto line=[](float x)->V{return {x,2.06f+(x-2.33f)*.238f,0};};
    // Large counterweight, brass breech lock, and the elevated inner tube.
    bar(m,line(-.845f),line(.32f),.562f,.471f,p.dark);
    bar(m,line(-.947f),line(-.595f),.661f,.541f,iron);
    rod(m,line(-1.052f),line(-.904f),.228f,carbon,10);
    rod(m,line(-1.064f),line(-1.037f),.163f,p.trim,10);
    for(float s:both) {
        const float z=s*.458f;
        cast(m,{1.102f,-.728f,.514f,.196f,.078f},
               {1.704f,-.415f,.237f,.142f,.081f},p.team,p.team,z);
        bevel(m,{-.091f,1.739f,z},{.69f,.109f,.314f},.042f,porcelain,.038f);
        box(m,{-.098f,1.797f,z},{.279f,.026f,.229f},p.light);
        rod(m,{0,1.456f,s*.22f},{0,1.456f,s*.645f},.23f,carbon,12);
        rod(m,{0,1.456f,s*.639f},{0,1.456f,s*.673f},.173f,steel,10);
        rod(m,{0,1.456f,s*.662f},{0,1.456f,s*.697f},.1f,p.trim,8);
        // Recoil struts land on the trunnion frame and the lower sleeve.
        const V a{.398f,1.152f,s*.419f},b{1.328f,1.72f,s*.15f};
        rod(m,a,a+(b-a)*.597f,.078f,p.dark,8);
        rod(m,a+(b-a)*.564f,b,.049f,piston,8);
        rod(m,{-.446f,1.374f,s*.589f},{-.652f,1.467f,s*.605f},.093f,iron,8);
    }
    rod(m,line(.201f),line(.554f),.244f,steel,12);
    cone(m,line(.515f),line(1.36f),.212f,.148f,carbon,12);
    for(int i=0;i<4;++i) {
        const float x=.575f+i*.114f;
        rod(m,line(x),line(x+.061f),.227f-.009f*i,iron,12);
    }
    rod(m,line(1.258f),line(1.413f),.225f,p.team,10);
    rod(m,line(1.399f),line(2.137f),.141f,iron,12);
    rod(m,line(1.791f),line(1.894f),.15f,porcelain,12);
    cone(m,line(1.99f),line(2.132f),.157f,.211f,steel,10);
    rod(m,line(2.115f),line(2.306f),.207f,carbon,10);
    rod(m,line(2.256f),line(2.316f),.212f,p.trim,10);
    rod(m,line(2.296f),line(2.33f),.138f,tyre,10);
    strobe(m,{-.629f,1.562f,.057f},.085f);
}

// 岩蟹 — an offset driving station leaves an unobstructed view of the ore tray.
void oreTray(Mesh& m, Paint p, bool loaded) {
    const Rim bottom=rim({.893f,-1.286f,.167f,.676f,.105f});
    const Rim outer=rim({1.501f,-1.48f,.252f,.883f,.147f});
    const Rim lip=rim({1.58f,-1.482f,.254f,.886f,.147f});
    const Rim inner=rim({1.58f,-1.366f,.139f,.771f,.099f});
    const Rim bed=rim({1.011f,-1.192f,.019f,.584f,.098f});
    join(m,bottom,outer,p.team);
    join(m,outer,lip,porcelain);
    join(m,lip,inner,p.trim);
    join(m,inner,bed,iron);
    for(int i=1;i<7;++i) {
        tri(m,bottom[0],bottom[i+1],bottom[i],carbon);
        tri(m,bed[0],bed[i],bed[i+1],carbon);
    }
    for(float s:both) {
        for(float x:{-.999f,-.598f,-.19f}) {
            bar(m,{x,.965f,s*.685f},{x,1.476f,s*.887f},.106f,.071f,p.light);
        }
        rod(m,{-1.193f,.954f,s*.641f},{-1.193f,.954f,s*.807f},.105f,steel,8);
        bar(m,{-1.33f,1.008f,s*.494f},{-1.468f,1.477f,s*.494f},.092f,.071f,p.light);
    }
    rod(m,{-1.335f,.986f,-.651f},{-1.335f,.986f,.651f},.083f,iron,8);
    if(!loaded) {
        for(int i=0;i<5;++i)
            box(m,{-1.076f+i*.238f,1.019f,0},{.044f,.027f,1.054f},iron);
        return;
    }
    // Several intersecting polyhedra around a solid core read as a full tray at distance.
    constexpr std::array<Color,5> ore{0xffbc31,0xf88419,0xffd64e,0xf6a419,0xffed8c};
    bevel(m,{-.619f,1.342f,0},{1.279f,.513f,1.296f},.202f,0xc76917,.058f);
    for(int ix=-1;ix<=1;++ix) for(int iz=-1;iz<=1;++iz) {
        const float lift=.113f*(2-std::abs(ix)-std::abs(iz));
        const float x=-.601f+.437f*ix+.047f*iz, z=.427f*iz-.052f*ix;
        const V a{x,1.479f+lift*.58f+.047f*ix-.012f*iz,z};
        orb(m,a,{.286f,.249f,.297f},ore[(9+ix*3+iz)%5],6,4);
        if(ix!=iz) {
            cone(m,a,a+V{.077f*iz,.333f,-.089f*ix},.132f,.083f,ore[(10+ix+iz*2)%5],5);
        }
    }
    cone(m,{-.648f,1.589f,.083f},{-.57f,1.985f,-.055f},.225f,.107f,ore[4],6);
}

void harvesterBody(Mesh& m, Paint p, bool loaded) {
    bevel(m,{-.033f,.548f,0},{2.875f,.48f,1.349f},.157f,carbon,.034f);
    for(float x:{-1.021f,-.109f,.947f}) {
        rod(m,{x,.429f,-.796f},{x,.429f,.796f},.136f,iron,8);
        for(float s:both) wheel(m,s,x,.93f,.42f,.417f,p.trim);
    }
    bevel(m,{-.024f,.851f,0},{2.983f,.188f,1.827f},.16f,p.dark,.044f);
    for(float s:both) {
        box(m,{-.333f,.891f,s*.898f},{1.954f,.075f,.067f},p.trim);
        bevel(m,{.934f,.918f,s*.791f},{.982f,.154f,.314f},.093f,p.team,.024f);
        box(m,{-1.495f,.823f,s*.623f},{.064f,.101f,.216f},brake);
    }
    oreTray(m,p,loaded);

    // Wide raked cab and a separate turbine bay.
    constexpr float cab=.339f;
    bevel(m,{.876f,1.09f,cab},{1.102f,.377f,.941f},.121f,p.team,.048f);
    cast(m,{1.231f,.423f,1.412f,.428f,.109f},
           {1.616f,.485f,1.246f,.402f,.113f},glass,visor,cab);
    for(float s:both) {
        bar(m,{1.399f,1.244f,cab+s*.319f},{1.233f,1.619f,cab+s*.293f},.082f,.057f,iron);
        box(m,{.516f,1.418f,cab+s*.407f},{.106f,.439f,.054f},pearl);
    }
    bar(m,{1.414f,1.244f,cab},{1.246f,1.617f,cab},.052f,.036f,carbon);
    bevel(m,{.879f,1.665f,cab},{.984f,.128f,.981f},.139f,porcelain,.046f);
    bevel(m,{.821f,1.721f,cab},{.651f,.067f,.774f},.111f,p.team,.018f);
    strobe(m,{.645f,1.747f,cab+.212f},.102f);
    stripe(m,{.961f,1.762f,cab},.464f,.145f,porcelain);

    bevel(m,{.829f,1.137f,-.496f},{1.096f,.464f,.649f},.087f,p.team,.059f);
    vent(m,{.87f,1.379f,-.479f},.633f,.49f,5);
    rod(m,{.392f,1.139f,-.592f},{.392f,1.706f,-.592f},.132f,iron,8);
    cone(m,{.392f,1.682f,-.592f},{.392f,1.79f,-.592f},.152f,.121f,steel,8);
    rod(m,{.392f,1.778f,-.592f},{.392f,1.803f,-.592f},.081f,tyre,8);

    // Plough lip and parallel feed teeth.
    bevel(m,{1.438f,.613f,0},{.184f,.58f,1.421f},.071f,iron,.025f);
    box(m,{1.529f,.466f,0},{.076f,.141f,1.492f},p.trim);
    for(int i=-2;i<=2;++i)
        bar(m,{1.526f,.491f,i*.31f},{1.628f,.289f,i*.31f},.121f,.11f,steel);
    for(float s:both) headlight(m,{1.512f,.769f,s*.48f},.282f);
}

// 潮汐 — a transporter for the prefabricated core of a command post.
// Two folded trusses flank the communications drum. All jacks are carried clear
// of the rolling radius; unfolding the vehicle replaces it with the base mesh.
void foldedTruss(Mesh& m, Paint p, float s) {
    const float z=s*.947f;
    bevel(m,{-.639f,1.309f,z},{2.612f,.406f,.606f},.112f,p.team,.071f);
    // Aft pivot, multi-stage hydraulic ram, upper hinge.
    const V a{-1.662f,1.583f,z}, b{.298f,1.943f,z};
    bar(m,a,b,.439f,.321f,porcelain);
    bar(m,a+V{.041f,.14f,0},b+V{0,.14f,0},.348f,.144f,p.team);
    for(float x:{-.926f,-.671f}) {
        const float y=1.583f+(x+1.662f)*.18367f;
        bar(m,{x,y+.174f,z},{x+.11f,y+.194f,z},.369f,.106f,p.trim);
    }
    rod(m,{a.x,a.y,z-s*.281f},{a.x,a.y,z+s*.316f},.246f,iron,10);
    rod(m,{a.x,a.y,z+s*.298f},{a.x,a.y,z+s*.349f},.154f,p.trim,8);
    rod(m,{b.x,b.y,z-s*.278f},{b.x,b.y,z+s*.267f},.218f,p.dark,10);
    rod(m,{b.x,b.y,z+s*.256f},{b.x,b.y,z+s*.314f},.145f,steel,8);
    const V low{-1.31f,1.294f,z+s*.269f}, high{.304f,1.871f,z+s*.281f};
    rod(m,low,low+(high-low)*.584f,.094f,iron,8);
    rod(m,low+(high-low)*.558f,high,.061f,piston,8);
    // Stowed stabiliser pads on the outer hull.
    for(float x:{-1.116f,.81f}) {
        box(m,{x,1.143f,s*1.242f},{.317f,.472f,.089f},iron);
        box(m,{x,1.174f,s*1.299f},{.236f,.294f,.051f},p.trim);
        box(m,{x,1.192f,s*1.325f},{.248f,.079f,.028f},carbon);
    }
}

void commandBody(Mesh& m, Paint p) {
    bevel(m,{-.014f,.673f,0},{3.938f,.598f,1.894f},.209f,carbon,.098f);
    for(float x:{-1.473f,-.486f,.486f,1.473f}) {
        rod(m,{x,.483f,-1.017f},{x,.483f,1.017f},.163f,iron,8);
        for(float s:both) wheel(m,s,x,1.264f,.447f,.457f,p.team);
    }
    bevel(m,{0,1.008f,0},{4.125f,.304f,2.526f},.19f,p.dark,.051f);
    for(float s:both) {
        box(m,{-.025f,1.047f,s*1.264f},{3.626f,.099f,.062f},p.light);
        foldedTruss(m,p,s);
        box(m,{-2.048f,1.012f,s*.948f},{.091f,.117f,.317f},brake);
        bevel(m,{-1.958f,.753f,s*.535f},{.211f,.253f,.417f},.068f,iron,.041f);
        rod(m,{-2.022f,.743f,s*.535f},{-2.105f,.743f,s*.535f},.083f,steel,8);
    }
    // Low engine treatment on the tail and a central service spine.
    bevel(m,{-.709f,1.333f,0},{2.608f,.421f,1.383f},.13f,iron,.054f);
    vent(m,{-1.638f,1.552f,0},.5f,1.074f,5);
    box(m,{-2.025f,1.288f,0},{.055f,.201f,.996f},carbon);
    box(m,{-2.061f,1.285f,0},{.043f,.091f,.689f},p.trim);

    // Telescoping communications drum. Alternating team and pearl bands are
    // deliberately broad enough to read from the normal gameplay camera.
    auto drum=[](float y)->V{return {-.458f,y,0};};
    rod(m,drum(1.485f),drum(1.701f),.662f,carbon,12);
    cone(m,drum(1.674f),drum(2.155f),.641f,.544f,p.team,12);
    rod(m,drum(1.874f),drum(1.944f),.636f,p.light,12);
    cone(m,drum(2.119f),drum(2.261f),.616f,.571f,porcelain,12);
    rod(m,drum(2.243f),drum(2.292f),.445f,p.dark,12);
    orb(m,drum(2.288f),{.348f,.226f,.348f},p.glass,10,5);
    rod(m,drum(2.309f),drum(2.348f),.36f,p.trim,12);

    // Reinforced panoramic command bridge.
    cast(m,{1.115f,.546f,2.074f,1.173f,.229f},
           {1.475f,.596f,2.026f,1.14f,.226f},p.team,p.team);
    cast(m,{1.457f,.697f,1.979f,1.064f,.24f},
           {1.856f,.756f,1.702f,.989f,.207f},glass,visor);
    for(int i=-2;i<=2;++i) {
        float z=i*.382f;
        bar(m,{1.98f,1.458f,z},{1.709f,1.842f,z},.075f,.076f,carbon);
    }
    bevel(m,{1.248f,1.881f,0},{1.241f,.191f,2.165f},.236f,porcelain,.052f);
    bevel(m,{1.202f,1.968f,0},{.983f,.126f,1.826f},.184f,p.team,.045f);
    stripe(m,{1.373f,2.04f,0},1.225f,.238f,porcelain);
    stripe(m,{1.036f,2.04f,0},1.225f,.238f,porcelain);
    for(float s:both) {
        bevel(m,{1.495f,1.373f,s*1.164f},{.758f,.352f,.225f},.099f,p.dark,.04f);
        bar(m,{.971f,1.436f,s*1.063f},{.963f,1.855f,s*.98f},.105f,.07f,steel);
        strobe(m,{1.096f,1.947f,s*.981f},.109f);
        headlight(m,{2.036f,1.299f,s*.774f},.288f);
    }
    bevel(m,{2.007f,.755f,0},{.238f,.231f,1.961f},.067f,steel,.047f);
    box(m,{2.055f,1.176f,0},{.101f,.416f,.978f},carbon);
    for(int i=-2;i<=2;++i)
        box(m,{2.109f,1.174f,i*.166f},{.043f,.304f,.071f},iron);
}
} // namespace

Mesh vehicle(Vehicle kind,int side,bool loaded) {
    Mesh hull;
    hull.vertices.reserve(kind==Vehicle::Command?16000:11000);
    const Paint p=paint(side);
    switch(kind) {
    case Vehicle::Scout:     scoutBody(hull,p); break;
    case Vehicle::Tank:      tankBody(hull,p); break;
    case Vehicle::Howitzer:  artilleryBody(hull,p); break;
    case Vehicle::Harvester: harvesterBody(hull,p,loaded); break;
    case Vehicle::Command:   commandBody(hull,p); break;
    }
    return hull;
}

Mesh weapon(Vehicle kind,int side) {
    Mesh turret;
    if(kind==Vehicle::Harvester || kind==Vehicle::Command) return turret;
    turret.vertices.reserve(4600);
    const Paint p=paint(side);
    switch(kind) {
    case Vehicle::Scout:    twinMount(turret,p); break;
    case Vehicle::Tank:     tankGun(turret,p); break;
    case Vehicle::Howitzer: artilleryGun(turret,p); break;
    default: break;
    }
    return turret;
}

} // namespace forge::art
