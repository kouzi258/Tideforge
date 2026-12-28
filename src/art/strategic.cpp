#include "mesh.hpp"

#include <array>
#include <cmath>
#include <utility>

namespace forge::art {
namespace {

constexpr float tau=6.28318530718f;
constexpr std::array<float,2> both{-1.f,1.f};
constexpr Color night=0x0d1b2c, rubber=0x1d2d3d, iron=0x374d5d, steel=0x657e8f;
constexpr Color zinc=0xa0b7c1, pearl=0xebeadd, brass=0xba7624, sun=0xffbe33, lamp=0xffe799;
constexpr Color deep=0x104961, teal=0x119cbc, ice=0x38efff, arc=0xb6ffff;
constexpr Color plum=0x453065, amethyst=0x8448e2, lilac=0xbe75ff, spark=0xf7cdff;
constexpr Color violet=0x682bc7, ultraviolet=0xad4bff, bloom=0xe2a0ff;
constexpr Color ember=0xf4791a, plasma=0xe467e9, flash=0xffbded;

// Local X is radial and local Z follows the circumference. The basis keeps
// meshes facing out even when a station uses an odd number of radial parts.
struct Radial {
    float c,s;
    explicit Radial(float a):c(std::cos(a)),s(std::sin(a)) {}
    V operator()(float r,float y,float z=0.f) const {
        return {c*r-s*z,y,s*r+c*z};
    }
};

struct Foundry {
    Mesh m;
    Paint p;
    explicit Foundry(int side):p(paint(side)) {m.vertices.reserve(12500);}

    void slab(V o,V size,Color color,float cut,float chamfer=0.f,float yaw=0.f) {
        bevel(m,o,size,cut,color,chamfer,yaw);
    }
    void cylinder(V o,float h,float r,Color color,int sides=10) {
        rod(m,o,o+V{0,h,0},r,color,sides);
    }
    void hub(float y0,float y1,float r,Color color,int sides=16) {
        cylinder({0,y0,0},y1-y0,r,color,sides);
    }
    void taper(float low,float high,float lowR,float highR,Color color,int sides=16) {
        cone(m,{0,low,0},{0,high,0},lowR,highR,color,sides);
    }
    void light(V o,float r,Color color) {
        cylinder(o,.61f*r,r*1.227f,night,8);
        cone(m,o+V{0,.532f*r,0},o+V{0,1.702f*r,0},r,r*.724f,color,8);
        cylinder(o+V{0,1.648f*r,0},r*.305f,r*.722f,lamp,8);
    }
    void vents(V o,float w,float d,int count) {
        slab(o,{w,.089f,d},night,.059f,.018f);
        const float pitch=(d-.075f)/static_cast<float>(count);
        for(int i=0;i<count;++i) {
            const float z=(i+.5f)*pitch-(d-.075f)*.5f;
            box(m,o+V{0,.056f,z},{w-.092f,.058f,.496f*pitch},steel);
        }
    }
    void intake(V o,float face,float w,float h,int count) {
        slab(o,{w,h,.15f},rubber,.053f,.03f);
        const float pitch=(h-.044f)/static_cast<float>(count);
        for(int i=0;i<count;++i) {
            const float y=(i+.5f)*pitch-(h-.044f)*.5f;
            box(m,o+V{0,y,face*.083f},{w-.117f,pitch*.507f,.066f},i%3?steel:zinc);
        }
    }
    // All four structures share prefabricated skirts and recessed entry doors.
    void deck(float width,float depth,float clip) {
        slab({0,.093f,0},{width,.186f,depth},rubber,clip,.031f);
        slab({0,.202f,0},{width-.062f,.141f,depth-.062f},zinc,clip-.03f,.027f);
        slab({0,.279f,0},{width-.179f,.136f,depth-.179f},iron,clip-.071f,.033f);
        for(float s : both) {
            box(m,{s*(width*.5f-.103f),.271f,0},{.142f,.129f,depth*.514f},p.team);
            for(float t : both) {
                const float x=t*(width*.5f-clip-.15f),z=s*(depth*.5f-.207f);
                slab({x,.331f,z},{.464f,.14f,.238f},night,.057f,.028f);
                box(m,{x,.394f,z},{.269f,.053f,.116f},p.trim);
            }
        }
    }
    void entrance(float front,float width,float height) {
        const float y=.347f+height*.5f;
        box(m,{0,y,front+.027f},{width+.16f,height,.122f},night);
        for(float s : both) {
            box(m,{s*width*.245f,y,front+.083f},{width*.447f,height*.913f,.091f},steel);
            box(m,{s*width*.54f,y,front+.102f},{.161f,height+.077f,.204f},p.dark);
            box(m,{s*width*.54f,y+.041f,front+.204f},{.086f,height*.491f,.041f},lamp);
            for(float level : {-.264f,-.091f,.082f}) {
                box(m,{s*width*.245f,y+level*height,front+.132f},{width*.386f,.052f,.027f},iron);
            }
        }
        box(m,{0,y+.279f*height,front+.132f},{width*.846f,.164f,.067f},night);
        box(m,{0,y+.279f*height,front+.172f},{width*.719f,.074f,.033f},p.glass);
        slab({0,.406f+height,front+.117f},{width+.439f,.163f,.421f},pearl,.078f,.041f);
        box(m,{0,.383f,front+.268f},{width+.213f,.149f,.225f},zinc);
    }

    // A coloured, faceted tube, optionally inclined or wound into a helix.
    // The eight profile sectors give each coil bright and dark longitudinal
    // bands without asking the renderer for a special animated material.
    void coil(float y,float radius,float tube,float tilt,float start,float turns,
              float rise,int segments,const std::array<Color,8>& palette);
    void institute();
    void observatory();
    void laboratory();
    void accelerator();
    void platform();
    void guide();
    void induction();
    void emitter();
};

void Foundry::coil(float y,float radius,float tube,float tilt,float start,float turns,
                   float rise,int segments,const std::array<Color,8>& palette) {
    const float co=std::cos(tilt),si=std::sin(tilt);
    const V axis{-si,co,0};
    auto at=[&](int i) {
        const float k=static_cast<float>(i)/segments;
        const float a=start+turns*tau*k;
        const V local{co*std::cos(a),si*std::cos(a),std::sin(a)};
        const V o=V{0,y+rise*k,0}+local*radius;
        std::array<V,8> ring{};
        for(int b=0;b<8;++b) {
            const float t=b*tau*.125f;
            ring[b]=o+local*(tube*std::cos(t))+axis*(tube*std::sin(t));
        }
        return ring;
    };
    auto prev=at(0);
    for(int i=1;i<=segments;++i) {
        const auto next=at(i);
        for(int b=0;b<8;++b) {
            const int c=(b+1)%8;
            quad(m,prev[b],prev[c],next[c],next[b],palette[b]);
        }
        prev=next;
    }
    if(rise!=0.f) {
        const auto first=at(0);
        for(int i=1;i<7;++i) {
            tri(m,first[0],first[i+1],first[i],palette[4]);
            tri(m,prev[0],prev[i],prev[i+1],palette[4]);
        }
    }
}

// The fixed aerials stand outside the swept diameter of the radar dish.
void Foundry::institute() {
    deck(5.f,5.f,.429f);
    slab({0,.873f,-.052f},{4.503f,1.104f,3.811f},p.dark,.36f,.097f);
    slab({0,1.411f,-.057f},{4.567f,.188f,3.828f},zinc,.419f,.047f);
    slab({0,1.548f,-.068f},{4.349f,.246f,3.68f},p.team,.416f,.086f);
    entrance(1.849f,1.512f,.985f);
    intake({0,.853f,-1.967f},-1.f,1.66f,.725f,5);
    for(float s : both) {
        const float x=s*1.739f;
        slab({x,.919f,1.44f},{1.046f,1.193f,1.487f},p.team,.193f,.093f);
        slab({x,1.577f,1.44f},{1.044f,.198f,1.452f},pearl,.174f,.047f);
        slab({x,1.678f,1.443f},{.945f,.18f,1.351f},p.team,.147f,.057f);
        intake({x,1.047f,2.181f},1.f,.665f,.554f,4);
        vents({x,1.763f,1.493f},.652f,.844f,5);
        box(m,{s*1.018f,.929f,1.899f},{.113f,.821f,.183f},p.light);
        box(m,{s*1.018f,1.079f,2.006f},{.074f,.257f,.062f},lamp);
        for(float z : {-.586f,-.177f,.232f,.641f}) {
            box(m,{s*2.246f,.979f,z},{.086f,.644f,.349f},night);
            box(m,{s*2.297f,1.078f,z},{.044f,.226f,.28f},p.glass);
        }
        const float ax=s*1.826f;
        slab({ax,1.054f,-1.662f},{.975f,1.461f,1.133f},iron,.149f,.082f);
        slab({ax,1.75f,-1.662f},{1.032f,.214f,1.201f},p.team,.152f,.053f);
        cylinder({ax,1.82f,-1.662f},.221f,.393f,rubber);
        cylinder({ax,1.989f,-1.662f},.139f,.334f,zinc);
        intake({ax,.976f,-2.206f},-1.f,.598f,.722f,4);
        for(float u : {-.148f,.148f}) {
            cylinder({s*(1.125f+u),.332f,-2.024f},.977f,.072f,steel,8);
            rod(m,{s*(1.125f+u),1.249f,-2.081f},{s*(1.125f+u),1.249f,-1.823f},.079f,brass,8);
        }
    }
    const V a{-1.826f,2.079f,-1.662f};
    cone(m,a,a+V{0,.758f,0},.253f,.104f,iron,8);
    cylinder(a+V{0,.707f,0},1.201f,.069f,zinc,8);
    for(float y : {.531f,.912f,1.261f}) {
        const float half=.549f-.154f*y;
        box(m,a+V{0,y,0},{half*2,.129f,.138f},p.dark);
        for(float s : both) {
            box(m,a+V{s*half,y+.117f,0},{.096f,.418f,.104f},pearl);
            box(m,a+V{s*half,y+.293f,0},{.101f,.099f,.11f},arc);
        }
    }
    light(a+V{0,1.881f,0},.115f,ice);
    const V b{1.826f,2.077f,-1.662f};
    cylinder(b,.512f,.112f,steel,8);
    for(float s : both) {
        bar(m,b+V{s*.135f,0,0},b+V{s*.258f,.681f,0},.074f,.082f,zinc);
    }
    slab(b+V{0,.761f,0},{.81f,.474f,.302f},p.dark,.066f,.048f);
    for(float x : {-.226f,0.f,.226f}) {
        box(m,b+V{x,.754f,.147f},{.128f,.257f,.073f},p.glass);
        box(m,b+V{x,.763f,-.147f},{.12f,.266f,.068f},steel);
    }
    box(m,b+V{0,1.017f,0},{.654f,.071f,.187f},pearl);
    hub(1.61f,1.849f,1.786f,rubber,20);
    hub(1.795f,1.973f,1.821f,ice,20);
    hub(1.936f,2.104f,1.708f,iron,20);
    for(int i=0;i<16;++i) {
        const float t=i*tau/16.f;
        box(m,Radial(t)(1.706f,2.021f),{.076f,.104f,.242f},i%4?zinc:ice,-t);
    }
}

void Foundry::observatory() {
    hub(2.065f,2.233f,1.636f,p.dark,20);
    taper(2.195f,2.333f,1.612f,1.412f,p.team,20);
    taper(2.264f,2.555f,.79f,.414f,iron,12);
    for(float s : both) {
        const V pivot{-.287f,2.59f,.694f*s};
        bar(m,{-.164f,2.279f,.981f*s},pivot,.306f,.364f,p.team);
        rod(m,pivot-V{0,0,.246f*s},pivot+V{0,0,.153f*s},.211f,p.dark,8);
        rod(m,pivot+V{0,0,.147f*s},pivot+V{0,0,.196f*s},.124f,ice,8);
    }

    // Parabolic reflector and feed share a local axis tilted towards +X.
    // Opposite slopes of the white rim read even when the dish faces away.
    constexpr V origin{-.071f,2.771f,0},axis{.422618f,.906308f,0};
    const auto focus=[&](float h) {return origin+axis*h;};
    const auto point=[&](int i,float r,float h) {
        const float a=(i%24)*tau/24;
        r*=.914f;
        const float x=r*std::cos(a);
        return focus(h)+V{axis.y*x,-axis.x*x,r*std::sin(a)};
    };
    struct Dish {float r,h; Color face;};
    const Dish profile[]={{.298f,.013f,night},{.461f,.031f,teal},
        {.966f,.136f,ice},{1.323f,.254f,arc},{1.397f,.286f,teal},
        {1.729f,.433f,pearl},{1.761f,.350f,ice},{1.687f,.231f,p.dark},
        {1.056f,-.053f,p.team},{.481f,-.208f,iron}};
    for(int i=0;i<24;++i) {
        const auto ring=[&](int j,Dish d) {return point(j,d.r,d.h);};
        V a=ring(i,profile[0]),b=ring(i+1,profile[0]);
        tri(m,origin,b,a,deep);
        for(unsigned k=1;k<std::size(profile);++k) {
            const V c=ring(i,profile[k]),d=ring(i+1,profile[k]);
            const Color colour=k==2 && i%3==0 ? 0x27d3ec :
                               k==3 && i%3==0 ? 0x6de5f7 : profile[k].face;
            quad(m,a,b,d,c,colour);
            a=c; b=d;
        }
        tri(m,focus(-.206f),a,b,iron);
    }
    for(int i : {0,8,16}) {
        const V foot=point(i,1.504f,.333f);
        bar(m,foot,focus(1.047f),.087f,.075f,deep);
        bar(m,point(i,1.673f,.411f),point(i,1.326f,.279f),.211f,.098f,p.team);
    }
    cone(m,focus(.811f),focus(1.059f),.286f,.187f,iron,10);
    rod(m,focus(1.017f),focus(1.189f),.202f,p.dark,10);
    cone(m,focus(1.164f),focus(1.311f),.186f,.113f,ice,10);
    rod(m,focus(1.296f),focus(1.352f),.093f,arc,10);
}

// The laboratory's low service wings leave room for two inclined accelerators
// and their suspended violet crystal to turn above the coolant banks.
void Foundry::laboratory() {
    deck(6.f,5.f,.548f);
    slab({0,.925f,-.049f},{4.811f,1.222f,3.874f},p.dark,.504f,.142f);
    slab({0,1.522f,-.049f},{4.297f,.277f,3.855f},p.team,.556f,.073f);
    slab({0,1.691f,-.058f},{3.444f,.176f,3.718f},plum,.602f,.064f);
    entrance(1.883f,1.517f,1.046f);
    intake({0,.962f,-1.979f},-1.f,1.348f,.784f,5);
    for(float s : both) {
        const float x=s*2.249f;
        slab({x,.856f,0},{1.278f,1.091f,4.167f},iron,.266f,.079f);
        slab({x,1.404f,0},{1.313f,.233f,4.194f},p.team,.257f,.059f);
        slab({x,1.558f,0},{1.132f,.228f,4.012f},p.light,.211f,.053f);
        slab({x,1.725f,.026f},{1.224f,.269f,3.728f},p.team,.24f,.084f);
        for(float z : {-.533f,.533f}) {
            cylinder({x,1.814f,z},.126f,.484f,night,12);
            cylinder({x,1.924f,z},.091f,.412f,zinc,12);
            cylinder({x,1.996f,z},.069f,.376f,violet,12);
            cylinder({x,2.06f,z},.048f,.289f,ultraviolet,12);
            cylinder({x,2.102f,z},.031f,.172f,spark,8);
        }
        for(float t : both) {
            const float u=s*1.287f,z=t*1.691f;
            slab({u,1.031f,z},{.546f,1.401f,.79f},p.team,.143f,.069f);
            box(m,{u,1.087f,t*2.087f},{.239f,.902f,.086f},plum);
            box(m,{u,1.111f,t*2.139f},{.117f,.723f,.041f},ultraviolet);
            box(m,{u,1.721f,z},{.29f,.066f,.574f},pearl);
            intake({x,.957f,t*2.083f},t,.65f,.608f,4);
            box(m,{x,1.861f,t*1.368f},{.857f,.065f,.224f},pearl);
        }
        for(int i=-2;i<=2;++i) {
            const float z=.655f*i;
            box(m,{s*2.878f,.887f,z},{.123f,.864f,.414f},p.dark);
            box(m,{s*2.948f,.963f,z},{.043f,.513f,.229f},i%2?steel:violet);
            box(m,{s*2.968f,1.113f,z},{.031f,.112f,.203f},bloom);
        }
        for(float z : {-1.279f,1.279f}) {
            bar(m,{s*1.58f,1.588f,z},{s*1.81f,1.856f,z},.186f,.211f,iron);
        }
    }
    hub(1.671f,1.865f,1.61f,iron,20);
    hub(1.818f,2.023f,1.578f,plum,20);
    hub(1.912f,2.004f,1.62f,ultraviolet,20);
    hub(1.994f,2.172f,1.452f,rubber,20);
}

void Foundry::accelerator() {
    hub(2.135f,2.308f,1.372f,p.team,20);
    taper(2.265f,2.586f,1.316f,.896f,steel);
    hub(2.482f,2.654f,.976f,p.dark);
    hub(2.609f,2.768f,.828f,violet);
    hub(2.726f,2.847f,.591f,plum,12);
    taper(2.827f,2.914f,.469f,.292f,bloom,12);

    // The specimen tapers through the low sides of both rings. Stagger the
    // facets around the waist to retain light and dark faces at every yaw.
    const auto sample=[](int i,float y,float r,float twist) {
        const float a=(i%8)*tau/8.f+twist;
        return V{r*std::cos(a),y,r*std::sin(a)};
    };
    for(int i=0;i<8;++i) {
        const V a=sample(i,3.577f,.784f,0),b=sample(i+1,3.577f,.784f,0);
        const V c=sample(i,4.078f,.741f,.29f),d=sample(i+1,4.078f,.741f,.29f);
        const V e=sample(i,4.948f,.371f,0),f=sample(i+1,4.948f,.371f,0);
        tri(m,{0,2.879f,0},a,b,i%2 ? violet : amethyst);
        quad(m,a,c,d,b,i%2 ? ultraviolet : amethyst);
        tri(m,c,e,d,i%2 ? lilac : ultraviolet);
        tri(m,e,f,d,i%2 ? bloom : lilac);
        tri(m,e,{0,5.398f,0},f,i%2 ? spark : bloom);
    }

    constexpr std::array<Color,8> outer{violet,ultraviolet,bloom,ultraviolet,plum,plum,violet,amethyst};
    constexpr std::array<Color,8> inner{lilac,spark,bloom,amethyst,violet,amethyst,lilac,spark};
    constexpr float y=3.714f;
    coil(y,1.813f,.166f,.641f,0,1,0,32,outer);
    coil(y,1.237f,.119f,-.914f,0,1,0,24,inner);
    // Short sleeves bind each complete ring to its two low-side supports.
    for(int j=0;j<2;++j) {
        const float radius=j?1.237f:1.813f,tilt=j?-.914f:.641f,collar=j?.159f:.219f;
        auto at=[&](float a){
            const float h=radius*std::cos(a);
            return V{h*std::cos(tilt),y+h*std::sin(tilt),radius*std::sin(a)};
        };
        for(int i=0;i<4;++i) {
            const float a=(i+.5f)*tau*.25f;
            rod(m,at(a-.125f),at(a+.125f),collar,p.dark,10);
            rod(m,at(a-.055f),at(a+.055f),collar+.013f,j?p.light:pearl,10);
            if(at(a).y<y) {
                const V u=at(a),v{u.x*.737f,2.276f,u.z*.737f};
                bar(m,v,u,.147f,.139f,iron);
                rod(m,v,v+(u-v)*.62f,.119f,p.team,8);
            }
        }
    }
}

// Reinforced firing platform. Each corner has its own capacitor bunker and
// hazard lighting. Cooling pipes and shutters remain below the rotating deck.
void Foundry::platform() {
    deck(7.f,7.f,.795f);
    slab({0,.926f,0},{5.762f,1.237f,6.004f},iron,.651f,.116f);
    slab({0,1.496f,0},{5.874f,.234f,6.069f},p.dark,.666f,.037f);
    slab({0,1.653f,0},{5.72f,.201f,5.783f},p.team,.741f,.053f);
    entrance(3.f,1.668f,1.109f);
    intake({0,1.009f,-2.992f},-1.f,1.752f,.756f,5);
    for(float s : both) {
        const float x=s*2.489f;
        slab({s*2.959f,.95f,0},{.757f,1.308f,2.979f},p.dark,.18f,.064f);
        slab({s*2.961f,1.589f,0},{.81f,.231f,2.96f},steel,.172f,.072f);
        for(float t : both) {
            const float z=t*2.378f;
            slab({x,.921f,z},{1.436f,1.186f,1.628f},rubber,.242f,.066f);
            slab({x,1.531f,z},{1.501f,.246f,1.656f},zinc,.257f,.061f);
            slab({x,1.791f,z},{1.436f,.466f,1.551f},p.team,.242f,.107f);
            box(m,{x,2.011f,z},{.937f,.123f,.836f},night);
            for(int i=-1;i<=1;++i)
                box(m,{x,2.083f,z+.241f*i},{.772f,.059f,.154f},i ? ember : sun);
            box(m,{x,2.01f,z+t*.522f},{.702f,.069f,.118f},sun);
            intake({x,1.002f,t*3.189f},t,.736f,.616f,4);
            for (float d : {-.258f,0.f,.258f}) {
                box(m,{s*3.201f,.923f,z+d},{.092f,.748f,.149f},steel);
            }
            slab({s*1.341f,1.012f,t*2.911f},{.495f,1.37f,.671f},p.team,.071f,.051f);
            box(m,{s*1.34f,1.173f,t*3.255f},{.173f,.729f,.074f},sun);
            light({s*1.341f,1.673f,t*2.911f},.103f,sun);
            const float u=s*(2.873f+t*.162f);
            rod(m,{u,1.813f,-1.316f},{u,1.813f,1.316f},.126f,brass,8);
            for(float end : both) {
                cylinder({u,1.469f,end*1.267f},.406f,.136f,sun,8);
            }
        }
        for(float z : {-.753f,0.f,.753f}) {
            slab({s*2.873f,1.754f,z},{.721f,.439f,.191f},p.dark,.059f,.037f);
            box(m,{s*2.873f,1.976f,z},{.572f,.051f,.147f},pearl);
            box(m,{s*3.333f,1.017f,z},{.046f,.373f,.352f},night);
            box(m,{s*3.354f,1.077f,z},{.047f,.148f,.251f},lamp);
        }
    }
    hub(1.703f,1.909f,2.591f,iron,24);
    hub(1.875f,2.021f,2.642f,sun,24);
    hub(1.978f,2.264f,2.551f,night,24);
    for(int i=0;i<12;++i) {
        const float a=i*tau/12.f;
        const Radial rim(a);
        box(m,rim(2.496f,2.132f),{.274f,.202f,.842f},i%2 ? steel : p.dark,-a);
        box(m,rim(2.637f,2.141f),{.041f,.099f,.657f},i%2 ? brass : sun,-a);
    }
}

// An octagonal cross-section slides radially as the three arms rise. Their
// shoulders flare out, then the uprights converge around a clear firing axis.
struct RailStep {float y,r,depth,width; Color color;};
void prong(Mesh& m,const Radial& R,const Paint& p) {
    const std::array<RailStep,10> steps{{
        {2.384f,1.461f,1.132f,1.473f,rubber},
        {2.798f,1.691f,1.184f,1.496f,p.dark},
        {3.539f,1.947f,1.031f,1.337f,p.team},
        {3.734f,1.936f,1.019f,1.304f,brass},
        {4.345f,1.731f,.733f,.984f,ember},
        {4.503f,1.672f,.717f,.928f,pearl},
        {5.428f,1.241f,.609f,.692f,brass},
        {5.594f,1.168f,.552f,.678f,sun},
        {5.855f,1.061f,.511f,.635f,ember},
        {5.996f,.978f,.411f,.507f,sun}
    }};
    const auto slice=[&](const RailStep& it) {
        const float w=it.width*.5f,d=it.depth*.5f,clip=d*.469f;
        const float a=it.r-d,b=it.r+d,y=it.y;
        return std::array<V,8>{R(a+clip,y,-w),R(b-clip,y,-w),R(b,y,-w+clip),
            R(b,y,w-clip),R(b-clip,y,w),R(a+clip,y,w),R(a,y,w-clip),R(a,y,-w+clip)};
    };
    const auto foot=slice(steps.front());
    auto low=foot;
    for(int k=1;k<10;++k) {
        const auto high=slice(steps[k]);
        for(int i=0;i<8;++i) {
            const int j=(i+1)&7;
            const Color c=i==6&&k<9?iron:steps[k].color;
            quad(m,low[i],high[i],high[j],low[j],c);
        }
        low=high;
    }
    for(int i=1;i<7;++i) {
        tri(m,foot[0],foot[i],foot[i+1],rubber);
        tri(m,low[0],low[i+1],low[i],lamp);
    }
    // Two exposed golden conductors on the inner face of each guide rail.
    for(float s : both) {
        const float z=s*.157f;
        bar(m,R(1.35f,3.488f,z),R(.968f,5.383f,z),.178f,.142f,sun);
        bar(m,R(1.291f,3.466f,z),R(.906f,5.337f,z),.081f,.059f,lamp);
        bar(m,R(1.491f,2.466f,s*.72f),R(1.883f,3.721f,s*.628f),
            .165f,.263f,steel);
        rod(m,R(1.785f,3.418f,s*.706f),R(1.344f,4.994f,s*.429f),
            .084f,zinc,8);
        rod(m,R(1.796f,3.383f,s*.711f),R(1.657f,3.976f,s*.608f),
            .147f,p.dark,8);
    }
    bar(m,R(2.451f,3.656f),R(2.103f,4.364f),.534f,.135f,brass);
    bar(m,R(2.511f,3.69f),R(2.168f,4.39f),.402f,.064f,sun);
    bar(m,R(2.074f,4.449f),R(1.508f,5.503f),.477f,.124f,iron);
    bar(m,R(2.131f,4.476f),R(1.564f,5.537f),.316f,.057f,sun);
    bar(m,R(1.453f,5.599f),R(1.23f,5.97f),.211f,.041f,sun);
}

void Foundry::guide() {
    hub(2.233f,2.424f,2.366f,p.dark,24);
    hub(2.399f,2.526f,2.273f,p.team,24);
    hub(2.496f,2.617f,1.431f,night,18);
    hub(2.597f,2.718f,1.281f,brass,18);
    hub(2.696f,2.794f,1.143f,sun,18);
    hub(2.751f,2.887f,.953f,iron,18);
    hub(2.851f,2.932f,.794f,lamp,18);
    hub(2.903f,2.975f,.693f,night,18);
    hub(2.948f,3.018f,.49f,sun,12);
    taper(2.994f,3.115f,.388f,.257f,lamp,12);
    for(int i=0;i<3;++i) {
        const float a=(i+.25f)*tau/3;
        prong(m,Radial(a),p);
        const float midway=a+tau/6;
        const Radial bay(midway);
        slab(bay(1.76f,2.573f),{.754f,.226f,.883f},iron,.103f,.053f,-midway);
        for(float z : {-.234f,0.f,.234f}) {
            box(m,bay(1.749f,2.694f,z),{.539f,.067f,.117f},p.trim,-midway);
        }
    }
    // The three guides carry a six-sided focusing collar. Its inner bevel
    // faces the beam, echoing the airborne lens and leaving the axis clear.
    struct Band {float r,y; Color face;};
    constexpr Band collar[]={{.839f,5.272f,iron},{.839f,5.385f,brass},
        {.946f,5.488f,lamp},{1.197f,5.587f,sun},{1.309f,5.564f,ember},
        {1.315f,5.452f,brass},{1.237f,5.276f,iron}};
    for(int i=0;i<6;++i) {
        const Radial a((i+.5f)*tau/6),b(((i+1)%6+.5f)*tau/6);
        Band prev=collar[std::size(collar)-1];
        for(Band next : collar) {
            quad(m,a(prev.r,prev.y),b(prev.r,prev.y),b(next.r,next.y),a(next.r,next.y),next.face);
            prev=next;
        }
    }
}

// A cylindrical transmitter with paired pulse windings and four insulated
// corner transformers. Neither winding rotates with the four-bladed emitter.
void Foundry::induction() {
    deck(6.f,6.f,.693f);
    slab({0,.849f,0},{4.739f,1.038f,5.033f},p.dark,.576f,.081f);
    slab({0,1.354f,0},{4.852f,.19f,5.091f},zinc,.531f,.046f);
    slab({0,1.475f,0},{4.697f,.262f,4.961f},p.team,.591f,.077f);
    entrance(2.515f,1.321f,.957f);
    intake({0,.873f,-2.505f},-1.f,1.417f,.602f,5);
    for(float s : both) {
        const float x=s*1.984f;
        for(float t : both) {
            const float z=t*1.984f;
            slab({x,.815f,z},{1.353f,.998f,1.355f},iron,.256f,.079f);
            slab({x,1.321f,z},{1.422f,.219f,1.413f},p.light,.235f,.073f);
            cylinder({x,1.387f,z},.344f,.615f,p.team,12);
            cylinder({x,1.68f,z},.144f,.552f,rubber,12);
            cylinder({x,1.781f,z},.214f,.482f,plasma,12);
            cylinder({x,1.889f,z},.083f,.509f,lilac,12);
            cylinder({x,1.945f,z},.194f,.539f,steel,12);
            cylinder({x,2.109f,z},.092f,.476f,p.dark,12);
            cylinder({x,2.175f,z},.109f,.412f,plasma,12);
            cylinder({x,2.27f,z},.051f,.294f,flash,8);
            intake({x,.839f,t*2.627f},t,.724f,.534f,4);
            box(m,{s*2.648f,.87f,z},{.111f,.568f,.626f},p.dark);
            box(m,{s*2.709f,.914f,z},{.071f,.143f,.463f},p.light);
            bar(m,{s*1.606f,1.635f,t*1.602f},{s*1.041f,1.877f,t*1.04f},.247f,.207f,steel);
            box(m,{s*.993f,1.009f,t*2.528f},{.264f,.474f,.134f},plum);
            box(m,{s*.993f,1.083f,t*2.602f},{.157f,.234f,.044f},lilac);
        }
        slab({s*2.464f,.876f,0},{.673f,1.117f,2.006f},p.team,.126f,.069f);
        slab({s*2.463f,1.438f,0},{.727f,.162f,1.851f},pearl,.122f,.051f);
        vents({s*2.48f,1.521f,0},.471f,1.449f,8);
        for(float z : {-.494f,0.f,.494f}) {
            box(m,{s*2.799f,.901f,z},{.107f,.574f,.225f},p.dark);
            box(m,{s*2.869f,.934f,z},{.058f,.382f,.135f},spark);
        }
    }
    hub(1.553f,1.741f,1.786f,rubber,20);
    hub(1.717f,1.884f,1.695f,p.light,20);
    taper(1.861f,2.138f,1.618f,1.124f,p.dark,20);
    hub(1.991f,4.033f,.968f,plum);
    for(int i=0;i<12;++i) {
        const float a=i*tau/12.f;
        box(m,Radial(a)(.965f,3.042f),{.111f,1.94f,.226f},i%3?iron:amethyst,-a);
    }
    constexpr std::array<Color,8> vivid{plasma,flash,lilac,amethyst,plum,amethyst,amethyst,plasma};
    constexpr std::array<Color,8> dark{amethyst,lilac,amethyst,plum,plum,plum,amethyst,amethyst};
    coil(1.96f,1.165f,.151f,0,0,2.26f,2.063f,36,vivid);
    coil(1.96f,1.165f,.144f,0,tau*.5f,2.26f,2.063f,36,dark);
    taper(3.856f,4.114f,1.111f,1.492f,p.dark,18);
    hub(4.086f,4.229f,1.521f,pearl,18);
    hub(4.201f,4.355f,1.393f,rubber,18);
    for(int i=0;i<18;++i) {
        const float a=i*tau/18.f;
        box(m,Radial(a)(1.369f,4.284f),{.127f,.087f,.213f},i%3?steel:lilac,-a);
    }
}

// Four swept emitter blades carry the field around the induction mast.
struct BladeStep {float x,y,front,back,h; Color upper;};
void vane(Mesh& m,const Radial& R,const Paint& p) {
    const std::array<BladeStep,7> sections{{
        {.416f,4.694f,-.384f,.431f,.421f,p.dark},
        {.989f,4.795f,-.453f,.558f,.557f,p.dark},
        {1.359f,4.928f,-.606f,.606f,.503f,p.team},
        {1.856f,5.013f,-1.029f,.252f,.448f,p.team},
        {2.141f,5.055f,-1.296f,-.075f,.371f,p.team},
        {2.279f,5.112f,-1.468f,-.407f,.293f,pearl},
        {2.342f,5.189f,-1.495f,-.811f,.184f,lilac}
    }};
    const auto slice=[&](const BladeStep& k) {
        const float lo=k.y-.5f*k.h,hi=k.y+.5f*k.h,b=.925f*k.back,a=.925f*k.front;
        const float x=k.x,c=k.h*.263f;
        return std::array<V,8>{R(x,lo+c,a),R(x,hi-c,a),R(x,hi,a+c),R(x,hi,b-c),
                               R(x,hi-c,b),R(x,lo+c,b),R(x,lo,b-c),R(x,lo,a+c)};
    };
    const auto root=slice(sections.front());
    auto prev=root;
    for(int k=1;k<7;++k) {
        const auto next=slice(sections[k]);
        for(int i=0;i<8;++i) {
            const int j=(i+1)&7;
            if(i==2) {
                // Divide the actual skin into conductive strips so the glow
                // follows the twist of the blade and cannot flicker at range.
                constexpr float cuts[]={0,.183f,.342f,.532f,.781f,1};
                const Color tones[]={sections[k].upper,plum,flash,plasma,sections[k].upper};
                const V u=prev[j]-prev[i],v=next[j]-next[i];
                for(int n=0;n<5;++n)
                    quad(m,prev[i]+u*cuts[n],prev[i]+u*cuts[n+1],
                        next[i]+v*cuts[n+1],next[i]+v*cuts[n],tones[n]);
            } else {
                const Color c=i==0 ? plasma : i==1 ? amethyst : i==6 ? iron :
                              i==4 ? plum : sections[k].upper;
                quad(m,prev[i],prev[j],next[j],next[i],c);
            }
        }
        prev=next;
    }
    for(int i=1;i<7;++i) {
        tri(m,root[0],root[i+1],root[i],p.dark);
        tri(m,prev[0],prev[i],prev[i+1],spark);
    }
    const V node=R(1.792f,5.183f,-.348f);
    rod(m,node,node+V{0,.164f,0},.216f,p.dark,8);
    rod(m,node+V{0,.151f,0},node+V{0,.208f,0},.139f,flash,8);
    bar(m,R(1.166f,4.626f,.321f),R(1.988f,4.882f,-.153f),.211f,.182f,steel);
    bar(m,R(1.171f,4.58f,.303f),R(1.988f,4.793f,-.153f),.143f,.122f,amethyst);
}

void Foundry::emitter() {
    hub(4.317f,4.533f,1.245f,p.team,18);
    hub(4.497f,4.691f,1.071f,plum,18);
    hub(4.616f,4.801f,1.086f,lilac,18);
    for(int i=0;i<4;++i) {
        const float a=(i+.115f)*tau/4;
        vane(m,Radial(a),p);
    }
    taper(4.763f,5.142f,1.067f,.869f,p.team,12);
    hub(5.097f,5.214f,.948f,p.light,12);
    hub(5.177f,5.305f,.763f,rubber,12);
    hub(5.275f,5.414f,.621f,amethyst,12);
    taper(5.383f,5.537f,.662f,.51f,plasma,12);
    taper(5.501f,5.902f,.554f,.363f,flash,8);
    taper(5.868f,6.f,.362f,.213f,spark,8);
}

} // namespace

Mesh academy(int side) {
    Foundry f(side); f.institute(); return std::move(f.m);
}
Mesh academyHead(int side) {
    Foundry f(side); f.observatory(); return std::move(f.m);
}
Mesh lab(int side) {
    Foundry f(side); f.laboratory(); return std::move(f.m);
}
Mesh labHead(int side) {
    Foundry f(side); f.accelerator(); return std::move(f.m);
}
Mesh orbital(int side) {
    Foundry f(side); f.platform(); return std::move(f.m);
}
Mesh orbitalHead(int side) {
    Foundry f(side); f.guide(); return std::move(f.m);
}
Mesh pulse(int side) {
    Foundry f(side); f.induction(); return std::move(f.m);
}
Mesh pulseHead(int side) {
    Foundry f(side); f.emitter(); return std::move(f.m);
}

} // namespace forge::art
