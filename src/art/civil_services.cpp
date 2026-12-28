#include "mesh.hpp"
#include <array>

namespace forge::art {
namespace {
constexpr std::array<float,2> signs{-1.f,1.f};
constexpr Color tar=0x142432, graphite=0x293d4c, steel=0x506675, alloy=0x95afba;
constexpr Color porcelain=0xe9f0e6, ivory=0xfff2d0, lamp=0xffeb94;
constexpr Color seaGlass=0x225b69, aqua=0x57bcca, green=0x168978, mint=0x55ffcd;
constexpr Color safety=0xf7aa28, ochre=0xbb611a, rubber=0x10202d;

void column(Mesh& m,float x,float z,float bottom,float top,float r,Color color,int sides=10){
    rod(m,{x,bottom,z},{x,top,z},r,color,sides);
}

// The three service yards share curb lamps and painted corner guards. The
// centre of the +Z curb is left clear for the driveway or the ambulance ramp.
void apron(Mesh& m,Paint p,Color paving){
    bevel(m,{0,.075f,0},{4.94f,.15f,4.94f},.41f,graphite,.026f);
    bevel(m,{0,.177f,0},{4.84f,.126f,4.84f},.41f,paving,.034f);
    for(float s:signs){
        for(float t:signs){
            const float x=2.035f*s,z=1.957f*t;
            bevel(m,{x,.263f,z},{.48f,.178f,.512f},.106f,p.dark,.048f);
            box(m,{x,.344f,z},{.286f,.052f,.245f},p.light);
        }
        box(m,{s*1.463f,.252f,2.29f},{1.066f,.139f,.173f},tar);
        box(m,{s*1.463f,.304f,2.328f},{.714f,.093f,.146f},lamp);
        box(m,{s*2.338f,.245f,0},{.117f,.094f,2.97f},p.team);
    }
}

// A shipping container is a single structural frame with an inset roof,
// paired tension bands and lifting eyes. The origin is its lower centre.
void container(Mesh& m,V o,Color shell,Color strap){
    box(m,o+V{0,.46f,0},{2.64f,.88f,1.07f},graphite);
    bevel(m,o+V{0,.503f,0},{2.57f,.856f,1.128f},.081f,shell,.075f);
    for(float s:signs){
        for(float x:{-.48f,-.16f,.16f,.48f})
            box(m,o+V{x,.485f,.565f*s},{.108f,.585f,.052f},graphite);
        box(m,o+V{0,.077f,.533f*s},{2.67f,.136f,.135f},steel);
        box(m,o+V{0,.876f,.526f*s},{2.67f,.107f,.119f},strap);
        for(float x:{-.864f,.864f}){
            box(m,o+V{x,.476f,.557f*s},{.159f,.91f,.096f},strap);
            box(m,o+V{x,.323f,.615f*s},{.23f,.203f,.059f},tar);
            box(m,o+V{x,.337f,.652f*s},{.135f,.078f,.044f},alloy);
        }
        box(m,o+V{.864f*s,.933f,0},{.159f,.092f,1.171f},strap);
        for(float z:{-.39f,.39f})
            box(m,o+V{1.22f*s,.947f,z},{.19f,.11f,.216f},graphite);
    }
    box(m,o+V{0,.934f,0},{.785f,.047f,.515f},tar);
    box(m,o+V{0,.964f,0},{.51f,.044f,.172f},ivory);
}

void supplyYard(Mesh& m,Paint p){
    apron(m,p,0x756f5d);
    // A stepped stack leaves each lid visible from the command camera.
    container(m,{-.785f,.238f,-1.35f},p.dark,alloy);
    container(m,{-.785f,1.216f,-1.35f},p.team,ivory);
    container(m,{-.785f,.238f,.07f},0xc78338,0x4a403c);
    // Strapped provisions on the front pallet.
    bevel(m,{-1.12f,.323f,1.445f},{2.035f,.196f,1.058f},.091f,graphite,.025f);
    for(float x:{-1.56f,-.661f}){
        box(m,{x,.762f,1.45f},{.799f,.695f,.79f},0xd5af6b);
        box(m,{x,1.047f,1.45f},{.838f,.095f,.835f},0x805538);
        for(float s:signs)box(m,{x+.23f*s,.775f,1.45f},{.091f,.719f,.856f},0x634e3a);
        box(m,{x,1.125f,1.45f},{.267f,.041f,.362f},ivory);
    }
    for(float x:{1.038f,1.886f}){
        column(m,x,.156f,.23f,1.17f,.393f,p.team);
        for(float y:{.279f,1.015f})column(m,x,.156f,y,y+.102f,.413f,graphite);
        column(m,x,.156f,.623f,.761f,.4f,ivory);
        column(m,x,.156f,1.15f,1.23f,.357f,p.dark);
        column(m,x+.132f,.156f,1.221f,1.305f,.104f,safety,7);
    }
    // Ground chevrons mark the open loading lane.
    for(float z:{1.12f,1.71f})for(float s:signs)
        bar(m,{.875f,.257f,z},{.875f+s*.50f,.257f,z+.287f},.168f,.032f,lamp);

    // The beacon carries an inclined two-sided pennant, readable from above.
    constexpr float x=1.416f,z=-1.286f;
    bevel(m,{x,.566f,z},{1.369f,.668f,1.382f},.219f,p.dark,.106f);
    cone(m,{x,.849f,z},{x,2.418f,z},.545f,.281f,steel,8);
    for(float s:signs)for(float t:signs)
        bar(m,{x+.449f*s,.812f,z+.449f*t},{x+.184f*s,2.438f,z+.184f*t},.146f,.128f,p.team);
    column(m,x,z,2.267f,2.482f,.447f,tar,8);
    column(m,x,z,2.445f,3.196f,.187f,alloy,8);
    column(m,x,z,3.131f,3.327f,.419f,p.dark,8);
    column(m,x,z,3.284f,3.786f,.314f,lamp,8);
    column(m,x,z,3.417f,3.698f,.328f,safety,8);
    cone(m,{x,3.757f,z},{x,3.933f,z},.397f,.165f,p.team,8);
    const auto edge=[](float dx,float dy,float dz){
        return V{x-dx,3.146f-dy,z+.045f+.541f*dy+dz};
    };
    for(int i=0;i<3;i++){
        constexpr float dx[]={.06f,.294f,1.225f,1.996f};
        constexpr float dz[]={0,.016f,.273f,.096f};
        const int j=i+1;
        quad(m,edge(dx[i],0,dz[i]),edge(dx[j],0,dz[j]),edge(dx[j],.834f,dz[j]),edge(dx[i],.834f,dz[i]),
             !i?ivory:p.team);
    }
    for(float s:signs)
        bar(m,edge(.672f,.417f,.139f),edge(1.159f,.417f+s*.27f,.272f),.092f,.096f,ivory);
}

void hospital(Mesh& m,Paint p){
    apron(m,p,0x859598);
    // Low isolation wards flank an octagonal, glazed emergency department.
    for(float s:signs){
        const float x=1.823f*s;
        bevel(m,{x,.444f,-.197f},{.966f,.425f,2.96f},.206f,graphite,.053f);
        bevel(m,{x,1.024f,-.197f},{.901f,1.017f,2.896f},.228f,porcelain,.111f);
        bevel(m,{x,1.49f,-.197f},{.945f,.294f,2.979f},.216f,p.team,.049f);
        bevel(m,{x,1.794f,-.197f},{.906f,.385f,2.817f},.212f,porcelain,.134f);
        for(float dz:{-.908f,-.197f,.514f}){
            box(m,{2.269f*s,1.101f,dz},{.069f,.452f,.552f},seaGlass);
            box(m,{2.302f*s,1.248f,dz},{.035f,.099f,.498f},aqua);
            box(m,{x,1.972f,dz},{.489f,.088f,.474f},alloy);
            box(m,{x,2.004f,dz},{.381f,.061f,.34f},seaGlass);
        }
        // Rear cooling towers and locator lamps.
        column(m,x,-1.793f,.238f,1.807f,.33f,steel,8);
        column(m,x,-1.793f,1.782f,2.113f,.371f,p.dark,8);
        column(m,x,-1.793f,2.084f,2.446f,.243f,p.light,8);
        column(m,x,-1.793f,2.435f,2.551f,.222f,lamp,8);
    }
    constexpr float z=-.32f;
    bevel(m,{0,.535f,z},{3.316f,.612f,3.17f},.644f,green,.074f);
    bevel(m,{0,1.348f,z},{3.193f,1.23f,3.098f},.592f,porcelain,.096f);
    bevel(m,{0,1.938f,z},{3.366f,.297f,3.206f},.64f,p.team,.047f);
    bevel(m,{0,2.318f,z},{3.173f,.594f,3.039f},.65f,seaGlass,.048f);
    for(float s:signs){
        box(m,{0,2.463f,z+1.52f*s},{1.83f,.112f,.034f},aqua);
        box(m,{1.59f*s,2.463f,z},{.044f,.112f,1.696f},aqua);
        for(float t:signs){
            box(m,{.668f*t,2.336f,z+1.509f*s},{.108f,.598f,.122f},porcelain);
            box(m,{1.586f*s,2.336f,z+.607f*t},{.108f,.598f,.118f},porcelain);
        }
    }
    // Permanent mint signage remains distinct from either owner's colour.
    bevel(m,{0,2.672f,z},{3.546f,.283f,3.376f},.751f,porcelain,.072f);
    column(m,0,z,2.784f,2.941f,1.542f,p.team,16);
    column(m,0,z,2.925f,3.026f,1.334f,0x12494e,16);
    box(m,{0,3.073f,z},{2.174f,.141f,.694f},mint);
    for(float s:signs)
        box(m,{0,3.073f,z+.718f*s},{.694f,.141f,.742f},mint);

    // The ambulance entrance has a sheltered, glass double door and two
    // shallow steps up from the forecourt.
    box(m,{0,.341f,1.786f},{2.187f,.213f,.995f},ivory);
    box(m,{0,.481f,1.591f},{1.784f,.114f,.565f},alloy);
    box(m,{0,1.164f,1.267f},{1.692f,1.316f,.166f},graphite);
    for(float s:signs){
        box(m,{.373f*s,1.16f,1.372f},{.697f,1.233f,.09f},seaGlass);
        box(m,{.373f*s,1.44f,1.422f},{.559f,.474f,.033f},aqua);
        box(m,{1.042f*s,1.01f,1.917f},{.134f,1.438f,.128f},green);
        box(m,{1.042f*s,.487f,1.917f},{.168f,.337f,.166f},ivory);
    }
    bevel(m,{0,1.726f,1.643f},{2.487f,.205f,1.108f},.223f,green,.057f);
    box(m,{0,1.774f,2.19f},{1.784f,.108f,.06f},mint);
}

// A contrasting open-ended spanner is built into the roof of the workshop.
void spanner(Mesh& m){
    constexpr V centre{.49f,2.627f,-.661f},axis{.8f,0,-.6f},across{.6f,0,.8f};
    const V eye=centre-axis*.872f;
    const auto at=[&](float forward,float right){return centre+axis*forward+across*right;};
    bar(m,at(-.906f,0),at(.641f,0),.325f,.083f,ivory);
    column(m,eye.x,eye.z,2.58f,2.688f,.368f,ivory,10);
    column(m,eye.x,eye.z,2.684f,2.714f,.176f,graphite,8);
    bar(m,at(.522f,-.352f),at(.522f,.352f),.374f,.116f,ivory);
    for(float s:signs){
        bar(m,at(.557f,.277f*s),at(.821f,.457f*s),.308f,.097f,ivory);
        bar(m,at(.722f,.445f*s),at(1.203f,.445f*s),.254f,.113f,ivory);
    }
}

void workshop(Mesh& m,Paint p){
    apron(m,p,steel);
    constexpr float x=.49f,z=-.69f;
    bevel(m,{x,1.248f,z},{3.284f,2.031f,2.884f},.18f,p.dark,.086f);
    bevel(m,{x,2.106f,z},{3.377f,.357f,2.976f},.194f,p.team,.068f);
    bevel(m,{x,2.303f,z},{3.56f,.203f,3.112f},.177f,safety,.043f);
    bevel(m,{x,2.453f,z},{3.492f,.29f,3.05f},.162f,graphite,.092f);
    spanner(m);
    for(float s:signs){
        // Corner intakes keep the owner colour visible at steep camera angles.
        const V a{x+1.333f*s,2.633f,z+1.209f*s},b=a-V{1.20f*s,0,0},c=a-V{0,0,1.16f*s};
        constexpr V lip{0,.051f,0};
        tri(m,a,c,b,p.team);
        quad(m,a,a-lip,c-lip,c,p.dark);
        quad(m,c,c-lip,b-lip,b,p.dark);
        quad(m,b,b-lip,a-lip,a,p.dark);
        for(float d:{.448f,.717f})
            bar(m,a-V{.108f*s,0,d*s},a-V{d*s,0,.108f*s},.086f,.059f,graphite);
        box(m,{x+1.542f*s,2.608f,z},{.136f,.073f,2.392f},p.light);
        for(float t:{-1.76f,-1.034f,-.309f,.416f}){
            box(m,{x+1.647f*s,1.08f,t},{.108f,1.629f,.137f},steel);
            box(m,{x+1.662f*s,1.79f,t},{.123f,.314f,.164f},safety);
        }
        box(m,{x+1.643f*s,1.323f,z},{.074f,.473f,2.461f},seaGlass);
        box(m,{x+1.661f*s,1.447f,z},{.063f,.127f,2.461f},aqua);
    }
    // Recessed shutter above a dark inspection pit, with two wheel tracks.
    box(m,{x,1.081f,.753f},{2.813f,1.721f,.153f},tar);
    for(int i=0;i<4;++i)
        box(m,{x,1.376f+.141f*i,.855f},{2.415f,.114f,.139f},alloy);
    box(m,{x,1.288f,.872f},{2.435f,.107f,.156f},p.team);
    box(m,{x,.264f,1.557f},{1.814f,.06f,1.421f},graphite);
    for(float s:signs){
        const float post=x+1.351f*s;
        box(m,{post,1.096f,.854f},{.248f,1.698f,.336f},safety);
        for(float y:{.539f,.987f,1.431f})box(m,{post,y,1.024f},{.251f,.179f,.053f},tar);
        box(m,{x+.524f*s,.317f,1.555f},{.351f,.075f,1.487f},safety);
        box(m,{x+.524f*s,.353f,1.555f},{.197f,.042f,1.446f},tar);
        box(m,{x+.873f*s,2.078f,.799f},{.598f,.142f,.152f},lamp);
    }
    for(int i=0;i<3;++i){
        float y=.247f+.245f*i;
        column(m,1.942f,1.429f,y,y+.215f,.373f,rubber,12);
        column(m,1.942f,1.429f,y+.213f,y+.254f,.309f,graphite,12);
    }
    column(m,1.942f,1.429f,.962f,1.022f,.167f,steel,10);

    // A high, triangulated travelling hoist with a suspended pulley block.
    // The jib sweeps out over the forecourt, keeping the roof mark clear.
    constexpr float cx=-1.742f;
    bevel(m,{cx,.522f,-.059f},{.975f,.583f,1.394f},.176f,tar,.053f);
    column(m,cx,-.067f,.737f,1.021f,.442f,p.team);
    box(m,{cx,1.923f,-.064f},{.534f,2.081f,.593f},safety);
    box(m,{cx,2.167f,-.064f},{.651f,.38f,.705f},p.team);
    box(m,{cx,2.934f,-.064f},{.627f,.473f,.694f},ochre);
    bevel(m,{cx,2.71f,-1.136f},{.88f,.898f,.86f},.138f,p.team,.091f);
    box(m,{cx,2.781f,-1.146f},{.954f,.194f,.924f},p.light);
    for(float s:signs){
        const float a=cx+.238f*s;
        bar(m,{a,.645f,.446f},{a,1.667f,.17f},.146f,.138f,alloy);
        bar(m,{a,2.889f,-1.403f},{a,3.375f,1.784f},.162f,.223f,safety);
        bar(m,{a,3.385f,-1.129f},{a,3.843f,1.796f},.123f,.133f,safety);
        for(int i=0;i<6;++i){
            float b=-1.088f+i*.456f;
            auto node=[&](float depth,bool high){
                return V{a,3.095f+.153f*depth+(high?.469f:0.f),depth};
            };
            bar(m,node(b,i%2==0),node(b+.456f,i%2!=0),.08f,.085f,ochre);
        }
        rod(m,{cx+.123f*s,3.289f,1.609f},{cx+.092f*s,1.821f,1.609f},.037f,tar,6);
    }
    box(m,{cx,3.632f,1.74f},{.698f,.576f,.275f},safety);
    box(m,{cx,3.678f,1.881f},{.492f,.234f,.067f},graphite);
    box(m,{cx,3.678f,1.927f},{.302f,.097f,.049f},lamp);
    bevel(m,{cx,1.784f,1.609f},{.459f,.41f,.362f},.069f,safety,.063f);
    box(m,{cx,1.79f,1.797f},{.295f,.136f,.053f},graphite);
    rod(m,{cx,1.609f,1.609f},{cx,1.26f,1.609f},.077f,steel,7);
    bar(m,{cx,1.297f,1.609f},{cx+.2f,1.207f,1.609f},.124f,.129f,steel);
    bar(m,{cx+.18f,1.214f,1.609f},{cx+.302f,1.36f,1.609f},.108f,.111f,steel);
}

} // namespace

// Ground supply, hospital and vehicle repair respectively. The owner only
// changes the livery; a hidden or unclaimed site uses the same neutral mesh.
Mesh serviceBuilding(int type,int side){
    const Paint p=side<0?Paint{0xda8828,0xffda6a,0x83472b,0xffdd72,0x79e7e5}:paint(side);
    Mesh m;
    m.vertices.reserve(10500);
    switch(type){
    case 0:supplyYard(m,p);break;
    case 1:hospital(m,p);break;
    case 2:workshop(m,p);break;
    }
    return m;
}
} // namespace forge::art
