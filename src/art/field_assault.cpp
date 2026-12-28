#include "mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace forge::art {
namespace {

constexpr Color seal=0x102030, suit=0x253848, graphite=0x394e61, steel=0x7893a2;
constexpr Color pearl=0xf5f0d9, silver=0xb3c6cd, ochre=0xb66f29, honey=0xffad2b;
constexpr Color amber=0xffda61, arcBlue=0x2479b8, cyan=0x32dfff, ice=0xc1fcff;
constexpr std::array<float,2> sides{-1.f,1.f};
constexpr float tau=6.28318530718f;

struct Pose {
    bool low,heavy;
    float gait;
    V hip,shift;
    V at(float x,float y,float z) const {return shift+V{x,y,z};}
};

Pose posture(bool heavy,int stride,bool kneel) {
    const float phase=kneel?0.f:float(std::clamp(stride,-1,1));
    const float walk=std::abs(phase);
    if(kneel) {
        // The sapper leans over the disc with the far knee down. The warden
        // rests on the near knee instead, bracing the shoulder-mounted weight.
        return heavy ? Pose{true,true,0,{-.087f,.458f,0},{.074f,-.308f,0}}
                     : Pose{true,false,0,{-.063f,.401f,0},{.154f,-.361f,0}};
    }
    return {false,heavy,phase,{-.026f,(heavy?.769f:.733f)-walk*.039f,0},
            {walk*.034f,-walk*.039f,-phase*.016f}};
}

// One faceted game prop is used for the ground marker, the carried disc and
// the placement pose. The striped rim stays visible from above or behind.
void disc(Mesh& m,Paint p) {
    auto hub=[](float y)->V {return {0,y,0};};
    cone(m,hub(0),hub(.052f),.339f,.4f,seal,16);
    rod(m,hub(.047f),hub(.097f),.399f,p.dark,16);
    cone(m,hub(.088f),hub(.148f),.384f,.314f,p.team,16);
    rod(m,hub(.132f),hub(.158f),.241f,graphite,12);
    cone(m,hub(.154f),hub(.18f),.202f,.163f,honey,12);
    rod(m,hub(.172f),hub(.191f),.108f,seal,12);
    cone(m,hub(.186f),hub(.214f),.078f,.062f,amber,8);
    for(int i=0;i<8;++i) {
        const float a=i*tau/8.f;
        const V outward{std::cos(a),0,-std::sin(a)};
        box(m,outward*.29f+hub(.141f),{.119f,.041f,.066f},i%2?pearl:p.trim,a);
        if(i%2==0)
            box(m,outward*.371f+hub(.078f),{.055f,.046f,.119f},steel,a);
    }
}

void fitDisc(Mesh& m,Paint p,V center,float scale,bool carried) {
    const auto turn=[carried](V v)->V {
        return carried?V{(21*v.x-20*v.y)/29.f,(20*v.x+21*v.y)/29.f,v.z}:v;
    };
    const auto start=m.vertices.size();
    disc(m,p);
    for(auto i=start;i<m.vertices.size();++i) {
        auto& v=m.vertices[i];
        v.p=center+turn(v.p)*scale;
        v.n=turn(v.n);
    }
}

void legs(Mesh& m,Paint p,const Pose& pose) {
    const bool heavy=pose.heavy;
    const float bulk=heavy?1.2f:1.f;
    for(float s:sides) {
        const bool planted=pose.low&&(heavy?s>0:s<0);
        const float foot=-s*pose.gait;
        const float lift=std::max(0.f,-foot)*.061f;
        const float x=pose.low?(planted?-.333f:.339f):
                      foot!=0.f?foot*.247f-.045f:-.028f-s*.092f;
        const float z=s*(pose.low?.192f:heavy?.176f:.149f);
        const V hip=pose.hip+V{0,.004f,s*.129f*bulk};
        const V knee=pose.low?(planted?V{.068f,heavy?.147f:.121f,z}:V{.345f,.462f,z})
                             :V{.05f+x*.478f+lift*1.43f,(heavy?.445f:.424f)+lift*.54f,z};
        const V ankle{x,.158f+lift,z};
        if(planted) {
            box(m,{x,.048f,z},{.161f,.096f,.181f*bulk},seal);
            bar(m,{x-.081f,.04f,z},{x-.142f,.284f,z},.197f*bulk,.07f,seal);
            bar(m,{x-.024f,.054f,z},{x-.076f,.241f,z},.178f*bulk,.147f,graphite);
        } else {
            bevel(m,{x+.052f,.036f+lift,z},{.336f*bulk,.072f,.202f*bulk},.04f,seal);
            bevel(m,{x+.045f,.116f+lift,z},{.319f*bulk,.128f,.193f*bulk},.04f,graphite,.028f);
            box(m,{x+.132f,.121f+lift,z},{.142f,.108f,.209f*bulk},p.dark);
        }
        const V outer{0,0,s*.087f*bulk};
        bar(m,hip,knee,.179f*bulk,.185f*bulk,suit);
        bar(m,hip+(knee-hip)*.135f+outer,hip+(knee-hip)*.789f+outer,
            .061f*bulk,.149f*bulk,heavy?p.team:p.dark);
        bar(m,ankle,knee,.146f*bulk,.153f*bulk,seal);
        const V guard=planted?V{0,-.041f,0}:V{.062f,0,0};
        bar(m,ankle+(knee-ankle)*.061f+guard,ankle+(knee-ankle)*.841f+guard,
            .167f*bulk,.114f*bulk,heavy?p.team:steel);
        rod(m,knee-outer*1.04f,knee+outer*1.04f,.095f*bulk,graphite,8);
        bevel(m,knee+V{.068f,0,0},{.133f,.17f*bulk,.183f*bulk},.035f,
              heavy?p.dark:p.team,.027f);
        if(heavy) {
            // Mechanical load paths on the outside of the knee and shin.
            const V link=outer*1.16f;
            bar(m,ankle+link,knee+link,.047f,.063f,silver);
            bar(m,hip+(knee-hip)*.22f+link,knee+(hip-knee)*.306f+link,.061f,.071f,steel);
            rod(m,knee+outer*.91f,knee+outer*1.47f,.079f,silver,8);
            rod(m,knee+outer*1.41f,knee+outer*1.61f,.044f,arcBlue,8);
            box(m,knee+V{.132f,.018f,0},{.033f,.046f,.147f},cyan);
        }
    }
}

void waist(Mesh& m,Paint p,const Pose& pose) {
    const float bulk=pose.heavy?1.16f:1.f;
    bevel(m,pose.hip,{.339f*bulk,.209f,.395f*bulk},.057f,suit,.036f);
    bar(m,pose.hip,pose.at(-.017f,1.144f,0),.346f*bulk,.286f*bulk,seal);
    const V belt=pose.hip+V{0,.082f,0};
    bevel(m,belt,{.379f*bulk,.099f,.443f*bulk},.062f,graphite);
    box(m,belt+V{.183f*bulk,0,0},{.051f,.086f,.153f},pose.heavy?silver:p.trim);
    for(float s:sides) {
        const V pouch=belt+V{-.044f,-.041f,s*.222f*bulk};
        bevel(m,pouch,{.178f,.145f,.105f},.019f,p.dark,.019f);
        box(m,pouch+V{0,.023f,.05f*s},{.138f,.045f,.029f},steel);
    }
}

void jointedArm(Mesh& m,Paint p,V shoulder,V elbow,V hand,float s,bool heavy) {
    const float bulk=heavy?1.198f:1.f;
    bar(m,shoulder,elbow,.146f*bulk,.157f*bulk,suit);
    rod(m,elbow-V{0,0,.076f*bulk},elbow+V{0,0,.076f*bulk},.078f*bulk,graphite,8);
    bar(m,elbow,hand,.109f*bulk,.111f*bulk,steel);
    const V forearm=hand-elbow;
    bar(m,elbow+forearm*.154f,elbow+forearm*.79f,.143f*bulk,.149f*bulk,p.team);
    bar(m,elbow+forearm*.642f,elbow+forearm*.751f,.153f*bulk,.162f*bulk,heavy?cyan:pearl);
    bevel(m,hand,{.157f*bulk,.142f*bulk,.137f*bulk},.031f,seal,.027f);
    box(m,hand+V{.024f,.017f,-s*.055f*bulk},{.106f,.083f,.066f},graphite);
    if(heavy) {
        bevel(m,shoulder,{.357f,.304f,.291f},.069f,p.dark,.053f);
        bevel(m,shoulder+V{-.027f,.105f,s*.019f},{.391f,.224f,.35f},.081f,p.team,.053f);
        box(m,shoulder+V{-.047f,.214f,s*.012f},{.218f,.035f,.087f},pearl);
        box(m,shoulder+V{0,.09f,s*.192f},{.184f,.061f,.029f},cyan);
        rod(m,elbow+V{0,0,s*.079f},elbow+V{0,0,s*.105f},.063f,silver,8);
    } else {
        bevel(m,shoulder,{.25f,.233f,.226f},.047f,p.team,.043f);
        box(m,shoulder+V{.004f,.116f,0},{.073f,.018f,.117f},p.trim);
        box(m,shoulder+V{0,-.005f,s*.106f},{.129f,.052f,.036f},pearl);
    }
}

void sapperSuit(Mesh& m,Paint p,const Pose& a) {
    bevel(m,a.at(-.024f,1.057f,0),{.358f,.385f,.435f},.067f,p.dark,.051f);
    bevel(m,a.at(.031f,1.141f,0),{.338f,.239f,.464f},.073f,p.team,.051f);
    bevel(m,a.at(-.008f,1.269f,0),{.298f,.133f,.346f},.066f,suit,.025f);
    for(float s:sides) {
        bar(m,a.at(.146f,1.234f,s*.166f),a.at(.17f,.94f,s*.121f),.058f,.075f,graphite);
        box(m,a.at(.183f,1.176f,.13f*s),{.055f,.048f,.079f},p.trim);
        box(m,a.at(.154f,.955f,s*.051f),{.09f,.128f,.088f},steel);
    }
    // The empty cradle stays on the back while the disc is being laid.
    bevel(m,a.at(-.206f,1.083f,0),{.158f,.393f,.318f},.039f,graphite,.032f);
    bar(m,a.at(-.174f,1.278f,0),a.at(-.368f,.974f,0),.294f,.158f,p.dark);
    box(m,a.at(-.31f,1.067f,0),{.097f,.139f,.329f},steel);
    if(a.low) {
        fitDisc(m,p,{.625f,0,-.242f},.784f,false);
    } else {
        fitDisc(m,p,a.at(-.375f,1.168f,0),.784f,true);
    }
}

void sapperHelmet(Mesh& m,Paint p,const Pose& a) {
    const auto first=m.vertices.size();
    const V offset=a.low?V{.077f,-.036f,0}:V{};
    auto at=[&](float x,float y,float z)->V{return a.at(x,y,z)+offset;};
    // The wide visor, raised brim and gold lamp form a single brow at distance.
    bevel(m,at(.016f,1.427f,0),{.407f,.27f,.403f},.087f,suit,.044f);
    bevel(m,at(.013f,1.579f,0),{.445f,.257f,.45f},.092f,p.team,.068f);
    bevel(m,at(.069f,1.551f,0),{.528f,.069f,.489f},.082f,p.dark,.016f);
    bevel(m,at(.192f,1.471f,0),{.149f,.134f,.393f},.047f,seal,.018f);
    bevel(m,at(.26f,1.48f,0),{.058f,.079f,.352f},.019f,honey,.006f);
    box(m,at(.29f,1.496f,-.06f),{.016f,.025f,.161f},amber);
    bevel(m,at(.205f,1.359f,0),{.122f,.107f,.229f},.031f,steel,.019f);
    for(float s:sides) {
        box(m,at(.268f,1.361f,s*.041f),{.019f,.048f,.038f},seal);
        rod(m,at(-.043f,1.463f,s*.179f),at(-.043f,1.463f,s*.231f),.093f,p.dark,8);
        rod(m,at(-.043f,1.463f,s*.223f),at(-.043f,1.463f,s*.249f),.06f,pearl,8);
    }
    box(m,at(.009f,1.705f,0),{.24f,.024f,.119f},p.trim);
    rod(m,at(.167f,1.624f,0),at(.253f,1.624f,0),.08f,graphite,8);
    rod(m,at(.245f,1.624f,0),at(.276f,1.624f,0),.055f,pearl,8);
    if(a.low) {
        // Follow the placing hand with the helmet and sight as a rigid unit.
        const V pivot=at(0,1.351f,0);
        const auto lookDown=[](V v)->V {
            const float x=(15*v.x+8*v.y)/17.f;
            return {(60*x+11*v.z)/61.f,(15*v.y-8*v.x)/17.f,(60*v.z-11*x)/61.f};
        };
        for(auto i=first;i<m.vertices.size();++i) {
            auto& v=m.vertices[i];
            v.p=pivot+lookDown(v.p-pivot);
            v.n=lookDown(v.n);
        }
    }
}

void sapperGun(Mesh& m,Paint p,const Pose& a) {
    // A short machine gun hangs to the right during the placement pose. Its
    // grip and fore-end move with the weapon rather than with the gait phase.
    auto at=[&](float x)->V {
        return a.low ? V{x+.102f,.565f+(.792f-x)*.361f,.364f}:a.at(x,1.114f,.156f);
    };
    const V grip=at(.229f)-V{0,.113f,0};
    const V support=a.low?V{.623f,.197f,-.241f}:at(.462f)-V{0,.096f,.052f};
    jointedArm(m,p,a.at(.005f,1.166f,.262f),a.at(.017f,.883f,.319f),grip,1,false);
    jointedArm(m,p,a.at(.005f,1.166f,-.262f),
               a.low?V{.397f,.503f,-.347f}:a.at(.235f,.919f,-.183f),support,-1,false);

    bar(m,at(.032f),at(.255f),.1f,.121f,suit);
    bar(m,grip-V{.019f,.046f,0},at(.25f),.083f,.077f,seal);
    bar(m,at(.184f),at(.541f),.145f,.161f,graphite);
    bar(m,at(.341f),at(.576f),.155f,.124f,p.dark);
    bar(m,at(.448f),at(.503f),.166f,.137f,pearl);
    bar(m,at(.239f)+V{0,.084f,0},at(.363f)+V{0,.084f,0},.066f,.048f,seal);
    box(m,at(.333f)+V{0,-.102f,.084f},{.147f,.167f,.144f},graphite);
    box(m,at(.333f)+V{0,-.102f,.158f},{.079f,.121f,.031f},p.trim);
    rod(m,at(.542f),at(.744f),.045f,seal,8);
    rod(m,at(.573f),at(.655f),.061f,steel,8);
    rod(m,at(.695f),at(.781f),.067f,graphite,8);
    rod(m,at(.75f),at(.785f),.071f,ochre,8);
    rod(m,at(.777f),at(.792f),.042f,seal,8);
}

// A bright core over a saturated blue sheath reads as an arc in the native
// flat-colour renderer. Each link overlaps its neighbours at a bent joint.
void arcLink(Mesh& m,V a,V b,float width) {
    const V d=(b-a)*.091f;
    rod(m,a-d,b+d,width,cyan,6);
    const V glow{0,width*.68f,0};
    rod(m,a-d*.753f+glow,b+d*.753f+glow,width*.59f,ice,5);
}

void inductionPack(Mesh& m,Paint p,const Pose& a) {
    bevel(m,a.at(-.281f,1.198f,0),{.236f,.544f,.585f},.056f,p.dark,.054f);
    bevel(m,a.at(-.371f,1.192f,0),{.151f,.446f,.347f},.041f,p.team,.038f);
    for(float y:{1.077f,1.187f,1.297f})
        box(m,a.at(-.445f,y,0),{.036f,.051f,.208f},cyan);
    for(float s:sides) {
        auto post=[&](float y)->V{return a.at(-.318f,y,.325f*s);};
        cone(m,post(1.055f),post(1.309f),.093f,.144f,graphite,10);
        rod(m,post(1.263f),post(1.41f),.13f,p.team,10);
        rod(m,post(1.391f),post(1.769f),.09f,cyan,10);
        for(float y:{1.394f,1.503f,1.612f}) {
            rod(m,post(y),post(y+.061f),.137f,p.dark,10);
            rod(m,post(y+.041f),post(y+.077f),.14f,ice,10);
        }
        cone(m,post(1.729f),post(1.789f),.142f,.103f,steel,10);
        rod(m,post(1.775f),post(1.836f),.079f,ice,10);
    }
    const std::array<V,5> chain{{
        a.at(-.318f,1.807f,-.325f),a.at(-.363f,1.879f,-.125f),
        a.at(-.322f,1.815f,-.023f),a.at(-.367f,1.888f,.122f),
        a.at(-.318f,1.807f,.325f)
    }};
    for(int i=1;i<5;++i)arcLink(m,chain[i-1],chain[i],.019f);
}

void wardenSuit(Mesh& m,Paint p,const Pose& a) {
    bevel(m,a.at(-.022f,1.111f,0),{.457f,.454f,.573f},.083f,p.dark,.067f);
    bevel(m,a.at(.045f,1.179f,0),{.419f,.347f,.603f},.099f,p.team,.076f);
    bevel(m,a.at(0,1.334f,0),{.443f,.137f,.512f},.079f,graphite,.036f);
    for(float s:sides) {
        bar(m,a.at(.222f,1.269f,s*.191f),a.at(.252f,1.171f,0),.072f,.056f,pearl);
        bar(m,a.at(.145f,.89f,s*.172f),a.at(.19f,1.073f,s*.222f),.088f,.077f,steel);
        box(m,a.at(.192f,.975f,s*.137f),{.119f,.141f,.14f},suit);
        box(m,a.at(.242f,.979f,s*.137f),{.037f,.056f,.079f},cyan);
    }
    rod(m,a.at(.239f,1.188f,0),a.at(.292f,1.188f,0),.084f,seal,8);
    rod(m,a.at(.284f,1.188f,0),a.at(.311f,1.188f,0),.061f,ice,8);
    inductionPack(m,p,a);
}

void wardenHelmet(Mesh& m,Paint p,const Pose& a) {
    // Faceted hood, split faceplate and a pair of swept luminous eye slits.
    bevel(m,a.at(.031f,1.567f,0),{.489f,.363f,.475f},.098f,seal,.046f);
    bevel(m,a.at(-.001f,1.717f,0),{.488f,.267f,.501f},.105f,p.team,.077f);
    bevel(m,a.at(.121f,1.694f,0),{.348f,.09f,.479f},.081f,p.dark,.025f);
    bevel(m,a.at(.251f,1.511f,0),{.161f,.219f,.245f},.045f,p.dark,.047f);
    for(float s:sides) {
        const V eye=a.at(.275f,1.594f,s*.041f);
        bar(m,eye,a.at(.24f,1.638f,s*.198f),.059f,.062f,cyan);
        bar(m,eye+V{.024f,.004f,0},a.at(.268f,1.641f,s*.183f),.031f,.028f,ice);
        rod(m,a.at(-.053f,1.577f,s*.211f),a.at(-.053f,1.577f,s*.278f),.113f,graphite,8);
        rod(m,a.at(-.053f,1.577f,s*.27f),a.at(-.053f,1.577f,s*.298f),.072f,p.light,8);
        bar(m,a.at(.179f,1.537f,s*.188f),a.at(.246f,1.43f,s*.148f),.092f,.099f,steel);
        box(m,a.at(.006f,1.85f,.094f*s),{.259f,.024f,.054f},pearl);
    }
    for(float x:{-.044f,.05f})box(m,a.at(x,1.851f,0),{.05f,.027f,.067f},cyan);
    for(int i=-1;i<=1;++i)
        box(m,a.at(.332f,1.489f,.043f*i),{.026f,.094f,.019f},steel);
}

void magneticGun(Mesh& m,Paint p,const Pose& a) {
    auto at=[&](float x)->V{return a.at(x,a.low?1.246f:1.182f,.183f);};
    const V grip=at(.304f)-V{0,.144f,-.037f},hand=at(.603f)-V{0,.119f,.066f};
    jointedArm(m,p,a.at(.014f,1.234f,.331f),a.at(.065f,.944f,.412f),grip,1,true);
    jointedArm(m,p,a.at(.014f,1.234f,-.331f),a.at(.312f,.998f,-.23f),hand,-1,true);

    // A short conduit loops from the pack, below the trigger elbow, to the stock.
    const V lead=a.at(-.174f,.87f,.412f),bend=a.at(.21f,.901f,.419f);
    rod(m,a.at(-.315f,1.092f,.325f),lead,.039f,arcBlue,7);
    rod(m,lead,bend,.04f,cyan,7);
    rod(m,bend,at(.389f)+V{0,0,.09f},.041f,p.dark,7);
    bar(m,at(.041f),at(.39f),.142f,.178f,graphite);
    bar(m,grip-V{0,.048f,0},at(.336f),.115f,.093f,seal);
    bevel(m,at(.45f),{.463f,.223f,.235f},.043f,p.dark,.042f);
    box(m,at(.463f)+V{0,0,.114f},{.254f,.112f,.044f},p.team);
    box(m,at(.459f)+V{0,0,.131f},{.167f,.051f,.026f},ice);
    bevel(m,at(.438f)+V{0,.122f,0},{.232f,.096f,.116f},.035f,graphite,.016f);
    box(m,at(.554f)+V{0,.134f,0},{.034f,.046f,.081f},cyan);

    rod(m,at(.642f),at(1.002f),.095f,ice,10);
    for(float x:{.673f,.779f,.885f}) {
        rod(m,at(x),at(x+.056f),.119f,steel,10);
        rod(m,at(x+.027f),at(x+.063f),.125f,arcBlue,10);
    }
    cone(m,at(.962f),at(1.022f),.137f,.112f,graphite,10);
    cone(m,at(1.018f),at(1.12f),.078f,.04f,a.low?ice:cyan,8);
    for(float s:sides) {
        const V base=at(.968f)+V{0,0,s*.095f},end=at(1.091f)+V{0,0,s*.134f};
        bar(m,base,end,.056f,.087f,p.team);
        box(m,end,{.048f,.067f,.067f},ice);
        if(a.low)arcLink(m,end,at(1.098f),.014f);
    }
}

} // namespace

Mesh fieldMine(int side) {
    Mesh m;
    m.vertices.reserve(1700);
    disc(m,paint(side));
    return m;
}

Mesh sapper(int side,int stride,bool kneel) {
    Mesh m;
    m.vertices.reserve(9650);
    const Paint p=paint(side);
    const Pose a=posture(false,stride,kneel);
    legs(m,p,a);
    waist(m,p,a);
    sapperSuit(m,p,a);
    sapperHelmet(m,p,a);
    sapperGun(m,p,a);
    return m;
}

Mesh warden(int side,int stride,bool kneel) {
    Mesh m;
    m.vertices.reserve(13700);
    const Paint p=paint(side);
    const Pose a=posture(true,stride,kneel);
    legs(m,p,a);
    waist(m,p,a);
    wardenSuit(m,p,a);
    wardenHelmet(m,p,a);
    magneticGun(m,p,a);
    return m;
}

} // namespace forge::art
