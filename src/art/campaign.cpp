#include "mesh.hpp"
#include <cmath>
#include <numbers>
#include <utility>

namespace forge::art {
namespace {
constexpr float pi=std::numbers::pi_v<float>;
constexpr Color night=0x152834, iron=0x43545a, zinc=0x81979d, white=0xf6ecd6, glass=0x286277,
    amber=0xf6b038, stone=0xb7ad95, green=0x26716d, scarlet=0xe53624;
void plate(Mesh& m,V a,V b,V c,V d,float thickness,Color top,Color edge){
    if((b.z-a.z)*(c.x-a.x)<(b.x-a.x)*(c.z-a.z))std::swap(b,d);
    V h{0,thickness,0};
    quad(m,a+h,b+h,c+h,d+h,top);quad(m,d,c,b,a,edge);
    quad(m,a,b,b+h,a+h,edge);quad(m,b,c,c+h,b+h,edge);
    quad(m,c,d,d+h,c+h,edge);quad(m,d,a,a+h,d+h,edge);
}
void crate(Mesh& m,V p,Color wood){
    bevel(m,p,{.76f,.67f,.64f},.05f,wood,.04f);
    for(float x:{-.24f,.24f})box(m,p+V{x,0,0},{.065f,.69f,.66f},iron);
    for(float z:{-.22f,.22f})box(m,p+V{0,.34f,z},{.77f,.04f,.045f},0xe2bf82);
}
}
Mesh courier(int side){
    Mesh m;
    auto skin=paint(side);
    constexpr Color ivory=0xdee4db,silver=0x9aaeb2;
    // Sections from the open cargo ramp to the nose. The belly rises behind the wing.
    struct Section {float x,y,w,h;};
    constexpr Section profile[]={{-3.34f,1.34f,.28f,.32f},{-2.35f,1.08f,.62f,.56f},
        {-1.44f,.95f,.78f,.73f},{1.72f,.95f,.78f,.73f},{2.43f,.97f,.71f,.66f},
        {3.07f,.87f,.47f,.42f},{3.44f,.83f,.13f,.16f}};
    auto point=[](Section s,int i){
        float a=(i-.5f)*pi/7;
        return V{s.x,s.y+s.h*std::cos(a),s.w*std::sin(a)};
    };
    for(int j=0;j<6;j++)for(int i=0;i<14;i++){
        float y=std::cos(i*pi/7);
        Color col=y<-.6f?iron:y<-.14f?skin.team:j<2?skin.dark:ivory;
        if(j==4&&y>.22f)col=i%2?0x16465b:0x267994;
        if(j==0)col=skin.team;
        quad(m,point(profile[j],i+1),point(profile[j+1],i+1),point(profile[j+1],i),point(profile[j],i),col);
    }
    orb(m,{3.39f,.83f,0},{.12f,.17f,.17f},iron);
    bevel(m,{-2.75f,.88f,0},{.85f,.14f,.97f},.11f,night);
    for(float s:{-1.f,1.f}){
        for(int i=0;i<6;i++){
            auto x=-1.23f+.48f*i;
            box(m,{x,1.12f,s*.749f},{.24f,.22f,.055f},iron);
            box(m,{x,1.13f,s*.773f},{.17f,.15f,.032f},glass);
        }
        bar(m,{2.46f,1.58f,s*.17f},{3.09f,1.29f,s*.12f},.046f,.052f,silver);
        bar(m,{2.36f,1.35f,s*.6f},{3.08f,1.1f,s*.39f},.055f,.056f,silver);
        bevel(m,{-.38f,.52f,s*.68f},{2.6f,.44f,.5f},.22f,skin.dark,.14f);
        // High, slightly swept wing with a separate flap, painted tip and navigation light.
        plate(m,{1.28f,1.44f,0},{.29f,1.37f,s*4.02f},{-.68f,1.37f,s*4.02f},{-.95f,1.44f,0},.16f,skin.team,skin.dark);
        plate(m,{.56f,1.555f,s*2.95f},{.45f,1.555f,s*3.32f},{-.72f,1.555f,s*3.32f},{-.76f,1.555f,s*2.95f},.025f,ivory,silver);
        plate(m,{.36f,1.55f,s*3.7f},{.29f,1.55f,s*4.01f},{-.69f,1.55f,s*4.01f},{-.71f,1.55f,s*3.7f},.03f,skin.trim,skin.dark);
        bar(m,{-.71f,1.61f,s*.89f},{-.51f,1.55f,s*3.86f},.045f,.022f,skin.dark);
        bar(m,{1.06f,1.57f,s*.78f},{.31f,1.52f,s*3.94f},.065f,.06f,silver);
        orb(m,{.16f,1.49f,s*4.02f},{.12f,.075f,.075f},s<0?scarlet:0x68f7ac,6,4);
        float z=s*1.84f;
        cone(m,{-.81f,1.22f,z},{.54f,1.22f,z},.19f,.46f,silver,12);
        rod(m,{.53f,1.22f,z},{1.4f,1.22f,z},.46f,skin.team,12);
        rod(m,{1.37f,1.22f,z},{1.57f,1.22f,z},.469f,ivory,12);
        rod(m,{1.56f,1.22f,z},{1.64f,1.22f,z},.398f,night,12);
        cone(m,{1.63f,1.22f,z},{1.95f,1.22f,z},.19f,.04f,skin.trim);
        rod(m,{-.875f,1.22f,z},{-.79f,1.22f,z},.17f,night);
        // Raised twin fins, leaving the cargo bay clear.
        plate(m,{-2.22f,1.33f,0},{-2.91f,1.36f,s*1.8f},{-3.61f,1.36f,s*1.8f},{-3.3f,1.33f,0},.15f,ivory,iron);
        float fin=s*1.34f;
        for(float f:{fin-.052f,fin+.052f}){
            quad(m,{-2.45f,1.34f,f},{-3.13f,2.55f,f},{-3.65f,2.55f,f},{-3.42f,1.34f,f},skin.team);
            quad(m,{-2.97f,2.24f,f+s*.006f},{-3.07f,2.42f,f+s*.006f},{-3.63f,2.42f,f+s*.006f},{-3.59f,2.24f,f+s*.006f},skin.trim);
        }
        bar(m,{-2.45f,1.34f,fin},{-3.13f,2.55f,fin},.11f,.05f,skin.dark);
        box(m,{-3.39f,2.56f,fin},{.54f,.055f,.116f},skin.light);
    }
    box(m,{-.03f,1.67f,0},{1.24f,.07f,.24f},skin.team);
    box(m,{-.03f,1.68f,0},{.25f,.067f,1.1f},skin.team);
    return m;
}
Mesh propeller(){
    Mesh m;
    for(int i=0;i<4;i++){
        float a=pi*i*.5f;
        V dir{0,std::sin(a),std::cos(a)},t{0,std::cos(a),-std::sin(a)};
        bar(m,dir*.13f,dir*.87f+t*.095f,.077f,.097f,night);
        bar(m,dir*.87f+t*.095f,dir*1.01f+t*.118f,.08f,.098f,white);
    }
    return m;
}
Mesh fuelDrum(){
    Mesh m;
    rod(m,{0,.06f,0},{0,1.69f,0},.665f,0xd42815,20);
    for(float h:{.065f,.54f,1.26f,1.7f}){
        rod(m,{0,h-.051f,0},{0,h+.051f,0},.714f,0x592f25,20);
        rod(m,{0,h+.011f,0},{0,h+.061f,0},.72f,h<.1f||h>1.6f?iron:0xffbf43,20);
    }
    rod(m,{0,1.71f,0},{0,1.774f,0},.604f,scarlet,20);
    rod(m,{.31f,1.75f,-.19f},{.31f,1.82f,-.19f},.118f,night,10);
    rod(m,{-.33f,1.75f,.17f},{-.33f,1.79f,.17f},.072f,zinc,8);
    for(float y:{.39f,1.36f})rod(m,{0,y,0},{0,y+.09f,0},.671f,white,20);
    for(int i=0;i<4;i++){
        float a=i*pi*.5f;
        V n{std::sin(a),0,std::cos(a)},s{std::cos(a),0,-std::sin(a)},u{0,1,0},c=n*.67f+u*.883f;
        quad(m,c+s*.3f,c+u*.308f,c-s*.3f,c-u*.308f,0xffdd81);
        c=c+n*.008f;
        tri(m,c-s*.12f-u*.095f,c+s*.125f-u*.095f,c+s*.038f+u*.158f,night);
        tri(m,c-s*.117f-u*.071f,c+u*.037f,c-s*.092f+u*.088f,night);
    }
    return m;
}

namespace {
void customs(Mesh& m,Color accent){
    // Stone quay office with two arcades and a glazed copper clock lantern.
    bevel(m,{0,1.42f,-.14f},{5.46f,2.49f,3.61f},.17f,0xe0be87,.11f);
    for(float z:{-1.94f,1.67f}){
        for(float x:{-2.13f,-1.07f,0.f,1.07f,2.13f}){
            box(m,{x,1.15f,z},{.68f,1.65f,.084f},night);
            box(m,{x,1.39f,z},{.54f,1.1f,.102f},glass);
            box(m,{x,1.97f,z},{.82f,.13f,.18f},white);
            box(m,{x,1.64f,z},{.54f,.052f,.12f},white);
        }
        box(m,{0,2.23f,z},{5.51f,.19f,.19f},accent);
        for(float x:{-2.59f,-1.6f,-.53f,.53f,1.6f,2.59f}){
            box(m,{x,1.19f,z},{.19f,1.95f,.25f},white);
            box(m,{x,.47f,z},{.29f,.56f,.35f},stone);
        }
    }
    for(float x:{-2.73f,2.73f}){
        for(float z:{-1.34f,-.24f,.87f}){
            box(m,{x,1.36f,z},{.07f,1.25f,.7f},glass);
            box(m,{x,1.37f,z},{.09f,.08f,.75f},white);
        }
    }
    bevel(m,{0,2.55f,-.12f},{5.78f,.27f,3.97f},.22f,white,.07f);
    bevel(m,{0,2.87f,-.12f},{5.71f,.46f,3.84f},.16f,green,.37f);
    for(float x:{-2.22f,-1.72f,-1.22f,1.22f,1.72f,2.22f})
        box(m,{x,3.11f,-.12f},{.075f,.039f,3.05f},0x5da098);
    bevel(m,{0,2.77f,.59f},{1.86f,3.53f,1.83f},.09f,0xffe3b8);
    bevel(m,{0,3.26f,.59f},{2.05f,.16f,1.99f},.075f,accent);
    for(int i=0;i<4;i++){
        float a=i*pi*.5f;
        V n{std::sin(a),0,std::cos(a)},s{std::cos(a),0,-std::sin(a)},c=V{0,3.93f,.59f}+n*.935f;
        rod(m,c,c+n*.074f,.53f,iron,20);c=c+n*.076f;
        rod(m,c,c+n*.038f,.444f,0xffeba5,20);c=c+n*.052f;
        rod(m,c,c+V{0,.357f,0},.041f,night,6);
        rod(m,c,c+s*.222f+V{0,.083f,0},.044f,night,6);
    }
    bevel(m,{0,4.59f,.59f},{2.12f,.19f,2.09f},.1f,white,.045f);
    cone(m,{0,4.68f,.59f},{0,5.53f,.59f},1.28f,.24f,green,8);
    orb(m,{0,5.57f,.59f},{.16f,.19f,.16f},amber);
    for(float z:{1.96f,2.24f})box(m,{0,z>2?.12f:.24f,z},{2.14f,.22f,.32f},stone);
    for(float x:{-1.1f,1.1f})bar(m,{x,.22f,1.86f},{x,2.02f,1.86f},.095f,.095f,iron);
    bevel(m,{0,2.03f,1.83f},{2.56f,.17f,1.14f},.06f,accent,.053f);
}
void warehouse(Mesh& m,Color accent){
    constexpr Color brick=0xb55e38,roof=0x97412a;
    bevel(m,{0,1.36f,-.42f},{5.53f,2.27f,3.46f},.09f,brick,.085f);
    for(float side:{-1.f,1.f}){
        float x=side*1.4f;
        box(m,{x,1.21f,1.33f},{2.2f,1.91f,.11f},night);
        box(m,{x,1.31f,1.4f},{1.92f,1.61f,.093f},zinc);
        for(int i=0;i<6;i++)box(m,{x,.65f+i*.26f,1.47f},{1.9f,.056f,.068f},iron);
        box(m,{x,2.23f,1.4f},{2.11f,.17f,.19f},accent);
        tri(m,{side*2.76f,2.4f,-2.16f},{side*2.76f,3.82f,-.42f},{side*2.76f,2.4f,1.32f},brick);
        for(float z:{-1.13f,.29f}){
            box(m,{side*2.77f,1.54f,z},{.066f,.88f,1.07f},night);
            box(m,{side*2.812f,1.6f,z},{.064f,.61f,.89f},glass);
            box(m,{side*2.86f,1.61f,z},{.047f,.61f,.069f},stone);
        }
        rod(m,{side*2.76f,2.9f,-.42f},{side*2.81f,2.9f,-.42f},.27f,night,12);
        bar(m,{0,3.8f,-.42f},{0,2.45f,-.42f+side*1.97f},5.82f,.15f,roof);
        for(int i=-8;i<=8;i++){
            float l=i*.349f;
            bar(m,{l,3.93f,-.42f},{l,2.58f,-.42f+side*1.97f},.068f,.066f,0xe88345);
        }
        bar(m,{-2.93f,2.46f,-.42f+side*1.97f},{2.93f,2.46f,-.42f+side*1.97f},.13f,.14f,white);
    }
    box(m,{0,3.94f,-.42f},{5.99f,.15f,.24f},accent);
    for(float x:{-1.36f,1.36f}){
        box(m,{x,3.88f,-.42f},{1.16f,.64f,.75f},iron);
        box(m,{x,3.99f,-.42f},{1.2f,.15f,.79f},0x8bc3ca);
        bevel(m,{x,4.24f,-.42f},{1.4f,.18f,1},.11f,0xc96e3c,.073f);
    }
    for(float x:{-2.68f,0.f,2.68f})box(m,{x,1.35f,1.33f},{.19f,2.23f,.21f},stone);
    crate(m,{-2.14f,.61f,1.95f},0xe2a550);crate(m,{-1.31f,.61f,2},0xbe733d);
    crate(m,{-1.83f,1.33f,1.95f},0xe3b75f);crate(m,{2.25f,.61f,1.94f},0xd38f4b);
}
void terminal(Mesh& m,Color accent){
    // Ticket hall with a glazed barrel vault and a cantilevered arrivals canopy.
    bevel(m,{0,1.26f,-.41f},{5.37f,2.11f,3.44f},.27f,glass,.14f);
    for(float y:{.48f,1.64f,2.23f})bevel(m,{0,y,-.41f},{5.53f,.112f,3.57f},.31f,white);
    for(int i=-3;i<=3;i++)box(m,{.78f*i,1.32f,-.41f},{.092f,1.99f,3.52f},iron);
    for(float s:{-1.f,1.f}){
        for(int i=0;i<5;i++)box(m,{s*2.72f,1.38f,-1.65f+i*.63f},{.12f,2.12f,.069f},white);
        box(m,{s*2.35f,1.2f,2.13f},{.12f,2.03f,.12f},zinc);
        box(m,{s*.68f,1.13f,1.38f},{1.13f,1.68f,.144f},night);
        box(m,{s*.68f,1.18f,1.47f},{.94f,1.54f,.093f},0x62b5bd);
    }
    bevel(m,{0,2.17f,1.65f},{5.86f,.2f,1.56f},.36f,accent,.07f);
    bevel(m,{0,2.35f,-.42f},{5.83f,.25f,3.93f},.22f,white,.083f);
    for(int i=0;i<12;i++){
        float a=i*pi/12,b=(i+1)*pi/12;
        auto arc=[](float x,float t){return V{x,2.41f+1.41f*std::sin(t),-.42f+1.73f*std::cos(t)};};
        quad(m,arc(-2.72f,a),arc(2.72f,a),arc(2.72f,b),arc(-2.72f,b),i==5||i==6?0xa9efe6:i%3?0x338998:0x226678);
        for(float x:{-2.72f,-1.39f,0.f,1.39f,2.72f})bar(m,arc(x,a),arc(x,b),.123f,.18f,white);
        for(float x:{-2.68f,2.68f})tri(m,{x,2.41f,-.42f},arc(x,a),arc(x,b),glass);
    }
    for(float x:{-2.29f,2.29f}){
        rod(m,{x,2.37f,.91f},{x,4.46f,.91f},.048f,iron);
        box(m,{x+.27f,4.17f,.91f},{.55f,.38f,.047f},accent);
    }
    box(m,{0,.196f,2},{3.34f,.18f,.72f},stone);
}
}
Mesh missionHouse(int variant,int side){
    Mesh m;
    auto accent=side<0?amber:paint(side).team;
    bevel(m,{0,.113f,0},{6,.24f,5},.19f,iron,.07f);
    bevel(m,{0,.207f,0},{5.88f,.12f,4.88f},.17f,stone,.035f);
    if(!variant)customs(m,accent);
    else if(variant==1)warehouse(m,accent);
    else terminal(m,accent);
    if(side>=0){
        rod(m,{-2.49f,.25f,1.74f},{-2.49f,4.69f,1.74f},.061f,night);
        box(m,{-1.81f,4.17f,1.74f},{1.41f,.88f,.071f},accent);
        box(m,{-1.64f,4.17f,1.74f},{.17f,.88f,.087f},white);
        orb(m,{-2.49f,4.71f,1.74f},{.11f,.11f,.11f},amber);
    }
    return m;
}
}

namespace forge::art {
Mesh freightPier(bool west){
    Mesh m;
    float direction=west?1.f:-1.f;
    bevel(m,{0,-.36f,0},{4.4f,1.01f,16},.32f,0x43525b,.09f);
    for(int i=0;i<8;i++){
        float z=-7+2.f*i;
        box(m,{0,.17f,z},{4.25f,.09f,1.97f},i%3==0?0x96968e:0x8b8980);
        for(float side:{-1.f,1.f}){
            box(m,{side*1.94f,.245f,z},{.16f,.03f,1.96f},amber);
            bevel(m,{side*2.22f,-.09f,z},{.33f,1.04f,.56f},.08f,night,.04f);
            if(i%2==0){
                rod(m,{side*1.68f,.21f,z},{side*1.68f,.69f,z},.14f,iron);
                rod(m,{side*1.68f,.64f,z},{side*1.68f,.74f,z},.21f,amber);
            }
        }
    }
    auto container=[&](float x,float z,float y,Color tint){
        V p{x,y+.56f,z};
        bevel(m,p,{1.35f,1.13f,3.1f},.07f,tint,.06f);
        for(float dx:{-.6f,.6f}){
            box(m,p+V{dx,.56f,0},{.086f,.07f,3.f},zinc);
            box(m,p+V{dx,0,1.56f},{.075f,1.04f,.08f},white);
        }
        for(int i=0;i<10;++i)box(m,p+V{0,.56f,.302f*i-1.37f},{1.02f,.04f,.078f},tint);
        box(m,p+V{0,0,1.56f},{.05f,1.06f,.05f},iron);
        box(m,p+V{.27f,.23f,1.57f},{.3f,.19f,.046f},white);
    };
    container(-.83f,-5.9f,.23f,0x296487);container(.79f,-5.9f,.23f,0x9a4636);
    container(.79f,-5.9f,1.38f,west?green:0xd99b48);
    container(-.83f,-2.48f,.23f,0x25877d);container(-.83f,-2.48f,1.38f,0xb3432f);
    crate(m,{.62f,.57f,-3.47f},0xc38d53);crate(m,{.75f,.57f,-2.6f},0xd0a16a);
    // A twin-track lattice crane with counterweight, slung hook and cabin.
    V hub{0,3.85f,3.3f};
    for(float x:{-1.42f,1.42f}){
        box(m,{x,.26f,3.3f},{.19f,.11f,8.4f},night);
        for(float z:{-1.42f,1.42f}){
            box(m,{x,.45f,3.3f+z},{.51f,.32f,1.52f},iron);
            bar(m,{x,.56f,3.3f+z},hub+V{x*.45f,0,z*.48f},.32f,.31f,amber);
            bar(m,{x,.87f,3.3f+z},hub+V{x*.45f,-.41f,-z*.45f},.115f,.14f,0xbe6723);
        }
    }
    bevel(m,hub,{2.92f,.44f,2.4f},.28f,0xe2912e,.12f);
    rod(m,hub+V{0,.21f,0},hub+V{0,.63f,0},.87f,iron,14);
    auto pivot=hub+V{0,.9f,0};
    bevel(m,pivot,{2.3f,.71f,1.95f},.18f,amber,.1f);
    V cab=pivot+V{.68f*direction,.74f,.43f};
    bevel(m,cab,{1.2f,.99f,1.04f},.13f,0xf0a132,.1f);
    bevel(m,cab+V{0,.11f,0},{1.245f,.48f,1.089f},.12f,glass);
    box(m,cab+V{0,.5f,0},{1.3f,.1f,1.09f},white);
    box(m,pivot+V{-direction*1.35f,.27f,0},{1.14f,1.08f,1.91f},iron);
    V beam=pivot+V{0,1.05f,-.4f};
    V end=beam+V{direction*5.65f,1.49f,0};
    for(float z:{-.38f,.38f}){
        V off{0,0,z};
        bar(m,beam+off,end+off,.16f,.16f,amber);
        bar(m,beam+off+V{0,.71f,0},end+off+V{0,.71f,0},.14f,.14f,amber);
        for(int i=0;i<8;++i){
            auto a=beam+off+(end-beam)*(i/8.f),b=beam+off+(end-beam)*((i+1)/8.f);
            bar(m,a+V{0,i%2?.68f:0.f,0},b+V{0,i%2?0.f:.68f,0},.09f,.09f,0xd58731);
        }
        V peak=beam+off+V{-direction,2.77f,0};
        bar(m,peak,beam+off,.14f,.16f,amber);
        rod(m,peak,end+off,.041f,iron,6);
        rod(m,peak,pivot+off+V{-1.6f*direction,.56f,0},.057f,night,6);
        rod(m,end+off,end+off+V{0,-3.12f,0},.026f,night,6);
    }
    box(m,end+V{0,-3.23f,0},{.5f,.44f,1.13f},amber);
    box(m,end+V{0,-3.28f,0},{.54f,.12f,1.16f},night);
    return m;
}
Mesh portStandard(int status){
    Mesh m;
    Color cloth=status==0?0xfbfdfd:status==1?0xff852d:0x2887da;
    rod(m,{0,0,0},{0,7.1f,0},.072f,iron);
    orb(m,{0,7.15f,0},{.13f,.13f,.13f},amber);
    auto at=[](float x,float y){return V{x,6.96f-y-.075f*x+.056f*std::sin(3*x),.16f*std::sin(x*3.f)};};
    for(int i=0;i<12;i++){
        float a=i*.21f,b=a+.211f;
        quad(m,at(a,0),at(a,1.23f),at(b,1.23f),at(b,0),cloth);
        quad(m,at(a,1.23f),at(a,1.43f),at(b,1.43f),at(b,1.23f),status==1?night:0x2d6373);
        if(i==2||i==3)quad(m,at(a,.27f)+V{0,0,.012f},at(a,.94f)+V{0,0,.012f},
            at(b,.94f)+V{0,0,.012f},at(b,.27f)+V{0,0,.012f},status==0?0x2788af:white);
    }
    return m;
}
}
