#include "mesh.hpp"
#include <array>
#include <cmath>
#include <utility>

namespace forge::art {
namespace {

// The same painted armour, sea-green glazing and exposed hydraulic fittings
// used by the land base. Small components are oversized for the battle camera.
constexpr Color tyre=0x182331, carbon=0x223342, recess=0x0c1925, iron=0x354756;
constexpr Color steel=0x647b87, zinc=0x9fb3b7, piston=0xc5d4d7, pearl=0xedeadd;
constexpr Color copper=0xc57536, amber=0xffad30, lamp=0xffe89c, orange=0xf57326;
constexpr Color glazing=0x17677c, tarmac=0x313c47;
constexpr Color pier=0x195664, marine=0x318a94, approach=0xf7fcdf, signal=0xffcf44;
constexpr std::array<float,2> sides{-1.f,1.f};
constexpr float tau=6.28318530718f;

struct Works {
    Mesh m;
    Paint p;

    explicit Works(int side) : p(paint(side)) { m.vertices.reserve(15000); }

    void slab(V c,V d,Color col,float cut,float edge=0.f) {
        bevel(m,c,d,cut,col,edge);
    }
    void post(float x,float z,float y0,float y1,float r,Color col,int n=12) {
        rod(m,{x,y0,z},{x,y1,z},r,col,n);
    }

    void grille(V o,float width,float depth,int count) {
        box(m,o,{width,.081f,depth},recess);
        const float pitch=(width-.068f)/static_cast<float>(count);
        for (int i=0;i<count;++i) {
            const float x=(i+.5f)*pitch-.5f*width+.034f;
            box(m,o+V{x,.046f,0},{pitch*.523f,.058f,depth-.09f},steel);
        }
    }

    // Recessed louvres on either side of the superstructure.
    void vent(V o,float face,float width,float height,int count) {
        box(m,o,{width,height,.088f},recess);
        const float pitch=(height-.032f)/static_cast<float>(count);
        for (int i=0;i<count;++i) {
            const float y=(i+.5f)*pitch-.5f*height+.016f;
            box(m,o+V{0,y,face*.052f},{width-.093f,pitch*.49f,.065f},i%3?steel:zinc);
        }
    }

    void beacon(V o,float radius,Color lens) {
        const float r=radius;
        post(o.x,o.z,o.y-.036f,o.y+r*.47f,r*1.151f,iron,8);
        cone(m,o+V{0,r*.42f,0},o+V{0,r*1.68f,0},r,r*.76f,lens,8);
        post(o.x,o.z,o.y+r*1.641f,o.y+r*1.897f,r*.706f,lamp,8);
    }

    // Flat paint on the vehicle, raised non-slip tread on the slipway.
    void arrow(V tip,float length,float halfWidth,float weight,Color color,float depth=0.f) {
        const V back=tip-V{weight,0,0};
        const V a{-length,0,-halfWidth},b{-length,0,halfWidth};
        quad(m,tip,tip+a,back+a,back,color);
        quad(m,tip,back,back+b,tip+b,color);
        if(depth==0)return;
        const V rim[]{tip,tip+a,back+a,back,back+b,tip+b};
        const V d{0,depth,0};
        for(int i=0;i<6;++i) {
            const V u=rim[i],v=rim[(i+1)%6];
            quad(m,u,u-d,v-d,v,color);
        }
        quad(m,back-d,back+a-d,tip+a-d,tip-d,color);
        quad(m,tip+b-d,back+b-d,back-d,tip-d,color);
    }

    void slipway();
    void airstrip();
    void launcherBase();
    void missiles();
    void trackPair();
    void gunMount();
};

void Works::slipway() {
    // Three independent bulkheads leave a genuine opening to the water on
    // the +X side. The black boot stripe crosses the nominal Y=.28 waterline.
    auto floatSection=[this](float x,float z,float w,float d,float lift=0.f) {
        slab({x,.204f+lift,z},{w-.126f,.408f,d-.124f},tyre,.213f);
        slab({x,.454f+lift,z},{w,.223f,d},p.dark,.243f,.036f);
        slab({x,.566f+lift,z},{w-.012f,.117f,d-.012f},p.team,.244f,.035f);
        slab({x,.673f+lift,z},{w-.045f,.163f,d-.044f},pearl,.229f,.042f);
        slab({x,.743f+lift,z},{w-.155f,.117f,d-.146f},pier,.203f,.033f);
    };
    // The bridge sits near the back, keeping the forward two-thirds of the
    // berth open in plan view. The ivory coping turns around the stern.
    constexpr float bridgeX=-1.223f;
    floatSection(-2.686f,0,1.628f,5.856f,.017f);
    box(m,{-1.941f,.848f,0},{.197f,.131f,3.146f},pearl);
    for (float s : sides) {
        const float z=s*2.211f;
        floatSection(.761f,z,5.478f,1.578f);
        // Steel cleats bridge the expansion joint at either end of the pier.
        slab({-1.869f,.81f,z},{.637f,.134f,1.217f},p.team,.102f,.028f);
        for (float x : {-2.012f,-1.731f}) {
            post(x,z,.854f,.928f,.089f,zinc,8);
        }

        // Vertical tyre fenders on the inside, ribbed flotation pods outside.
        for (float x : {-1.339f,-.501f,.337f,1.175f,2.013f,2.851f}) {
            rod(m,{x,.536f,s*1.517f},{x,.536f,s*1.337f},.226f,tyre,10);
            rod(m,{x,.536f,s*1.373f},{x,.536f,s*1.314f},.118f,iron,8);
            box(m,{x,.56f,s*2.948f},{.29f,.466f,.097f},steel);
            box(m,{x,.637f,s*2.969f},{.207f,.108f,.061f},p.trim);
        }
        // Protective rail and staggered approach lights guide ships at night.
        box(m,{.674f,.842f,s*1.553f},{5.284f,.141f,.222f},pearl);
        box(m,{.744f,.853f,s*2.865f},{5.119f,.134f,.17f},marine);
        for (float x : {-1.547f,-.849f,-.151f,.547f,1.245f,1.943f,2.641f}) {
            box(m,{x,.917f,s*1.552f},{.327f,.057f,.16f},p.glass);
            box(m,{x,.921f,s*2.865f},{.275f,.035f,.151f},signal);
        }
        slab({1.801f,.914f,z},{2.989f,.327f,1.152f},p.team,.157f,.074f);
        for (float x : {1.085f,1.726f,2.367f}) {
            arrow({x,1.094f,z},.302f,.407f,.255f,approach,.031f);
        }
        post(2.881f,z,1.041f,1.244f,.229f,iron,10);
        post(2.881f,z,1.227f,1.409f,.164f,pearl,10);
        beacon({2.881f,1.385f,z},.127f,s>0 ? amber : p.glass);
        box(m,{3.43f,.646f,z},{.138f,.357f,.888f},carbon);
        for(float d : sides) {
            box(m,{3.469f,.659f,z+d*.269f},{.053f,.141f,.18f},lamp);
        }
        for(float x : {-2.948f,.052f}) {
            post(x,z,.771f,.963f,.226f,tyre,10);
            post(x,z,.921f,1.172f,.134f,zinc,10);
            post(x,z,1.093f,1.222f,.207f,iron,10);
        }
        box(m,{bridgeX,.952f,z},{2.127f,.316f,.816f},pier);
        for (float t : sides) {
            const float x=bridgeX+t*.721f;
            // The gantry has a paired A-frame on each floating leg.
            slab({x,1.131f,z},{.581f,.622f,1.051f},steel,.088f,.046f);
            const V root{x,1.355f,z}, crown{bridgeX+t*.165f,3.861f,z};
            bar(m,root,crown,.572f,.452f,marine);
            bar(m,root+V{0,0,s*.294f},crown+V{0,0,s*.294f},.079f,.175f,pearl);
            bar(m,{x,1.32f,z+.349f*s},{bridgeX,2.362f,z+.349f*s},.123f,.124f,zinc);
            box(m,{x,1.129f,z+s*.536f},{.325f,.146f,.051f},amber);
        }
        bar(m,{bridgeX-.56f,2.365f,z},{bridgeX+.56f,2.365f,z},.384f,.216f,iron);
        slab({bridgeX,3.857f,z},{1.269f,.417f,1.214f},pier,.131f,.053f);
        slab({bridgeX,4.068f,z},{1.187f,.183f,1.195f},pearl,.114f,.041f);
    }

    // The operator's pilot house and a vented pump unit on the back pontoon.
    slab({-2.67f,1.473f,-.848f},{1.438f,1.381f,1.917f},p.team,.215f,.155f);
    slab({-2.67f,2.162f,-.848f},{1.476f,.178f,1.979f},zinc,.191f,.027f);
    slab({-2.67f,2.452f,-.848f},{1.316f,.51f,1.793f},recess,.186f);
    slab({-2.67f,2.493f,-.848f},{1.359f,.278f,1.819f},glazing,.186f);
    for(float s : sides) {
        for(float z : {-1.331f,-.848f,-.365f}) {
            box(m,{-2.67f+s*.681f,2.484f,z},{.057f,.187f,.396f},p.glass);
        }
        box(m,{-2.67f,2.484f,-.848f+s*.912f},{.821f,.184f,.057f},p.glass);
        vent({-2.67f,1.491f,-.848f+s*.957f},s,.86f,.55f,4);
    }
    slab({-2.67f,2.753f,-.848f},{1.515f,.218f,2.001f},marine,.197f,.058f);
    box(m,{-2.677f,2.853f,-.968f},{.398f,.059f,1.367f},pearl);
    beacon({-3.093f,2.851f,-1.454f},.096f,amber);
    box(m,{-3.38f,1.456f,-.847f},{.115f,1.176f,.844f},p.dark);
    box(m,{-3.444f,1.397f,-.847f},{.045f,1.065f,.679f},steel);
    box(m,{-3.468f,1.743f,-.847f},{.036f,.185f,.498f},p.glass);
    for(float z : {-1.407f,-.288f}) {
        box(m,{-3.4f,1.471f,z},{.088f,.899f,.081f},zinc);
    }
    slab({-2.636f,1.226f,1.041f},{1.346f,.893f,1.322f},p.dark,.148f,.074f);
    slab({-2.636f,1.676f,1.041f},{1.322f,.194f,1.32f},p.team,.154f,.053f);
    grille({-2.636f,1.769f,1.041f},.954f,.844f,6);
    for(float x : {-2.914f,-2.405f}) {
        post(x,1.794f,.797f,1.417f,.11f,copper,8);
        rod(m,{x,1.347f,1.829f},{x,1.347f,1.602f},.107f,p.trim,8);
    }

    // The trussed yellow bridge is the shipyard's long-range identifier.
    for(float s : sides) {
        const float x=bridgeX+s*.334f;
        box(m,{x,4.197f,0},{.249f,.323f,5.317f},amber);
        box(m,{x,4.369f,0},{.169f,.081f,5.253f},signal);
        for (int i=0;i<7;++i) {
            const float z=-1.583f+i*.526f;
            box(m,{x+s*.123f,4.213f,z},{.04f,.241f,.222f},iron);
        }
    }
    for (int i=0;i<9;++i) {
        const float z=-2.296f+i*.512f;
        const float sign=i%2 ? -1.f : 1.f;
        bar(m,{bridgeX-sign*.295f,4.189f,z},{bridgeX+sign*.295f,4.189f,z+.512f},
            .104f,.149f,copper);
    }
    slab({bridgeX,4.403f,.223f},{1.147f,.29f,.813f},p.team,.119f,.043f);
    grille({bridgeX,4.536f,.223f},.802f,.517f,5);
    for(float s : sides) {
        const float z=.223f+s*.179f;
        rod(m,{bridgeX,4.35f,z},{bridgeX,3.167f,z},.042f,tyre,6);
    }
    slab({bridgeX,3.127f,.223f},{.497f,.402f,.694f},amber,.089f,.042f);
    rod(m,{bridgeX-.316f,3.13f,.223f},{bridgeX+.315f,3.13f,.223f},.118f,iron,8);
    rod(m,{bridgeX,2.99f,.223f},{bridgeX,2.719f,.223f},.078f,steel,8);
    bar(m,{bridgeX,2.722f,.223f},{bridgeX+.217f,2.611f,.223f},.108f,.118f,iron);
    bar(m,{bridgeX+.197f,2.602f,.223f},{bridgeX+.361f,2.821f,.223f},.112f,.121f,iron);
}

// Low landing apron to the south, hangar and glazed approach control behind.
// The marked strip remains unobstructed along the entire X axis.
void Works::airstrip() {
    slab({0,.093f,0},{7.f,.186f,6.f},tyre,.363f,.045f);
    slab({0,.191f,0},{6.952f,.145f,5.952f},zinc,.364f,.028f);
    slab({0,.273f,0},{6.824f,.138f,5.824f},iron,.314f,.023f);
    slab({0,.357f,1.012f},{6.643f,.078f,3.187f},tarmac,.136f,.019f);
    constexpr float strip=1.012f;
    for (float s : sides) {
        const float z=strip+s*1.503f;
        box(m,{0,.404f,z},{6.254f,.028f,.112f},approach);
        box(m,{0,.392f,z+s*.203f},{6.207f,.14f,.188f},p.team);
        for (int i=-5;i<=5;++i) {
            box(m,{i*.569f,.465f,z+s*.202f},{.177f,.061f,.105f},i%2?lamp:p.glass);
        }
        for (int i=-2;i<=2;++i) {
            const float u=strip+.433f*i;
            box(m,{s*2.887f,.404f,u},{.574f,.029f,.206f},approach);
        }
        for (int i=-2;i<=2;++i) {
            box(m,{s*3.267f,.411f,strip+.491f*i},{.069f,.054f,.176f},
                s>0 ? p.glass : orange);
        }
        for (float t : sides) {
            box(m,{s*1.695f,.411f,strip+t*1.024f},{1.012f,.042f,.149f},signal);
        }
    }

    // Fixed-wing apron. Keep the centreline uninterrupted by team paint.
    // Threshold bars, touchdown blocks and turn-in marks each have a distinct
    // cadence so that the runway remains legible at twelve pixels per metre.
    for(int i=-2;i<=2;++i)
        box(m,{i*1.012f,.406f,strip},{.644f,.035f,.142f},approach);
    for(float s:sides) {
        const float z=strip+s*.544f;
        for(float t:sides) {
            box(m,{1.923f*t,.412f,z},{.569f,.041f,.231f},approach);
            box(m,{1.312f*t,.411f,z},{.267f,.036f,.161f},pearl);
        }
        bar(m,{-.541f,.41f,z+s*.419f},{.011f,.41f,z},.132f,.039f,signal);
        bar(m,{-.011f,.41f,z+s*.419f},{.541f,.41f,z},.132f,.039f,signal);
    }

    // Short-span aircraft shelter with an overhanging door on the apron side.
    constexpr float hangar=-1.607f;
    slab({hangar,.947f,-1.876f},{3.298f,1.243f,1.864f},p.dark,.158f,.112f);
    for(float s : sides) {
        const float x=hangar+s*1.433f;
        slab({x,1.039f,-1.831f},{.464f,1.44f,1.976f},p.team,.085f,.041f);
        box(m,{x,1.041f,-.854f},{.191f,.987f,.123f},zinc);
        box(m,{x,1.124f,-.786f},{.093f,.512f,.052f},lamp);
        for(float z : {-2.486f,-2.045f,-1.604f,-1.163f}) {
            box(m,{x+s*.231f,.998f,z},{.104f,.9f,.146f},steel);
        }
        vent({hangar+s*.774f,.979f,-2.811f},-1.f,1.156f,.812f,5);
    }
    box(m,{hangar,1.01f,-.929f},{2.471f,1.287f,.107f},recess);
    for (int i=0;i<4;++i) {
        box(m,{hangar,.947f+i*.16f,-.858f},{2.309f,.134f,.074f},steel);
    }
    box(m,{hangar,.891f,-.813f},{2.177f,.076f,.055f},p.trim);
    slab({hangar,1.678f,-1.797f},{3.473f,.244f,2.13f},pearl,.192f,.049f);
    slab({hangar,1.951f,-1.836f},{3.38f,.478f,2.025f},p.team,.219f,.214f);
    slab({hangar,2.184f,-1.836f},{2.493f,.064f,1.697f},tarmac,.182f,.021f);
    for (float s : sides) {
        box(m,{hangar+s*1.357f,2.18f,-1.836f},{.117f,.055f,1.403f},p.light);
        // Swept white wings wrap the central aircraft marking on the roof.
        bar(m,{hangar+s*.082f,2.221f,-2.067f},{hangar+s*1.038f,2.221f,-1.638f},
            .279f,.042f,approach);
        bar(m,{hangar+s*.065f,2.223f,-1.454f},{hangar+s*.46f,2.223f,-1.3f},
            .159f,.047f,approach);
    }
    slab({hangar,2.229f,-1.865f},{.245f,.063f,1.397f},approach,.097f);
    for(float x : {-.973f,.973f}) {
        box(m,{hangar+x,1.629f,-.725f},{.251f,.095f,.038f},p.glass);
    }

    // Power cart, fuel lines and an approach windsock between tower and roof.
    slab({.703f,.747f,-1.891f},{1.062f,.859f,1.694f},p.team,.149f,.093f);
    grille({.715f,1.161f,-2.091f},.734f,.862f,5);
    for(float x : {.487f,.913f}) {
        post(x,-.981f,.32f,.939f,.089f,copper,8);
        rod(m,{x,.889f,-.932f},{x,.889f,-1.214f},.093f,p.trim,8);
    }
    post(.703f,-1.347f,1.137f,1.407f,.103f,steel,8);
    post(.703f,-1.347f,1.38f,2.773f,.041f,pearl,8);
    rod(m,{.703f,2.651f,-1.347f},{.763f,2.896f,-1.211f},.027f,steel,6);
    rod(m,{.703f,2.651f,-1.347f},{.763f,2.535f,-1.211f},.027f,steel,6);
    for(int i=0;i<4;++i) {
        const float r=.197f-i*.031f;
        const V a{.763f+i*.081f,2.717f-i*.039f,-1.211f+i*.172f};
        cone(m,a,a+V{.083f,-.04f,.176f},r,r-.031f,i%2?pearl:orange,10);
    }

    constexpr float tx=2.259f,tz=-1.862f;
    slab({tx,.603f,tz},{1.756f,.549f,1.785f},p.dark,.217f,.086f);
    slab({tx,1.54f,tz},{1.142f,1.656f,1.179f},p.team,.148f,.085f);
    for(float s : sides) {
        box(m,{tx+s*.55f,1.572f,tz},{.137f,1.525f,.338f},p.light);
        box(m,{tx,1.525f,tz+s*.591f},{.41f,1.054f,.094f},iron);
        for(int i=0;i<4;++i) {
            box(m,{tx,1.099f+i*.253f,tz+s*.643f},{.261f,.128f,.047f},p.glass);
        }
    }
    slab({tx,2.281f,tz},{1.646f,.252f,1.626f},pearl,.366f,.04f);
    slab({tx,2.473f,tz},{1.779f,.262f,1.741f},orange,.377f,.069f);
    for(float s:sides) for(float t:sides) {
        box(m,{tx+s*.287f,2.447f,tz+t*.869f},{.253f,.207f,.029f},pearl);
        box(m,{tx+s*.887f,2.447f,tz+t*.276f},{.034f,.207f,.229f},pearl);
    }
    slab({tx,2.794f,tz},{1.564f,.494f,1.544f},recess,.327f);
    slab({tx,2.794f,tz},{1.599f,.326f,1.583f},glazing,.338f);
    for(float s : sides) {
        for(float d : {-.213f,.213f}) {
            box(m,{tx+d,2.804f,tz+s*.802f},{.357f,.221f,.064f},p.glass);
            box(m,{tx+s*.808f,2.804f,tz+d},{.063f,.221f,.35f},p.glass);
        }
    }
    slab({tx,3.081f,tz},{1.774f,.216f,1.731f},pearl,.355f,.051f);
    slab({tx,3.212f,tz},{1.643f,.19f,1.606f},p.team,.326f,.064f);
    post(tx,tz,3.282f,3.516f,.235f,iron);
    post(tx,tz,3.497f,3.793f,.092f,zinc,8);
    slab({tx,3.714f,tz},{1.073f,.229f,.294f},p.dark,.058f,.033f);
    box(m,{tx,3.715f,tz+.149f},{.852f,.092f,.049f},p.glass);
    beacon({tx,3.818f,tz},.101f,orange);
}

// The launcher has a low fixed foundation and four massive corner shoes.
// Its independently rotating upper assembly only touches the inner race.
void Works::launcherBase() {
    slab({0,.087f,0},{3.f,.174f,3.f},tyre,.341f,.027f);
    slab({0,.196f,0},{2.928f,.153f,2.928f},zinc,.321f,.049f);
    slab({0,.312f,0},{2.754f,.209f,2.754f},iron,.27f,.052f);
    post(0,0,.394f,.788f,1.237f,carbon,12);
    post(0,0,.698f,.837f,1.267f,p.light,12);
    cone(m,{0,.791f,0},{0,1.169f,0},1.244f,.977f,p.team,12);
    for(float s : sides) {
        for(float t : sides) {
            const float x=s*1.006f,z=t*1.006f;
            slab({x,.512f,z},{.744f,.547f,.743f},p.dark,.129f,.067f);
            slab({x,.771f,z},{.689f,.242f,.684f},p.team,.128f,.062f);
            post(x,z,.86f,.956f,.246f,iron,8);
            post(x,z,.941f,1.013f,.169f,zinc,8);
            box(m,{x,.617f,t*1.38f},{.317f,.114f,.073f},lamp);
            box(m,{s*1.38f,.617f,z},{.073f,.114f,.317f},lamp);
            bar(m,{s*.941f,.793f,t*.941f},{s*.633f,1.216f,t*.633f},.243f,.167f,pearl);
        }
        vent({0,.546f,s*1.22f},s,.941f,.241f,2);
        box(m,{s*1.224f,.537f,0},{.124f,.228f,.907f},steel);
        box(m,{s*1.286f,.536f,0},{.049f,.095f,.628f},p.glass);
    }
    post(0,0,1.13f,1.28f,1.156f,zinc,16);
    post(0,0,1.247f,1.435f,1.063f,recess,16);
    for(int i=0;i<16;++i) {
        const float a=i*tau/16.f;
        box(m,{1.046f*std::cos(a),1.358f,1.046f*std::sin(a)},
            {.099f,.104f,.201f},i%2?steel:p.trim,-a);
    }
    post(0,0,1.41f,1.562f,.972f,iron,16);
}

void Works::missiles() {
    post(0,0,1.518f,1.733f,.859f,p.dark,16);
    slab({0,1.833f,0},{1.467f,.364f,1.565f},iron,.267f,.072f);
    slab({-.057f,2.193f,0},{1.2f,.801f,.732f},p.team,.146f,.137f);
    rod(m,{-.272f,2.615f,-.904f},{-.272f,2.615f,.904f},.279f,steel,12);

    // The white tapered tips, two tilted rails and search panel are visible
    // from directly overhead. Each launcher points forward and 42 degrees up.
    constexpr V dir{.7431448f,.6691306f,0};
    constexpr V top{-.6691306f,.7431448f,0};
    for(float s : sides) {
        const float z=s*.629f;
        const V tail{-.997f,1.962f,z};
        auto at=[&](float t,float elev=0.f) { return tail+dir*t+top*elev; };
        bar(m,at(-.022f,-.143f),at(2.227f,-.143f),.612f,.288f,p.dark);
        bar(m,at(.05f),at(1.936f),.539f,.547f,p.team);
        bar(m,at(.258f,.272f),at(1.709f,.272f),.272f,.061f,p.light);
        for (float t : {.103f,1.542f,1.883f}) {
            bar(m,at(t-.085f),at(t+.087f),.604f,.607f,t>1.8f?carbon:pearl);
        }
        rod(m,at(-.086f),at(.056f),.255f,steel,10);
        rod(m,at(-.093f),at(-.072f),.161f,recess,10);
        rod(m,at(1.892f),at(2.496f),.222f,pearl,10);
        rod(m,at(2.342f),at(2.431f),.235f,p.dark,10);
        cone(m,at(2.481f),at(2.762f),.226f,.162f,pearl,10);
        cone(m,at(2.754f),at(3.054f),.163f,.019f,orange,10);
        bar(m,at(2.064f,.184f),at(2.294f,.184f),.068f,.224f,amber);
        for (float t : sides) {
            const V d{0,0,t*.229f};
            bar(m,at(1.965f)+d,at(2.249f)+d,.215f,.052f,zinc);
        }
        const V pivot=at(.976f);
        rod(m,pivot+V{0,0,s*.179f},pivot+V{0,0,s*.401f},.326f,carbon,10);
        rod(m,pivot+V{0,0,s*.391f},pivot+V{0,0,s*.436f},.24f,p.team,10);
        rod(m,pivot+V{0,0,s*.426f},pivot+V{0,0,s*.466f},.115f,p.trim,8);
        const V foot{.542f,1.958f,s*.566f};
        rod(m,foot,at(1.945f,-.212f),.076f,piston,8);
        rod(m,foot,foot+(at(1.945f,-.212f)-foot)*.61f,.116f,iron,8);
    }
    slab({.334f,2.456f,0},{.618f,.316f,.523f},carbon,.085f,.039f);
    box(m,{.646f,2.458f,0},{.062f,.17f,.383f},p.glass);
    box(m,{.35f,2.613f,0},{.291f,.043f,.306f},pearl);
    post(-.446f,0,2.409f,2.824f,.112f,zinc,8);
    slab({-.47f,2.952f,0},{.342f,.455f,1.077f},p.dark,.061f,.041f);
    box(m,{-.295f,2.957f,0},{.059f,.262f,.951f},glazing);
    for(float z : {-.359f,-.12f,.12f,.359f}) {
        box(m,{-.251f,2.956f,z},{.038f,.146f,.15f},p.glass);
    }
    box(m,{-.47f,3.186f,0},{.218f,.047f,.871f},p.light);
    box(m,{-.643f,2.971f,0},{.036f,.133f,.672f},p.team);
}

// The shortened tracked hull has exposed road wheels and boxy bolt-on skirts.
// Forward is +X. The upper annulus is the only point of contact with the gun.
void Works::trackPair() {
    slab({0,.398f,0},{2.791f,.401f,1.317f},carbon,.158f,.064f);
    for (float s : sides) {
        const float z=.697f*s;
        slab({0,.198f,z},{2.406f,.396f,.383f},tyre,.085f);
        slab({0,.438f,z},{2.914f,.415f,.411f},carbon,.069f,.032f);
        for(float end : sides) {
            bar(m,{end*1.131f,.112f,z},{end*1.387f,.347f,z},.396f,.255f,tyre);
            for(int i=0;i<3;++i) {
                const V a{end*(1.192f+.091f*i),.029f+.089f*i,z};
                bar(m,a,a+V{end*.055f,.058f,0},.417f,.053f,iron);
            }
            box(m,{end*1.452f,.409f,z},{.043f,.115f,.351f},steel);
        }
        for(int i=-2;i<=2;++i) {
            const float x=.535f*i;
            const bool drive=std::abs(i)==2;
            const float y=drive?.321f:.287f;
            auto axle=[=](float d){return V{x,y,s*d};};
            rod(m,axle(.856f),axle(.906f),.235f,iron,10);
            rod(m,axle(.9f),axle(.919f),.179f,drive?p.dark:tyre,10);
            rod(m,axle(.915f),axle(.945f),.088f,drive?p.trim:steel,8);
            box(m,{x,.086f,s*.904f},{.267f,.067f,.044f},carbon);
        }
        slab({0,.635f,z},{2.956f,.193f,.49f},iron,.072f,.034f);
        for(int i=-1;i<=1;++i) {
            const float x=i*.911f;
            slab({x,.754f,z},{.877f,.232f,.501f},p.team,.058f,.056f);
            box(m,{x,.72f,s*.947f},{.413f,.064f,.006f},p.light);
        }
        box(m,{1.036f,.865f,z},{.176f,.051f,.349f},pearl);
        box(m,{-1.186f,.87f,z},{.147f,.039f,.352f},p.light);
        box(m,{1.426f,.704f,z},{.095f,.155f,.255f},carbon);
        box(m,{1.477f,.721f,z},{.046f,.079f,.19f},lamp);
        box(m,{-1.439f,.726f,z},{.091f,.121f,.214f},carbon);
        box(m,{-1.4825f,.749f,z},{.035f,.052f,.161f},orange);
    }
    slab({0,.639f,0},{2.899f,.342f,1.34f},p.dark,.174f,.065f);
    slab({-.03f,.788f,0},{2.774f,.232f,1.193f},p.team,.161f,.133f);
    grille({-.979f,.904f,0},.476f,.832f,5);
    slab({.966f,.904f,0},{.38f,.108f,.677f},iron,.058f,.026f);
    box(m,{1.158f,.915f,0},{.036f,.073f,.449f},p.glass);
    arrow({.804f,.918f,0},.166f,.3f,.138f,pearl);
    for(float s : sides) {
        bar(m,{1.302f,.783f,s*.334f},{1.173f,.9f,s*.334f},.118f,.038f,zinc);
    }
    slab({1.388f,.498f,0},{.198f,.149f,1.03f},steel,.046f,.019f);
    box(m,{-1.426f,.528f,0},{.063f,.214f,.77f},tyre);
    for(float z : {-.275f,-.1375f,0.f,.1375f,.275f}) {
        box(m,{-1.462f,.527f,z},{.047f,.154f,.067f},steel);
    }
    post(0,0,.884f,.989f,.656f,carbon,16);
    post(0,0,.978f,1.035f,.601f,zinc,16);
}

void Works::gunMount() {
    post(0,0,1.014f,1.183f,.587f,iron,14);
    slab({-.137f,1.218f,0},{1.414f,.312f,1.409f},p.dark,.175f,.059f);
    slab({-.216f,1.408f,0},{1.144f,.365f,.693f},p.team,.127f,.048f);
    slab({.209f,1.531f,0},{.564f,.213f,.503f},carbon,.079f,.032f);
    box(m,{.485f,1.557f,0},{.047f,.109f,.353f},p.glass);
    box(m,{.187f,1.637f,0},{.315f,.036f,.176f},pearl);
    for(float s : sides) {
        const float z=s*.544f;
        const V pivot{.068f,1.319f,z};
        const V axis{.9486833f,.3162278f,0};
        auto at=[&](float t){ return pivot+axis*t; };

        // Separate breeches, copper feed blocks and prominent slotted muzzles.
        slab({-.31f,1.383f,z},{1.013f,.482f,.517f},p.team,.091f,.066f);
        box(m,{-.566f,1.62f,z},{.225f,.044f,.334f},pearl);
        slab({-.243f,1.338f,s*.822f},{.793f,.263f,.205f},carbon,.051f,.024f);
        for(float x : {-.536f,-.398f,-.26f,-.122f}) {
            box(m,{x,1.359f,s*.926f},{.077f,.158f,.043f},copper);
        }
        bar(m,at(-.095f),at(.591f),.349f,.342f,p.dark);
        bar(m,at(.397f),at(.548f),.362f,.354f,p.light);
        rod(m,at(.543f),at(.798f),.143f,steel,10);
        rod(m,at(.698f),at(.821f),.157f,p.trim,10);
        rod(m,at(.804f),at(1.651f),.084f,tyre,10);
        for(float t : {.873f,1.017f,1.161f}) {
            rod(m,at(t),at(t+.061f),.117f,steel,8);
        }
        rod(m,at(1.514f),at(1.779f),.137f,iron,10);
        for(float t : {1.546f,1.659f}) {
            rod(m,at(t),at(t+.048f),.143f,tyre,10);
        }
        rod(m,at(1.736f),at(1.811f),.141f,zinc,10);
        rod(m,at(1.803f),at(1.824f),.089f,recess,10);
        rod(m,{.056f,1.333f,s*.751f},{.056f,1.333f,s*.901f},.188f,iron,10);
        rod(m,{.056f,1.333f,s*.885f},{.056f,1.333f,s*.95f},.113f,p.trim,8);
    }

    // This crosswise radar folds into the gap behind the two cannon mounts.
    slab({-.473f,1.624f,0},{.443f,.163f,.398f},p.light,.066f,.03f);
    post(-.546f,0,1.681f,1.909f,.102f,zinc,8);
    slab({-.584f,1.94f,0},{.262f,.337f,1.113f},p.dark,.066f,.046f);
    box(m,{-.453f,1.938f,0},{.047f,.229f,.943f},glazing);
    for(float z : {-.342f,-.114f,.114f,.342f}) {
        box(m,{-.422f,1.945f,z},{.051f,.117f,.172f},p.glass);
    }
    box(m,{-.581f,2.104f,0},{.166f,.043f,.904f},pearl);
    box(m,{-.711f,1.962f,0},{.059f,.154f,.899f},p.team);
    for(float z : {-.246f,0.f,.246f}) {
        box(m,{-.741f,1.949f,z},{.053f,.189f,.069f},p.light);
    }
}

} // namespace

Mesh facility(Facility kind,int side) {
    Works w(side);
    switch (kind) {
    case Facility::Shipyard: w.slipway(); break;
    case Facility::Airfield: w.airstrip(); break;
    case Facility::SAM:      w.launcherBase(); break;
    }
    return std::move(w.m);
}

Mesh samHead(int side) {
    Works w(side);
    w.missiles();
    return std::move(w.m);
}

Mesh flakVehicle(int side) {
    Works w(side);
    w.trackPair();
    return std::move(w.m);
}

Mesh flakHead(int side) {
    Works w(side);
    w.gunMount();
    return std::move(w.m);
}

} // namespace forge::art
