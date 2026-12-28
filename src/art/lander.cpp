#include "mesh.hpp"

#include <array>

namespace forge::art {
namespace {

constexpr Color rubber=0x142433, coal=0x223342, iron=0x415568;
constexpr Color alloy=0x8299a9, zinc=0xb3c5ce, pearl=0xf1f1e0;
constexpr Color window=0x16495c, headlamp=0xffeba4, stop=0xff632e, go=0x48eeb8;
constexpr std::array<float,2> sides{-1.f,1.f};

// Hard chines and blunt, flared bows keep the ramp protected between the floats.
// With the standard ship placement at -.62, the sea crosses the belt at y=.28.
void pontoon(Mesh& m,Paint p,float s) {
    const float z=.978f*s;
    using Ring=std::array<V,12>;
    auto section=[z](float y,float half,float aft,float bow) {
        const float a=-2.548f+aft,b=2.7f-bow;
        Ring r{};
        constexpr float t[]={0,.052f,.222f,.736f,.925f,1};
        constexpr float width[]={.711f,.94f,1,1,.808f,.292f};
        for(int i=0;i<6;++i) {
            const float x=a+(b-a)*t[i];
            r[i]={x,y,z+half*width[i]};
            r[11-i]={x,y,z-half*width[i]};
        }
        return r;
    };
    Ring last=section(0,.19f,.188f,.531f);
    for(int i=0;i<12;++i) tri(m,{0,0,z},last[(i+1)%12],last[i],coal);
    auto course=[&](const Ring& next,Color c) {
        for(int i=0;i<12;++i) {
            const int j=(i+1)%12;
            quad(m,last[i],last[j],next[j],next[i],c);
        }
        last=next;
    };
    course(section(.232f,.256f,.047f,.193f),coal);
    course(section(.379f,.287f,.021f,.074f),p.dark);
    course(section(.601f,.303f,0,0),p.team);
    course(section(.68f,.298f,.015f,.023f),pearl);
    course(section(.744f,.263f,.04f,.092f),alloy);
    for(int i=0;i<12;++i) tri(m,{0,.744f,z},last[i],last[(i+1)%12],iron);

    // Stern water jet, paired cooling louvers and rub rails.
    auto jet=[z](float x)->V{return {x,.389f,z};};
    cone(m,jet(-2.394f),jet(-2.621f),.19f,.228f,coal,10);
    rod(m,jet(-2.612f),jet(-2.667f),.229f,zinc,10);
    rod(m,jet(-2.657f),jet(-2.692f),.175f,rubber,10);
    rod(m,jet(-2.68f),jet(-2.7f),.059f,p.glass,8);
    bevel(m,{-1.965f,.817f,z},{.904f,.177f,.441f},.096f,p.team,.044f);
    box(m,{-1.957f,.902f,z},{.632f,.043f,.306f},rubber);
    for(int i=-2;i<=2;++i)
        box(m,{-1.957f+.124f*i,.928f,z},{.067f,.046f,.249f},alloy);
    for(float x:{-1.335f,-.336f,.663f,1.662f}) {
        const float flank=s*(x>1.5f?1.211f:1.231f);
        const float yaw=x>1.5f?s*.058f:0;
        bevel(m,{x,.505f,flank},{.792f,.276f,.105f},.05f,p.dark,.028f,yaw);
        box(m,{x,.501f,flank+s*.055f},{.512f,.102f,.028f},alloy,yaw);
    }

    // Three buoyancy cells separated by dark seams, each with a light inner lip.
    for(int i=-1;i<=1;++i) {
        const float x=.012f+.967f*i;
        bevel(m,{x,.818f,z},{.941f,.211f,.485f},.068f,p.team,.046f);
        box(m,{x,.924f,z-.138f*s},{.747f,.028f,.072f},p.light);
    }
    for(float x:{-.947f,1.011f}) {
        box(m,{x,.927f,z+.042f*s},{.261f,.026f,.139f},p.dark);
        box(m,{x,.944f,z+.042f*s},{.144f,.027f,.049f},zinc);
    }
    bevel(m,{1.878f,.813f,z},{.782f,.197f,.4f},.104f,p.team,.042f);
    for(float x:{1.729f,1.917f}) box(m,{x,.912f,z},{.104f,.033f,.322f},pearl);
    bevel(m,{2.315f,.768f,z},{.277f,.099f,.24f},.061f,coal,.019f);
    box(m,{2.349f,.817f,z},{.134f,.034f,.164f},headlamp);
}

// One closed chevron eliminates the notch and overlapping faces at the bend.
void chevron(Mesh& m,V origin,V axis,V normal,float width,Color color) {
    const V span{0,0,normal.y>0?width:-width};
    const V ring[]={axis*.34f,axis*.09f-span,axis*(-.08f)-span,
                    axis*.17f,axis*(-.08f)+span,axis*.09f+span};
    const V center=origin+axis*.255f;
    const V rise=normal*.031f;
    for(int i=0;i<6;++i) {
        const V a=origin+ring[i],b=origin+ring[(i+1)%6];
        tri(m,center+rise,a+rise,b+rise,color);
        tri(m,center,b,a,color);
        quad(m,a,b,b+rise,a+rise,color);
    }
}

void deck(Mesh& m,Paint p) {
    bevel(m,{-.215f,.438f,0},{4.407f,.269f,1.878f},.191f,p.dark,.042f);
    bevel(m,{.234f,.562f,0},{3.664f,.111f,1.551f},.095f,iron,.022f);
    // Ribbed tyre paths and three broad directional arrows remain visible at RTS zoom.
    for(float s:sides) {
        box(m,{.244f,.618f,s*.448f},{3.451f,.026f,.311f},coal);
        for(int i=0;i<13;++i)
            box(m,{-1.313f+i*.261f,.632f,s*.448f},{.099f,.018f,.286f},alloy);
        box(m,{.206f,.62f,s*.644f},{3.489f,.027f,.047f},p.trim);
    }
    for(float x:{-.835f,.049f,.933f})
        chevron(m,{x,.607f,0},{1,0,0},{0,1,0},.264f,p.trim);
    box(m,{1.737f,.619f,0},{.155f,.024f,.548f},pearl);
}

void bridge(Mesh& m,Paint p) {
    bevel(m,{-1.974f,.68f,0},{1.083f,.278f,1.629f},.155f,p.dark,.054f);
    bevel(m,{-1.987f,.984f,0},{.974f,.422f,1.409f},.142f,p.team,.061f);
    bevel(m,{-1.992f,1.272f,0},{.817f,.264f,1.286f},.126f,window);
    bevel(m,{-1.991f,1.446f,0},{.978f,.136f,1.483f},.151f,pearl,.041f);
    bevel(m,{-2.f,1.548f,0},{.806f,.111f,1.288f},.108f,p.team,.033f);
    for(float s:sides) {
        box(m,{-1.582f,1.288f,s*.213f},{.044f,.248f,.054f},coal);
        box(m,{-1.989f,1.269f,s*.645f},{.064f,.244f,.033f},alloy);
        box(m,{-1.849f,1.45f,s*.733f},{.247f,.071f,.047f},s>0?go:stop);
        box(m,{-2.476f,1.062f,s*.411f},{.032f,.096f,.227f},stop);
        box(m,{-1.919f,1.601f,s*.436f},{.437f,.036f,.103f},pearl);
    }
    // A compact navigation beacon above the wheelhouse, with no gun mount.
    bevel(m,{-2.08f,1.62f,0},{.404f,.131f,.481f},.068f,iron,.025f);
    cone(m,{-2.084f,1.678f,0},{-2.177f,1.961f,0},.109f,.066f,alloy,8);
    rod(m,{-2.164f,1.92f,0},{-2.164f,1.983f,0},.139f,coal,8);
    cone(m,{-2.164f,1.975f,0},{-2.164f,2.099f,0},.097f,.079f,p.trim,8);
    box(m,{-1.536f,.939f,0},{.101f,.21f,.811f},coal);
    for(int i=-2;i<=2;++i)
        box(m,{-1.486f,.942f,i*.134f},{.052f,.135f,.064f},alloy);
}

void bowRamp(Mesh& m,Paint p) {
    // Lower leaf is raised for transit. The short fold-back nose, pin and side
    // rams form a second hinge line, visible from both the cab and the beach.
    auto plate=[](float t,float z,float offset=0)->V {
        return {1.938f+.522f*t+.853f*offset,.639f+.853f*t-.522f*offset,z};
    };
    bar(m,plate(0,0),plate(.917f,0),1.436f,.14f,coal);
    bar(m,plate(.04f,0,.07f),plate(.863f,0,.07f),1.214f,.052f,p.team);
    for(float s:sides) {
        bar(m,plate(.014f,.66f*s),plate(.936f,.66f*s),.126f,.212f,p.team);
        bar(m,plate(.167f,.66f*s,.105f),plate(.73f,.66f*s,.105f),.091f,.031f,pearl);
        bar(m,plate(.074f,.379f*s,-.068f),plate(.848f,.379f*s,-.068f),.215f,.046f,alloy);
        bar(m,plate(.224f,.468f*s,.097f),plate(.699f,.468f*s,.097f),.101f,.048f,p.dark);
        rod(m,plate(0,.516f*s),plate(0,.86f*s),.135f,iron,10);
        rod(m,plate(0,.733f*s),plate(0,.793f*s),.145f,p.trim,10);
        const V base{1.298f,.905f,.774f*s},joint=plate(.735f,.774f*s);
        rod(m,base,base+(joint-base)*.579f,.072f,coal,8);
        rod(m,base+(joint-base)*.551f,joint,.045f,zinc,8);
        rod(m,plate(.735f,.624f*s),plate(.735f,.829f*s),.104f,iron,8);
        rod(m,plate(.735f,.816f*s),plate(.735f,.852f*s),.063f,p.trim,8);
    }
    chevron(m,plate(.345f,0,.086f),{.562f,.918f,0},{.853f,-.522f,0},.341f,pearl);
    rod(m,plate(.912f,-.74f),plate(.912f,.74f),.095f,alloy,10);
    const V fold=plate(.912f,0),lip=fold+V{-.277f,.166f,0};
    bar(m,fold,lip,1.411f,.113f,p.dark);
    for(int i=-3;i<=3;++i) {
        const V z{.025f,.046f,i*.191f};
        bar(m,fold+z,lip+z,.099f,.041f,p.trim);
    }
}

// The unarmed six-wheel carrier is appended last, preserving the entire empty
// vessel as a prefix for optional separation of payload and ship when editing.
void carrier(Mesh& m,Paint p) {
    bevel(m,{.277f,.962f,0},{2.182f,.332f,.881f},.159f,coal,.049f);
    for(float s:sides) {
        for(float x:{-.546f,.143f,1.066f}) {
            auto axle=[=](float z)->V{return {x,.87f,s*z};};
            rod(m,axle(.36f),axle(.564f),.243f,rubber,12);
            rod(m,axle(.552f),axle(.596f),.16f,alloy,10);
            rod(m,axle(.581f),axle(.618f),.104f,p.dark,8);
        }
        bevel(m,{.283f,1.148f,.482f*s},{2.271f,.133f,.271f},.065f,p.dark,.044f);
        for(float x:{-.222f,.614f})
            box(m,{x,1.178f,.601f*s},{.087f,.096f,.062f},p.trim);
    }
    bevel(m,{.262f,1.248f,0},{2.359f,.263f,1.117f},.192f,p.team,.092f);
    bevel(m,{-.17f,1.415f,0},{1.422f,.383f,1.048f},.125f,pearl,.083f);
    bevel(m,{-.169f,1.615f,0},{1.242f,.1f,.889f},.106f,alloy,.039f);
    for(float s:sides) {
        box(m,{-.164f,1.461f,s*.517f},{1.065f,.089f,.043f},window);
        for(float x:{-.443f,.077f}) box(m,{x,1.448f,s*.527f},{.083f,.156f,.055f},pearl);
        box(m,{-.883f,1.356f,s*.306f},{.055f,.082f,.151f},stop);
        box(m,{1.428f,1.256f,s*.268f},{.05f,.094f,.167f},headlamp);
    }
    // Wide driver's visor, two roof escape hatches and paired recovery stripes.
    bevel(m,{.802f,1.396f,0},{.779f,.302f,.93f},.129f,window,.079f);
    bevel(m,{.73f,1.559f,0},{.602f,.113f,.918f},.142f,p.team,.05f);
    bar(m,{1.187f,1.35f,0},{1.187f,1.468f,0},.053f,.05f,coal);
    for(float x:{-.469f,.092f}) {
        bevel(m,{x,1.673f,0},{.451f,.092f,.589f},.083f,p.dark,.028f);
        box(m,{x,1.72f,0},{.247f,.034f,.4f},p.team);
    }
    for(float s:sides) box(m,{.723f,1.615f,s*.117f},{.322f,.023f,.09f},pearl);
}

} // namespace

Mesh lander(int side,bool loaded) {
    Mesh m;
    m.vertices.reserve(loaded?16000:11600);
    const Paint p=paint(side);
    for(float s:sides) pontoon(m,p,s);
    deck(m,p);
    bridge(m,p);
    bowRamp(m,p);
    if(loaded) carrier(m,p);
    return m;
}

} // namespace forge::art
