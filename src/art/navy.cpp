#include "mesh.hpp"

#include <array>
#include <cmath>
#include <numbers>

namespace forge::art {
namespace {

constexpr Color rubber=0x11202e, charcoal=0x223342, iron=0x435769;
constexpr Color steel=0x8298a8, zinc=0xb5c6cb, ivory=0xf1f1e0;
constexpr Color window=0x154a62, ice=0x70dfee, amber=0xffad32;
constexpr Color bronze=0xc37034, navPort=0xff6a42, navStarboard=0x49efb8;
constexpr std::array<float,2> sides{-1.f,1.f};

// Half breadths at longitudinal stations. Beam changes across several
// horizontal courses to form a keel, the waterline belt and the deck lip.
struct Station {float x, width;};
using Plan=std::array<Station,7>;
using Loop=std::array<V,14>;
constexpr Plan runner{{{0,.77f},{.062f,1},{.265f,.99f},{.553f,.88f},
                       {.815f,.663f},{.951f,.282f},{1,.071f}}};
constexpr Plan patrol{{{0,.623f},{.07f,.91f},{.268f,1},{.605f,.99f},
                       {.802f,.769f},{.943f,.333f},{1,.047f}}};
constexpr Plan dreadnought{{{0,.58f},{.062f,.85f},{.207f,1},{.643f,1},
                            {.823f,.814f},{.964f,.289f},{1,.08f}}};

struct Hull {
    const Plan& plan;
    float stern,bow,half,deck,z;
    Loop course(float y,float width,float aft,float fore) const {
        Loop r{};
        for(int i=0;i<7;++i) {
            const auto [t,b]=plan[i];
            const float x=stern+aft+t*(bow-stern-fore-aft);
            r[i]={x,y,z+half*width*b};
            r[13-i]={x,y,z-half*width*b};
        }
        return r;
    }
    void form(Mesh& m,Paint p) const {
        Loop base=course(0,.443f,.187f,.443f);
        V bottom{(stern+bow)*.5f,0,z};
        for(int i=0;i<14;++i) tri(m,bottom,base[(i+1)%14],base[i],charcoal);
        auto rise=[&](Loop next,Color c) {
            for(int i=0;i<14;++i) {
                int j=(i+1)%14;
                quad(m,base[i],base[j],next[j],next[i],c);
            }
            base=next;
        };
        // The in-game ocean crosses the hull at y=.28.
        rise(course(.235f,.868f,.06f,.149f),charcoal);
        rise(course(.331f,.918f,.042f,.1f),p.dark);
        rise(course(deck-.107f,1,0,0),p.team);
        rise(course(deck-.044f,.989f,.019f,.012f),ivory);
        rise(course(deck,.919f,.052f,.071f),steel);
        const V top{bottom.x,deck,z};
        for(int i=0;i<14;++i) tri(m,top,base[i],base[(i+1)%14],iron);
    }
};

void grate(Mesh& m,V p,float length,float width,int slats) {
    box(m,p,{length,.038f,width},rubber);
    const float section=length/float(slats);
    for(int i=0;i<slats;++i)
        box(m,p+V{(i+.5f)*section-length*.5f,.029f,0},{section*.53f,.034f,width*.874f},steel);
}

void exhaust(Mesh& m,V pos,float radius) {
    auto vent=[&](float d){return pos+V{radius*d,0,0};};
    cone(m,vent(.595f),vent(-.331f),radius*.816f,radius,iron,10);
    rod(m,vent(-.24f),vent(-.5f),radius*1.058f,zinc,10);
    rod(m,vent(-.485f),vent(-.55f),radius*.79f,rubber,10);
    rod(m,vent(-.51f),vent(-.601f),radius*.31f,ice,8);
}

void bearing(Mesh& m,float y,float r,Paint p) {
    cone(m,{0,y-.025f,0},{0,y+.06f,0},r,r*.896f,p.dark,16);
    rod(m,{0,y+.052f,0},{0,y+.109f,0},r*.837f,zinc,16);
    rod(m,{0,y+.101f,0},{0,y+.153f,0},r*.763f,rubber,16);
}

void bridge(Mesh& m,Paint p,V center,float length,float width,float height) {
    const auto at=[&](float t){return center+V{0,height*t,0};};
    const float cut=width*.119f;
    bevel(m,at(.17f),{length,height*.399f,width},cut,p.team,.024f);
    bevel(m,at(.508f),{length*.941f,height*.376f,width*.936f},cut,window);
    bevel(m,at(.777f),{length*1.022f,height*.194f,width*1.031f},cut,ivory,.019f);
    bevel(m,at(.927f),{length*.82f,height*.146f,width*.873f},cut*.777f,p.team,.024f);
    for(int i=-1;i<=1;++i)
        box(m,at(.525f)+V{length*.471f,0,i*width*.221f},
            {length*.041f,height*.34f,width*.04f},p.dark);
    for(float s:sides) {
        box(m,at(.53f)+V{-.091f*length,0,s*width*.469f},
            {length*.076f,height*.34f,.028f},charcoal);
        box(m,at(.783f)+V{.185f*length,0,s*width*.515f},
            {length*.172f,height*.116f,.048f},s>0?navStarboard:navPort);
    }
}

void ringHatch(Mesh& m,V a,float r,Color cap) {
    rod(m,a,a+V{0,.069f,0},r,charcoal,12);
    cone(m,a+V{0,.065f,0},a+V{0,.113f,0},r*.87f,r*.714f,cap,12);
    box(m,a+V{0,.119f,0},{r*.301f,.036f,r*.944f},ivory);
}

// Narrow, independently buoyant runners leave a real channel under the bow.
void cutter(Mesh& m,Paint p) {
    for(float s:sides) {
        const float z=s*.549f;
        Hull{runner,-1.676f,1.804f,.251f,.552f,z}.form(m,p);
        exhaust(m,{-1.68f,.335f,z},.181f);
        bevel(m,{-1.018f,.592f,z},{1.078f,.142f,.409f},.114f,p.team,.038f);
        grate(m,{-1.143f,.662f,z},.503f,.27f,5);
        // Two swept vertical stabilisers, each carrying a high-visibility cap.
        bar(m,{-1.251f,.613f,z+s*.097f},{-1.553f,1.069f,z+s*.097f},.087f,.227f,p.dark);
        bar(m,{-1.514f,1.012f,z+s*.097f},{-1.569f,1.094f,z+s*.097f},.101f,.243f,p.trim);
        bevel(m,{.799f,.595f,z},{.961f,.157f,.313f},.111f,p.team,.057f);
        box(m,{.875f,.668f,z},{.099f,.04f,.264f},ivory);
        box(m,{1.046f,.666f,z},{.055f,.036f,.253f},ivory);
        box(m,{1.387f,.567f,z},{.145f,.057f,.124f},p.glass);
        bar(m,{.567f,.536f,z},{.873f,.583f,s*.13f},.132f,.106f,p.dark);
    }
    bevel(m,{-.054f,.548f,0},{1.58f,.255f,1.229f},.219f,p.dark,.064f);
    bevel(m,{-.057f,.687f,0},{1.338f,.194f,1.131f},.207f,p.team,.045f);
    bevel(m,{0,.763f,0},{.957f,.135f,.92f},.185f,ivory,.046f);
    bevel(m,{-1.046f,.6f,0},{.801f,.169f,1.019f},.133f,iron,.039f);
    bridge(m,p,{-.991f,.676f,0},.679f,.723f,.335f);
    box(m,{-1.112f,1.01f,0},{.106f,.026f,.437f},ivory);
    bearing(m,.824f,.417f,p);
}

void flak(Mesh& m,Paint p) {
    bevel(m,{0,1.049f,0},{.714f,.187f,.782f},.154f,iron,.067f);
    bevel(m,{-.079f,1.191f,0},{.633f,.247f,.603f},.108f,p.team,.054f);
    for(float s:sides) {
        auto barrel=[=](float x)->V{return {x,1.4f+(x-1.f)*.245f,s*.16f};};
        bar(m,barrel(.076f),barrel(.431f),.202f,.207f,p.dark);
        rod(m,barrel(.378f),barrel(.948f),.061f,charcoal,8);
        rod(m,barrel(.424f),barrel(.635f),.088f,steel,8);
        rod(m,barrel(.844f),barrel(.983f),.081f,iron,8);
        rod(m,barrel(.854f),barrel(.905f),.089f,p.trim,8);
        rod(m,barrel(.977f),barrel(1.f),.052f,rubber,8);
        rod(m,{.034f,1.166f,s*.288f},{.034f,1.166f,s*.418f},.164f,p.team,10);
        rod(m,{.034f,1.166f,s*.415f},{.034f,1.166f,s*.437f},.108f,ivory,8);
    }
    bevel(m,{-.093f,1.333f,0},{.434f,.095f,.455f},.054f,ivory,.019f);
    // The tracking array moves with the autocannons.
    box(m,{-.152f,1.397f,0},{.144f,.103f,.222f},iron);
    bevel(m,{-.136f,1.487f,0},{.193f,.151f,.55f},.045f,p.dark,.025f);
    box(m,{-.039f,1.487f,0},{.04f,.07f,.421f},p.glass);
}


// The aft radome and paired stern racks distinguish the escort from gunships.
void frigate(Mesh& m,Paint p) {
    Hull{patrol,-2.198f,2.307f,.91f,.695f,0}.form(m,p);
    bevel(m,{.034f,.735f,0},{2.176f,.188f,1.376f},.248f,p.team,.056f);
    bevel(m,{.036f,.841f,0},{1.533f,.094f,1.243f},.264f,p.dark,.041f);
    bearing(m,.885f,.54f,p);
    for(float s:sides) {
        exhaust(m,{-2.166f,.337f,s*.314f},.19f);
        // Caged depth charges on either side of the stern recovery hatch.
        bevel(m,{-1.935f,.736f,s*.464f},{.46f,.112f,.477f},.091f,p.dark,.026f);
        for(float x:{-2.042f,-1.826f}) {
            rod(m,{x,.847f,s*.265f},{x,.847f,s*.663f},.096f,steel,8);
            rod(m,{x,.847f,s*.297f},{x,.847f,s*.346f},.104f,p.trim,8);
            rod(m,{x,.847f,s*.554f},{x,.847f,s*.601f},.104f,p.trim,8);
        }
        bevel(m,{-.163f,.728f,s*.757f},{1.319f,.135f,.239f},.073f,ivory,.032f);
        box(m,{-.133f,.804f,s*.755f},{.864f,.044f,.159f},p.light);
        for(float x:{-.555f,-.323f,-.091f})
            box(m,{x,.494f,s*.891f},{.151f,.128f,.05f},p.dark);
        // Directional stripes outline the long sonar fairing.
        bar(m,{.716f,.748f,s*.578f},{1.636f,.741f,s*.369f},.095f,.108f,p.team);
        box(m,{1.192f,.749f,s*.246f},{.138f,.126f,.456f},ivory);
    }
    grate(m,{-1.945f,.709f,0},.302f,.327f,3);
    bevel(m,{-1.359f,.845f,0},{.939f,.351f,1.283f},.192f,p.dark,.083f);
    bridge(m,p,{-1.37f,1.005f,0},.793f,1.16f,.424f);
    rod(m,{-1.369f,1.415f,0},{-1.369f,1.543f,0},.318f,iron,12);
    orb(m,{-1.369f,1.782f,0},{.318f,.327f,.318f},ivory,12,6);
    rod(m,{-1.369f,1.701f,0},{-1.369f,1.767f,0},.339f,p.team,12);
    for(float s:sides) {
        rod(m,{-1.48f,1.396f,s*.407f},{-1.551f,1.919f,s*.407f},.032f,steel,6);
        box(m,{-1.549f,1.911f,s*.407f},{.096f,.094f,.096f},amber);
    }
    // A ring transducer on the foredeck is visible even at tactical zoom.
    rod(m,{1.493f,.681f,0},{1.493f,.794f,0},.364f,p.dark,12);
    cone(m,{1.493f,.787f,0},{1.493f,.846f,0},.354f,.311f,p.trim,12);
    rod(m,{1.493f,.841f,0},{1.493f,.871f,0},.25f,rubber,12);
    orb(m,{1.493f,.865f,0},{.195f,.116f,.195f},p.glass,10,4);
    bevel(m,{1.967f,.718f,0},{.243f,.093f,.282f},.077f,p.light,.038f);
}

void missileCradle(Mesh& m,Paint p) {
    bevel(m,{.011f,1.079f,0},{.91f,.159f,1.136f},.149f,charcoal,.028f);
    rod(m,{0,1.207f,-.57f},{0,1.207f,.57f},.167f,steel,10);
    for(float s:sides) {
        auto line=[=](float x) -> V {return {x,1.4f+(x-.72f)*.216f,s*.35f};};
        // Independent rectangular launch pods, each carrying a circular canister.
        bar(m,line(-.522f),line(.562f),.474f,.416f,p.team);
        bar(m,line(-.408f),line(-.318f),.49f,.436f,ivory);
        bar(m,line(.322f),line(.426f),.49f,.44f,ivory);
        bar(m,line(-.238f)+V{0,.197f,0},line(.219f)+V{0,.197f,0},.267f,.091f,p.light);
        rod(m,line(-.583f),line(-.503f),.175f,charcoal,10);
        rod(m,line(.532f),line(.661f),.207f,iron,10);
        rod(m,line(.608f),line(.679f),.194f,p.trim,10);
        rod(m,line(.674f),line(.696f),.144f,rubber,10);
        cone(m,line(.692f),line(.72f),.102f,.054f,ivory,10);
    }
    bevel(m,{-.169f,1.359f,0},{.368f,.423f,.212f},.058f,p.dark,.053f);
    box(m,{.014f,1.458f,0},{.042f,.113f,.142f},p.glass);
}

// A broad armour belt, raised quarterdeck and three long guns define the cruiser.
void cruiser(Mesh& m,Paint p) {
    Hull{dreadnought,-3.08f,3.207f,1.118f,.879f,0}.form(m,p);
    bevel(m,{-.531f,.919f,0},{4.494f,.212f,1.907f},.29f,p.dark,.062f);
    bevel(m,{-.014f,1.036f,0},{2.242f,.202f,1.828f},.338f,p.team,.079f);
    bearing(m,1.127f,.82f,p);
    for(float s:sides) {
        exhaust(m,{-3.054f,.388f,s*.347f},.247f);
        // Wrapped side plates separate the bulwarks from the fighting deck.
        for(float x:{-1.483f,-.671f,.141f,.953f}) {
            const float z=s*1.024f;
            bevel(m,{x,.647f,z},{.782f,.389f,.18f},.078f,p.dark,.053f);
            box(m,{x,.716f,z+s*.084f},{.551f,.104f,.032f},p.light);
            box(m,{x,.535f,z+s*.083f},{.308f,.064f,.038f},steel);
        }
        for(float x:{-1.052f,.933f}) {
            bevel(m,{x,1.028f,s*.815f},{.453f,.165f,.327f},.057f,ivory,.029f);
            box(m,{x,1.108f,s*.811f},{.154f,.033f,.274f},p.trim);
        }
        // Port and starboard banks of recessed covers on the long foredeck.
        bevel(m,{1.521f,.988f,s*.561f},{1.017f,.196f,.413f},.097f,p.team,.042f);
        for(int j=0;j<3;++j)
            bevel(m,{1.245f+j*.275f,1.091f,s*.561f},{.205f,.086f,.28f},.049f,zinc,.016f);
        bar(m,{1.99f,.918f,s*.68f},{2.821f,.943f,s*.248f},.101f,.14f,ivory);

        // Low exhaust stacks stay below the traversing muzzle arc.
        const float z=s*.55f;
        bevel(m,{-1.831f,1.176f,z},{.673f,.38f,.546f},.099f,p.team,.058f);
        bevel(m,{-1.88f,1.373f,z},{.628f,.183f,.489f},.078f,iron,.032f);
        bevel(m,{-1.925f,1.46f,z},{.598f,.102f,.454f},.056f,steel,.029f);
        grate(m,{-1.933f,1.511f,z},.481f,.341f,4);
    }
    bevel(m,{2.157f,.958f,0},{1.327f,.22f,.537f},.147f,p.team,.055f);
    ringHatch(m,{2.455f,1.06f,0},.21f,p.dark);
    box(m,{2.04f,1.074f,0},{.136f,.029f,.373f},ivory);
    grate(m,{-1.79f,1.039f,0},.832f,.394f,6);

    // The navigation tower stands outside the entire swept cylinder of the guns.
    bevel(m,{-2.551f,1.265f,0},{.866f,.58f,1.359f},.149f,p.team,.083f);
    bevel(m,{-2.66f,1.635f,0},{.634f,.369f,1.084f},.117f,p.dark,.076f);
    bridge(m,p,{-2.66f,1.772f,0},.689f,1.183f,.424f);
    cone(m,{-2.66f,2.174f,0},{-2.66f,2.526f,0},.163f,.111f,steel,10);
    bevel(m,{-2.66f,2.546f,0},{.196f,.197f,1.043f},.064f,p.dark,.044f);
    box(m,{-2.564f,2.546f,0},{.054f,.098f,.881f},p.glass);
    for(float s:sides)
        box(m,{-2.659f,2.555f,s*.516f},{.106f,.098f,.073f},p.trim);
}

void tripleGun(Mesh& m,Paint p) {
    bevel(m,{-.104f,1.344f,0},{1.603f,.205f,1.463f},.279f,iron,.053f);
    bevel(m,{-.137f,1.551f,0},{1.542f,.405f,1.416f},.253f,p.team,.115f);
    for(int i=-1;i<=1;++i) {
        auto bore=[=](float x) -> V {return {x,1.81f+(x-2.18f)*.169f,i*.27f};};
        rod(m,bore(.471f),bore(.744f),.133f,steel,10);
        cone(m,bore(.725f),bore(1.211f),.121f,.092f,p.dark,10);
        rod(m,bore(.848f),bore(.933f),.126f,ivory,10);
        rod(m,bore(1.18f),bore(2.103f),.08f,iron,10);
        rod(m,bore(1.873f),bore(1.972f),.094f,p.trim,10);
        rod(m,bore(1.999f),bore(2.156f),.111f,charcoal,10);
        rod(m,bore(2.15f),bore(2.18f),.075f,rubber,10);
    }
    for(float s:sides) {
        const float z=s*.574f;
        bevel(m,{.216f,1.562f,z},{.799f,.362f,.267f},.093f,p.light,.056f);
        box(m,{.176f,1.743f,z},{.511f,.044f,.161f},ivory);
        box(m,{-.438f,1.555f,s*.693f},{.246f,.163f,.062f},p.trim);
    }
    ringHatch(m,{-.434f,1.746f,.241f},.211f,p.dark);
    bevel(m,{-.39f,1.829f,-.218f},{.44f,.236f,.342f},.059f,p.dark,.047f);
    box(m,{-.177f,1.854f,-.218f},{.043f,.113f,.234f},p.glass);
    for(int i=-1;i<=1;++i)
        box(m,{.144f,1.758f,i*.216f},{.345f,.033f,.102f},ivory);
}

// A rounded pressure hull uses elliptical frames rather than a surface ship's
// waterline sections. Horizontal fins and a low sail keep its outline distinct.
void submarine(Mesh& m,Paint p) {
    struct Frame {float x,ry,rz; Color color;};
    const Frame frames[]={
        {-2.126f,.116f,.147f,iron},{-1.901f,.182f,.232f,p.dark},
        {-1.465f,.296f,.381f,p.dark},{-1.16f,.346f,.475f,p.team},
        {-1.058f,.359f,.488f,ivory},{-.646f,.395f,.533f,p.team},
        {.866f,.395f,.533f,p.team},{1.562f,.36f,.493f,p.dark},
        {1.704f,.348f,.477f,p.trim},{1.873f,.332f,.456f,p.team},
        {2.164f,.268f,.391f,charcoal},{2.305f,.197f,.119f,iron},
        {2.378f,.132f,.103f,iron},{2.416f,.076f,.067f,iron}
    };
    constexpr int n=16;
    auto at=[](Frame f,int i)->V {
        const float a=2.f*std::numbers::pi_v<float>*float(i%n)/float(n);
        return {f.x,.395f+f.ry*std::cos(a),f.rz*std::sin(a)};
    };
    const auto last=std::size(frames)-1;
    for(int i=0;i<n;++i) {
        tri(m,{-2.131f,.395f,0},at(frames[0],i+1),at(frames[0],i),iron);
        for(std::size_t j=1;j<=last;++j) {
            Frame a=frames[j-1],b=frames[j];
            const Color coat=i>=5 && i<11?rubber:b.color;
            quad(m,at(a,i),at(a,i+1),at(b,i+1),at(b,i),coat);
        }
        tri(m,{2.439f,.395f,0},at(frames[last],i),at(frames[last],i+1),iron);
    }
    for(float s:sides) {
        // Bow torpedo doors, carried on a fixed firing axis.
        cone(m,{2.114f,.43f,s*.21f},{2.256f,.43f,s*.21f},.142f,.123f,charcoal,10);
        rod(m,{2.231f,.43f,s*.21f},{2.308f,.43f,s*.21f},.113f,steel,10);
        rod(m,{2.291f,.43f,s*.21f},{2.32f,.43f,s*.21f},.078f,rubber,10);
        bevel(m,{.997f,.456f,s*.511f},{.526f,.089f,.348f},.11f,p.dark,.024f,s*.286f);
        bevel(m,{-1.736f,.423f,s*.407f},{.419f,.092f,.543f},.087f,p.team,.024f,s*.391f);
        box(m,{.326f,.649f,s*.37f},{.83f,.092f,.078f},p.light);
        for(int i=0;i<3;++i)
            box(m,{-.752f+i*.184f,.564f,s*.469f},{.091f,.077f,.062f},rubber);
    }
    bar(m,{-1.701f,.573f,0},{-1.986f,.85f,0},.126f,.25f,p.team);
    bar(m,{-1.92f,.789f,0},{-1.984f,.851f,0},.139f,.261f,ivory);
    bar(m,{-1.701f,.226f,0},{-1.923f,.102f,0},.101f,.125f,p.dark);
    // Shrouded pump jet with a short central hub.
    cone(m,{-2.095f,.395f,0},{-2.281f,.395f,0},.157f,.224f,p.dark,12);
    rod(m,{-2.257f,.395f,0},{-2.409f,.395f,0},.236f,steel,12);
    rod(m,{-2.391f,.395f,0},{-2.427f,.395f,0},.185f,rubber,12);
    rod(m,{-2.405f,.395f,0},{-2.452f,.395f,0},.084f,bronze,8);

    bevel(m,{.087f,.756f,0},{2.168f,.123f,.437f},.134f,p.dark,.04f);
    for(float x:{.428f,.806f}) ringHatch(m,{x,.802f,0},.145f,p.team);
    bevel(m,{-.318f,.899f,0},{.908f,.294f,.391f},.121f,p.team,.062f);
    bevel(m,{-.296f,1.049f,0},{.841f,.108f,.324f},.102f,window);
    bevel(m,{-.295f,1.118f,0},{.859f,.087f,.35f},.103f,ivory,.035f);
    rod(m,{-.466f,1.134f,0},{-.466f,1.237f,0},.058f,iron,8);
    bevel(m,{-.396f,1.224f,0},{.211f,.092f,.154f},.037f,p.dark,.018f);
    box(m,{-.293f,1.225f,0},{.039f,.059f,.091f},p.glass);
    box(m,{-.097f,1.158f,0},{.157f,.029f,.222f},p.trim);
}
} // namespace

Mesh ship(Vessel kind,int side) {
    Mesh m;
    m.vertices.reserve(11200);
    const Paint p=paint(side);
    switch(kind) {
    case Vessel::Cutter:    cutter(m,p); break;
    case Vessel::Frigate:   frigate(m,p); break;
    case Vessel::Cruiser:   cruiser(m,p); break;
    case Vessel::Submarine: submarine(m,p); break;
    }
    return m;
}

Mesh navalWeapon(Vessel kind,int side) {
    Mesh m;
    if(kind==Vessel::Submarine) return m;
    m.vertices.reserve(5100);
    const Paint p=paint(side);
    switch(kind) {
    case Vessel::Cutter:    flak(m,p); break;
    case Vessel::Frigate:   missileCradle(m,p); break;
    case Vessel::Cruiser:   tripleGun(m,p); break;
    case Vessel::Submarine: break;
    }
    return m;
}

} // namespace forge::art
