#include "wing.hpp"
#include <array>
#include <cmath>
#include <initializer_list>
#include <numbers>

namespace forge::art {
namespace {

constexpr Color bone=0xe9e5d6, graphite=0x253040, mint=0x4ef1ce, bronze=0xf8b53b;
constexpr Color black=0x101b25, slate=0x455974, steel=0x88a2b1, glass=0x124c62, shine=0x238391, ice=0xbcffea;
constexpr std::array<float,2> sides{-1.f,1.f};
constexpr V xAxis{1,0,0},yAxis{0,1,0},zAxis{0,0,1};
constexpr float pi=std::numbers::pi_v<float>;
using Ring=std::array<V,8>;

// All longitudinal sections are closed and individually cambered. The narrow
// dorsal facets carry team color while the leading ridges expose the ceramic skin.
struct Section {
    float x,y,z,w,h;
    V center() const {return {x,y,z};}
    Ring rim() const {
        return {{{x,y+h,z-.48f*w},{x,y+h,z+.48f*w},{x,y+.36f*h,z+w},{x,y-.39f*h,z+w},
            {x,y-h,z+.53f*w},{x,y-h,z-.53f*w},{x,y-.39f*h,z-w},{x,y+.36f*h,z-w}}};
    }
};

// Cross sections progress from wing root to tip. Reversing the vertex order on
// the port wing keeps normals outside, even when the trailing edge folds over.
struct Rib {
    float span,back,front,y,h;
    V center(float s) const {return {(back+front)*.5f,y,s*span};}
    Ring rim(float s) const {
        float z=s*span,chord=front-back;
        return {{{front,y,z},{front-.23f*chord,y+h,z},{back+.296f*chord,y+.84f*h,z},
            {back+.066f*chord,y+.43f*h,z},{back,y-.22f*h,z},{back+.199f*chord,y-.694f*h,z},
            {front-.267f*chord,y-h,z},{front-.065f*chord,y-.561f*h,z}}};
    }
};

void cap(Mesh& m,const Ring& rim,V mid,Color tone,bool invert) {
    for(int i=0;i<8;i++){
        V a=rim[i],b=rim[(i+1)%8];
        if(invert)tri(m,mid,b,a,tone);else tri(m,mid,a,b,tone);
    }
}

void bridge(Mesh& m,const Ring& a,const Ring& b,std::array<Color,8> palette,bool invert) {
    for(int i=0;i<8;i++){
        int j=(i+1)%8;
        if(invert)quad(m,a[j],a[i],b[i],b[j],palette[i]);
        else quad(m,a[i],a[j],b[j],b[i],palette[i]);
    }
}

void body(Mesh& m,Color roof,Color edge,Color keel,std::initializer_list<Section> path) {
    auto q=path.begin();
    auto a=q->rim();
    cap(m,a,q->center(),keel,true);
    while(++q!=path.end()){
        auto b=q->rim();
        bridge(m,a,b,{roof,edge,roof,keel,keel,keel,roof,edge},false);
        a=b;
    }
    cap(m,a,(q-1)->center(),edge,false);
}

void wing(Mesh& m,float s,Color c,Color leading,Color aft,std::initializer_list<Rib> path) {
    auto q=path.begin();
    auto a=q->rim(s);
    cap(m,a,q->center(s),aft,s>0);
    while(++q!=path.end()){
        auto b=q->rim(s);
        bridge(m,a,b,{leading,c,aft,aft,graphite,graphite,aft,leading},s<0);
        a=b;
    }
    cap(m,a,(q-1)->center(s),leading,s<0);
}

void cockpit(Mesh& m,Paint p,V c,float l,float w,float h){
    auto f=[&](float x,float y,float a,float b)->Section{
        return {c.x+x*l,c.y+y*h,c.z,a*w,b*h};
    };
    body(m,p.dark,bone,graphite,{f(-.593f,.132f,.259f,.331f),f(-.245f,.213f,.547f,.521f),
        f(.087f,.208f,.527f,.416f),f(.56f,.066f,.116f,.164f)});
    body(m,glass,shine,black,{f(-.361f,.567f,.252f,.211f),f(-.134f,.638f,.45f,.362f),
        f(.187f,.53f,.403f,.342f),f(.48f,.204f,.115f,.137f)});
    for(float s:sides)
        bar(m,c+V{-.087f*l,.784f*h,.435f*s*w},c+V{.219f*l,.634f*h,.373f*s*w},.033f,.047f,mint);
    bar(m,c+V{-.469f*l,.503f*h,0},c+V{-.193f*l,.958f*h,0},.112f,.087f,bone);
}

void fin(Mesh& m,Paint p,float s,V c,float l,float h,float sweep) {
    // Pitched, outward-canted fins, with a gold cap on the trailing segment.
    auto f=[&](float x,float y,float z)->V{return c+V{x*l,y*h,s*z*sweep};};
    V a=f(-.41f,0,0),b=f(.54f,.015f,0),d=f(-.74f,1,1),e=f(-.418f,.911f,.886f);
    V u=zAxis*(s*.061f),v=zAxis*(s*.027f);
    auto panel=[&](V v1,V v2,V v3,V v4,Color color){
        if(s>0)quad(m,v1,v2,v3,v4,color);
        else quad(m,v4,v3,v2,v1,color);
    };
    panel(a+u,b+u,e+v,d+v,p.team);
    panel(a-u,d-v,e-v,b-u,p.dark);
    panel(a-u,b-u,b+u,a+u,graphite);
    panel(b-u,e-v,e+v,b+u,bone);
    panel(e-v,d-v,d+v,e+v,bronze);
    panel(d-v,a-u,a+u,d+v,p.light);
    bar(m,f(-.49f,.911f,.907f),f(-.65f,.961f,.96f),.087f,.058f,bronze);
}

void jet(Mesh& m,Paint p,V c,float l,float r,bool white=false) {
    auto frame=[&](float x,float y,float w,float h)->Section{
        return {c.x+l*x,c.y+r*y,c.z,r*w,r*h};
    };
    body(m,white?bone:p.team,white?p.team:bone,p.dark,{
        frame(-.434f,.049f,.697f,.749f),frame(-.244f,.073f,1.f,1.f),
        frame(.211f,.052f,1.044f,.942f),frame(.489f,-.059f,.777f,.816f)});
    auto n=[&](float x)->V{return c+xAxis*(x*l);};
    cone(m,n(-.376f),n(-.524f),r*.891f,r*.754f,graphite,10);
    rod(m,n(-.485f),n(-.538f),r*.623f,mint,10);
    rod(m,n(-.529f),n(-.555f),r*.379f,black,10);
    V front=n(.489f)-yAxis*(.07f*r);
    rod(m,front-xAxis*.082f,front+xAxis*.027f,r*.749f,black,10);
    rod(m,front,front+xAxis*.039f,r*.514f,slate,8);
    rod(m,front+xAxis*.03f,front+xAxis*.053f,r*.266f,mint,8);
    for(float x:{-.173f,-.05f,.073f})
        box(m,n(x)+yAxis*(r*1.025f),{l*.061f,r*.132f,r*.777f},graphite);
}

void store(Mesh& m,Paint p,V tip,float l,float r,Color trim) {
    auto at=[&](float d){return tip-xAxis*(l*d);};
    cone(m,at(.243f),tip,r,.29f*r,trim,8);
    rod(m,at(.836f),at(.236f),r,bone,8);
    rod(m,at(.436f),at(.328f),r*1.07f,p.team,8);
    cone(m,at(.993f),at(.818f),r*.683f,r,slate,8);
    rod(m,at(1),at(.964f),r*.492f,mint,8);
    for(float s:sides)
        bar(m,at(.798f)+zAxis*(.563f*r*s),at(.966f)+zAxis*(1.73f*r*s),r*.828f,r*.341f,p.dark);
}

void interceptor(Mesh& m,Paint p) {
    // Split delta with forward canards and a pair of low, shrouded engines.
    body(m,p.team,bone,p.dark,{{-1.384f,.409f,0,.134f,.118f},{-.686f,.359f,0,.368f,.281f},
        {.089f,.321f,0,.376f,.321f},{.855f,.327f,0,.285f,.243f},
        {1.498f,.287f,0,.139f,.106f},{1.835f,.315f,0,.041f,.038f}});
    cockpit(m,p,{.641f,.483f,0},1.257f,.511f,.41f);
    for(float s:sides){
        wing(m,s,p.team,bone,p.dark,{{.132f,-.846f,.933f,.418f,.133f},
            {.581f,-1.246f,.547f,.421f,.132f},{.95f,-1.221f,.083f,.428f,.093f},
            {1.386f,-1.078f,-.492f,.527f,.062f},{1.551f,-1.267f,-.92f,.656f,.036f}});
        wing(m,s,p.team,bone,p.dark,{{.151f,.4f,1.271f,.374f,.083f},
            {.716f,.25f,.514f,.398f,.039f},{.819f,.177f,.233f,.429f,.018f}});
        V c={-.793f,.402f,.414f*s};
        jet(m,p,c,1.789f,.293f);
        fin(m,p,s,{-.985f,.608f,.452f*s},1.048f,.498f,.339f);
        bar(m,{-.283f,.32f,1.111f*s},{-.342f,.452f,1.121f*s},.117f,.27f,graphite);
        store(m,p,{.22f,.25f,1.13f*s},1.161f,.086f,mint);
        bar(m,{-.944f,.531f,1.04f*s},{-.898f,.57f,1.338f*s},.103f,.058f,bronze);
        bar(m,{-.169f,.523f,.883f*s},{-.649f,.56f,1.261f*s},.068f,.047f,mint);
    }
    box(m,{1.792f,.317f,0},{.076f,.079f,.099f},bronze);
}

void rotorHead(Mesh& m,Paint p) {
    rod(m,{0,1.456f,0},{0,1.612f,0},.171f,graphite,12);
    cone(m,{0,1.587f,0},{0,1.664f,0},.189f,.101f,p.team,10);
    rod(m,{0,1.641f,0},{0,1.668f,0},.069f,mint,10);
    Mesh blade;
    wing(blade,1,p.dark,steel,graphite,{{.073f,-.07f,.07f,1.559f,.047f},
        {.475f,-.155f,.118f,1.548f,.039f},{1.169f,-.269f,-.052f,1.543f,.035f},
        {1.584f,-.421f,-.242f,1.552f,.026f}});
    wing(blade,1,bone,mint,p.team,{{1.543f,-.415f,-.232f,1.555f,.032f},
        {1.687f,-.514f,-.326f,1.57f,.028f},{1.728f,-.572f,-.442f,1.583f,.021f}});
    for(int i=0;i<4;i++)append(m,blade,{0,0,0},i*pi*.5f+.213f);
}

void gunship(Mesh& m,Paint p) {
    body(m,p.team,bone,p.dark,{{-1.041f,.697f,0,.225f,.216f},{-.389f,.66f,0,.512f,.424f},
        {.371f,.589f,0,.533f,.413f},{1.102f,.547f,0,.328f,.332f},
        {1.452f,.464f,0,.166f,.155f}});
    cockpit(m,p,{.711f,.78f,0},1.281f,.751f,.442f);
    body(m,graphite,p.team,p.dark,{{-.697f,.949f,0,.218f,.118f},
        {-.168f,1.069f,0,.398f,.232f},{.404f,1.052f,0,.214f,.093f}});
    cone(m,{0,1.249f,0},{0,1.397f,0},.25f,.145f,slate,10);
    rod(m,{0,1.37f,0},{0,1.501f,0},.115f,mint,10);
    for(float s:sides){
        body(m,p.team,bone,p.dark,{{-1.879f,.93f,.59f*s,.084f,.067f},
            {-1.214f,.798f,.527f*s,.137f,.134f},{-.687f,.733f,.364f*s,.188f,.181f},
            {-.149f,.671f,.295f*s,.138f,.123f}});
        fin(m,p,s,{-1.544f,.936f,.541f*s},.54f,.418f,.236f);
        wing(m,s,p.team,bone,p.dark,{{.315f,-.685f,.714f,.688f,.152f},
            {.813f,-.31f,.58f,.635f,.119f},{1.123f,-.215f,.369f,.552f,.066f}});
        jet(m,p,{-.312f,.866f,.486f*s},1.108f,.229f);
        rod(m,{-.271f,.482f,.931f*s},{.523f,.482f,.931f*s},.182f,p.dark,8);
        rod(m,{.483f,.482f,.931f*s},{.56f,.482f,.931f*s},.172f,bone,8);
        for(float t:sides)for(float h:sides){
            V a={.539f,.482f+.055f*t,(.931f+.057f*h)*s};
            rod(m,a,a+xAxis*.046f,.041f,black,6);
        }
        bevel(m,{.036f,.053f,.412f*s},{1.716f,.106f,.112f},.046f,graphite);
        bar(m,{.859f,.055f,.412f*s},{1.078f,.152f,.415f*s},.11f,.101f,bone);
        for(float x:{-.491f,.493f})
            bar(m,{x,.058f,.414f*s},{x+.061f,.392f,.327f*s},.079f,.093f,steel);
    }
    bevel(m,{1.279f,.293f,0},{.449f,.261f,.371f},.071f,graphite,.037f);
    rod(m,{1.411f,.255f,0},{1.801f,.255f,0},.079f,steel,8);
    rod(m,{1.727f,.255f,0},{1.82f,.255f,0},.091f,black,8);
    box(m,{1.505f,.325f,0},{.076f,.049f,.118f},mint);
}

void bomber(Mesh& m,Paint p) {
    body(m,p.team,bone,p.dark,{{-1.466f,.44f,0,.234f,.127f},
        {-.923f,.469f,0,.561f,.287f},{.106f,.436f,0,.687f,.436f},
        {1.136f,.477f,0,.437f,.304f},{1.889f,.407f,0,.234f,.153f},{2.105f,.401f,0,.065f,.064f}});
    cockpit(m,p,{1.086f,.711f,0},1.429f,.712f,.413f);
    for(float s:sides){
        wing(m,s,p.team,bone,p.dark,{{.203f,-1.21f,1.837f,.552f,.221f},
            {.785f,-1.771f,1.212f,.558f,.241f},{1.022f,-1.424f,.934f,.531f,.171f},
            {1.453f,-1.754f,.47f,.512f,.167f},{1.758f,-1.423f,.114f,.507f,.124f},
            {2.153f,-1.813f,-.281f,.542f,.082f},{2.5f,-1.617f,-.898f,.589f,.053f}});
        V nacelle={-.822f,.705f,.891f*s};
        jet(m,p,nacelle,2.23f,.328f,true);
        fin(m,p,s,{-.972f,.94f,.904f*s},.958f,.282f,.31f);
        // Recessed bomb doors and sequential release lights mark the two racks.
        bevel(m,{.13f,.145f,.28f*s},{1.649f,.19f,.281f},.055f,graphite);
        rod(m,{.13f,.128f,.28f*s},{.13f,.035f,.28f*s},.092f,bronze,8);
        for(int i=0;i<3;i++) {
            V a={-.128f-.228f*i,.677f,(1.459f+.09f*i)*s};
            bar(m,a,a+V{-.331f,-.041f,.317f*s},.109f,.072f,i?bone:mint);
        }
        bar(m,{-1.396f,.634f,2.263f*s},{-1.321f,.631f,2.452f*s},.194f,.07f,bronze);
        bar(m,{.838f,.719f,.807f*s},{.282f,.637f,1.271f*s},.106f,.089f,mint);
    }
    for(float s:sides)bar(m,{-.307f,.829f,.055f*s},{-.822f,.774f,.37f*s},.147f,.072f,bone);
}

void scanner(Mesh& m,Paint p,bool large) {
    if(!large){
        // Two swept antenna blades give the short-range scanner a broken ring.
        rod(m,{0,1.257f,0},{0,1.522f,0},.104f,graphite,10);
        cone(m,{0,1.491f,0},{0,1.558f,0},.142f,.098f,mint,10);
        for(float s:sides) {
            wing(m,s,p.team,bone,p.dark,{{.029f,-.124f,.124f,1.441f,.053f},
                {.38f,-.214f,.082f,1.443f,.058f},{.641f,-.298f,-.134f,1.468f,.052f}});
            bar(m,{-.081f,1.47f,.264f*s},{-.246f,1.479f,.625f*s},.093f,.074f,mint);
            box(m,{-.214f,1.478f,.621f*s},{.184f,.091f,.091f},bronze);
        }
        return;
    }
    // Open annular radome with a triple asymmetric scanning array.
    rod(m,{0,1.539f,0},{0,1.934f,0},.235f,p.dark,12);
    cone(m,{0,1.861f,0},{0,2.013f,0},.313f,.201f,bone,12);
    cone(m,{0,1.984f,0},{0,2.052f,0},.19f,.143f,mint,12);
    for(int i=0;i<24;i++){
        auto radial=[](int k,float r,float y)->V{
            float a=pi*(k%24)/12;
            return {r*std::cos(a),y,r*std::sin(a)};
        };
        auto band=[&](float r0,float h0,float r1,float h1,Color color) {
            quad(m,radial(i,r0,h0),radial(i+1,r0,h0),
                 radial(i+1,r1,h1),radial(i,r1,h1),color);
        };
        band(.893f,1.792f,.956f,1.96f,bone);
        band(.956f,1.96f,1.116f,1.976f,i%8==2?bronze:p.team);
        band(1.116f,1.976f,1.194f,1.891f,bone);
        band(1.194f,1.891f,1.194f,1.817f,i%8==2?bronze:mint);
        band(1.194f,1.817f,1.103f,1.753f,p.dark);
        band(1.103f,1.753f,.893f,1.792f,graphite);
    }
    Mesh arm;
    wing(arm,1,p.team,bone,p.dark,{{.128f,-.214f,.168f,1.879f,.103f},
        {.614f,-.316f,.091f,1.861f,.072f},{.924f,-.357f,-.057f,1.868f,.067f}});
    bar(arm,{-.061f,1.949f,.314f},{-.222f,1.913f,.818f},.073f,.058f,mint);
    for(int i=0;i<3;i++)append(m,arm,{0,0,0},i*(2*pi/3));
}

void seeker(Mesh& m,Paint p) {
    body(m,p.team,bone,p.dark,{{-1.681f,.59f,0,.109f,.068f},{-1.072f,.504f,0,.18f,.182f},
        {-.474f,.487f,0,.382f,.345f},{.263f,.442f,0,.454f,.442f},
        {1.289f,.494f,0,.344f,.323f},{1.715f,.485f,0,.078f,.117f}});
    cockpit(m,p,{1.006f,.669f,0},1.027f,.637f,.392f);
    cone(m,{0,.784f,0},{0,1.074f,0},.25f,.164f,p.dark,10);
    rod(m,{0,1.052f,0},{0,1.295f,0},.127f,steel,10);
    rod(m,{0,1.124f,0},{0,1.189f,0},.164f,mint,10);
    for(float s:sides){
        wing(m,s,p.team,bone,p.dark,{{.231f,-.772f,.764f,.643f,.151f},
            {.698f,-.479f,.721f,.612f,.114f},{1.346f,-.481f,.571f,.427f,.118f},
            {1.782f,-.813f,.182f,.618f,.078f},{1.976f,-.904f,-.522f,.856f,.044f}});
        wing(m,s,p.team,bone,p.dark,{{.027f,-1.476f,-.871f,.588f,.083f},
            {.677f,-1.61f,-1.393f,.713f,.039f}});
        fin(m,p,s,{-1.108f,.596f,.323f*s},.711f,.449f,.271f);
        jet(m,p,{-.074f,.619f,.808f*s},1.216f,.232f);
        body(m,p.team,bone,p.dark,{{-.895f,.558f,1.43f*s,.074f,.057f},
            {-.454f,.456f,1.42f*s,.147f,.143f},{.459f,.418f,1.41f*s,.159f,.164f},
            {.751f,.346f,1.403f*s,.079f,.067f}});
        box(m,{.154f,.279f,1.412f*s},{.716f,.165f,.138f},graphite);
        store(m,p,{.73f,.14f,1.41f*s},1.059f,.121f,bronze);
        bar(m,{-.619f,.748f,1.884f*s},{-.282f,.646f,1.774f*s},.087f,.073f,mint);
    }
}

void mariner(Mesh& m,Paint p) {
    body(m,p.team,bone,p.dark,{{-1.821f,.661f,0,.216f,.132f},{-.612f,.592f,0,.428f,.336f},
        {.338f,.486f,0,.402f,.486f},{1.416f,.501f,0,.327f,.303f},{2.2f,.381f,0,.044f,.042f}});
    cockpit(m,p,{.947f,.77f,0},1.53f,.578f,.422f);
    for(float s:sides){
        wing(m,s,p.team,bone,p.dark,{{.17f,-.896f,1.485f,.679f,.181f},
            {.837f,-1.166f,.866f,.633f,.178f},{1.211f,-.844f,.683f,.556f,.142f},
            {1.575f,-.594f,.836f,.683f,.094f},{1.959f,-.776f,.388f,.821f,.081f},
            {2.4f,-1.32f,-.62f,.919f,.051f}});
        body(m,p.team,bone,p.dark,{{-2.164f,.979f,.778f*s,.085f,.074f},
            {-1.18f,.797f,.69f*s,.156f,.148f},{.051f,.628f,.648f*s,.203f,.18f}});
        jet(m,p,{-.236f,.733f,.667f*s},2.107f,.322f,true);
        fin(m,p,s,{-1.614f,.952f,.743f*s},.776f,.62f,.279f);
        wing(m,s,p.team,bone,p.dark,{{.066f,-1.949f,-1.527f,.744f,.084f},
            {.79f,-2.199f,-1.413f,.963f,.109f},{1.215f,-2.061f,-1.798f,.933f,.044f}});
        // Twin low-slung torpedoes share the simulation's actual release points.
        bar(m,{-.511f,.384f,1.25f*s},{.409f,.439f,1.25f*s},.157f,.217f,graphite);
        store(m,p,{1.4f,.22f,1.25f*s},2.684f,.194f,bronze);
        rod(m,{-.979f,.22f,1.25f*s},{-.812f,.22f,1.25f*s},.159f,p.team,8);
        for(float x:{-.322f,-.551f})
            bar(m,{x,.86f,1.873f*s},{x-.36f,.951f,2.156f*s},.109f,.073f,x<-.4f?mint:bone);
        box(m,{-1.011f,.923f,2.37f*s},{.146f,.12f,.071f},bronze);
    }
    bar(m,{-1.683f,.815f,-.781f},{-1.683f,.815f,.781f},.197f,.141f,slate);
}

void sentinel(Mesh& m,Paint p) {
    body(m,p.team,bone,p.dark,{{-2.186f,.766f,0,.129f,.107f},{-1.429f,.658f,0,.295f,.246f},
        {-.558f,.551f,0,.527f,.551f},{.731f,.532f,0,.561f,.524f},
        {1.668f,.59f,0,.431f,.354f},{2.2f,.561f,0,.162f,.197f}});
    cockpit(m,p,{1.369f,.855f,0},1.337f,.811f,.481f);
    cone(m,{0,.916f,0},{0,1.264f,0},.368f,.233f,p.dark,12);
    rod(m,{0,1.241f,0},{0,1.602f,0},.194f,steel,12);
    rod(m,{0,1.433f,0},{0,1.501f,0},.208f,mint,12);
    for(float s:sides){
        wing(m,s,p.team,bone,p.dark,{{.297f,-1.445f,.591f,.742f,.182f},
            {1.228f,-1.286f,.612f,.641f,.169f},{1.788f,-.722f,.909f,.585f,.129f},
            {2.162f,-.248f,.756f,.608f,.091f},{2.594f,.097f,.623f,.816f,.046f}});
        wing(m,s,p.team,bone,p.dark,{{.127f,-2.013f,-1.018f,.677f,.123f},
            {.943f,-2.126f,-1.363f,.829f,.085f},{1.283f,-2.172f,-1.823f,.924f,.064f}});
        fin(m,p,s,{-1.591f,.836f,.948f*s},.777f,.659f,.221f);
        jet(m,p,{-.162f,.549f,1.388f*s},1.954f,.356f);
        body(m,bone,p.team,p.dark,{{-.518f,.716f,2.419f*s,.098f,.072f},
            {.198f,.709f,2.41f*s,.154f,.148f},{.884f,.674f,2.4f*s,.103f,.103f}});
        rod(m,{.781f,.672f,2.4f*s},{.999f,.672f,2.4f*s},.077f,mint,8);
        bar(m,{-.262f,.739f,1.892f*s},{.093f,.696f,2.183f*s},.149f,.093f,bronze);
        for(float x:{-.081f,.111f,.303f})box(m,{x,.641f,.523f*s},{.117f,.119f,.059f},mint);
    }
}

void duct(Mesh& m,Paint p,V c) {
    constexpr int count=14;
    auto radial=[&](int k,float r,float y) {
        float a=(k%count)*2*pi/count;
        return c+V{std::cos(a)*r,y,std::sin(a)*r};
    };
    for(int i=0;i<count;i++) {
        auto band=[&](float r0,float h0,float r1,float h1,Color color) {
            quad(m,radial(i,r0,h0),radial(i+1,r0,h0),
                 radial(i+1,r1,h1),radial(i,r1,h1),color);
        };
        band(.456f,-.159f,.429f,.104f,graphite);
        band(.429f,.104f,.472f,.151f,mint);
        band(.472f,.151f,.613f,.177f,i%7==0?bronze:p.team);
        band(.613f,.177f,.664f,.084f,bone);
        band(.664f,.084f,.641f,-.155f,p.dark);
        band(.641f,-.155f,.456f,-.159f,slate);
    }
    for(int i=0;i<7;i++)
        bar(m,radial(i*2,.082f,.023f),radial(i*2+1,.454f,-.024f),.107f,.057f,steel);
    rod(m,c-yAxis*.119f,c+yAxis*.081f,.122f,graphite,10);
    cone(m,c+yAxis*.056f,c+yAxis*.149f,.129f,.071f,bone,10);
}

void airlift(Mesh& m,Paint p,bool loaded) {
    body(m,p.team,bone,p.dark,{{-2.449f,1.096f,0,.281f,.121f},
        {-1.54f,1.076f,0,.723f,.247f},{.389f,1.057f,0,.756f,.251f},
        {1.408f,.908f,0,.746f,.434f},{2.129f,.798f,0,.534f,.376f},{2.447f,.729f,0,.264f,.219f}});
    cockpit(m,p,{1.633f,1.108f,0},1.384f,1.209f,.541f);
    body(m,p.team,p.light,p.dark,{{-1.567f,1.285f,0,.342f,.077f},
        {-.997f,1.338f,0,.404f,.168f},{.354f,1.312f,0,.451f,.165f},{1.116f,1.199f,0,.307f,.099f}});
    for(float s:sides){
        for(float front:sides) {
            float x=front>0?.994f:-1.306f;
            wing(m,s,p.team,bone,p.dark,{{.516f,x-.712f,x+.632f,1.222f,.208f},
                {1.056f,x-.38f,x+.385f,1.089f,.17f},{1.191f,x-.231f,x+.214f,1.064f,.114f}});
            duct(m,p,{x,1.074f,1.702f*s});
        }
        body(m,p.team,bone,p.dark,{{-2.178f,1.346f,.694f*s,.109f,.124f},
            {-1.31f,1.169f,.724f*s,.189f,.304f},{1.145f,.996f,.728f*s,.18f,.271f},
            {1.983f,.765f,.541f*s,.116f,.106f}});
        fin(m,p,s,{-1.717f,1.296f,.692f*s},.951f,.758f,.238f);
        jet(m,p,{-.189f,1.029f,1.022f*s},1.041f,.28f,true);
        for(float x:{-1.333f,.696f}){
            V base={x,.086f,.756f*s};
            bar(m,base,base+V{.188f,.883f,-.063f*s},.097f,.176f,graphite);
            bar(m,base+V{.043f,.241f,0},base+V{.122f,.646f,0},.123f,.193f,steel);
            bevel(m,base,{.801f,.172f,.22f},.075f,black,.041f);
        }
        bar(m,{.764f,1.414f,.019f*s},{.307f,1.51f,.321f*s},.109f,.08f,bone);
        for(int i=0;i<4;i++)box(m,{-.186f-.163f*i,1.499f,.152f*s},{.078f,.039f,.241f},graphite);
        box(m,{2.376f,.71f,.277f*s},{.136f,.093f,.149f},mint);
    }
    if(!loaded)return;
    // Six occupied portholes and a pair of roof indicators belong to the
    // removable passenger module. The empty transport remains a byte prefix.
    body(m,p.team,bone,p.dark,{{-1.868f,.594f,0,.46f,.227f},{-1.438f,.54f,0,.664f,.392f},
        {.594f,.521f,0,.654f,.387f},{1.123f,.682f,0,.433f,.237f}});
    for(float s:sides){
        for(int i=0;i<3;i++){
            float x=-.815f+i*.395f;
            box(m,{x,.612f,.659f*s},{.334f,.242f,.079f},black);
            box(m,{x,.617f,.694f*s},{.251f,.165f,.061f},bronze);
            box(m,{x,.679f,.724f*s},{.194f,.035f,.016f},ice);
        }
        bar(m,{-.916f,1.54f,.288f*s},{-.129f,1.501f,.368f*s},.113f,.108f,bronze);
        bar(m,{-1.672f,.604f,.57f*s},{-1.506f,.987f,.632f*s},.122f,.107f,bone);
    }
    box(m,{-1.854f,.619f,0},{.079f,.328f,.761f},graphite);
    for(int i=-1;i<=1;i++)box(m,{-1.901f,.619f,.189f*i},{.039f,.123f,.099f},bronze);
}

} // namespace

Mesh wingAircraft(K k,int side,int pose) {
    Mesh m;
    auto p=paint(side);
    m.vertices.reserve(pose==5?2100:k==K::Lift?14300:8500);
    if(pose==5){
        if(k==K::Gunship)rotorHead(m,p);
        if(k==K::Seeker||k==K::Sentinel)scanner(m,p,k==K::Sentinel);
        return m;
    }
    switch(k) {
        case K::Interceptor: interceptor(m,p); break;
        case K::Gunship: gunship(m,p); break;
        case K::Bomber: bomber(m,p); break;
        case K::Seeker: seeker(m,p); break;
        case K::Mariner: mariner(m,p); break;
        case K::Sentinel: sentinel(m,p); break;
        case K::Lift: airlift(m,p,pose==4); break;
        default: break;
    }
    return m;
}

Mesh wingDrone(int side) {
    Mesh m;
    auto p=paint(side);
    m.vertices.reserve(1710);
    body(m,p.team,bone,p.dark,{{-.69f,.224f,0,.071f,.072f},
        {-.177f,.209f,0,.203f,.209f},{.289f,.203f,0,.154f,.136f},{.799f,.179f,0,.033f,.037f}});
    for(float s:sides){
        wing(m,s,p.team,bone,p.dark,{{.051f,-.434f,.601f,.225f,.084f},
            {.511f,-.292f,.112f,.234f,.047f},{.826f,-.668f,-.425f,.346f,.029f}});
        body(m,p.dark,p.light,graphite,{{-.794f,.387f,.472f*s,.052f,.048f},
            {-.312f,.296f,.327f*s,.078f,.096f},{.225f,.228f,.143f*s,.055f,.061f}});
        bar(m,{-.238f,.371f,.317f*s},{-.714f,.527f,.477f*s},.076f,.062f,bone);
        box(m,{-.313f,.381f,.331f*s},{.091f,.071f,.107f},bronze);
    }
    rod(m,{-.661f,.224f,0},{-.729f,.224f,0},.073f,mint,8);
    body(m,mint,shine,black,{{.041f,.353f,0,.068f,.062f},
        {.194f,.338f,0,.126f,.092f},{.453f,.288f,0,.043f,.029f}});
    return m;
}
} // namespace forge::art
