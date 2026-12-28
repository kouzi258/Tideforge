#include "mesh.hpp"

#include <cmath>
#include <utility>

namespace forge::art {
namespace {

// Shared materials on the sea wall's prefabricated structures. Their high-contrast
// shapes and roof markings are deliberately scaled for the strategic camera.
constexpr Color rubber = 0x182432;
constexpr Color recess = 0x0c1925;
constexpr Color iron = 0x354756;
constexpr Color steel = 0x647b87;
constexpr Color zinc = 0x9fb3b7;
constexpr Color shell = 0xedeadd;
constexpr Color copper = 0xc57536;
constexpr Color amber = 0xffad30;
constexpr Color lamp = 0xffe89c;
constexpr Color sea = 0x1a556a;
// Service colours belong to the equipment. The player owns the chassis,
// access panels and shoulder bands even when a structure changes hands.
constexpr Color bridge = 0x327bcc, navy = 0x163b60;
constexpr Color coil = 0xd6ef48, dynamo = 0x099f99, ceramic = 0x84f9da;
constexpr Color oreGold = 0xffb229, oreLight = 0xffd65a, ochre = 0xb6691c;
constexpr Color canvas = 0x566d42, canvasShade = 0x344e36, linen = 0xffefd1;
constexpr Color forgeBlack = 0x242c36, gantry = 0xff8426;
constexpr Color service = 0x12bbae, enamel = 0xf4f8ed, serviceDark = 0x126464;
constexpr float tau = 6.28318530718f;

struct Yard {
    Mesh m;
    Paint p;

    explicit Yard(int side) : p(paint(side)) { m.vertices.reserve(13500); }

    void plate(V center, V size, Color color, float clip, float edge=0.f) {
        bevel(m, center, size, clip, color, edge);
    }

    void drum(float x, float z, float low, float top, float radius, Color color, int sides=12) {
        rod(m, {x,low,z}, {x,top,z}, radius, color, sides);
    }

    // Load bearing skirt, concrete edge and nonslip floor at Y=.32.
    void deck(float width, float depth) {
        plate({0,.091f,0}, {width,.182f,depth}, rubber,.36f,.046f);
        plate({0,.202f,0}, {width-.07f,.134f,depth-.07f}, zinc,.34f,.024f);
        plate({0,.269f,0}, {width-.19f,.102f,depth-.19f}, iron,.31f,.023f);
        for (float s : {-1.f,1.f}) {
            for (float t : {-1.f,1.f}) {
                const float x=s*(width*.5f-.39f), z=t*(depth*.5f-.38f);
                plate({x,.318f,z}, {.48f,.129f,.41f}, rubber,.096f,.023f);
                box(m,{x,.385f,z},{.275f,.037f,.114f},p.trim);
            }
            box(m,{s*(width*.5f-.12f),.26f,0},{.126f,.143f,depth*.55f},p.team);
        }
    }

    // Lights along an inset steel door. The wall behind ends at Z=front.
    void gate(float x, float front, float width, float height, float bottom=.32f) {
        const float mid=bottom+height*.5f;
        box(m,{x,mid,front+.028f},{width+.1f,height,.11f},recess);
        for (float s : {-1.f,1.f}) {
            box(m,{x+s*width*.239f,mid,front+.092f},{width*.447f,height*.92f,.088f},steel);
            box(m,{x+s*width*.517f,mid,front+.12f},{.104f,height+.088f,.183f},p.dark);
            box(m,{x+s*width*.517f,mid+.12f,front+.217f},{.068f,height*.38f,.036f},lamp);
            for (float k : {-.28f,-.11f,.065f}) {
                box(m,{x+s*width*.239f,mid+k*height,front+.143f},
                    {width*.412f,.038f,.041f},iron);
            }
        }
        box(m,{x,mid+height*.328f,front+.158f},{width*.775f,.086f,.081f},recess);
        box(m,{x,mid+height*.328f,front+.207f},{width*.67f,.052f,.025f},p.glass);
        plate({x,bottom+height+.053f,front+.126f},{width+.33f,.152f,.439f},shell,.066f,.029f);
    }

    // Recessed roof louvres run across X, with roof surface given by o.y.
    void vent(V o, float width, float depth, int count) {
        plate(o+V{0,.018f,0},{width,.093f,depth},rubber,.061f,.016f);
        const float gap=(depth-.08f)/static_cast<float>(count);
        for (int i=0;i<count;++i) {
            const float z=(static_cast<float>(i)+.5f)*gap-depth*.5f+.04f;
            box(m,o+V{0,.068f,z},{width-.106f,.047f,gap*.568f},steel);
        }
    }

    // Rear cooling screens face -Z. The first two ribs are zinc for visibility
    // when the opposing player's buildings are seen from behind.
    void screen(V o, float width, float height, int count) {
        plate(o+V{0,0,-.034f},{width+.125f,height+.113f,.154f},steel,.046f,.021f);
        box(m,o+V{0,0,-.117f},{width,height,.049f},recess);
        const float gap=height/static_cast<float>(count);
        for (int i=0;i<count;++i) {
            const float y=height*.5f-(static_cast<float>(i)+.5f)*gap;
            box(m,o+V{0,y,-.149f},{width-.065f,gap*.512f,.052f},i<2?zinc:iron);
        }
    }

    // Visible impeller set into an annular cowling. Blades are swept in plan.
    void fan(V o, float radius, Color rim, bool generator=false) {
        const float r=radius;
        drum(o.x,o.z,o.y-.065f,o.y+.055f,r,rim,16);
        drum(o.x,o.z,o.y+.041f,o.y+.069f,r*(generator?.794f:.862f),recess,16);
        auto blade=[o,r](float a,float d,float h){
            return o+V{r*d*std::cos(a),h,r*d*std::sin(a)};
        };
        const int count=generator?6:8;
        for (int i=0;i<count;++i) {
            const float a=static_cast<float>(i)*tau/count;
            const V edge[]={blade(a,.23f,.078f),blade(a+.4f,.23f,.096f),
                blade(a+(generator?.855f:.67f),.747f,.118f),blade(a+.287f,.756f,.078f)};
            const V d{0,.022f,0};
            quad(m,edge[0],edge[1],edge[2],edge[3],generator?ceramic:zinc);
            quad(m,edge[3]-d,edge[2]-d,edge[1]-d,edge[0]-d,steel);
            for(int j=0;j<4;++j) {
                const V u=edge[j],v=edge[(j+1)%4];
                quad(m,u,u-d,v-d,v,iron);
            }
        }
        drum(o.x,o.z,o.y+.058f,o.y+.124f,r*.302f,generator?dynamo:iron);
        drum(o.x,o.z,o.y+.117f,o.y+.146f,r*.184f,generator?coil:p.trim);
    }

    // Continuous raised ribs face inland (-Z). The inboard seam is shared.
    void chevron(V tip, float halfWidth, float depth, float thickness, Color color) {
        const V a{halfWidth,0,depth},b{-halfWidth,0,depth},back{0,0,thickness};
        const V e[]{tip,tip+b,tip+b+back,tip+back,tip+a+back,tip+a};
        const V drop{0,.068f,0};
        for(int i=0;i<6;i++) {
            const V u=e[i],v=e[(i+1)%6];
            quad(m,u,u-drop,v-drop,v,color);
        }
        for(int i:{0,3}) {
            const V u=e[i],v=e[i+1],w=e[i+2],q=e[(i+3)%6];
            quad(m,u,v,w,q,color);
            quad(m,q-drop,w-drop,v-drop,u-drop,color);
        }
    }

    // A short stack. The outlet is dark even when the sun is directly above.
    void flue(float x, float z, float bottom, float top, float r) {
        drum(x,z,bottom,top-.103f,r,iron);
        drum(x,z,bottom-.015f,bottom+.29f,r*1.242f,steel);
        drum(x,z,top-.704f,top-.194f,r*1.059f,gantry);
        drum(x,z,top-.407f,top-.303f,r*1.085f,shell);
        drum(x,z,top-.198f,top-.056f,r*1.104f,rubber);
        drum(x,z,top-.074f,top,r*1.136f,zinc);
        drum(x,z,top-.016f,top+.01f,r*.776f,recess);
    }

    void headquarters();
    void power();
    void refinery();
    void barracks();
    void factory();
    void sentry();
    void head();
    void repair();
};

// A ship's bridge riding on broad pontoons. The split-chevron roof remains
// legible after the movable command carrier has unfolded into its base.
void Yard::headquarters() {
    deck(7.f,6.f);
    plate({0,.922f,-.11f},{5.87f,1.277f,4.32f},p.dark,.52f,.137f);
    plate({0,1.561f,-.14f},{5.72f,.244f,4.33f},p.light,.57f,.047f);
    gate(0,2.05f,1.98f,1.106f);
    for(int i=0;i<3;++i) {
        const float n=static_cast<float>(i);
        box(m,{0,.385f+.084f*n,2.763f-.16f*n},{2.05f,.136f+.042f*n,.172f},i==2?zinc:steel);
    }
    for(float s : {-1.f,1.f}) {
        const float x=s*2.454f;
        plate({x,.816f,0},{1.57f,1.049f,4.94f},iron,.34f,.095f);
        plate({x,1.353f,0},{1.667f,.228f,4.95f},p.light,.365f,.064f);
        plate({x,1.585f,0},{1.5f,.456f,4.772f},p.team,.345f,.124f);
        plate({x,.88f,2.469f},{1.07f,.85f,.267f},p.dark,.102f,.053f);
        for(int i=0;i<4;++i) {
            box(m,{x,.66f+.135f*static_cast<float>(i),2.613f},{.813f,.073f,.059f},steel);
        }
        box(m,{x,1.376f,2.477f},{.716f,.085f,.063f},lamp);
        box(m,{x,1.815f,1.974f},{1.046f,.056f,.221f},shell);
        vent({x,1.81f,1.248f},.893f,.922f,5);
        vent({x,1.81f,-1.716f},.824f,.71f,4);
        for (float z : {-1.39f,-.53f,.33f,1.19f}) {
            box(m,{s*3.243f,.859f,z},{.156f,.868f,.225f},steel);
            box(m,{s*3.325f,1.043f,z},{.036f,.154f,.148f},amber);
        }
        plate({s*1.453f,1.132f,2.056f},{.468f,1.577f,.651f},p.team,.135f,.106f);
        box(m,{s*1.453f,1.281f,2.387f},{.174f,.961f,.089f},shell);
        box(m,{s*1.453f,1.622f,2.439f},{.091f,.145f,.039f},amber);
        screen({x,.873f,-2.467f},.781f,.513f,4);
        screen({s*1.014f,.893f,-2.269f},.794f,.764f,5);
        box(m,{s*.471f,.936f,-2.372f},{.112f,1.046f,.214f},p.team);
        box(m,{s*.471f,1.207f,-2.493f},{.07f,.246f,.056f},amber);
    }
    box(m,{0,.9f,-2.284f},{.851f,1.012f,.153f},rubber);
    box(m,{0,.888f,-2.361f},{.685f,.939f,.067f},steel);
    box(m,{0,1.174f,-2.397f},{.501f,.127f,.061f},p.glass);
    box(m,{0,.38f,-2.615f},{1.019f,.148f,.34f},zinc);

    // Glazed upper bridge with a protruding storm visor.
    plate({0,1.987f,-.173f},{3.841f,.857f,3.786f},p.team,.546f,.183f);
    plate({0,2.295f,-.121f},{4.03f,.165f,3.766f},zinc,.598f,.036f);
    plate({0,2.568f,-.117f},{3.889f,.508f,3.641f},recess,.536f);
    plate({0,2.56f,-.114f},{3.924f,.316f,3.67f},sea,.544f);
    for(float x : {-1.08f,-.54f,0.f,.54f,1.08f}) {
        box(m,{x,2.54f,1.736f},{.463f,.227f,.047f},p.glass);
        box(m,{x,2.54f,-1.969f},{.463f,.227f,.051f},p.glass);
    }
    for (float s : {-1.f,1.f}) {
        for(float z : {-1.04f,-.48f,.08f,.64f}) {
            box(m,{s*1.976f,2.533f,z},{.046f,.222f,.472f},p.glass);
        }
        for (float z : {-1.311f,-.761f,-.201f,.359f,.919f}) {
            box(m,{s*1.986f,2.57f,z},{.083f,.463f,.09f},p.dark);
        }
    }
    // A high, three-pronged bridge crown. White buttresses turn in at the
    // visor and frame the blue flag deck independently of ownership.
    plate({0,2.863f,-.127f},{4.059f,.237f,3.793f},shell,.656f,.057f);
    plate({0,3.051f,-.111f},{3.917f,.353f,3.679f},navy,.642f,.083f);
    plate({0,3.283f,-.163f},{2.848f,.381f,3.436f},bridge,.455f,.104f);
    plate({0,3.492f,-.304f},{2.452f,.117f,2.897f},bridge,.339f,.034f);
    chevron({0,3.591f,-1.406f},1.13f,.575f,.435f,enamel);
    chevron({0,3.591f,-.499f},1.13f,.575f,.435f,enamel);
    plate({0,3.563f,.886f},{.808f,.065f,.216f},navy,.062f,.018f);
    box(m,{0,3.597f,.886f},{.564f,.038f,.111f},p.trim);
    for(float s : {-1.f,1.f}) {
        const float x=1.572f*s;
        plate({x,3.306f,-.427f},{.532f,.455f,2.591f},shell,.149f,.073f);
        plate({x,3.581f,-1.131f},{.514f,.225f,1.213f},enamel,.124f,.055f);
        box(m,{x,3.692f,-1.317f},{.313f,.037f,.411f},bridge);
        bar(m,{x,3.344f,.725f},{.872f*s,3.255f,1.398f},.481f,.336f,shell);
        box(m,{s*.514f,3.294f,1.491f},{.73f,.132f,.185f},p.team);
        box(m,{s*.513f,3.307f,1.593f},{.539f,.078f,.067f},p.glass);
    }

    // Port radome and starboard cross-bar antenna.
    drum(-2.565f,-.315f,1.747f,2.061f,.619f,p.dark);
    drum(-2.565f,-.315f,2.006f,2.145f,.573f,shell);
    orb(m,{-2.565f,2.139f,-.315f},{.531f,.51f,.531f},shell,12,8);
    drum(-2.565f,-.315f,2.108f,2.232f,.551f,steel);
    drum(-2.565f,-.315f,2.199f,2.256f,.556f,p.trim);
    drum(2.571f,-.352f,1.773f,2.041f,.572f,rubber);
    drum(2.571f,-.352f,1.998f,2.183f,.489f,zinc);
    cone(m,{2.571f,2.091f,-.352f},{2.571f,3.353f,-.352f},.394f,.215f,p.dark,8);
    for(float z : {-.673f,-.03f}) {
        rod(m,{2.571f,2.103f,z},{2.571f,3.232f,-.352f},.07f,steel,6);
    }
    drum(2.571f,-.352f,3.221f,3.417f,.306f,p.trim);
    drum(2.571f,-.352f,3.399f,4.872f,.082f,zinc,8);
    for(float y : {3.658f,4.225f}) {
        plate({2.571f,y,-.352f},{.351f,.222f,1.604f},p.dark,.073f,.036f);
        box(m,{2.571f,y+.12f,-.352f},{.194f,.057f,1.397f},shell);
        for (float z : {-1.076f,.373f}) {
            box(m,{2.571f,y+.206f,z},{.149f,.534f,.132f},p.team);
            box(m,{2.571f,y+.467f,z},{.152f,.105f,.136f},amber);
        }
    }
    drum(2.571f,-.352f,4.81f,4.997f,.104f,lamp,8);
}

// Twin seawater turbines and their front electrical switchboard.
void Yard::power() {
    deck(4.f,4.f);
    plate({0,.587f,-.23f},{3.568f,.576f,2.97f},p.dark,.365f,.098f);
    plate({0,.856f,-.23f},{3.509f,.195f,2.873f},steel,.345f,.061f);
    for (float s : {-1.f,1.f}) {
        const float x=s*.883f, z=-.545f;
        drum(x,z,.861f,1.192f,.859f,p.team);
        cone(m,{x,1.154f,z},{x,1.833f,z},.821f,.619f,dynamo,12);
        drum(x,z,1.715f,2.29f,.643f,rubber);
        for(int i=0;i<12;++i) {
            const float a=static_cast<float>(i)*tau/12.f;
            const float c=std::cos(a), d=std::sin(a);
            rod(m,{x+c*.666f,1.598f,z+d*.666f},{x+c*.676f,2.345f,z+d*.676f},
                .072f,i%3?copper:coil,6);
        }
        drum(x,z,1.636f,1.776f,.743f,iron);
        drum(x,z,2.222f,2.416f,.758f,coil);
        cone(m,{x,2.371f,z},{x,2.954f,z},.675f,.85f,dynamo,12);
        drum(x,z,2.888f,3.081f,.848f,p.team);
        drum(x,z,3.004f,3.138f,.857f,ceramic);
        drum(x,z,3.096f,3.285f,.763f,recess,16);
        drum(x,z,3.221f,3.351f,.863f,dynamo,16);
        fan({x,3.334f,z},.831f,coil,true);

        // High-current risers and isolators are visible from the seaward side.
        const float path=s*1.417f;
        for (float shift : {-.132f,.132f}) {
            const float u=path+shift;
            rod(m,{x,1.185f,z+.331f},{u,1.185f,.254f},.108f,steel,8);
            rod(m,{u,1.104f,.248f},{u,1.658f,.248f},.101f,copper,8);
            rod(m,{u,1.65f,.175f},{u,1.65f,1.36f},.108f,coil,8);
            rod(m,{u,1.721f,1.302f},{u,.583f,1.302f},.104f,copper,8);
            for(float k : {.804f,1.044f,1.284f}) drum(u,1.302f,k,k+.09f,.126f,zinc,8);
        }
        plate({path,.609f,1.271f},{.619f,.637f,.768f},p.dark,.111f,.055f);
        plate({path,1.682f,.626f},{.602f,.301f,.237f},dynamo,.048f,.034f);
        for (float y : {.531f,.707f}) box(m,{path,y,1.664f},{.375f,.08f,.054f},lamp);
        box(m,{s*1.806f,.688f,-.459f},{.127f,.331f,1.179f},p.team);
        screen({x,.594f,-1.713f},.996f,.343f,3);
        drum(x,-1.528f,.886f,1.596f,.101f,copper,8);
        rod(m,{x,1.562f,-1.56f},{x,1.562f,z},.124f,steel,8);
    }
    rod(m,{-.883f,1.451f,-1.53f},{.883f,1.451f,-1.53f},.089f,p.trim,8);
    plate({0,1.266f,-1.547f},{.52f,.722f,.513f},p.dark,.089f,.052f);
    plate({0,1.595f,-1.547f},{.54f,.154f,.55f},p.team,.091f,.037f);
    box(m,{0,1.286f,-1.806f},{.278f,.146f,.055f},p.glass);

    plate({0,.996f,1.062f},{2.086f,1.373f,1.305f},p.team,.243f,.148f);
    plate({0,1.651f,1.066f},{2.088f,.15f,1.312f},dynamo,.223f,.042f);
    plate({0,1.794f,1.052f},{1.957f,.252f,1.231f},recess,.206f,.056f);
    for(float x : {-.689f,.689f}) vent({x,1.916f,1.064f},.335f,.819f,4);
    // A continuous raised bolt. The two notches stay open at low zoom.
    constexpr float h=1.962f;
    constexpr V bolt[]={{-.138f,h,.558f},{.32f,h,.558f},{.055f,h,.932f},
                        {.429f,h,.932f},{-.285f,h,1.55f},{-.103f,h,1.111f},{-.426f,h,1.111f}};
    constexpr V drop{0,.071f,0};
    constexpr int faces[][3]={{0,2,1},{0,6,2},{6,5,2},{2,4,3},{2,5,4}};
    for(const auto& face:faces) {
        const V a=bolt[face[0]],b=bolt[face[1]],c=bolt[face[2]];
        tri(m,a,b,c,coil);
        tri(m,a-drop,c-drop,b-drop,dynamo);
    }
    for(int i=0;i<7;++i) {
        const V a=bolt[i],b=bolt[(i+1)%7];
        quad(m,a,b,b-drop,a-drop,coil);
    }
    box(m,{0,1.012f,1.714f},{1.435f,.649f,.128f},p.dark);
    for (float x : {-.457f,0.f,.457f}) {
        box(m,{x,1.141f,1.788f},{.272f,.104f,.084f},p.glass);
        box(m,{x,.884f,1.79f},{.269f,.184f,.087f},iron);
        box(m,{x,.883f,1.831f},{.155f,.064f,.064f},amber);
    }
}

// A pair of pressure vessels, an open ore hopper and a loaded cable gantry.
void Yard::refinery() {
    deck(5.f,4.f);
    plate({-1.436f,.623f,0},{1.775f,.633f,3.46f},p.dark,.246f,.076f);
    plate({-1.436f,.937f,0},{1.716f,.163f,3.443f},steel,.236f,.049f);
    for(int i=0;i<2;++i) {
        const float z=i==0 ? -.798f : .788f;
        const float x=-1.438f, top=i==0 ? 3.62f : 2.64f;
        drum(x,z,.926f,top-.434f,.711f,oreGold);
        drum(x,z,1.033f,1.222f,.765f,iron);
        drum(x,z,1.298f,1.583f,.731f,p.team);
        drum(x,z,top-.846f,top-.648f,.751f,ochre);
        cone(m,{x,top-.517f,z},{x,top-.193f,z},.751f,.525f,oreLight,12);
        drum(x,z,top-.563f,top-.397f,.773f,iron);
        drum(x,z,top-.281f,top-.055f,.541f,oreGold);
        drum(x,z,top-.112f,top,.422f,ochre);
        drum(x,z,top-.018f,top+.049f,.303f,rubber);
        box(m,{x,top+.049f,z},{.423f,.072f,.109f},lamp);
        // Narrow level indicator, protected behind the outside ladder.
        box(m,{-2.159f,1.55f,z},{.107f,.916f,.187f},rubber);
        box(m,{-2.22f,1.552f,z},{.05f,.657f,.093f},amber);
        rod(m,{-.712f,1.679f,z},{-.712f,1.018f,z},.087f,copper,8);
        rod(m,{-.744f,1.161f,z},{-.179f,1.161f,z},.093f,p.trim,8);
    }
    rod(m,{-1.428f,2.174f,-.481f},{-1.428f,2.174f,.512f},.12f,iron,8);
    for(float x : {-1.917f,-1.682f}) {
        box(m,{x,.671f,1.756f},{.146f,.431f,.128f},p.light);
    }
    for (float x : {-1.283f,-1.039f}) {
        box(m,{x,.607f,1.765f},{.123f,.34f,.121f},p.trim);
    }

    // The tank car unloads on the low apron. Rollers carry ore up an exposed
    // black belt to a shorter hopper, leaving the feed path visible from above.
    plate({.852f,.806f,-.055f},{2.733f,.991f,1.859f},iron,.264f,.088f);
    plate({.852f,1.271f,-.055f},{2.744f,.256f,1.876f},p.team,.211f,.063f);
    const V low{.852f,.437f,1.807f}, high{.852f,1.713f,.898f};
    const V lift{0,.58f,.814f};
    bar(m,low,high,1.659f,.195f,recess);
    for(int n=0;n<7;++n) {
        const V tread=low+(high-low)*(.035f+.151f*n)+lift*.095f;
        bar(m,tread-V{.785f,0,0},tread+V{.785f,0,0},.09f,.114f,n%3?steel:zinc);
        if(n==1||n==3||n==4) {
            const V chip=tread+V{n==3?-.407f:.291f,.122f,.051f};
            cone(m,chip-lift*.084f,chip+lift*.14f,.191f,.094f,n==1?oreLight:oreGold,5);
        }
    }
    for(float s : {-1.f,1.f}) {
        const V out{.923f*s,0,0};
        bar(m,low+out,high+out,.209f,.412f,oreGold);
        plate({.852f+s*1.117f,.707f,1.183f},{.412f,.793f,1.059f},p.team,.092f,.069f);
        box(m,{.852f+s*1.124f,.743f,1.709f},{.275f,.165f,.098f},rubber);
        box(m,{.852f+s*1.124f,.751f,1.763f},{.202f,.094f,.046f},lamp);
    }
    plate({.852f,1.417f,.133f},{2.535f,.229f,1.631f},p.dark,.255f,.042f);
    plate({.852f,1.549f,.133f},{2.688f,.27f,1.727f},oreGold,.231f,.084f);
    plate({.852f,1.688f,.133f},{2.346f,.043f,1.469f},recess,.219f);
    // Each triple gives X, exposed height and Z for an irregular load of ore.
    constexpr V ore[]={{.051f,.36f,.058f},{.642f,.257f,-.074f},{1.11f,.4f,.212f},
        {1.55f,.191f,-.096f},{.27f,.249f,.728f},{.84f,.417f,.529f},
        {1.306f,.281f,.92f},{1.623f,.301f,.612f},{.851f,.226f,1.044f}};
    int i=0;
    for(V stone : ore) {
        const float x=stone.x,z=stone.z*.761f-.118f,h=stone.y;
        const float tilt=i%2==0?.105f:-.083f;
        cone(m,{x,1.613f,z},{x+tilt,1.697f+h,z+.051f},.351f,.162f,
            i%3==1?ochre:oreGold,5);
        cone(m,{x+tilt,1.693f+h,z+.051f},{x+tilt+.06f,1.836f+h,z+.134f},
            .163f,.046f,i%3==0?lamp:oreLight,5);
        ++i;
    }
    for(float s : {-1.f,1.f}) {
        box(m,{.852f+1.128f*s,1.566f,.982f},{.188f,.141f,.056f},rubber);
    }

    // Counterweighted crane. The lower A-frame carries a pulley over the ore.
    plate({.851f,1.105f,-1.243f},{1.974f,1.613f,1.087f},p.team,.137f,.084f);
    plate({.851f,1.921f,-1.243f},{1.998f,.232f,1.076f},zinc,.147f,.044f);
    screen({.851f,1.18f,-1.775f},1.196f,.799f,5);
    screen({-1.436f,.593f,-1.707f},.96f,.351f,3);
    for(float x : {-.001f,1.703f}) {
        box(m,{x,1.075f,-1.797f},{.108f,1.246f,.144f},p.dark);
        box(m,{x,1.49f,-1.872f},{.107f,.172f,.018f},amber);
    }
    drum(.851f,-1.243f,2.008f,2.232f,.511f,rubber);
    for(float s : {-1.f,1.f}) {
        const float x=.851f+s*.346f;
        bar(m,{x,2.149f,-1.47f},{x,3.617f,-.994f},.209f,.216f,p.trim);
        bar(m,{x,2.165f,-.934f},{x,3.762f,.227f},.178f,.154f,ochre);
        bar(m,{x,3.533f,-1.469f},{x,3.884f,.924f},.221f,.231f,oreGold);
        rod(m,{x,3.703f,-.992f},{x,3.972f,.879f},.032f,iron,6);
        rod(m,{x,2.594f,-.646f},{x,3.372f,-.447f},.046f,zinc,6);
        box(m,{x,3.882f,.91f},{.26f,.22f,.181f},p.dark);
        box(m,{x,3.906f,1.014f},{.153f,.127f,.052f},lamp);
    }
    plate({.851f,3.458f,-1.334f},{1.127f,.694f,.775f},p.team,.111f,.066f);
    vent({.851f,3.799f,-1.313f},.898f,.488f,4);
    rod(m,{.273f,3.832f,.757f},{1.433f,3.832f,.757f},.157f,iron,10);
    rod(m,{.671f,3.832f,.757f},{1.035f,3.832f,.757f},.206f,copper,10);
    for (float s : {-1.f,1.f}) {
        const float x=.851f+s*.103f;
        rod(m,{x,3.794f,.731f},{x,2.843f,.731f},.034f,rubber,6);
        bar(m,{x,2.886f,.731f},{.851f+s*.392f,2.557f,.731f},.144f,.152f,amber);
        bar(m,{.851f+s*.392f,2.599f,.731f},{.851f+s*.266f,2.312f,.731f},
            .163f,.142f,iron);
    }
    plate({.851f,2.94f,.731f},{.56f,.245f,.267f},steel,.076f,.029f);
}

// Ribbed, faceted barrel vaults. The caps are solid so the roof silhouettes
// survive a low camera angle or a partially constructed wall.
void vault(Mesh& m,V origin,float width,float depth,float rise,Color color,Color wall) {
    const float w=width*.5f, d=depth*.5f;
    const V points[]={
        {-w,0,d},{-w*.784f,rise*.677f,d},{-w*.492f,rise,d},
        {w*.492f,rise,d},{w*.784f,rise*.677f,d},{w,0,d}
    };
    const V delta{0,0,depth};
    for (int i=0;i<5;++i) {
        const V a=origin+points[i],b=origin+points[i+1];
        quad(m,a,b,b-delta,a-delta,i==0||i==4?wall:color);
        if(i>0) {
            tri(m,origin+points[0],b,a,wall);
            tri(m,origin+points[0]-delta,a-delta,b-delta,wall);
        }
    }
    const V a=origin+points[0],b=origin+points[5];
    quad(m,a,a-delta,b-delta,b,color);
}

void Yard::barracks() {
    deck(4.f,4.f);
    for(float s : {-1.f,1.f}) {
        const float x=.935f*s;
        plate({x,.542f,-.112f},{1.727f,.489f,3.292f},p.team,.133f,.051f);
        plate({x,1.015f,-.138f},{1.573f,.862f,3.068f},steel,.147f,.038f);
        plate({x,1.322f,-.141f},{1.731f,.24f,3.195f},rubber,.132f,.034f);
        gate(x,1.396f,.911f,.923f);
        box(m,{x,.383f,1.761f},{1.072f,.142f,.298f},zinc);
        box(m,{x,.458f,1.826f},{.831f,.032f,.059f},amber);
        for(float z : {-1.164f,-.501f,.162f,.825f}) {
            box(m,{x+s*.787f,.991f,z},{.142f,.346f,.537f},recess);
            box(m,{x+s*.871f,1.017f,z},{.038f,.165f,.414f},p.glass);
        }
        for(float z : {-1.435f,-.803f,-.14f,.523f,1.184f}) {
            box(m,{x+s*.829f,.932f,z},{.154f,.865f,.106f},zinc);
        }
        // Each bunkhouse has its own high canvas vault. Two broad canvas
        // straps follow the roof profile, visible even from directly above.
        vault(m,{x,1.358f,-.138f},1.664f,3.19f,.727f,canvas,canvasShade);
        for(float z : {-1.579f,-.719f,.644f,1.335f}) {
            vault(m,{x,1.371f,z},1.724f,.101f,.763f,canvasShade,canvasShade);
            box(m,{x+s*.828f,1.363f,z},{.177f,.146f,.202f},p.team);
        }
        for(float z : {-.348f,.242f})
            vault(m,{x,1.375f,z},1.719f,.265f,.753f,linen,linen);
        vent({x,2.078f,-1.128f},.637f,.538f,4);
        plate({x,2.099f,.989f},{.753f,.123f,.448f},p.team,.089f,.036f);
        box(m,{x,2.163f,.994f},{.422f,.027f,.086f},p.light);
        plate({x,1.588f,1.455f},{.974f,.298f,.124f},p.team,.046f,.028f);
        box(m,{x,1.599f,1.521f},{.506f,.102f,.033f},linen);
        screen({x,.945f,-1.688f},.787f,.408f,3);
        box(m,{x,1.523f,-1.743f},{.679f,.148f,.068f},p.dark);
        box(m,{x,1.528f,-1.781f},{.537f,.086f,.051f},p.glass);
    }

    // Lookout at the connection between both sections.
    plate({0,1.103f,-1.328f},{.669f,1.613f,.923f},iron,.076f,.054f);
    for (float x : {-.131f,.131f}) {
        box(m,{x,1.206f,-1.812f},{.045f,1.59f,.078f},zinc);
    }
    for (float y : {.51f,.751f,.992f,1.233f,1.474f,1.715f}) {
        box(m,{0,y,-1.858f},{.289f,.053f,.057f},steel);
    }
    plate({0,1.987f,-1.329f},{.896f,.24f,.985f},p.team,.105f,.052f);
    plate({0,2.169f,-1.339f},{.823f,.236f,.878f},recess,.096f);
    box(m,{0,2.19f,-.899f},{.563f,.137f,.062f},p.glass);
    box(m,{0,2.19f,-1.789f},{.563f,.137f,.062f},p.glass);
    for(float s : {-1.f,1.f}) {
        box(m,{s*.42f,2.19f,-1.341f},{.037f,.108f,.531f},p.glass);
    }
    plate({0,2.368f,-1.317f},{1.038f,.211f,1.128f},shell,.171f,.058f);
    plate({0,2.454f,-1.317f},{.917f,.138f,1.007f},p.team,.148f,.046f);
    drum(0,-1.317f,2.489f,2.599f,.162f,iron,8);
    drum(0,-1.317f,2.582f,2.719f,.111f,p.trim,8);
}

// Through-door vehicle assembly hall. The recessed loading bay is open at the
// front with overhead lamps, tracks in the floor and a warning beam above it.
void Yard::factory() {
    deck(6.f,5.f);
    constexpr float bay=.203f;
    plate({bay,1.292f,-.662f},{3.946f,1.973f,2.967f},forgeBlack,.237f,.113f);
    box(m,{bay,1.207f,.832f},{3.091f,1.768f,.134f},recess);
    for (float y : {.846f,1.154f,1.462f,1.77f}) {
        box(m,{bay,y,.916f},{2.801f,.123f,.102f},rubber);
    }
    for (float s : {-1.f,1.f}) {
        const float x=bay+s*1.724f;
        plate({x,1.321f,1.136f},{.568f,2.029f,2.102f},p.team,.107f,.07f);
        box(m,{x,1.207f,2.176f},{.248f,1.654f,.131f},p.dark);
        for (float y : {.571f,.865f,1.159f,1.453f}) {
            box(m,{x,y,2.266f},{.147f,.168f,.104f},steel);
        }
        box(m,{x,1.804f,2.268f},{.162f,.217f,.087f},p.glass);
        box(m,{x-s*.282f,1.293f,1.636f},{.112f,1.648f,.189f},lamp);
        box(m,{bay+s*.861f,.335f,1.567f},{.601f,.056f,1.529f},rubber);
        for(int i=0;i<7;++i) {
            box(m,{bay+s*.861f,.375f,.985f+.196f*static_cast<float>(i)},
                {.539f,.051f,.109f},steel);
        }
        box(m,{bay+s*1.271f,.363f,1.562f},{.071f,.096f,1.526f},p.trim);
        box(m,{bay+s*.72f,1.975f,1.448f},{.689f,.1f,.427f},lamp);
    }
    plate({bay,2.189f,-.031f},{4.223f,.395f,4.525f},iron,.212f,.06f);
    box(m,{bay,2.18f,2.233f},{3.657f,.278f,.122f},amber);
    for (int i=0;i<10;++i) {
        const float x=bay-1.736f+static_cast<float>(i)*.351f;
        const V rib[]={{x,2.047f,2.311f},{x+.164f,2.047f,2.311f},
                       {x+.324f,2.312f,2.311f},{x+.161f,2.312f,2.311f}};
        constexpr V depth{0,0,.037f};
        quad(m,rib[0],rib[1],rib[2],rib[3],rubber);
        quad(m,rib[3]-depth,rib[2]-depth,rib[1]-depth,rib[0]-depth,rubber);
        for(int j=0;j<4;++j) {
            const V u=rib[j],v=rib[(j+1)%4];
            quad(m,u,u-depth,v-depth,v,rubber);
        }
    }
    plate({bay,2.376f,-.048f},{4.196f,.205f,4.427f},gantry,.207f,.041f);
    plate({bay,2.568f,-.14f},{4.024f,.411f,4.118f},forgeBlack,.308f,.146f);
    plate({bay,2.763f,-.14f},{2.812f,.219f,3.823f},iron,.253f,.079f);
    for(float s : {-1.f,1.f}) {
        vent({bay+s*1.641f,2.767f,.002f},.376f,2.489f,12);
        box(m,{bay+s*1.626f,2.778f,1.507f},{.329f,.061f,.326f},p.light);
        box(m,{bay+s*1.626f,2.778f,-1.669f},{.329f,.061f,.326f},p.light);
    }
    // Gear-shaped white inlay with a hexagonal hub.
    drum(bay,.084f,2.831f,2.901f,1.247f,recess,16);
    drum(bay,.084f,2.891f,2.947f,.867f,shell,16);
    for(int i=0;i<8;++i) {
        const float a=static_cast<float>(i)*tau/8.f;
        box(m,{bay+.913f*std::cos(a),2.931f,.084f+.913f*std::sin(a)},
            {.347f,.064f,.382f},shell,-a);
    }
    drum(bay,.084f,2.924f,2.966f,.526f,forgeBlack,12);
    drum(bay,.084f,2.947f,3.022f,.317f,gantry,6);
    box(m,{bay,2.884f,-1.508f},{1.986f,.059f,.216f},p.team);

    // The travelling crane rides two orange rails. Its carriage reaches
    // over the open door without obscuring the gear on the roof.
    for(float s : {-1.f,1.f}) {
        const float x=bay+s*1.314f;
        plate({x,2.868f,-.081f},{.237f,.215f,3.817f},gantry,.057f,.031f);
        box(m,{x,2.978f,-.281f},{.096f,.045f,3.253f},zinc);
        plate({x,3.131f,1.59f},{.464f,.48f,.645f},forgeBlack,.083f,.067f);
        bar(m,{x,2.967f,1.228f},{x-s*.353f,3.446f,1.66f},.166f,.214f,gantry);
        box(m,{x,3.186f,1.913f},{.261f,.147f,.034f},lamp);
    }
    plate({bay,3.443f,1.708f},{3.466f,.358f,.454f},gantry,.095f,.056f);
    box(m,{bay,3.615f,1.707f},{3.114f,.057f,.12f},forgeBlack);
    plate({bay,3.493f,1.781f},{.806f,.499f,.731f},forgeBlack,.098f,.044f);
    box(m,{bay,3.744f,1.796f},{.558f,.048f,.342f},p.team);
    rod(m,{bay-.336f,3.313f,2.079f},{bay+.336f,3.313f,2.079f},.176f,steel,10);
    for(float s : {-1.f,1.f}) {
        const float x=bay+s*.177f;
        rod(m,{x,3.287f,2.122f},{x,2.821f,2.122f},.048f,rubber,6);
    }
    plate({bay,2.803f,2.12f},{.594f,.212f,.281f},gantry,.059f,.037f);

    // Filter banks, twin chimneys and exposed return plumbing.
    plate({-2.256f,.921f,-.152f},{1.31f,1.263f,4.163f},iron,.263f,.07f);
    plate({-2.268f,1.546f,-.151f},{1.213f,.176f,4.088f},p.team,.19f,.037f);
    flue(-2.323f,-1.334f,1.587f,3.799f,.392f);
    flue(-2.323f,.014f,1.587f,3.346f,.392f);
    fan({-2.327f,1.633f,1.276f},.439f,zinc);
    for(float z : {-1.404f,-.883f,-.362f,.159f,.68f,1.201f}) {
        box(m,{-2.898f,1.003f,z},{.151f,.922f,.188f},steel);
    }
    plate({2.498f,.947f,-.105f},{.843f,1.336f,4.125f},p.dark,.153f,.072f);
    plate({2.51f,1.69f,-.057f},{.786f,.447f,4.057f},p.team,.133f,.083f);
    for(float x : {2.408f,2.672f}) {
        rod(m,{x,2.04f,-1.424f},{x,2.04f,1.471f},.099f,copper,8);
        for (float z : {-1.383f,1.432f}) {
            drum(x,z,1.833f,2.122f,.105f,amber,8);
        }
    }
    for(float z : {-1.634f,-.732f,.17f,1.072f,1.706f}) {
        box(m,{2.894f,.987f,z},{.135f,1.057f,.259f},zinc);
    }
    for(float z : {-.981f,-.029f,.923f}) {
        plate({2.54f,2.028f,z},{.61f,.352f,.194f},iron,.056f,.036f);
        box(m,{2.54f,2.203f,z},{.406f,.057f,.102f},p.light);
    }
    for (float s : {-1.f,1.f}) {
        const float x=bay+s*1.16f;
        screen({x,1.196f,-2.134f},.835f,1.103f,7);
        box(m,{bay+s*.587f,1.151f,-2.181f},{.114f,1.546f,.216f},p.team);
        box(m,{bay+s*.587f,1.722f,-2.299f},{.067f,.235f,.056f},lamp);
    }
    box(m,{bay,1.022f,-2.147f},{1.068f,1.453f,.15f},iron);
    box(m,{bay,1.023f,-2.223f},{.858f,1.336f,.053f},steel);
    box(m,{bay,1.373f,-2.264f},{.728f,.243f,.094f},rubber);
    box(m,{bay,1.389f,-2.31f},{.596f,.133f,.031f},p.glass);
    box(m,{bay,.413f,-2.326f},{1.089f,.187f,.237f},zinc);
    screen({-2.235f,.876f,-2.224f},.555f,.694f,4);
}

// Static base and bearing. Everything above the bearing belongs to head(),
// including the ammunition boxes, so the complete upper carriage slews.
void Yard::sentry() {
    deck(3.f,3.f);
    drum(0,0,.312f,.554f,1.318f,steel,12);
    cone(m,{0,.492f,0},{0,1.232f,0},1.27f,.869f,p.dark,12);
    drum(0,0,1.191f,1.326f,.963f,zinc,12);
    for(int i=0;i<8;++i) {
        const float a=static_cast<float>(i)*tau/8.f;
        const V unit{std::cos(a),0,std::sin(a)};
        bar(m,unit*1.244f+V{0,.378f,0},unit*.903f+V{0,1.192f,0},.349f,.247f,p.team);
        box(m,unit*1.177f+V{0,.827f,0},{.101f,.11f,.158f},lamp,-a);
    }
    drum(0,0,1.295f,1.716f,.872f,p.team,12);
    drum(0,0,1.438f,1.616f,.881f,p.light,12);
    drum(0,0,1.681f,1.829f,1.034f,rubber,16);
    drum(0,0,1.798f,1.964f,.96f,iron,16);
    for(int i=0;i<16;++i) {
        const float a=static_cast<float>(i)*tau/16.f;
        box(m,{.969f*std::cos(a),1.869f,.969f*std::sin(a)},
            {.096f,.114f,.081f},i%4==0?amber:zinc,-a);
    }
    drum(0,0,1.94f,2.07f,.822f,zinc,16);
}

void Yard::head() {
    drum(0,0,2.021f,2.171f,.802f,rubber,16);
    plate({-.092f,2.31f,0},{1.868f,.443f,1.649f},iron,.268f,.08f);
    plate({-.161f,2.623f,0},{1.807f,.695f,1.556f},p.team,.231f,.149f);
    for(float s : {-1.f,1.f}) {
        const float z=s*.351f;
        plate({.558f,2.581f,z},{.558f,.63f,.631f},p.dark,.078f,.092f);
        rod(m,{.771f,2.581f,z},{1.038f,2.581f,z},.241f,steel,10);
        rod(m,{.879f,2.581f,z},{1.115f,2.581f,z},.187f,p.trim,10);
        rod(m,{1.084f,2.581f,z},{1.68f,2.581f,z},.121f,rubber,10);
        for(float x : {1.163f,1.287f,1.411f}) {
            rod(m,{x,2.581f,z},{x+.058f,2.581f,z},.149f,steel,10);
        }
        rod(m,{1.566f,2.581f,z},{1.748f,2.581f,z},.176f,zinc,10);
        rod(m,{1.737f,2.581f,z},{1.762f,2.581f,z},.114f,recess,10);
        plate({-.304f,2.515f,s*.794f},{1.217f,.557f,.443f},p.dark,.073f,.054f);
        plate({-.303f,2.788f,s*.793f},{1.204f,.181f,.441f},p.team,.074f,.047f);
        for (float x : {-.646f,-.412f,-.178f,.056f}) {
            box(m,{x,2.527f,s*1.016f},{.106f,.328f,.061f},zinc);
        }
        box(m,{-.264f,2.869f,s*.789f},{.318f,.05f,.31f},shell);
    }
    plate({-.219f,2.979f,0},{1.571f,.167f,1.289f},p.light,.187f,.066f);
    plate({-.253f,3.077f,0},{1.417f,.137f,1.142f},p.team,.16f,.041f);
    vent({-.609f,3.132f,0},.449f,.829f,4);
    plate({.161f,3.167f,0},{.62f,.263f,.764f},rubber,.101f,.047f);
    box(m,{.471f,3.169f,0},{.083f,.146f,.499f},p.glass);
    box(m,{.155f,3.299f,0},{.377f,.043f,.373f},shell);
    box(m,{-1.061f,2.626f,0},{.109f,.243f,.715f},recess);
    for(float z : {-.226f,.226f}) box(m,{-1.123f,2.644f,z},{.067f,.109f,.178f},amber);
}

// Drive-through dry dock. Angular articulated arms fold in from the two side
// columns, leaving the centre open so the platform cross can be seen overhead.
void Yard::repair() {
    deck(4.f,4.f);
    plate({0,.367f,0},{2.909f,.157f,3.663f},steel,.223f,.027f);
    plate({0,.449f,0},{2.644f,.09f,3.505f},serviceDark,.2f,.026f);
    // A clear, uninterrupted rescue marking in the drive-through lane.
    plate({0,.492f,0},{1.975f,.107f,2.508f},service,.359f,.026f);
    box(m,{0,.549f,0},{1.632f,.049f,.528f},enamel);
    for(float z : {-.606f,.606f}) box(m,{0,.549f,z},{.525f,.049f,.684f},enamel);
    for(float s : {-1.f,1.f}) {
        const float x=s*1.526f;
        for(int i=0;i<9;++i) {
            const float z=static_cast<float>(i-4)*.342f;
            box(m,{s*1.072f,.516f,z},{.228f,.075f,.232f},i%2==0?enamel:iron);
        }
        for (float z : {-1.523f,1.523f}) {
            box(m,{s*.56f,.504f,z},{.776f,.065f,.167f},enamel);
        }
        plate({x,.734f,0},{.737f,.87f,3.53f},p.team,.121f,.074f);
        plate({x,1.143f,0},{.761f,.139f,3.545f},shell,.126f,.033f);
        plate({x,1.229f,.079f},{.624f,.267f,3.246f},p.team,.132f,.047f);
        vent({x,1.36f,1.052f},.459f,.816f,5);
        box(m,{x,.743f,1.773f},{.423f,.474f,.114f},rubber);
        for (float y : {.624f,.824f}) box(m,{x,y,1.833f},{.279f,.107f,.064f},p.glass);
        plate({x,1.903f,-.812f},{.704f,1.484f,1.212f},p.team,.131f,.084f);
        plate({x,2.575f,-.829f},{.731f,.197f,1.201f},service,.109f,.045f);
        box(m,{x,2.677f,-1.159f},{.422f,.066f,.233f},shell);
        for (float z : {-1.193f,-.866f,-.539f}) {
            box(m,{s*1.882f,1.91f,z},{.091f,1.037f,.157f},steel);
        }
        for (float z : {-.916f,0.f,.916f}) {
            box(m,{s*1.896f,.751f,z},{.046f,.421f,.572f},p.dark);
            box(m,{s*1.927f,.774f,z},{.034f,.117f,.416f},p.light);
        }
        screen({x,.751f,-1.76f},.408f,.517f,4);
        box(m,{x,1.946f,-.197f},{.419f,.711f,.131f},rubber);
        box(m,{x,1.98f,-.123f},{.22f,.503f,.084f},ceramic);
        // Piston and hinge pins on both ends of each manipulator.
        const V shoulder{x,2.51f,-.658f}, elbow{s*1.313f,3.096f,.396f};
        const V wrist{s*1.045f,2.431f,1.126f};
        bar(m,shoulder,elbow,.375f,.351f,enamel);
        bar(m,elbow,wrist,.309f,.321f,service);
        bar(m,shoulder+(elbow-shoulder)*.36f,shoulder+(elbow-shoulder)*.58f,.385f,.372f,service);
        rod(m,shoulder+V{-.37f,0,0},shoulder+V{.37f,0,0},.244f,iron,10);
        rod(m,shoulder+V{s*.356f,0,0},shoulder+V{s*.427f,0,0},.142f,p.trim,10);
        rod(m,elbow+V{-.243f,0,0},elbow+V{.243f,0,0},.227f,rubber,10);
        rod(m,elbow+V{s*.231f,0,0},elbow+V{s*.295f,0,0},.14f,p.light,10);
        const V mount=shoulder+V{s*.237f,-.087f,.047f};
        const V anchor=elbow+V{s*.118f,-.2f,.136f};
        rod(m,mount,anchor,.067f,zinc,8);
        rod(m,mount,mount+(anchor-mount)*.55f,.094f,iron,8);
        rod(m,wrist+V{-.192f,0,0},wrist+V{.192f,0,0},.193f,enamel,10);
        cone(m,wrist,wrist+V{0,-.391f,0},.181f,.12f,steel,8);
        drum(wrist.x,wrist.z,1.974f,2.107f,.132f,rubber,8);
        drum(wrist.x,wrist.z,1.846f,1.996f,.075f,p.glass,8);
    }
    // Rear light rail joining the uprights.
    plate({0,2.458f,-1.325f},{2.961f,.39f,.451f},serviceDark,.079f,.05f);
    box(m,{0,2.454f,-1.102f},{2.257f,.143f,.097f},p.glass);
    box(m,{0,2.454f,-1.554f},{2.134f,.119f,.096f},p.glass);
    plate({0,2.644f,-1.33f},{2.273f,.122f,.546f},p.team,.077f,.031f);
    for(float x : {-.613f,0.f,.613f}) {
        box(m,{x,2.708f,-1.33f},{.253f,.041f,.201f},shell);
    }
}

} // namespace

Mesh building(Structure kind,int side) {
    Yard yard(side);
    switch (kind) {
    case Structure::Command:  yard.headquarters(); break;
    case Structure::Power:    yard.power(); break;
    case Structure::Refinery: yard.refinery(); break;
    case Structure::Barracks: yard.barracks(); break;
    case Structure::Factory:  yard.factory(); break;
    case Structure::Turret:   yard.sentry(); break;
    case Structure::Repair:   yard.repair(); break;
    }
    return std::move(yard.m);
}

Mesh sentryHead(int side) {
    Yard yard(side);
    yard.head();
    return std::move(yard.m);
}

} // namespace forge::art
