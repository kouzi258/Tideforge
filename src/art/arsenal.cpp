#include "mesh.hpp"

#include <array>
#include <cmath>

namespace forge::art {
namespace {

constexpr Color tyre=0x152431, graphite=0x233342, pad=0x374958, iron=0x4b6376;
constexpr Color alloy=0x869fab, chrome=0xc5d4d7, ivory=0xf4f2e3, glass=0x164f67;
constexpr Color lamp=0xffefae, brake=0xfb5930;
constexpr Color enamel=0xffb52e, ochre=0xbf6b19, mint=0x50f5b1, jade=0x116756;
constexpr std::array<float,2> sides{-1.f,1.f};

// Horizontal armoured sections. A displaced top section rakes the cab glass,
// turret shoulders and front glacis while keeping hard creases at the corners.
struct Course { float y,rear,front,half,cut; };
using Rim=std::array<V,8>;
Rim corners(Course q,float z) {
    const auto [y,a,b,h,d]=q;
    return {{{a,y,z-h+d},{a,y,z+h-d},{a+d,y,z+h},{b-d,y,z+h},
             {b,y,z+h-d},{b,y,z-h+d},{b-d,y,z-h},{a+d,y,z-h}}};
}

void plate(Mesh& m,Course lower,Course upper,Color face,Color lid,float z=0) {
    const auto a=corners(lower,z),b=corners(upper,z);
    for(int i=0;i<8;++i) {
        const int j=(i+1)%8;
        quad(m,a[i],a[j],b[j],b[i],face);
    }
    for(int i=1;i<7;++i) {
        tri(m,a[0],a[i+1],a[i],face);
        tri(m,b[0],b[i],b[i+1],lid);
    }
}

void radiator(Mesh& m,V center,float length,float width,int n) {
    box(m,center,{length,.046f,width},tyre);
    const float step=length/float(n);
    for(int i=0;i<n;++i)
        box(m,center+V{(i+.5f)*step-.5f*length,.031f,0},
            {step*.53f,.034f,.85f*width},alloy);
}

void light(Mesh& m,V center,float width) {
    box(m,center,{.108f,.159f,width},graphite);
    box(m,center+V{.054f,.004f,0},{.036f,.09f,.78f*width},lamp);
}

void bearing(Mesh& m,float y,float radius) {
    cone(m,{0,y-.031f,0},{0,y+.061f,0},radius,.896f*radius,graphite,16);
    rod(m,{0,y+.053f,0},{0,y+.113f,0},.836f*radius,alloy,16);
    rod(m,{0,y+.104f,0},{0,y+.164f,0},.741f*radius,tyre,16);
}

// Deep-section tyres with recessed coloured hubs and eight raised blocks.
void wheel(Mesh& m,float s,float x,float edge,float r,Color hub) {
    auto axle=[=](float offset)->V {return {x,r,s*(edge+offset)};};
    rod(m,axle(-.336f),axle(-.064f),r,tyre,12);
    cone(m,axle(-.075f),axle(0),r*.993f,r*.821f,pad,12);
    rod(m,axle(-.014f),axle(.012f),r*.674f,graphite,10);
    cone(m,axle(.007f),axle(.047f),r*.561f,r*.389f,hub,8);
    rod(m,axle(.039f),axle(.06f),r*.214f,chrome,6);
    for(int i=0;i<8;++i) {
        const float a=.39269908f+i*.78539816f;
        const V radial{std::cos(a),std::sin(a),0};
        const V half=V{-radial.y,radial.x,0}*(r*.162f);
        const V center=axle(-.187f)+radial*(r*.944f);
        bar(m,center-half,center+half,.238f,.116f*r,pad);
    }
}

// One independent three-wheel track pod. The two per side are joined by a
// recessed axle and a visible suspension link, leaving a gap in the tread.
void trackPod(Mesh& m,Paint p,float x,float s) {
    const float z=s*1.043f;
    const std::array<V,8> profile{{
        {-.721f,0,0},{.721f,0,0},{1.033f,.292f,0},{1.033f,.624f,0},
        {.856f,.859f,0},{-.856f,.859f,0},{-1.033f,.624f,0},{-1.033f,.292f,0}
    }};
    const V a{x,0,z-.322f},b{x,0,z+.322f};
    for(int i=0;i<8;++i) {
        const int j=(i+1)%8;
        quad(m,profile[i]+a,profile[j]+a,profile[j]+b,profile[i]+b,tyre);
        if(i>0&&i<7) {
            tri(m,profile[0]+a,profile[j]+a,profile[i]+a,graphite);
            tri(m,profile[0]+b,profile[i]+b,profile[j]+b,graphite);
        }
    }
    for(float d:sides) {
        for(int i=0;i<3;++i) {
            const V foot{x+d*(.755f+.11f*i),.03f+.103f*i,z};
            bar(m,foot,foot+V{d*.072f,.068f,0},.662f,.052f,pad);
        }
        for(float y:{.395f,.563f})
            box(m,{x+d*1.029f,y,z},{.069f,.087f,.637f},iron);
    }
    for(int i=-1;i<=1;++i) {
        auto axle=[=](float pos)->V {
            return {x+i*.621f,i==0?.344f:.418f,s*pos};
        };
        box(m,{x+i*.445f,.038f,z},{.166f,.073f,.686f},pad);
        rod(m,axle(1.342f),axle(1.389f),.298f,pad,10);
        rod(m,axle(1.384f),axle(1.416f),.232f,i==0?iron:p.dark,10);
        rod(m,axle(1.41f),axle(1.436f),.119f,i==0?graphite:alloy,8);
    }

    bevel(m,{x,.868f,z},{2.023f,.224f,.796f},.133f,iron,.048f);
    // Shoulder plates overhang the cleats. Nose and tail carry different marks.
    for(float d:sides) {
        const float px=x+d*.482f;
        bevel(m,{px,.984f,z},{.936f,.472f,.774f},.134f,p.team,.104f);
        box(m,{px,.949f,1.427f*s},{.531f,.087f,.046f},p.light);
        if(x>0) {
            box(m,{px-.087f,1.222f,z},{.207f,.035f,.529f},ivory);
            box(m,{px+.13f,1.221f,z},{.075f,.032f,.511f},p.light);
        } else {
            radiator(m,{px,1.219f,z},.574f,.402f,4);
        }
    }
}

} // namespace

Mesh siegeTank(int side) {
    Mesh m;
    m.vertices.reserve(12500);
    const Paint p=paint(side);
    bevel(m,{-.009f,.572f,0},{4.183f,.616f,1.627f},.205f,graphite,.092f);
    plate(m,{.718f,-2.108f,2.121f,.876f,.236f},
            {.983f,-2.164f,2.189f,1.02f,.214f},p.dark,p.dark);
    plate(m,{.956f,-2.159f,2.197f,.94f,.244f},
            {1.284f,-1.953f,1.578f,.822f,.18f},p.team,p.team);
    for(float s:sides) {
        for(float x:{-1.18f,1.18f}) trackPod(m,p,x,s);
        auto link=[=](float y,float z)->V{return {0,y,s*z};};
        rod(m,link(.719f,.722f),link(.719f,1.267f),.251f,iron,10);
        rod(m,link(.719f,1.251f),link(.719f,1.337f),.168f,p.trim,8);
        rod(m,link(.719f,1.325f),link(.719f,1.363f),.103f,graphite,8);
        bar(m,{-.441f,1.048f,s*.907f},{.441f,1.048f,s*.907f},.169f,.154f,chrome);
        // Angled ram below the upper glacis, with outer towing eyes.
        bar(m,{2.136f,.485f,0},{1.992f,.532f,s*.752f},.162f,.34f,iron);
        bevel(m,{2.135f,.667f,s*.518f},{.224f,.169f,.224f},.061f,p.trim,.031f);
        bar(m,{2.137f,.998f,s*.519f},{1.571f,1.286f,s*.481f},.149f,.038f,ivory);
        light(m,{2.134f,.951f,s*1.019f},.384f);
        box(m,{-2.138f,.963f,s*1.037f},{.082f,.112f,.337f},brake);
        radiator(m,{-1.583f,1.277f,s*.363f},.486f,.458f,5);
        rod(m,{-1.908f,.627f,s*.425f},{-2.19f,.627f,s*.425f},.17f,iron,8);
        rod(m,{-2.182f,.627f,s*.425f},{-2.249f,.627f,s*.425f},.128f,tyre,8);
    }
    bevel(m,{1.37f,1.296f,0},{.456f,.157f,.643f},.127f,p.dark,.047f);
    box(m,{1.594f,1.314f,0},{.054f,.069f,.373f},p.glass);
    bearing(m,1.275f,.84f);
    return m;
}

Mesh siegeHead(int side) {
    Mesh m;
    m.vertices.reserve(4300);
    const Paint p=paint(side);
    plate(m,{1.411f,-1.037f,.857f,.856f,.232f},
            {1.618f,-1.219f,.929f,.986f,.264f},p.dark,iron);
    plate(m,{1.612f,-1.215f,.92f,.973f,.258f},
            {2.219f,-.984f,.644f,.738f,.202f},p.team,p.team);
    for(float s:sides) {
        const float z=.419f*s;
        // Two tall cheeks wrapping the gun mantlets and a pair of side skirts.
        plate(m,{1.594f,-.187f,1.069f,.225f,.109f},
                {2.109f,-.017f,.891f,.171f,.085f},p.light,ivory,.762f*s);
        bevel(m,{-.664f,1.871f,.875f*s},{.717f,.335f,.277f},.093f,p.dark,.061f);
        box(m,{-.628f,1.857f,1.012f*s},{.423f,.128f,.038f},ivory);
        box(m,{-.628f,1.86f,1.032f*s},{.11f,.094f,.041f},p.trim);
        bevel(m,{.856f,1.978f,z},{.695f,.557f,.563f},.114f,p.dark,.078f);
        box(m,{.869f,2.253f,z},{.398f,.041f,.227f},ivory);
        // Local muzzle centres (3.56, 2.23, +/- .419).
        auto bore=[=](float x)->V{return {x,2.23f+(x-3.56f)*.087f,z};};
        cone(m,bore(1.162f),bore(1.549f),.226f,.175f,alloy,12);
        rod(m,bore(1.52f),bore(3.379f),.122f,graphite,10);
        rod(m,bore(1.63f),bore(2.047f),.168f,iron,10);
        rod(m,bore(1.681f),bore(1.789f),.175f,ivory,10);
        rod(m,bore(2.756f),bore(2.853f),.141f,p.trim,10);
        bar(m,bore(3.016f),bore(3.501f),.399f,.364f,iron);
        bar(m,bore(3.363f),bore(3.514f),.411f,.379f,p.dark);
        rod(m,bore(3.498f),bore(3.56f),.128f,tyre,10);
        for(float x:{3.109f,3.25f})
            box(m,bore(x)+V{0,0,.197f*s},{.079f,.219f,.044f},tyre);
        // Raised spine stripes are still legible above the overlapping barrels.
        bar(m,{-.372f,2.219f,.488f*s},{.378f,2.219f,.253f*s},.154f,.035f,ivory);
        box(m,{-.761f,2.221f,.479f*s},{.216f,.034f,.091f},p.trim);
    }
    // An asymmetric sight tower and hatch make the turret direction readable.
    rod(m,{-.563f,2.202f,.192f},{-.563f,2.326f,.192f},.264f,iron,12);
    cone(m,{-.563f,2.313f,.192f},{-.563f,2.387f,.192f},.239f,.202f,p.light,12);
    box(m,{-.56f,2.393f,.192f},{.098f,.041f,.234f},ivory);
    bevel(m,{-.491f,2.338f,-.308f},{.578f,.288f,.448f},.086f,p.dark,.057f);
    box(m,{-.203f,2.373f,-.308f},{.059f,.104f,.302f},p.glass);
    bevel(m,{-.558f,2.502f,-.306f},{.293f,.123f,.374f},.051f,iron,.028f);
    box(m,{-.556f,2.57f,-.306f},{.155f,.048f,.211f},p.trim);
    radiator(m,{.108f,2.222f,0},.403f,.246f,4);
    return m;
}

Mesh barrageTruck(int side) {
    Mesh m;
    m.vertices.reserve(11400);
    const Paint p=paint(side);
    bevel(m,{-.031f,.5f,0},{3.741f,.475f,1.521f},.16f,graphite,.087f);
    bevel(m,{-.044f,.793f,0},{3.714f,.202f,1.921f},.113f,p.dark,.048f);
    for(float s:sides) {
        for(float x:{-1.408f,-.536f,.452f,1.324f})
            wheel(m,s,x,1.04f,.374f,p.team);
        for(float x:{-.972f,.888f})
            bevel(m,{x,.809f,s*.859f},{1.781f,.178f,.421f},.085f,p.team,.049f);
        // Retracted hydraulic feet over the two wheel pairs.
        for(float x:{-1.808f,-.032f}) {
            box(m,{x,.681f,.974f*s},{.169f,.444f,.176f},iron);
            box(m,{x,.542f,.981f*s},{.237f,.114f,.183f},p.trim);
        }
        box(m,{-1.89f,.748f,.719f*s},{.063f,.117f,.215f},brake);
        light(m,{1.874f,.791f,.661f*s},.348f);
    }
    // The low armoured cab leaves the whole sky clear for the traversing rack.
    plate(m,{.695f,.839f,1.869f,.908f,.172f},
            {.913f,.827f,1.917f,.955f,.182f},p.team,p.team);
    plate(m,{.904f,.921f,1.865f,.901f,.138f},
            {1.113f,.956f,1.562f,.806f,.112f},glass,graphite);
    bevel(m,{1.264f,1.128f,0},{.728f,.12f,1.798f},.104f,ivory,.032f);
    bevel(m,{1.27f,1.194f,0},{.527f,.058f,1.561f},.082f,p.team,.018f);
    for(float s:sides) {
        box(m,{1.282f,1.219f,.563f*s},{.308f,.043f,.127f},ivory);
        bar(m,{1.825f,.905f,.799f*s},{1.538f,1.119f,.708f*s},.075f,.061f,p.dark);
        box(m,{1.131f,1.025f,.852f*s},{.078f,.219f,.072f},p.dark);
    }
    bar(m,{1.879f,.907f,0},{1.557f,1.118f,0},.082f,.049f,alloy);
    bevel(m,{1.849f,.556f,0},{.202f,.181f,1.731f},.099f,iron,.039f);
    box(m,{1.914f,.786f,0},{.043f,.173f,.725f},tyre);
    for(int i=-2;i<=2;++i)
        box(m,{1.937f,.785f,.136f*i},{.026f,.127f,.061f},alloy);

    bevel(m,{-.446f,.946f,0},{2.606f,.182f,1.586f},.172f,p.team,.052f);
    for(float s:sides) {
        radiator(m,{-1.358f,1.031f,s*.409f},.501f,.414f,5);
        box(m,{-.522f,1.039f,.674f*s},{.676f,.039f,.086f},ivory);
    }
    bevel(m,{-1.861f,.467f,0},{.178f,.213f,1.479f},.068f,iron,.035f);
    bearing(m,1.032f,.596f);
    return m;
}

Mesh barrageHead(int side) {
    Mesh m;
    m.vertices.reserve(8100);
    const Paint p=paint(side);
    rod(m,{0,1.184f,0},{0,1.285f,0},.533f,iron,16);
    bevel(m,{0,1.317f,0},{1.272f,.122f,1.469f},.175f,p.dark,.038f);
    rod(m,{0,1.542f,-.913f},{0,1.542f,.913f},.193f,graphite,12);

    // The orthogonal basis gives all twelve launch cups the same elevation.
    // At the lip x=1.0752-.28*h, y=2.2736+.96*h, h=+/- .158.
    auto at=[](float t,float h,float z)->V {
        return {.96f*t-.28f*h,1.96f+.28f*t+.96f*h,z};
    };
    for(float s:sides) {
        plate(m,{1.321f,-.579f,.574f,.149f,.073f},
                {1.707f,-.186f,.362f,.121f,.069f},p.team,p.dark,.666f*s);
        rod(m,{0,1.536f,.862f*s},{0,1.536f,.979f*s},.155f,alloy,10);
        rod(m,{0,1.536f,.967f*s},{0,1.536f,.999f*s},.096f,p.trim,8);
        const V ram{.376f,1.357f,s*.439f},joint=at(.883f,-.333f,s*.439f);
        rod(m,ram,ram+(joint-ram)*.67f,.076f,graphite,8);
        rod(m,ram+(joint-ram)*.62f,joint,.047f,chrome,8);

        const float z=s*.502f;
        bar(m,at(-1.011f,0,z),at(.942f,0,z),.927f,.672f,p.team);
        bar(m,at(-1.041f,0,z),at(-.884f,0,z),.948f,.695f,iron);
        bar(m,at(-.744f,0,z),at(-.616f,0,z),.953f,.697f,ivory);
        bar(m,at(.551f,0,z),at(.685f,0,z),.953f,.697f,ivory);
        bar(m,at(.812f,0,z),at(1.01f,0,z),.969f,.719f,p.dark);
        bar(m,at(-.529f,0,.964f*s),at(.469f,0,.964f*s),.037f,.326f,p.light);
        for(int i=-1;i<=1;++i)
            bar(m,at(-.102f+.286f*i,0,.985f*s),at(.042f+.286f*i,0,.985f*s),.031f,.186f,iron);
        for(int col=-1;col<=1;++col) {
            const float tube=(.502f+.309f*col)*s;
            // A rib along the top of each tube bank indicates forward direction.
            bar(m,at(-.502f,.341f,tube),at(.403f,.341f,tube),.159f,.041f,p.light);
            bar(m,at(.222f,.364f,tube),at(.421f,.364f,tube),.137f,.025f,ivory);
            for(float h:{-.158f,.158f}) {
                rod(m,at(-1.039f,h,tube),at(-1.058f,h,tube),.108f,tyre,8);
                rod(m,at(.987f,h,tube),at(1.045f,h,tube),.144f,alloy,8);
                rod(m,at(1.036f,h,tube),at(1.073f,h,tube),.116f,tyre,8);
                cone(m,at(1.064f,h,tube),at(1.12f,h,tube),.072f,.039f,p.trim,8);
            }
        }
    }
    // The central backbone holds the paired rectangular pods together.
    bar(m,at(-.764f,-.143f,0),at(.867f,-.143f,0),.236f,.381f,graphite);
    return m;
}

Mesh mechanic(int side) {
    Mesh m;
    m.vertices.reserve(9750);
    const Paint p=paint(side);
    bevel(m,{-.026f,.443f,0},{2.957f,.423f,1.411f},.16f,graphite,.053f);
    bevel(m,{-.036f,.704f,0},{2.988f,.184f,1.73f},.118f,p.dark,.052f);
    for(float s:sides) {
        for(float x:{-1.023f,-.073f,.988f}) wheel(m,s,x,.94f,.329f,p.team);
        bevel(m,{-.041f,.721f,.779f*s},{2.779f,.168f,.388f},.094f,ivory,.039f);
        // Service lockers with mint latches, ahead of the rear recovery winch.
        for(float x:{-1.061f,-.48f,.101f}) {
            bevel(m,{x,.884f,.741f*s},{.549f,.246f,.421f},.056f,p.team,.039f);
            box(m,{x,.891f,.949f*s},{.31f,.086f,.049f},graphite);
            box(m,{x,.889f,.977f*s},{.17f,.054f,.033f},mint);
            box(m,{x,1.003f,.737f*s},{.256f,.057f,.096f},p.dark);
            box(m,{x,1.032f,.737f*s},{.178f,.033f,.067f},enamel);
        }
        box(m,{-1.36f,.578f,s*.761f},{.139f,.093f,.227f},brake);
        light(m,{1.474f,.631f,s*.528f},.259f);
    }
    plate(m,{.664f,.422f,1.476f,.793f,.154f},
            {.811f,.451f,1.539f,.864f,.127f},p.team,p.team);
    plate(m,{.804f,.551f,1.49f,.756f,.142f},
            {1.048f,.658f,1.204f,.67f,.105f},glass,graphite);
    bevel(m,{.932f,1.064f,0},{.709f,.092f,1.515f},.107f,ivory,.026f);
    for(float s:sides) {
        bar(m,{1.404f,.794f,.702f*s},{1.149f,1.061f,.594f*s},.074f,.058f,p.dark);
        box(m,{.938f,1.111f,.546f*s},{.497f,.035f,.177f},jade);
        box(m,{.941f,1.127f,.546f*s},{.376f,.028f,.115f},mint);
    }
    bar(m,{1.493f,.812f,0},{1.205f,1.059f,0},.068f,.056f,alloy);
    bevel(m,{1.498f,.427f,0},{.2f,.188f,1.425f},.069f,iron,.042f);
    box(m,{1.536f,.719f,0},{.068f,.14f,.666f},enamel);

    bevel(m,{-.568f,.866f,0},{1.743f,.227f,1.203f},.142f,p.team,.046f);
    radiator(m,{-1.02f,.982f,0},.442f,.831f,5);
    box(m,{-1.469f,.657f,0},{.228f,.337f,1.217f},graphite);
    rod(m,{-1.456f,.694f,-.519f},{-1.456f,.694f,.519f},.144f,chrome,10);
    for(float s:sides)
        rod(m,{-1.445f,.704f,.361f*s},{-1.445f,.704f,.459f*s},.151f,enamel,10);
    bearing(m,.977f,.515f);
    return m;
}

Mesh mechanicHead(int side) {
    Mesh m;
    m.vertices.reserve(3650);
    const Paint p=paint(side);
    // A low turntable, rear counterweight and an open twin-girder boom.
    rod(m,{0,1.127f,0},{0,1.198f,0},.398f,iron,12);
    bevel(m,{-.119f,1.279f,0},{1.171f,.204f,1.018f},.154f,p.dark,.047f);
    bevel(m,{-.622f,1.419f,0},{.411f,.367f,.811f},.098f,p.team,.061f);
    box(m,{-.822f,1.472f,0},{.051f,.118f,.544f},ivory);
    box(m,{-.628f,1.604f,0},{.187f,.029f,.437f},mint);
    const V shoulder{-.276f,1.416f,0},elbow{.186f,2.009f,0},wrist{1.106f,1.658f,0};
    for(float s:sides) {
        const V z{0,0,.211f*s};
        bar(m,shoulder+z,elbow+z,.176f,.219f,enamel);
        const V accent=z+V{0,0,s*.092f},inset=(elbow-shoulder)*.122f;
        bar(m,shoulder+accent+inset,elbow+accent-inset,.048f,.083f,ivory);
        const V foot{.281f,1.369f,.308f*s},head=elbow+V{0,-.053f,.248f*s};
        rod(m,foot,foot+(head-foot)*.614f,.074f,graphite,8);
        rod(m,foot+(head-foot)*.559f,head,.046f,chrome,8);
        rod(m,foot-V{0,0,.091f*s},foot+V{0,0,.104f*s},.101f,ochre,8);
        box(m,{-.434f,1.414f,.412f*s},{.213f,.096f,.098f},mint);
    }
    // Oversized pins and exposed pistons distinguish the arm from a gun barrel.
    for(V joint:{shoulder,elbow}) {
        rod(m,joint-V{0,0,.34f},joint+V{0,0,.34f},.141f,iron,12);
        for(float s:sides) {
            rod(m,joint+V{0,0,.334f*s},joint+V{0,0,.359f*s},.109f,enamel,10);
            rod(m,joint+V{0,0,.352f*s},joint+V{0,0,.374f*s},.068f,chrome,6);
        }
    }
    const V reach=wrist-elbow;
    bar(m,elbow,elbow+reach*.756f,.337f,.214f,enamel);
    bar(m,elbow+reach*.27f,elbow+reach*.479f,.361f,.231f,ivory);
    bar(m,elbow+reach*.651f,elbow+reach*.781f,.378f,.253f,ochre);
    bar(m,elbow+reach*.761f,wrist,.218f,.146f,chrome);

    // Open repair jaws show a mint induction head down the centre.
    rod(m,wrist-V{0,0,.195f},wrist+V{0,0,.195f},.153f,iron,10);
    for(float s:sides) {
        rod(m,wrist+V{0,0,.187f*s},wrist+V{0,0,.226f*s},.096f,mint,8);
        const V root=wrist+V{0,0,.079f*s},knuckle{1.322f,1.611f,.327f*s};
        const V padEnd{1.522f,1.581f,.298f*s};
        bar(m,root,knuckle,.143f,.142f,enamel);
        bar(m,knuckle+V{-.048f,0,0},padEnd,.134f,.139f,ivory);
        bar(m,padEnd-V{.039f,0,0},{1.559f,1.563f,.164f*s},.092f,.159f,jade);
        box(m,{1.553f,1.563f,.16f*s},{.089f,.133f,.074f},mint);
    }
    cone(m,{1.208f,1.64f,0},{1.37f,1.611f,0},.119f,.073f,jade,8);
    rod(m,{1.353f,1.614f,0},{1.479f,1.583f,0},.069f,mint,8);
    return m;
}

} // namespace forge::art
