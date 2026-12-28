#include "wing.hpp"
#include <array>
#include <cmath>
#include <initializer_list>

namespace forge::art {
namespace {

constexpr Color bone=0xe9e5d6, graphite=0x253040, mint=0x4ef1ce, bronze=0xf8b53b;
constexpr Color joint=0x121c28, slate=0x44566b, steel=0x879eae, glass=0x115264, ice=0xc7ffec;
constexpr std::array<float,2> sides{-1.f,1.f};
constexpr V ex{1,0,0},ey{0,1,0},ez{0,0,1};

// Longitudinal frames create continuous facets around the hull. Width and height
// are radii, so a skid can sweep sideways or curl upwards without a yaw joint.
struct Frame {
    float x,y,z,w,h;
    V pivot() const { return {x,y,z}; }
    std::array<V,8> rim() const {
        return {{{x,y+h,z-.61f*w},{x,y+h,z+.61f*w},{x,y+.41f*h,z+w},{x,y-.45f*h,z+w},
                 {x,y-h,z+.67f*w},{x,y-h,z-.67f*w},{x,y-.45f*h,z-w},{x,y+.41f*h,z-w}}};
    }
};

void shell(Mesh& m,Color roof,Color edge,Color keel,std::initializer_list<Frame> path) {
    auto p=path.begin();
    auto a=p->rim();
    for(int i=0;i<8;++i)tri(m,p->pivot(),a[(i+1)%8],a[i],keel);
    while(++p!=path.end()){
        auto b=p->rim();
        for(int i=0;i<8;++i){
            int j=(i+1)%8;
            Color tone=i==0?roof:i==1||i==7?edge:i>=3&&i<=5?keel:roof;
            quad(m,a[i],a[j],b[j],b[i],tone);
        }
        a=b;
    }
    for(int i=0;i<8;++i)tri(m,(p-1)->pivot(),a[i],a[(i+1)%8],edge);
}

void stripe(Mesh& m,V a,V b,float w,Color color,float thick=.034f) {
    bar(m,a,b,w,thick,color);
}

void arrow(Mesh& m,V p,float length,float width,float weight,Color c) {
    for(float s:sides)stripe(m,p+V{-length,0,s*width},p,weight,c);
}

void pivot(Mesh& m,V p,float s,float r,Color c) {
    V axis=ez*(s*r);
    rod(m,p-axis*.40f,p+axis*.12f,r,joint,10);
    cone(m,p+axis*.09f,p+axis*.32f,r*.91f,r*.74f,c,10);
    rod(m,p+axis*.30f,p+axis*.39f,r*.48f,graphite,8);
    rod(m,p+axis*.37f,p+axis*.42f,r*.26f,mint,8);
}

void turnRing(Mesh& m,float y,float r,Paint p,bool upper) {
    if(upper){
        rod(m,{0,y-.02f,0},{0,y+.093f,0},r*.81f,joint,12);
        cone(m,{0,y+.066f,0},{0,y+.14f,0},r*.89f,r*.96f,p.dark,12);
    }else{
        cone(m,{0,y-.187f,0},{0,y-.053f,0},r*1.15f,r,graphite,12);
        rod(m,{0,y-.069f,0},{0,y-.024f,0},r*.96f,mint,12);
        rod(m,{0,y-.029f,0},{0,y,0},r*.98f,steel,12);
    }
}

// Split ski with a replaceable ceramic toe, a dark sole, and an exposed
// magnetic suspension hub on the outer edge. Each shoe rests on y=0.
void ski(Mesh& m,Paint p,float s,float x,float z,float l,float w,float h,bool forward) {
    auto pt=[&](float a,float b,float c){return V{x+a*l,h*b,s*(z+c*w)};};
    auto rib=[&](float a,float b,float c,float u,float v)->Frame{
        auto o=pt(a,b,c);
        return {o.x,o.y,o.z,w*u,h*v};
    };
    shell(m,graphite,slate,joint,{
        rib(-.412f,.23f,.008f,.358f,.204f),rib(.06f,.222f,0,.421f,.222f),
        rib(.361f,.249f,-.028f,.35f,.219f),rib(.461f,.38f,-.072f,.206f,.074f)});
    shell(m,p.team,p.dark,graphite,{
        rib(-.50f,.60f,.074f,.308f,.156f),rib(-.29f,.496f,.018f,.482f,.29f),
        rib(.16f,.49f,0,.50f,.306f),rib(.44f,.54f,-.063f,.355f,.23f),
        rib(.50f,.597f,-.09f,.188f,.118f)});
    shell(m,p.team,forward?bone:p.light,p.dark,{
        rib(-.47f,forward?.812f:.868f,.18f,.168f,.08f),rib(-.174f,.779f,.057f,.392f,.184f),
        rib(.193f,.784f,.025f,.447f,.216f),rib(.46f,.689f,-.052f,.246f,.128f)});
    pivot(m,pt(-.134f,.463f,.369f),s,h*.218f,forward?bone:steel);
    stripe(m,pt(.114f,.488f,.492f),pt(.391f,.53f,.348f),.058f,mint,.061f);
    stripe(m,pt(-.43f,.625f,.427f),pt(-.278f,.697f,.456f),.061f,bronze,.07f);
    stripe(m,pt(.324f,.907f,-.189f),pt(.324f,.907f,.162f),.052f,forward?mint:bone,.048f);
    box(m,pt(.498f,.601f,-.092f),{.028f,.087f*h,.274f*w},forward?ice:mint);
    box(m,pt(-.494f,.601f,.072f),{.038f,.193f*h,.495f*w},joint);
    box(m,pt(-.508f,.625f,.072f),{.02f,.062f*h,.39f*w},mint);
}

void sled(Mesh& m,Paint p,float l,float w,float h,float split,bool triple=false){
    const float shoe=w*(triple?.259f:.272f);
    const float z=(w-shoe)*.5f;
    for(float s:sides){
        bar(m,{-.37f*l,h*.43f,s*(z-.17f*shoe)},{.36f*l,h*.43f,s*(z-.17f*shoe)},
            shoe*.61f,h*.31f,graphite);
        for(float f:{-.246f,.236f})
            bar(m,{l*f,h*.515f,s*z},{l*(f+.057f),h*.627f,0},.25f,h*.24f,slate);
        if(triple){
            for(int i=-1;i<=1;i++)
                ski(m,p,s,l*.339f*i,z,l*.322f,shoe,h*(i==0?.945f:1.f),i>0);
        }else{
            ski(m,p,s,l*(split-.5f)*.5f-.0175f,z,l*(.5f+split)-.035f,shoe,h,false);
            ski(m,p,s,l*(split+.5f)*.5f+.0175f,z,l*(.5f-split)-.035f,shoe,h*.933f,true);
        }
    }
}

void wheel(Mesh& m,Paint p,float x,float halfSpan,float s,float r) {
    V a{x,r,s*(halfSpan-.89f*r)};
    V t=ez*(r*s);
    rod(m,a,a+t*.72f,r,joint,12);
    cone(m,a+t*.70f,a+t*.80f,r*.91f,r*.76f,slate,12);
    rod(m,a+t*.78f,a+t*.84f,.643f*r,p.dark,10);
    cone(m,a+t*.828f,a+t*.89f,.517f*r,.353f*r,bone,10);
    rod(m,a+t*.868f,a+t*.902f,.219f*r,mint,8);
    rod(m,a+ez*(-s*.26f),a+t*.25f,r*.59f,graphite,8);
}

void canopy(Mesh& m,Paint p,V c,float l,float w,float h) {
    auto rib=[&](float u,float v,float b,float a)->Frame{
        return {c.x+l*u,c.y+h*v,c.z,w*b,h*a};
    };
    shell(m,p.dark,bone,graphite,{rib(-.5f,.16f,.38f,.32f),rib(-.18f,.246f,.55f,.5f),
        rib(.09f,.219f,.534f,.4f),rib(.5f,.124f,.183f,.26f)});
    shell(m,glass,0x247a8b,joint,{rib(-.30f,.65f,.297f,.22f),rib(-.093f,.639f,.43f,.36f),
        rib(.23f,.458f,.349f,.30f),rib(.433f,.298f,.139f,.117f)});
    for(float s:sides){
        stripe(m,{c.x-.084f*l,c.y+.812f*h,c.z+w*.408f*s},
                {c.x+.263f*l,c.y+.596f*h,c.z+w*.308f*s},.037f,mint,.036f);
    }
    stripe(m,{c.x-.384f*l,c.y+.559f*h,c.z},{c.x-.186f*l,c.y+.96f*h,c.z},.11f,bone,.063f);
}

// Armored saddle for the rotating units. The closed, low nose leaves space
// for the turret to swing into reverse, even on the folded artillery carriage.
void deck(Mesh& m,Paint p,float l,float w,float y,float r) {
    shell(m,p.dark,slate,graphite,{
        {-.468f*l,y*.524f,0,w*.186f,y*.208f},{-.304f*l,y*.54f,0,w*.339f,y*.29f},
        {.133f*l,y*.533f,0,w*.358f,y*.306f},{.407f*l,y*.516f,0,w*.245f,y*.242f},
        {.493f*l,y*.555f,0,w*.087f,y*.143f}});
    shell(m,p.team,bone,p.dark,{
        {-.409f*l,y*.788f,0,w*.148f,y*.081f},{-.187f*l,y*.797f,0,w*.289f,y*.109f},
        {.181f*l,y*.811f,0,w*.283f,y*.115f},{.475f*l,y*.698f,0,w*.095f,y*.081f}});
    for(float s:sides){
        stripe(m,{.45f*l,.76f*y,s*.095f*w},{.372f*l,.803f*y,s*.153f*w},.064f,ice,.068f);
        for(int i=0;i<3;i++){
            float x=l*(-.343f+.035f*i);
            box(m,{x,y*(.883f+.006f*i),s*.087f*w},{.022f*l,.046f,.131f*w},graphite,s*.14f);
        }
    }
    for(float s:sides)stripe(m,{l*.413f,y*.816f,0},{l*.32f,y*.863f,s*w*.081f},.062f,bronze,.051f);
    turnRing(m,y,r,p,false);
}

struct Cannon {
    V tip;
    float rise;
    V at(float d,float h=0,float offset=0) const {
        return tip+V{-d-rise*h,h-rise*d,offset};
    }
    void tube(Mesh& m,float total,float r,Paint p) const {
        rod(m,at(total-.012f),at(.054f),r*.742f,slate,8);
        cone(m,at(total),at(total*.62f),r*1.33f,r*1.05f,p.team,8);
        rod(m,at(total*.644f),at(total*.543f),r*1.12f,bone,8);
        rod(m,at(total*.569f),at(total*.501f),r*1.024f,mint,8);
        rod(m,at(r*2.84f),at(r*1.606f),r*.96f,graphite,8);
        cone(m,at(r*2.05f),at(.019f),r*.96f,r*1.26f,p.dark,8);
        rod(m,at(r*.56f),at(.006f),r*1.215f,bone,8);
        rod(m,at(.023f),tip,r*.86f,joint,8);
    }
};

void scout(Mesh& m,Paint p,bool head) {
    if(head){
        turnRing(m,1.066f,.299f,p,true);
        shell(m,p.team,bone,p.dark,{{-.365f,1.318f,0,.178f,.064f},{-.112f,1.271f,0,.302f,.168f},
            {.229f,1.206f,0,.284f,.111f},{.443f,1.228f,0,.103f,.061f}});
        for(float s:sides)Cannon{{1.22f,1.19f,.16f*s},.005f}.tube(m,1.035f,.069f,p);
        arrow(m,{-.083f,1.444f,0},.132f,.095f,.051f,mint);
        box(m,{.236f,1.313f,0},{.086f,.067f,.093f},graphite);
        box(m,{.277f,1.312f,0},{.025f,.039f,.072f},mint);
        return;
    }
    for(float s:sides){
        ski(m,p,s,-.51f,.552f,1.337f,.438f,.618f,false);
        bar(m,{-.655f,.36f,.524f*s},{.144f,.536f,.184f*s},.211f,.22f,slate);
        shell(m,p.team,bone,p.dark,{{-1.151f,.744f,.713f*s,.059f,.037f},
            {-.617f,.66f,.546f*s,.221f,.127f},{.251f,.648f,.312f*s,.161f,.115f},
            {.593f,.542f,.23f*s,.101f,.06f}});
        stripe(m,{-1.049f,.795f,.679f*s},{-.714f,.794f,.576f*s},.061f,mint,.058f);
    }
    wheel(m,p,.849f,.294f,-1,.311f);
    wheel(m,p,.849f,.294f,1,.311f);
    deck(m,p,2.41f,1.194f,1.066f,.299f);
    canopy(m,p,{.686f,.712f,0},.891f,.544f,.323f);
    for(float s:sides)box(m,{1.102f,.672f,.099f*s},{.078f,.077f,.132f},ice);
}

void tank(Mesh& m,Paint p,bool head,bool heavy) {
    const float l=heavy?4.5f:3.1f,w=heavy?2.9f:2.f,y=heavy?1.433f:1.056f,r=heavy?.793f:.535f;
    if(!head){
        sled(m,p,l,w,.807f*y,heavy?-.055f:.011f,heavy);
        deck(m,p,l,w,y,r);
        for(float s:sides){
            shell(m,heavy?p.team:bone,heavy?bone:p.light,p.dark,{
                {-.484f*l,.894f*y,.433f*w*s,.033f*w,.041f*y},
                {-.31f*l,.847f*y,.345f*w*s,.111f*w,.116f*y},
                {-.133f*l,.764f*y,.297f*w*s,.091f*w,.155f*y},
                {.038f*l,.681f*y,.288f*w*s,.035f*w,.044f*y}});
            stripe(m,{-.392f*l,.939f*y,.389f*w*s},{-.271f*l,.952f*y,.33f*w*s},.082f,mint,.068f);
            if(heavy)for(float x:{.656f,1.726f}){
                stripe(m,{x-.216f,.934f,.93f*s},{x+.168f,.993f,.8f*s},.19f,bone,.139f);
            }
        }
        return;
    }
    turnRing(m,y,r,p,true);
    if(heavy){
        shell(m,p.team,p.light,p.dark,{
            {-1.232f,2.081f,0,.399f,.193f},{-.63f,1.942f,0,.83f,.381f},
            {.285f,1.889f,0,.786f,.317f},{.985f,1.858f,0,.309f,.197f}});
        for(float s:sides){
            shell(m,p.team,bone,p.dark,{
                {-1.25f,2.46f,.867f*s,.066f,.077f},{-.686f,2.172f,.638f*s,.345f,.341f},
                {.191f,2.063f,.649f*s,.403f,.346f},{1.139f,1.981f,.406f*s,.256f,.194f}});
            Cannon b{{3.56f,2.23f,.419f*s},.073f};
            b.tube(m,2.82f,.161f,p);
            stripe(m,b.at(2.72f,.17f),b.at(1.255f,.114f),.152f,bone,.112f);
            stripe(m,b.at(2.39f,.23f),b.at(1.425f,.184f),.073f,mint,.051f);
            pivot(m,{.046f,2.024f,1.009f*s},s,.221f,bone);
            stripe(m,{-1.166f,2.503f,.849f*s},{-.826f,2.47f,.698f*s},.084f,bronze,.095f);
        }
        canopy(m,p,{-.334f,2.171f,0},1.146f,.527f,.423f);
    }else{
        shell(m,p.team,p.light,p.dark,{{-.853f,1.394f,0,.251f,.119f},{-.29f,1.389f,0,.594f,.267f},
            {.322f,1.352f,0,.542f,.2f},{.774f,1.336f,0,.171f,.139f}});
        for(float s:sides){
            shell(m,p.team,bone,p.dark,{{-.918f,1.551f,.663f*s,.069f,.049f},
                {-.372f,1.403f,.492f*s,.25f,.218f},{.202f,1.366f,.464f*s,.233f,.184f},
                {.849f,1.293f,.211f*s,.102f,.084f}});
            stripe(m,{-.774f,1.582f,.616f*s},{-.397f,1.602f,.491f*s},.071f,mint,.071f);
        }
        Cannon b{{2.5f,1.44f,0},.04f};
        b.tube(m,2.18f,.131f,p);
        stripe(m,b.at(1.992f,.115f),b.at(.993f,.092f),.154f,bone,.128f);
        arrow(m,{-.207f,1.655f,0},.216f,.177f,.096f,bone);
        bevel(m,{.13f,1.592f,0},{.363f,.083f,.233f},.046f,graphite,.021f);
        box(m,{.266f,1.628f,0},{.079f,.037f,.173f},mint);
        for(float s:sides)stripe(m,{.242f,1.54f,.394f*s},{.593f,1.405f,.275f*s},.071f,bronze,.065f);
    }
}

void artillery(Mesh& m,Paint p,bool head) {
    if(!head){
        sled(m,p,3.193f,1.912f,.714f,.112f);
        deck(m,p,3.122f,1.91f,.991f,.492f);
        for(float s:sides) {
            // Folded recoil spades and paired hydraulic rods.
            V root={-.612f,.645f,s*.621f},end={-1.454f,.803f,s*.756f};
            bar(m,root,end,.18f,.167f,bone);
            rod(m,root+ez*(.111f*s),end+ez*(.102f*s),.057f,steel,7);
            pivot(m,root+ez*(.112f*s),s,.122f,p.dark);
            bar(m,end+V{-.099f,-.317f,0},end+V{.015f,.058f,0},.365f,.135f,p.team);
            box(m,end+V{-.099f,-.285f,0},{.095f,.061f,.39f},bronze);
        }
        return;
    }
    turnRing(m,.991f,.492f,p,true);
    shell(m,p.dark,p.team,graphite,{{-1.012f,1.409f,0,.211f,.177f},{-.618f,1.316f,0,.515f,.271f},
        {.087f,1.297f,0,.497f,.225f},{.537f,1.324f,0,.298f,.094f}});
    Cannon b{{2.33f,2.06f,0},.25f};
    b.tube(m,3.058f,.153f,p);
    for(float s:sides){
        shell(m,p.team,bone,p.dark,{{-1.11f,1.839f,.49f*s,.084f,.088f},
            {-.59f,1.556f,.413f*s,.253f,.316f},{.096f,1.402f,.374f*s,.209f,.269f},
            {.461f,1.425f,.232f*s,.082f,.115f}});
        pivot(m,{-.13f,1.447f,.554f*s},s,.23f,bone);
        stripe(m,{-.923f,1.874f,.458f*s},{-.58f,1.855f,.383f*s},.079f,mint,.071f);
        rod(m,b.at(2.62f,.018f,.23f*s),b.at(1.254f,.086f,.144f*s),.073f,steel,8);
        rod(m,b.at(2.757f,.011f,.23f*s),b.at(1.925f,.071f,.19f*s),.101f,bronze,8);
    }
    stripe(m,b.at(2.32f,.166f),b.at(1.13f,.14f),.221f,bone,.089f);
    stripe(m,b.at(2.175f,.213f),b.at(1.312f,.193f),.064f,mint,.04f);
}

void antiAir(Mesh& m,Paint p,bool head) {
    if(!head){
        deck(m,p,3.035f,1.919f,1.028f,.512f);
        for(float s:sides){
            wheel(m,p,-.957f,.941f,s,.399f);
            wheel(m,p,.973f,.941f,s,.398f);
            shell(m,p.team,bone,p.dark,{
                {-1.491f,.782f,.798f*s,.079f,.081f},{-.979f,.783f,.675f*s,.26f,.17f},
                {-.318f,.604f,.578f*s,.243f,.26f},{.436f,.623f,.556f*s,.276f,.245f},
                {.943f,.73f,.675f*s,.261f,.193f},{1.494f,.648f,.48f*s,.131f,.078f}});
            stripe(m,{.668f,.868f,.66f*s},{.951f,.916f,.707f*s},.106f,mint,.053f);
            bar(m,{-.279f,.616f,.773f*s},{.239f,.272f,.863f*s},.108f,.143f,steel);
            bar(m,{.221f,.228f,.83f*s},{.404f,.255f,.83f*s},.209f,.071f,p.team);
            pivot(m,{-.175f,.546f,.831f*s},s,.118f,bronze);
        }
        return;
    }
    turnRing(m,1.028f,.512f,p,true);
    shell(m,p.team,p.light,p.dark,{{-.818f,1.436f,0,.273f,.168f},{-.252f,1.423f,0,.428f,.309f},
        {.249f,1.354f,0,.364f,.198f},{.596f,1.303f,0,.081f,.069f}});
    for(float s:sides){
        Cannon b{{1.798f,1.896f,.544f*s},.246f};
        shell(m,p.team,bone,p.dark,{{-.667f,1.327f,.613f*s,.165f,.119f},
            {-.209f,1.407f,.566f*s,.267f,.293f},{.345f,1.561f,.544f*s,.197f,.178f},
            {.752f,1.638f,.544f*s,.113f,.126f}});
        pivot(m,{-.101f,1.405f,.777f*s},s,.278f,bone);
        b.tube(m,1.666f,.088f,p);
        stripe(m,b.at(1.593f,.122f),b.at(.668f,.081f),.144f,p.light,.077f);
        rod(m,b.at(1.497f,-.108f),b.at(.471f,-.085f),.044f,steel,7);
    }
    bevel(m,{-.138f,1.703f,0},{.409f,.128f,.269f},.049f,graphite,.036f);
    box(m,{.055f,1.712f,0},{.054f,.069f,.211f},mint);
    rod(m,{-.44f,1.542f,0},{-.58f,1.981f,0},.084f,steel,8);
    for(float s:sides) {
        stripe(m,{-.551f,1.868f,0},{-.818f,2.036f,.411f*s},.129f,bone,.141f);
        stripe(m,{-.491f,1.906f,0},{-.747f,2.066f,.394f*s},.058f,mint,.075f);
    }
}

void ripple(Mesh& m,Paint p,bool head) {
    if(!head) {
        deck(m,p,3.943f,2.233f,1.234f,.65f);
        for(float s:sides){
            for(float x:{-1.452f,-.463f,1.323f})wheel(m,p,x,1.091f,s,.445f);
            shell(m,p.team,bone,p.dark,{{-1.94f,.929f,.818f*s,.213f,.119f},
                {-1.45f,.899f,.788f*s,.305f,.203f},{-.214f,.793f,.711f*s,.297f,.228f},
                {.628f,.651f,.654f*s,.316f,.229f},{1.299f,.774f,.753f*s,.325f,.244f},
                {1.956f,.59f,.521f*s,.156f,.084f}});
            bevel(m,{.426f,.579f,.834f*s},{.567f,.464f,.327f},.083f,p.dark,.057f);
            for(int i=-1;i<=1;i++)box(m,{.414f+.129f*i,.598f,.997f*s},{.056f,.245f,.033f},bone);
            canopy(m,p,{1.368f,.874f,.376f*s},1.058f,.589f,.292f);
        }
        return;
    }
    turnRing(m,1.234f,.65f,p,true);
    shell(m,graphite,p.team,p.dark,{{-1.039f,1.592f,0,.286f,.104f},
        {-.602f,1.585f,0,.707f,.239f},{.24f,1.565f,0,.669f,.246f},{.706f,1.593f,0,.298f,.105f}});
    for(float s:sides){
        for(float z:{.193f,.502f,.811f}){
            Cannon b{{1.031f,2.425f,s*z},.408f};
            rod(m,b.at(2.078f),b.at(.093f),.146f,slate,8);
            rod(m,b.at(1.976f),b.at(1.5f),.165f,p.team,8);
            rod(m,b.at(1.616f),b.at(1.506f),.176f,bone,8);
            rod(m,b.at(.651f),b.at(.109f),.157f,p.team,8);
            rod(m,b.at(.201f),b.at(.024f),.151f,bone,8);
            rod(m,b.at(.045f),b.at(.006f),.123f,joint,8);
            cone(m,b.at(.021f),b.tip,.078f,.047f,bronze,8);
        }
        const auto b=Cannon{{1.031f,2.425f,.512f*s},.408f};
        stripe(m,b.at(1.597f,.131f),b.at(.465f,.123f),.899f,p.team,.105f);
        stripe(m,b.at(1.136f,.179f),b.at(.452f,.174f),.11f,bone,.05f);
        stripe(m,b.at(1.627f,-.166f),b.at(.344f,-.177f),.946f,graphite,.163f);
        stripe(m,b.at(1.828f,.043f,.456f*s),b.at(.236f,-.038f,.458f*s),.108f,bone,.196f);
        pivot(m,{-.433f,1.736f,.948f*s},s,.25f,p.dark);
        stripe(m,b.at(1.215f,.074f,.50f*s),b.at(.455f,.018f,.50f*s),.054f,mint,.065f);
        bar(m,{.406f,1.523f,.352f*s},b.at(.703f,-.183f,-.174f*s),.188f,.133f,steel);
    }
}

void repair(Mesh& m,Paint p,bool head) {
    if(!head){
        deck(m,p,3.179f,2.029f,1.133f,.494f);
        for(float s:sides){
            wheel(m,p,-.983f,.981f,s,.426f);
            wheel(m,p,.927f,.981f,s,.405f);
            shell(m,bone,p.team,p.dark,{{-1.591f,.776f,.808f*s,.09f,.095f},
                {-.998f,.784f,.664f*s,.321f,.241f},{-.177f,.661f,.626f*s,.284f,.27f},
                {.912f,.723f,.658f*s,.32f,.222f},{1.569f,.581f,.392f*s,.206f,.137f}});
            bevel(m,{-.033f,.676f,.788f*s},{.748f,.566f,.368f},.067f,p.team,.071f);
            box(m,{-.063f,.657f,.971f*s},{.351f,.112f,.039f},bone);
            box(m,{-.063f,.657f,.968f*s},{.115f,.335f,.049f},bone);
            rod(m,{-.562f,.947f,.694f*s},{-.822f,.944f,.737f*s},.133f,bronze,8);
            stripe(m,{.794f,.935f,.622f*s},{1.126f,.895f,.547f*s},.157f,mint,.117f);
        }
        canopy(m,p,{.999f,.818f,0},1.216f,.988f,.283f);
        return;
    }
    turnRing(m,1.133f,.494f,p,true);
    shell(m,p.team,bone,p.dark,{{-.867f,1.427f,0,.197f,.121f},{-.491f,1.402f,0,.437f,.209f},
        {.202f,1.388f,0,.362f,.179f},{.408f,1.323f,0,.175f,.088f}});
    const V stem={-.302f,1.435f,0},elbow={.221f,1.995f,0},tip={1.11f,1.649f,0};
    bar(m,elbow,tip,.243f,.198f,bronze);
    bar(m,stem,elbow,.296f,.269f,bone);
    for(float s:sides){
        pivot(m,stem+ez*(s*.38f),s,.193f,bone);
        pivot(m,elbow+ez*(s*.153f),s,.154f,p.dark);
        pivot(m,tip+ez*(s*.141f),s,.12f,bone);
        bar(m,stem+V{-.133f,.057f,.193f*s},elbow+V{-.038f,-.033f,.174f*s},.092f,.112f,p.team);
        rod(m,stem+V{.193f,0,.201f*s},elbow+V{.125f,-.08f,.13f*s},.047f,steel,7);
        rod(m,tip+V{-.18f,0,.139f*s},elbow+V{0,-.037f,.143f*s},.047f,steel,7);
        stripe(m,tip,{1.389f,1.624f,.254f*s},.107f,bone,.127f);
        stripe(m,{1.356f,1.625f,.243f*s},{1.551f,1.616f,.155f*s},.121f,bronze,.137f);
        box(m,{1.548f,1.616f,.154f*s},{.092f,.099f,.086f},mint);
    }
    rod(m,tip,tip+ex*.33f,.102f,graphite,8);
    cone(m,tip+ex*.301f,tip+ex*.404f,.097f,.04f,mint,8);
}

void ore(Mesh& m) {
    // Appended after the empty tub with a distinct mineral palette for export.
    for(int i=0;i<3;i++)for(int j=-1;j<=1;j++){
        V base={-1.12f+.464f*i,1.001f,j*.391f};
        float h=1.7f+.184f*(i==1)-.032f*j*j+.092f*((i+j+2)%2);
        V top={base.x+.074f*(i-1),h,base.z+.085f*j};
        V waist=base+(top-base)*.68f;
        cone(m,base,waist,.243f,.222f,(i+j)%2?0xdf7712:0xf19d15,6);
        cone(m,waist-ey*.021f,top,.224f,.067f,j==0?0xffd545:0xffb916,6);
        rod(m,waist-ey*.048f,waist+ey*.018f,.224f,0xffea8d,6);
    }
}

void collector(Mesh& m,Paint p,bool loaded) {
    sled(m,p,3.03f,1.924f,.953f,-.081f);
    shell(m,slate,p.dark,graphite,{{-1.459f,.795f,0,.721f,.22f},
        {-.66f,.727f,0,.836f,.3f},{.594f,.728f,0,.803f,.309f},{1.394f,.544f,0,.517f,.249f}});
    bevel(m,{-.681f,.998f,0},{1.667f,.123f,1.486f},.131f,joint);
    for(int i=-2;i<=2;i++)box(m,{-.689f+i*.285f,1.066f,0},{.061f,.048f,1.328f},steel);
    bevel(m,{-1.412f,1.199f,0},{.177f,.448f,1.496f},.039f,p.team,.041f);
    shell(m,p.team,bone,p.dark,{{.087f,1.216f,0,.708f,.218f},{.352f,1.249f,0,.716f,.431f},
        {.894f,1.057f,0,.632f,.395f},{1.498f,.665f,0,.427f,.171f}});
    canopy(m,p,{.797f,1.206f,0},1.132f,1.116f,.684f);
    for(float s:sides){
        shell(m,p.team,bone,p.dark,{{-1.512f,1.328f,.7f*s,.098f,.132f},
            {-.934f,1.217f,.769f*s,.156f,.29f},{-.217f,1.196f,.747f*s,.134f,.296f},
            {.379f,1.301f,.654f*s,.166f,.361f},{.868f,1.158f,.563f*s,.126f,.128f}});
        stripe(m,{-1.24f,1.256f,.876f*s},{-.316f,1.209f,.896f*s},.096f,bronze,.124f);
        stripe(m,{-.271f,1.261f,.866f*s},{.257f,1.351f,.809f*s},.071f,mint,.061f);
        V elbow={.714f,1.053f,.709f*s};
        bar(m,{.157f,1.59f,.683f*s},elbow,.158f,.178f,bone);
        bar(m,elbow,{1.445f,.519f,.667f*s},.157f,.186f,bronze);
        pivot(m,elbow+ez*(s*.105f),s,.143f,p.dark);
        rod(m,{.388f,1.581f,.6f*s},{.366f,1.881f,.604f*s},.078f,graphite,8);
        rod(m,{.37f,1.829f,.602f*s},{.358f,1.939f,.604f*s},.079f,bronze,8);
    }
    rod(m,{1.395f,.388f,-.788f},{1.395f,.388f,.788f},.217f,graphite,10);
    for(int i=-3;i<=3;i++){
        float z=i*.219f;
        rod(m,{1.395f,.388f,z-.073f},{1.395f,.388f,z+.073f},.256f,i%2?bronze:bone,8);
        bar(m,{1.517f,.353f,z},{1.661f,.218f,z},.114f,.107f,bronze);
    }
    if(loaded)ore(m);
}

void citadel(Mesh& m,Paint p) {
    sled(m,p,4.191f,2.656f,1.139f,0,true);
    shell(m,p.team,bone,graphite,{
        {-2.074f,1.073f,0,.766f,.241f},{-1.308f,1.088f,0,1.137f,.501f},
        {.416f,1.036f,0,1.196f,.471f},{1.631f,.932f,0,.844f,.338f},{2.091f,.774f,0,.484f,.192f}});
    shell(m,p.team,bone,p.dark,{
        {-.242f,1.562f,0,.676f,.26f},{.273f,1.545f,0,.881f,.301f},
        {1.059f,1.386f,0,.781f,.347f},{1.891f,.993f,0,.426f,.196f}});
    canopy(m,p,{1.175f,1.353f,0},1.579f,1.308f,.686f);
    const V axis={-.765f,1.552f,0};
    cone(m,axis-ey*.191f,axis+ey*.289f,.783f,.612f,graphite,10);
    rod(m,axis+ey*.261f,axis+ey*.341f,.598f,mint,10);
    cone(m,axis+ey*.307f,axis+ey*.513f,.646f,.474f,bone,10);
    cone(m,axis+ey*.506f,axis+ey*.667f,.441f,.375f,p.team,10);
    cone(m,axis+ey*.649f,axis+ey*.716f,.319f,.278f,bronze,8);
    cone(m,axis+ey*.715f,axis+ey*.962f,.238f,.041f,mint,6);
    for(float s:sides){
        // Paired deployment vanes fold around the command beacon on the march.
        shell(m,p.team,bone,p.dark,{
            {-2.082f,2.421f,1.216f*s,.082f,.104f},{-1.431f,2.062f,.987f*s,.326f,.348f},
            {-.787f,1.806f,.928f*s,.313f,.526f},{.13f,1.651f,.796f*s,.351f,.427f},
            {1.273f,1.132f,.773f*s,.243f,.152f}});
        stripe(m,{-1.926f,2.486f,1.169f*s},{-1.069f,2.342f,.979f*s},.132f,bronze,.095f);
        stripe(m,{-1.06f,2.321f,.95f*s},{-.09f,2.129f,.858f*s},.113f,mint,.129f);
        stripe(m,{-.431f,1.986f,.67f*s},{.761f,1.52f,.776f*s},.152f,bone,.164f);
        for(float x:{-.918f,.033f})pivot(m,{x,1.553f,(x<0?1.193f:1.102f)*s},s,.269f,bone);
        for(int i=0;i<3;i++)
            stripe(m,{.117f+.201f*i,1.562f-.066f*i,(1.14f-.012f*i)*s},
                     {.394f+.168f*i,1.286f-.064f*i,(1.107f-.012f*i)*s},.086f,steel,.103f);
        box(m,{1.918f,.966f,.421f*s},{.133f,.149f,.297f},mint);
        rod(m,{-1.981f,1.211f,.431f*s},{-2.076f,1.211f,.431f*s},.212f,slate,10);
        rod(m,{-2.062f,1.211f,.431f*s},{-2.095f,1.211f,.431f*s},.145f,mint,10);
    }
}
} // namespace

Mesh wingVehicle(K k,int side,int pose) {
    Mesh m;
    const auto p=paint(side);
    const bool head=pose==5;
    m.vertices.reserve(head?6000:13000);
    switch(k){
        case K::Scout: scout(m,p,head); break;
        case K::Tank: case K::Siege: tank(m,p,head,k==K::Siege); break;
        case K::Gun: artillery(m,p,head); break;
        case K::Flak: antiAir(m,p,head); break;
        case K::Barrage: ripple(m,p,head); break;
        case K::Mechanic: repair(m,p,head); break;
        case K::MCV: if(!head)citadel(m,p); break;
        case K::Hauler: if(!head)collector(m,p,pose==4); break;
        default: break;
    }
    return m;
}
} // namespace forge::art
