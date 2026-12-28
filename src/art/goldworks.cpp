#include "mesh.hpp"
#include <cmath>
#include <numbers>

namespace forge::art {
namespace {

constexpr float pi=std::numbers::pi_v<float>;
constexpr Color black=0x13212b, charcoal=0x243543, iron=0x425463, steel=0x79919a;
constexpr Color silver=0xc4d5d5, ivory=0xfff1c8, signal=0xffae18, orange=0xe07020;
constexpr Color bronze=0x995322, honey=0xf99b0d, gold=0xffd332, gleam=0xfff392;
constexpr Color tide=0x127185, azure=0x3bb9bb, glass=0x84edf2;

// Cast bars have sloped sides and a split highlight across the broad top.
void ingot(Mesh& m,V foot,float length,float depth,float height){
    const float a=length*.5f,b=depth*.5f;
    const V ring[]={{-a,0,-b},{-a,0,b},{a,0,b},{a,0,-b}};
    const Color wall[]={bronze,honey,0xffbf12,0xef8c0c};
    auto top=[&](int i){return foot+V{ring[i].x*.84f,height,ring[i].z*.68f};};
    for(int i=0;i<4;++i){
        int j=(i+1)%4;
        quad(m,foot+ring[i],foot+ring[j],top(j),top(i),wall[i]);
    }
    quad(m,foot+ring[3],foot+ring[2],foot+ring[1],foot+ring[0],bronze);
    tri(m,top(0),top(1),top(2),gold);
    tri(m,top(0),top(2),top(3),gleam);
}

// Both variants share a working deck at y=.40. The offshore model's origin
// is the waterline, so the displacement hull extends below it.
void foundation(Mesh& m,bool water){
    if(water){
        bevel(m,{0,-.047f,0},{3.96f,.46f,3.82f},1.05f,black,.041f);
        bevel(m,{0,.139f,0},{3.97f,.235f,3.82f},1.047f,tide,.046f);
        bevel(m,{0,.264f,0},{3.93f,.09f,3.79f},1.026f,ivory,.024f);
    }else{
        bevel(m,{0,.075f,0},{3.87f,.241f,3.7f},.845f,0x614937,.042f);
        bevel(m,{0,.212f,0},{3.78f,.212f,3.62f},.813f,steel,.053f);
    }
    bevel(m,{0,.338f,0},{3.82f,.124f,3.68f},.884f,charcoal,.035f);
    for(float s:{-1.f,1.f}){
        if(water){
            // Flanking flotation tanks with white lifting bands.
            const float z=s*1.876f;
            rod(m,{-.803f,.176f,z},{.803f,.176f,z},.211f,orange,8);
            for(float d:{-1.f,1.f}){
                rod(m,{d*.472f,.176f,z},{d*.617f,.176f,z},.229f,ivory,8);
                rod(m,{d*.775f,.176f,z},{d*.866f,.176f,z},.191f,black,8);
                box(m,{d*.551f,.381f,z},{.211f,.103f,.302f},steel);
            }
        }else{
            // Wide, embedded rock jaws surround the excavation.
            for(float d:{-1.f,1.f}){
                bar(m,{d*.768f,.204f,s*1.791f},{d*1.846f,.204f,s*.773f},.352f,.495f,iron);
                bar(m,{d*1.08f,.464f,s*1.497f},{d*1.524f,.464f,s*1.076f},.272f,.052f,signal);
            }
            for(int i=-1;i<=1;++i){
                float x=i*.54f;
                box(m,{x,.252f,s*1.823f},{.472f,.31f,.245f},charcoal);
                box(m,{x,.418f,s*1.814f},{.293f,.04f,.209f},steel);
            }
        }
        // Open ore cradles facing both sides of the yard.
        bevel(m,{.447f,.521f,1.268f*s},{1.419f,.282f,1.047f},.156f,water?tide:bronze,.054f);
        bevel(m,{.447f,.675f,1.268f*s},{1.39f,.111f,1.001f},.124f,black,.024f);
        for(float t:{-1.f,1.f}){
            ingot(m,{.444f,.727f,1.268f*s+.235f*t},1.082f,.449f,.29f);
            box(m,{.447f+.617f*t,.816f,1.268f*s},{.107f,.429f,.918f},steel);
        }
        ingot(m,{.444f,1.014f,1.268f*s},1.041f,.465f,.31f);
        box(m,{.445f,.769f,1.752f*s},{1.204f,.111f,.086f},water?ivory:signal);
    }
}

void dispatchBelt(Mesh& m){
    // The last roller is on the +X edge, just short of the pickup point.
    bevel(m,{1.053f,.629f,0},{1.952f,.48f,1.431f},.139f,iron,.081f);
    box(m,{1.08f,.891f,0},{1.892f,.096f,1.169f},black);
    for(int j=0;j<7;++j){
        const float x=.312f+j*.273f;
        rod(m,{x,.937f,-.568f},{x,.937f,.568f},.081f,j==6?steel:iron,6);
    }
    for(float s:{-1.f,1.f}){
        box(m,{1.112f,.959f,s*.631f},{1.895f,.245f,.149f},signal);
        for(int j=0;j<4;++j)
            box(m,{.593f+.411f*j,1.087f,.631f*s},{.151f,.027f,.155f},charcoal,s*.3f);
        box(m,{2.029f,.795f,s*.631f},{.158f,.508f,.182f},black);
        box(m,{2.088f,.867f,s*.631f},{.061f,.146f,.128f},glass);
    }
    for(float x:{.655f,1.428f})ingot(m,{x,1.013f,0},.615f,.816f,.255f);
    for(float s:{-1.f,1.f})
        bar(m,{2.042f,.682f,s*.357f},{2.042f,.535f,0},.052f,.098f,gleam);
}

void shaft(Mesh& m,bool water){
    constexpr float x=-.678f;
    const Color accent=water?azure:signal;
    bevel(m,{x,.665f,0},{1.702f,.562f,1.701f},.238f,black,.044f);
    bevel(m,{x,.963f,0},{1.685f,.196f,1.661f},.197f,accent,.052f);
    bevel(m,{x,1.08f,0},{1.362f,.101f,1.359f},.19f,charcoal);
    // The lift slides between twin guide rails inside the headframe.
    for(float s:{-1.f,1.f}){
        box(m,{x,2.13f,s*.402f},{.145f,2.108f,.12f},silver);
        box(m,{x+.389f*s,2.582f,0},{.044f,1.33f,.047f},black);
    }
    bevel(m,{x,1.674f,0},{.88f,.874f,.74f},.106f,iron,.06f);
    bevel(m,{x,2.081f,0},{.963f,.155f,.794f},.087f,signal,.041f);
    for(float s:{-1.f,1.f}){
        box(m,{x+.443f*s,1.663f,0},{.038f,.423f,.547f},black);
        for(float t:{-1.f,1.f})
            box(m,{x+.456f*s,1.663f,t*.104f},{.044f,.388f,.064f},signal);
    }
    // Lean the four legs in towards the bearing. Leave the discharge end open.
    auto corner=[&](float dx,float dz,float t){
        return V{x+(.739f-.334f*t)*dx,.506f+2.716f*t,(.768f-.329f*t)*dz};
    };
    for(float s:{-1.f,1.f}){
        for(float d:{-1.f,1.f}){
            V p=corner(d,s,0);
            box(m,p+V{0,.181f,0},{.277f,.573f,.29f},iron);
            bar(m,p,corner(d,s,1),.158f,.187f,signal);
            bar(m,corner(d,s,.115f),corner(d,s,.19f),.177f,.218f,black);
        }
        bar(m,corner(-1,s,.193f),corner(1,s,.581f),.103f,.122f,steel);
        bar(m,corner(1,s,.581f),corner(-1,s,.985f),.111f,.127f,accent);
        bar(m,corner(s,-1,.975f),corner(s,1,.581f),.088f,.112f,steel);
        box(m,{x,2.07f,s*.593f},{1.331f,.142f,.143f},charcoal);
        box(m,{x,2.069f,s*.679f},{.785f,.089f,.049f},ivory);
        // The rear capstans double as seawater pumps on the floating rig.
        V a={-.923f,.388f,s*1.296f};
        rod(m,a,a+V{0,.653f,0},.341f,water?tide:iron,8);
        rod(m,a+V{0,.448f,0},a+V{0,.586f,0},.373f,water?ivory:signal,8);
        cone(m,a+V{0,.631f,0},a+V{0,.799f,0},.343f,.245f,steel,8);
        rod(m,a+V{0,.786f,0},a+V{0,.863f,0},.218f,black,8);
        if(water){
            rod(m,a+V{0,.837f,0},a+V{0,1.112f,0},.118f,orange,6);
            rod(m,a+V{0,1.102f,0},a+V{0,1.102f,-s*.783f},.113f,orange,6);
        }else{
            box(m,a+V{0,.865f,0},{.266f,.055f,.098f},signal);
        }
    }
    bevel(m,{x,3.141f,0},{1.51f,.277f,1.452f},.211f,black,.049f);
    bevel(m,{x,3.282f,0},{1.433f,.114f,1.413f},.165f,water?ivory:signal,.022f);
}

// The visible openings in each sheave distinguish it from a solid tank.
void wheel(Mesh& m,float z){
    constexpr int n=16;
    const V centre={-.678f,3.932f,z};
    auto radial=[&](int i,float r,float side){
        float a=2*pi*float(i%n)/n;
        return centre+V{r*std::cos(a),r*std::sin(a),side};
    };
    for(int i=0;i<n;++i){
        const int j=i+1;
        constexpr float out=.812f,in=.598f,t=.118f;
        quad(m,radial(i,out,-t),radial(j,out,-t),radial(j,out,t),radial(i,out,t),signal);
        quad(m,radial(i,in,t),radial(j,in,t),radial(j,in,-t),radial(i,in,-t),bronze);
        quad(m,radial(i,out,t),radial(j,out,t),radial(j,in,t),radial(i,in,t),gold);
        quad(m,radial(i,in,-t),radial(j,in,-t),radial(j,out,-t),radial(i,out,-t),gold);
        if(i%2==0)bar(m,centre,radial(i,.635f,0),.104f,.106f,signal);
    }
    rod(m,centre-V{0,0,.14f},centre+V{0,0,.14f},.247f,black,10);
    float s=z<0?-1.f:1.f;
    rod(m,centre+V{0,0,.125f*s},centre+V{0,0,.209f*s},.152f,gleam,8);
    bar(m,radial(n/2,.78f,0),{-1.69f,.759f,z},.052f,.055f,black);
}

void windingGear(Mesh& m){
    for(float z:{-.436f,.436f}){
        wheel(m,z);
        bar(m,{-1.708f,.533f,z},{-1.199f,3.139f,z},.165f,.171f,iron);
    }
    rod(m,{-.678f,3.932f,-.561f},{-.678f,3.932f,.561f},.128f,steel,10);
    rod(m,{-1.692f,.713f,-.588f},{-1.692f,.713f,.588f},.18f,bronze,8);
    // Split yoke carries the axle between the two wheels.
    for(float s:{-1.f,1.f})
        bar(m,{-.678f+s*.479f,3.284f,0},{-.678f,3.943f,0},.327f,.19f,iron);
}

void divingCrane(Mesh& m){
    // A braced cantilever and hanging tackle replace the inland winding wheels.
    bevel(m,{-.726f,3.661f,0},{1.166f,.683f,1.13f},.149f,tide,.075f);
    bevel(m,{-.726f,3.955f,0},{1.179f,.216f,1.146f},.141f,glass,.035f);
    bevel(m,{-.726f,4.123f,0},{1.271f,.166f,1.204f},.125f,ivory,.036f);
    box(m,{-.751f,4.419f,0},{.313f,.618f,.471f},charcoal);
    box(m,{-.751f,4.72f,0},{.346f,.161f,.509f},signal);
    for(float s:{-1.f,1.f}){
        bar(m,{-1.452f,3.593f,s*.56f},{.943f,4.176f,s*.307f},.184f,.275f,signal);
        bar(m,{-.751f,4.695f,s*.181f},{.816f,4.18f,s*.316f},.069f,.072f,iron);
        box(m,{-1.368f,3.708f,.535f*s},{.339f,.537f,.292f},iron);
        rod(m,{.893f,4.141f,s*.157f},{.893f,2.926f,s*.157f},.035f,black,5);
        bar(m,{.678f,2.757f,0},{.889f,2.537f,s*.165f},.095f,.109f,signal);
    }
    rod(m,{.89f,4.17f,-.457f},{.89f,4.17f,.457f},.172f,iron,8);
    bevel(m,{.894f,3.005f,0},{.431f,.421f,.504f},.073f,orange,.041f);
    box(m,{.894f,3.046f,0},{.452f,.14f,.523f},ivory);
    bar(m,{1.109f,2.762f,0},{.893f,2.546f,0},.13f,.093f,signal);
}

void cornerMark(Mesh& m,float x,float z,bool water){
    // Strips of charcoal underpaint keep the stencil legible on pale sand.
    const V corner={x*2.292f,.042f,z*1.793f};
    const V dx={-x,0,0},dz={0,0,-z};
    const V a=corner+dx*1.263f,b=corner+dx*.249f;
    const V c=corner+dz*.249f,d=corner+dz*1.003f;
    auto stripe=[&](V from,V to){
        V lift={0,.046f,0};
        bar(m,from,to,.35f,.069f,black);
        bar(m,from+lift,to+lift,.174f,.028f,signal);
    };
    stripe(a,b);stripe(b,c);stripe(c,d);
    for(float t:{.655f,.981f})
        box(m,corner+dx*t+V{0,.062f,0},{.103f,.027f,.187f},charcoal,x*z*.37f);
    if(water){
        V mount=corner+(dx+dz)*.156f;
        rod(m,mount-V{0,.22f,0},mount+V{0,.075f,0},.245f,tide,8);
        cone(m,mount+V{0,.071f,0},mount+V{0,.224f,0},.242f,.134f,orange,8);
        rod(m,mount+V{0,.22f,0},mount+V{0,.312f,0},.137f,ivory,8);
        rod(m,mount+V{0,.307f,0},mount+V{0,.42f,0},.097f,gold,8);
    }else{
        // Dark recessed anchor socket and a pale locator pin.
        V socket=corner+(dx+dz)*.143f;
        box(m,socket+V{0,.049f,0},{.302f,.065f,.302f},black,pi*.25f);
        box(m,socket+V{0,.078f,0},{.158f,.031f,.158f},gleam,pi*.25f);
    }
}

} // namespace

Mesh goldWorks(bool water){
    Mesh m;
    m.vertices.reserve(9000);
    foundation(m,water);
    dispatchBelt(m);
    shaft(m,water);
    if(water)divingCrane(m);
    else windingGear(m);
    return m;
}

Mesh refineryApron(bool water){
    Mesh m;
    m.vertices.reserve(water?2700:1600);
    for(float x:{-1.f,1.f}){
        for(float z:{-1.f,1.f}){
            cornerMark(m,x,z,water);
            V a={x*1.611f,.036f,z*.371f},b={x*1.288f,.036f,0};
            bar(m,a,b,.294f,.064f,black);
            bar(m,a+V{0,.048f,0},b+V{0,.048f,0},.132f,.027f,gold);
        }
    }
    // Three stamped ingots mark the refinery socket. No solid floor covers
    // the area between the registration corners and the central inlay.
    bevel(m,{0,.041f,0},{1.973f,.083f,1.514f},.383f,water?tide:iron,.019f);
    bevel(m,{0,.096f,0},{1.829f,.041f,1.399f},.337f,black);
    for(float x:{-1.f,1.f})ingot(m,{x*.378f,.115f,.207f},.676f,.443f,.058f);
    ingot(m,{0,.115f,-.291f},.697f,.441f,.058f);
    return m;
}

} // namespace forge::art
