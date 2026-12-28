#include "wing.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace forge::art {
namespace {

// The Federation's foundries form their ceramic shells over a graphite spine.
// Tapered deckhouses, swept airfoils and segmented optics share that process.
constexpr Color bone = 0xe9e5d6, carbon = 0x253040, mint = 0x4ef1ce;
constexpr Color ink = 0x101d2b, alloy = 0x495f71, silver = 0x98b6bd;
constexpr Color glass = 0x096478, ice = 0xc6fff2, gold = 0xf6bc52;
constexpr Color bronze = 0xaf6334, amber = 0xff993d, pale = 0xffed99;
constexpr Color violet = 0xaa7bea, lilac = 0xf0bcff, indigo = 0x473663;
// Equipment colours persist when a facility changes hands. Player paint
// stays on the outer castings, wing tips, outriggers and access gates.
constexpr Color cobalt=0x285eb3, navy=0x17345e;
constexpr Color lime=0xcde935, leaf=0x7ea535, cell=0xedff7c;
constexpr Color ore=0xffb222, ochre=0xd9821e, sulphur=0xffde53;
constexpr Color olive=0x536c42, canvas=0x799453, pine=0x293e34;
constexpr Color orange=0xff7824, enamel=0xb24b1a, graphite=0x252e38;
constexpr Color turquoise=0x0fb6ac, lagoon=0x126568, marine=0x115362;
constexpr Color sky=0x35d7e8, ocean=0x108899, plum=0x7037ad, prism=0xa659ec;
constexpr Color solar=0xff8c21, corona=0xffcd44, plasma=0x49deff, flux=0x3668ba;
constexpr float tau = 2.f * pi;
constexpr std::array<float, 2> pair{-1.f, 1.f};

V radial(float a, float x, float y, float z = 0) {
    const float c = std::cos(a), s = std::sin(a);
    return {c * x + s * z, y, c * z - s * x};
}

struct Yard {
    Mesh m;
    Paint c;

    explicit Yard(int side) : c(paint(side)) {}

    void deck(float x, float z);
    void gate(float x, float z, float w, float h);
    void louvres(V centre, float w, float h, int count);
    void fan(V base, float radius, int count = 7);
    void vents(V base, float width, float length, int count = 4);
    void wings(V base, float size, Color stripe = bone);
    void beacon(V foot, float height, float r = .076f);

    void slab(V at, V size, Color paint, float cut = .12f, float edge = .034f, float yaw = 0) {
        bevel(m, at, size, cut, paint, edge, yaw);
    }
    void drum(float x, float z, float y0, float y1, float r, Color paint, int count = 12) {
        rod(m, {x,y0,z}, {x,y1,z}, r, paint, count);
    }
    void shaft(float y0, float y1, float r0, float r1, Color paint, int count = 16) {
        cone(m, {0,y0,0}, {0,y1,0}, r0, r1, paint, count);
    }

    // Loft two clipped rectangles. Offsetting the upper one gives the raked
    // pylons, cabin overhangs and shield plates their forward/rearward lean.
    void loft(V a, float x, float z, V b, float u, float v, Color paint,
              float yaw = 0, float clip = .215f) {
        auto section = [&](V core, float width, float depth) {
            const float w = width * .5f, d = depth * .5f;
            const float k = clip * std::min(width, depth);
            std::array<V,8> out;
            const std::array<V,8> plan{{
                {-w+k,0,-d}, {w-k,0,-d}, {w,0,-d+k}, {w,0,d-k},
                {w-k,0,d}, {-w+k,0,d}, {-w,0,d-k}, {-w,0,-d+k}}};
            for (int i = 0; i < 8; ++i)
                out[i] = core + radial(yaw, plan[i].x, 0, plan[i].z);
            return out;
        };
        const auto lo = section(a,x,z), hi = section(b,u,v);
        for (int i = 0; i < 8; ++i) {
            const int j = (i+1)%8;
            quad(m,lo[i],hi[i],hi[j],lo[j],paint);
            tri(m,a,lo[i],lo[j],paint);
            tri(m,b,hi[j],hi[i],paint);
        }
    }

    // A swept blade between two stations. Their chord, thickness and centre
    // vary independently; the narrow nose facet carries a bright leading edge.
    void foil(V a, V b, float chord, float tip, float height, float thin, Color paint,
              Color edge = bone, float yaw = 0) {
        auto section = [&](V centre, float width, float depth) {
            constexpr std::array<V,8> shape{{
                {-.50f,-.14f,0}, {-.31f,-.50f,0}, {.28f,-.50f,0}, {.50f,-.14f,0},
                {.475f,.141f,0}, {.28f,.50f,0}, {-.26f,.50f,0}, {-.471f,.142f,0}}};
            std::array<V,8> out;
            for (int i = 0; i < 8; ++i)
                out[i] = centre + radial(yaw, shape[i].x * width, shape[i].y * depth);
            return out;
        };
        auto lo = section(a,chord,height), hi = section(b,tip,thin);
        const V tangent = radial(yaw,0,0,1);
        if ((b.x-a.x)*tangent.x + (b.z-a.z)*tangent.z < 0) {
            std::swap(lo,hi);
            std::swap(a,b);
        }
        const std::array<Color,8> skin{carbon,c.dark,carbon,alloy,edge,paint,paint,c.dark};
        for (int i = 0; i < 8; ++i) {
            const int j = (i+1)%8;
            quad(m,lo[i],lo[j],hi[j],hi[i],skin[i]);
            tri(m,a,lo[j],lo[i],paint);
            tri(m,b,hi[i],hi[j],paint);
        }
    }

    // Circular or interrupted flange with a real opening.
    void arc(V core, float inner, float outer, float height, float initialAngle, float sweep,
             Color paint, int count = 12) {
        auto ring = [&](float a) {
            return std::array<V,4>{core+radial(a,outer,0),core+radial(a,outer,height),
                                   core+radial(a,inner,height),core+radial(a,inner,0)};
        };
        auto prev = ring(initialAngle);
        if (sweep < tau) quad(m,prev[0],prev[1],prev[2],prev[3],paint);
        for (int j = 1; j <= count; ++j) {
            const auto next = ring(initialAngle + sweep * float(j) / float(count));
            for (int i = 0; i < 4; ++i) {
                const int k = (i+1)%4;
                quad(m,prev[i],next[i],next[k],prev[k],paint);
            }
            prev = next;
        }
        if (sweep < tau) quad(m,prev[3],prev[2],prev[1],prev[0],paint);
    }

    void castle();
    void plant();
    void refinery();
    void barracks();
    void forgeHall();
    void service();
    void pier();
    void runway();
    void watch(bool sam);
    void guns();
    void missiles();
    void observatory();
    void scanningHead();
    void prismLab();
    void prismHead();
    void sunwell();
    void sunHead();
    void tempest();
    void stormHead();
};

void Yard::deck(float x, float z) {
    const float cut = std::min(x,z)*.19f;
    slab({0,.074f,0},{x,.148f,z},ink,cut,.047f);
    slab({0,.171f,0},{x-.069f,.138f,z-.069f},alloy,cut,.027f);
    slab({0,.252f,0},{x-.182f,.125f,z-.182f},carbon,cut-.011f,.029f);
    const float a = x*.5f, b = z*.5f;
    for (float s : pair) {
        for (float t : pair) {
            const V e{(a-.166f)*s,.315f,(b-cut-.071f)*t};
            const V f{(a-cut-.071f)*s,.315f,(b-.166f)*t};
            bar(m,e,f,.177f,.093f,c.team);
            const V lamp = e+(f-e)*.5f + V{0,.05f,0};
            box(m,lamp,{cut*.545f,.045f,.087f},mint,s*t*pi*.25f);
        }
        const float extent = b-cut;
        bar(m,{(a-.137f)*s,.308f,-extent*.802f},{(a-.137f)*s,.308f,extent*.802f},
            .097f,.086f,silver);
    }
}

// A recessed bifold portal with twin lock bars and a blade-shaped rain hood.
void Yard::gate(float x, float z, float w, float h) {
    slab({x,.269f+h*.495f,z},{w+.305f,h+.094f,.34f},c.dark,.091f,.055f);
    box(m,{x,.304f+h*.5f,z+.165f},{w+.042f,h,.153f},ink);
    for (float s : pair) {
        const float a=x+s*w*.245f;
        box(m,{a,.293f+h*.465f,z+.242f},{w*.469f,h*.917f,.084f},alloy);
        box(m,{a,.305f+h*.697f,z+.281f},{w*.359f,h*.135f,.035f},glass);
        box(m,{a,.304f+h*.729f,z+.302f},{w*.346f,h*.046f,.025f},mint);
        for (int i=0;i<3;++i)
            box(m,{a,.315f+h*(.145f+.128f*i),z+.28f},{w*.386f,.043f,.044f},carbon);
        const V foot{x+s*(w*.5f+.104f),.281f,z+.225f};
        const V top{x+s*(w*.48f+.071f),.330f+h,z+.147f};
        bar(m,foot,top,.151f,.198f,bone);
        bar(m,foot+V{0,.177f,.106f},top+V{0,-.224f,.113f},.074f,.061f,gold);
    }
    slab({x,h+.328f,z+.179f},{w+.501f,.169f,.525f},bone,.144f,.043f);
    box(m,{x,h+.365f,z+.439f},{w*.665f,.081f,.042f},mint);
}

void Yard::louvres(V centre, float w, float h, int count) {
    slab(centre,{w,h,.318f},c.dark,.093f,.052f);
    box(m,centre+V{0,0,-.149f},{w*.824f,h*.734f,.104f},ink);
    for (int i=0; i<count; ++i) {
        const float y=(float(i)+.5f)*h*.673f/float(count)-h*.3365f;
        box(m,centre+V{0,y,-.208f},{w*.739f,h*.380f/float(count),.066f},alloy);
    }
    for (float s : pair) {
        bar(m,centre+V{w*.482f*s,-h*.409f,-.138f},
              centre+V{w*.412f*s,h*.356f,-.153f},.096f,.097f,bone);
        box(m,centre+V{w*.453f*s,.072f*h,-.202f},{.074f,h*.173f,.046f},mint);
    }
}

void Yard::fan(V base, float r, int count) {
    const float x=base.x, y=base.y, z=base.z;
    drum(x,z,y-.051f,y+.042f,r,alloy,16);
    drum(x,z,y+.028f,y+.067f,r*.889f,ink,16);
    for (int i=0;i<count;++i) {
        const float a=tau*float(i)/float(count);
        bar(m,base+radial(a,.103f*r,.078f,-r*.05f),
              base+radial(a,.762f*r,.074f,.246f*r),.198f*r,.044f,silver);
    }
    drum(x,z,y+.048f,y+.122f,r*.283f,c.dark,8);
    drum(x,z,y+.101f,y+.141f,r*.156f,mint,8);
}

void Yard::vents(V base, float w, float length, int count) {
    slab(base,{w,.092f,length},ink,.075f,.016f);
    for (int i=0; i<count; ++i) {
        const float z=length*((float(i)+.5f)/float(count)-.5f)*.887f;
        box(m,base+V{0,.051f,z},{w*.803f,.063f,length*.589f/float(count)},alloy);
    }
}

// Split pinion insignia. Both ends rake back from a gold centre lozenge.
void Yard::wings(V base, float size, Color stripe) {
    for (float s : pair) {
        bar(m,base+V{s*.014f,.005f,.375f}*size,base+V{s*.606f,.005f,-.177f}*size,
            size*.143f,.045f,stripe);
        bar(m,base+V{s*.131f,.002f,.006f}*size,base+V{s*.417f,.002f,-.325f}*size,
            size*.104f,.037f,stripe);
    }
    box(m,base+V{0,.008f,.008f}*size,{size*.133f,.055f,size*.133f},gold,pi*.25f);
}

void Yard::beacon(V a, float h, float r) {
    const V b=a+V{0,h,0};
    cone(m,a,b-V{0,.091f,0},r*1.14f,r*.627f,carbon,8);
    rod(m,b-V{0,.175f,0},b-V{0,.062f,0},r*1.351f,gold,8);
    cone(m,b-V{0,.078f,0},b,r*1.09f,r*.797f,ice,8);
}


// The command bridge is suspended between two flying buttresses. The very
// tall split stern and the broad forward canopy survive at tactical zoom.
void Yard::castle() {
    deck(7,6);
    loft({0,.271f,-.094f},5.83f,4.70f,{0,1.474f,-.282f},5.16f,4.28f,c.dark);
    slab({0,1.468f,-.098f},{5.33f,.216f,4.47f},bone,.914f,.067f);
    gate(0,2.004f,1.866f,1.219f);
    for (int i=0;i<3;++i)
        box(m,{0,.335f+.057f*i,2.779f-.149f*i},{1.982f-.013f*i,.073f+.076f*i,.173f},i==0?alloy:silver);

    for (float s : pair) {
        const float x=s*2.561f;
        loft({x,.278f,-.129f},1.483f,4.136f,{s*2.338f,1.397f,-.658f},1.57f,3.779f,c.team);
        loft({s*2.496f,1.328f,-.538f},1.544f,3.987f,{s*2.431f,1.559f,-.628f},1.302f,3.744f,bone);
        fan({s*2.521f,1.553f,.684f},.471f);
        for (int i=0;i<4;++i) {
            const float z=-1.172f+.530f*i;
            bar(m,{s*3.283f,.410f,z},{s*3.077f,1.335f,z-.245f},.192f,.138f,carbon);
            box(m,{s*3.243f,.879f,z-.119f},{.083f,.126f,.098f},mint);
        }
        loft({s*1.886f,.288f,1.711f},1.077f,1.323f,
             {s*1.709f,1.889f,1.256f},.758f,1.203f,c.team);
        bar(m,{s*1.882f,.334f,2.378f},{s*1.714f,1.861f,1.855f},.301f,.145f,bone);
        bar(m,{s*1.890f,.539f,2.405f},{s*1.752f,1.537f,2.061f},.123f,.097f,gold);
        // Feathered canopy over the bridge. Tangent points towards the flanks.
        foil({s*.617f,2.598f,.073f},{s*3.356f,2.267f,-1.889f},
            3.776f,1.046f,.767f,.407f,c.team,bone,-pi*.5f);
        foil({s*1.191f,2.100f,.634f},{s*3.102f,1.751f,-.719f},
            2.824f,.704f,.443f,.218f,bone,cobalt,-pi*.5f);
        // Two tapering aft towers carry an illuminated split tail.
        loft({s*.937f,1.351f,-1.364f},1.173f,1.453f,
             {s*1.559f,4.802f,-2.159f},.718f,.971f,bone);
        loft({s*.957f,1.558f,-1.231f},1.251f,1.264f,
             {s*1.554f,4.733f,-1.969f},.492f,.681f,cobalt);
        bar(m,{s*1.212f,2.814f,-.978f},{s*1.549f,4.616f,-1.637f},.165f,.138f,sky);
        loft({s*1.549f,4.642f,-2.082f},.764f,1.067f,
             {s*1.585f,4.866f,-2.164f},.613f,.871f,c.team);
        beacon({s*1.585f,4.808f,-2.176f},.492f,.112f);
        bar(m,{s*1.081f,2.453f,-1.807f},{s*2.979f,2.073f,-1.617f},.169f,.232f,bone);
        for (int i=0;i<3;++i)
            box(m,{s*(.629f+.512f*i),.876f,-2.400f},{.337f,.814f,.162f},alloy);
    }
    loft({0,1.504f,.138f},3.571f,3.315f,{0,1.987f,.409f},3.102f,3.613f,c.team);
    loft({0,1.931f,.413f},3.106f,3.618f,{0,2.391f,.474f},3.531f,3.836f,ink);
    loft({0,1.996f,.429f},3.269f,3.698f,{0,2.293f,.468f},3.518f,3.867f,glass);
    for(int i=-3;i<=3;++i) {
        const float x=.274f*float(i);
        bar(m,{x,2.027f,2.290f},{x,2.212f,2.387f},.233f,.039f,mint);
    }
    loft({0,2.334f,.471f},3.588f,3.936f,{0,2.532f,.486f},3.639f,4.011f,bone);
    loft({0,2.493f,.411f},3.492f,3.971f,{0,3.135f,-.035f},2.653f,2.799f,cobalt);
    loft({0,3.078f,.101f},2.599f,2.522f,{0,3.234f,.117f},2.419f,2.186f,navy);
    // Three ceramic ridges follow the bridge's structural ribs into the
    // stern towers. Their stepped crown stays readable from straight above.
    for(float s:pair) {
        loft({s*.672f,3.151f,.114f},.493f,1.797f,
             {s*.924f,3.454f,-.358f},.354f,1.478f,bone,s*.301f);
        bar(m,{s*.723f,3.291f,.668f},{s*1.033f,3.416f,-.819f},.273f,.236f,bone);
        bar(m,{s*.763f,3.264f,.753f},{0,3.26f,.844f},.352f,.166f,bone);
        bar(m,{s*1.26f,3.122f,.98f},{s*1.907f,2.838f,-.642f},.204f,.093f,bone);
    }
    loft({0,3.141f,-.044f},.541f,1.779f,{0,3.647f,-.818f},.278f,1.231f,bone);
    loft({0,2.953f,-1.208f},1.312f,1.192f,{0,3.733f,-1.659f},.814f,.866f,cobalt);
    slab({0,3.781f,-1.654f},{.969f,.217f,.939f},bone,.176f,.064f);
    box(m,{0,3.774f,-1.177f},{.451f,.122f,.064f},gold);
    beacon({0,3.876f,-1.689f},.891f,.079f);
    louvres({0,.857f,-2.409f},.833f,.861f,4);
    for (float s : pair) {
        box(m,{s*1.581f,.866f,-2.474f},{.140f,.397f,.072f},mint);
        bar(m,{s*1.311f,1.893f,-2.075f},{s*1.742f,4.411f,-2.527f},.144f,.157f,c.dark);
        for (int i=0;i<2;++i)
            bar(m,{s*1.984f,2.755f,-.497f-.303f*i},{s*2.748f,2.607f,-.989f-.303f*i},
                .134f,.075f,i==0?gold:bone);
    }
}

// A vertical wind impeller. Four fixed guide vanes shelter the fan and conduct
// power to the armoured foot through the luminous central induction stack.
void Yard::plant() {
    deck(4,4);
    shaft(.263f,.766f,1.779f,1.582f,c.dark,12);
    shaft(.713f,.918f,1.591f,1.433f,bone,12);
    shaft(.861f,1.193f,1.407f,1.061f,c.team,12);
    shaft(1.159f,2.189f,.842f,.716f,pine);
    for (int i=0;i<3;++i) {
        const float y=1.214f+.293f*i;
        shaft(y,y+.181f,.951f-.038f*i,.909f-.038f*i,i==1?cell:lime,12);
    }
    shaft(2.057f,2.458f,.807f,1.388f,pine);
    shaft(2.409f,2.575f,1.373f,1.399f,alloy);
    shaft(2.562f,2.654f,1.346f,1.315f,ink);
    arc({0,2.558f,0},1.239f,1.457f,.223f,0,tau,bone,24);
    for (int i=0;i<4;++i) {
        const float a=pi*(.25f+.5f*i);
        loft(radial(a,1.421f,.289f,-.123f),.929f,1.098f,
             radial(a,1.574f,1.181f,.081f),.716f,.872f,c.team,a);
        loft(radial(a,1.586f,1.135f,.072f),.711f,.863f,
             radial(a,1.365f,2.621f,.122f),.437f,.634f,bone,a);
        loft(radial(a,1.601f,1.177f,.072f),.748f,.569f,
             radial(a,1.454f,2.592f,.118f),.376f,.387f,leaf,a);
        bar(m,radial(a,1.965f,1.237f,.085f),radial(a,1.656f,2.563f,.115f),.184f,.104f,lime);
        arc({0,2.721f,0},1.21f,1.662f,.249f,a-.553f,1.134f,c.team,7);
        arc({0,2.951f,0},1.228f,1.631f,.097f,a-.495f,.764f,lime,5);
        loft(radial(a,1.465f,2.801f,.339f),.539f,.821f,
             radial(a,1.571f,3.500f,.879f),.204f,.419f,cell,a);
        box(m,radial(a,1.402f,2.997f,-.58f),{.271f,.083f,.133f},bone,a);
    }
    // Five swept blades, with wide dark slots between their outer tips.
    for (int i=0;i<5;++i) {
        const float a=tau*i/5.f;
        foil(radial(a,.191f,2.788f,-.071f),radial(a,1.031f,2.979f,.314f),
             .339f,.763f,.193f,.159f,lime,cell,a+pi*.5f);
        bar(m,radial(a,.336f,2.884f,-.012f),radial(a,.979f,3.05f,.239f),
            .126f,.049f,cell);
    }
    shaft(2.612f,2.973f,.469f,.427f,carbon,12);
    shaft(2.936f,3.084f,.336f,.223f,lime,12);
    shaft(3.072f,3.137f,.218f,.160f,pale,12);
    for (float s : pair)
        for (int i=0;i<3;++i) {
            const float a=-pi*.5f+.31f*s+.148f*s*i;
            bar(m,radial(a,1.652f,.405f),radial(a,1.492f,.759f),.110f,.118f,silver);
        }
}

// A split refinery: containment on the left, a jewel-coloured conveyor on
// the right, and an overhead transfer pipe descending between the two.
void Yard::refinery() {
    deck(5,4);
    loft({0,.267f,-.230f},4.511f,2.953f,{-.092f,1.033f,-.417f},4.093f,2.716f,c.dark);
    slab({-.102f,1.031f,-.413f},{4.297f,.211f,2.776f},bone,.423f,.061f);
    constexpr float x=-1.022f,z=-.182f;
    auto kettle=[&](float a,float b,float u,float v,Color paint) {
        cone(m,{x,a,z},{x,b,z},u,v,paint,10);
    };
    kettle(.881f,1.495f,1.227f,1.052f,c.team);
    kettle(1.465f,1.724f,1.093f,.967f,carbon);
    kettle(1.689f,2.855f,.934f,.786f,bronze);
    for (int i=0;i<3;++i)
        kettle(1.739f+.343f*i,2.013f+.343f*i,.952f-.044f*i,.912f-.044f*i,ore);
    for (int i=0;i<6;++i) {
        const float a=tau*i/6.f;
        const V origin{x,0,z};
        loft(origin+radial(a,1.003f,1.382f),.219f,.366f,
             origin+radial(a,.777f,3.131f),.271f,.293f,bone,a);
        bar(m,origin+radial(a,1.107f,1.587f),origin+radial(a,.935f,2.845f),.119f,.084f,alloy);
    }
    // An open throat with a cast gold rim. The same faceted feedstock can
    // be seen on the incline and in the receiving vessel next to the stacks.
    kettle(2.827f,3.038f,.945f,.917f,carbon);
    kettle(2.988f,3.322f,.908f,1.112f,ochre);
    kettle(3.266f,3.349f,.921f,.908f,ink);
    arc({x,3.296f,z},.816f,1.144f,.221f,0,tau,ore,12);
    arc({x,3.488f,z},.789f,.914f,.053f,0,tau,sulphur,12);
    auto nugget=[&](V a,float w,float h,float yaw,Color face) {
        auto corner=[&](int i,float r,float y) {return a+radial(yaw+i*pi*.4f,r*w,y*h);};
        const V tip=a+radial(yaw,.219f*w,h);
        for(int i=0;i<5;++i) {
            const int j=(i+1)%5;
            const V b=corner(i,.667f,0),d=corner(j,.667f,0);
            const V e=corner(i,1,.514f),f=corner(j,1,.514f);
            quad(m,b,d,f,e,i%2?ochre:face);
            tri(m,e,f,tip,i%2?face:pale);
            tri(m,a,d,b,bronze);
        }
    };
    nugget({x-.323f,3.321f,z+.163f},.418f,.529f,.251f,ore);
    nugget({x+.327f,3.328f,z+.221f},.366f,.483f,1.62f,sulphur);
    nugget({x+.083f,3.324f,z-.265f},.483f,.695f,2.16f,ore);
    loft({1.074f,.982f,-.811f},1.706f,1.548f,{1.209f,2.123f,-.959f},1.609f,1.388f,c.team);
    slab({1.191f,2.155f,-.923f},{1.672f,.208f,1.488f},c.team,.305f,.060f);
    slab({1.182f,2.257f,-1.109f},{1.357f,.104f,.763f},bone,.188f,.025f);
    for (int i=0;i<2;++i) {
        const float a=.879f+.607f*i;
        drum(a,-1.109f,2.206f,2.934f,.274f,graphite,10);
        drum(a,-1.109f,2.365f,2.559f,.286f,ochre,10);
        drum(a,-1.109f,2.777f,3.109f,.291f,ore,10);
        drum(a,-1.109f,3.087f,3.184f,.281f,alloy,10);
        drum(a,-1.109f,3.149f,3.204f,.205f,ink,10);
    }
    beacon({1.806f,2.114f,-1.144f},1.936f);
    for (float s : pair) {
        const V a{-.468f,2.854f,-.348f+s*.166f};
        const V b{.472f,2.854f,-.491f+s*.166f};
        rod(m,a,b,.125f,silver,8);
        rod(m,b+V{-.033f,.041f,0},{.822f,2.189f,b.z},.128f,alloy,8);
        rod(m,b+V{-.065f,.028f,0},b+V{.063f,-.125f,0},.152f,amber,8);
    }
    auto belt=[](float t,float h,float side) {
        return V{1.109f+side,.434f+1.268f*t+h,1.693f-2.003f*t};
    };
    bar(m,belt(0,0,0),belt(1,0,0),1.563f,.282f,ink);
    for (float s : pair) {
        bar(m,belt(.009f,.052f,s*.757f),belt(1.103f,.052f,s*.757f),.199f,.373f,c.dark);
        bar(m,belt(.009f,.236f,s*.751f),belt(1.048f,.236f,s*.751f),.162f,.084f,ore);
        for (int i=0;i<3;++i) {
            const V a=belt(.089f+.153f*i,.286f,s*.751f);
            box(m,a,{.138f,.074f,.125f},graphite);
        }
    }
    for (int i=0;i<8;++i) {
        const float t=.029f+.129f*i;
        rod(m,belt(t,.172f,-.674f),belt(t,.172f,.674f),.083f,alloy,8);
    }
    for(int i=0;i<5;++i) {
        const float t=.146f+.144f*i;
        nugget(belt(t,.136f,i%2?.242f:-.224f),.304f,.467f+.055f*(i%3),.791f*i,i%2?ore:sulphur);
    }
    for (float s : pair)
        loft({1.107f+.812f*s,.639f,.510f},.281f,.511f,
             {1.107f+.624f*s,2.104f,.213f},.312f,.415f,c.dark);
    slab({1.107f,2.149f,.212f},{1.779f,.260f,.497f},graphite,.122f,.051f);
    box(m,{1.107f,2.153f,.467f},{.941f,.107f,.044f},ore);
    slab({-.990f,.668f,1.190f},{1.939f,.739f,.824f},c.team,.209f,.08f);
    vents({-.987f,1.021f,1.261f},1.329f,.421f,3);
    louvres({-.934f,.657f,-1.692f},1.777f,.639f,3);
    louvres({1.207f,1.642f,-1.617f},1.197f,.744f,4);
    for(int i=0;i<4;++i)
        box(m,{-1.517f+.341f*i,.679f,1.596f},{.188f,.264f,.081f},i==0?gold:c.dark);
}


// Twin company bays open under the pinions of a low V-shaped roof.
void Yard::barracks() {
    deck(4,4);
    loft({0,.266f,-.051f},3.530f,2.982f,{0,1.464f,-.182f},3.149f,2.791f,c.dark);
    slab({0,1.445f,-.069f},{3.497f,.165f,2.918f},bone,.495f,.045f);
    for (float s : pair) {
        const float x=s*.718f;
        gate(x,1.164f,.859f,1.073f);
        for (int i=0;i<3;++i) {
            const float z=-.922f+.592f*i;
            loft({s*1.701f,.323f,z},.332f,.411f,{s*1.504f,1.431f,z-.192f},.307f,.421f,c.team);
            bar(m,{s*1.863f,.457f,z},{s*1.701f,1.182f,z-.178f},.227f,.052f,bone);
        }
        foil({s*.077f,1.848f,.225f},{s*1.884f,1.607f,-.599f},
             3.041f,2.191f,.633f,.362f,olive,canvas,-pi*.5f);
        foil({s*.118f,1.599f,.441f},{s*1.783f,1.512f,.437f},
             2.426f,1.361f,.281f,.234f,c.team,bone,-pi*.5f);
        foil({s*1.195f,1.923f,-.104f},{s*1.888f,1.696f,-.512f},
             1.977f,1.366f,.285f,.237f,c.team,bone,-pi*.5f);
        // Two parallel white ridge caps run over the two squad entrances.
        // The eaves retain their V plan and the central valley stays dark.
        loft({s*.731f,1.781f,-.136f},1.282f,2.477f,
             {s*.676f,2.197f,-.184f},.932f,2.255f,olive);
        slab({s*.671f,2.201f,-.105f},{.442f,.11f,1.876f},bone,.097f,.025f);
        bar(m,{s*.667f,2.22f,.766f},{s*.705f,1.638f,1.428f},.431f,.082f,bone);
        for(int i=0;i<3;++i) {
            const V a{s*1.171f,2.094f,.335f-.259f*i};
            bar(m,a,a+V{s*.539f,-.209f,-.258f},.119f,.074f,pine);
        }
        // Upright slashed pennants mark the mustering points.
        const V foot{s*1.026f,1.397f,-1.081f};
        const V high{s*1.412f,2.751f,-1.553f};
        loft(foot,.516f,.841f,high,.313f,.557f,c.team);
        bar(m,foot+V{0,.052f,.413f},high+V{0,.023f,.243f},.125f,.091f,bone);
        loft(high-V{0,.036f,0},.319f,.56f,high+V{0,.149f,-.065f},.246f,.452f,bone);
    }
    loft({0,1.417f,.011f},.838f,2.807f,{0,2.054f,.065f},.625f,2.396f,pine);
    slab({0,2.109f,.079f},{.39f,.146f,2.312f},pine,.077f,.039f);
    vents({0,2.176f,-.648f},.321f,.621f);
    slab({0,.922f,1.382f},{.301f,1.361f,.591f},c.team,.081f,.046f);
    box(m,{0,1.069f,1.684f},{.131f,.616f,.041f},mint);
    louvres({0,.859f,-1.535f},1.978f,.931f,4);
    for(float s:pair)
        bar(m,{1.236f*s,.328f,-1.491f},{1.077f*s,1.439f,-1.533f},.163f,.153f,alloy);
}

// A vehicle-sized unlit throat under two production nacelles. The articulated
// amber jaws are suspended from a gantry, with the central loading lane clear.
void Yard::forgeHall() {
    deck(6,5);
    loft({0,.277f,-.925f},4.992f,2.321f,{0,2.269f,-1.129f},4.412f,2.259f,c.dark);
    slab({0,2.233f,-1.146f},{4.601f,.256f,2.273f},bone,.576f,.071f);
    slab({0,2.466f,-1.167f},{4.392f,.337f,2.031f},graphite,.539f,.106f);
    slab({0,.341f,.993f},{3.281f,.147f,2.702f},alloy,.157f,.033f);
    slab({0,.399f,.971f},{2.952f,.085f,2.652f},carbon,.174f,.025f);
    box(m,{0,1.235f,.153f},{2.873f,1.901f,.347f},ink);
    for (int i=0;i<6;++i)
        box(m,{0,1.412f+.129f*i,.339f},{2.822f,.086f,.042f},alloy);
    for (float s : pair) {
        for (int i=0;i<8;++i) {
            const float z=.484f+.233f*i;
            box(m,{s*.991f,.453f,z},{.528f,.061f,.158f},i%2?alloy:silver);
        }
        bar(m,{s*1.387f,.459f,.317f},{s*1.387f,.459f,2.184f},.135f,.044f,orange);
        for (int i=0;i<2;++i)
            bar(m,{0,.448f,1.636f-.576f*i},{s*.422f,.448f,1.407f-.576f*i},.119f,.043f,bone);
        loft({s*2.074f,.289f,.076f},1.533f,3.977f,
             {s*1.955f,1.892f,-.189f},1.392f,4.071f,c.team);
        loft({s*2.007f,1.846f,-.119f},1.587f,4.143f,
             {s*2.022f,2.066f,-.131f},1.521f,4.051f,alloy);
        for (int i=0;i<5;++i) {
            const V low{s*2.816f,.329f,-1.261f+.646f*i};
            const V high{s*2.649f,1.892f,low.z-.278f};
            bar(m,low,high,.277f,.133f,c.dark);
            bar(m,low+V{s*.065f,.151f,-.032f},high+V{s*.066f,-.159f,.032f},.131f,.084f,silver);
        }
        slab({s*2.092f,1.004f,1.891f},{1.142f,1.229f,.381f},carbon,.115f,.064f);
        for (int i=0;i<5;++i)
            box(m,{s*2.092f,.611f+.175f*i,2.078f},{.827f,.095f,.096f},alloy);
        box(m,{s*2.092f,1.477f,2.081f},{.712f,.102f,.078f},amber);
        loft({s*2.187f,1.986f,-.123f},1.197f,3.883f,
             {s*2.106f,2.621f,-.537f},1.226f,3.078f,c.team);
        fan({s*2.127f,2.616f,-1.192f},.484f);
        vents({s*2.122f,2.629f,-.114f},.791f,.685f,4);
        foil({s*1.653f,2.274f,-.606f},{s*2.791f,2.333f,-1.139f},
             2.979f,2.088f,.645f,.482f,graphite,orange,-pi*.5f);
        // A pair of canted supports frames the production aperture.
        loft({s*1.537f,.303f,1.725f},.498f,.558f,
             {s*1.752f,2.817f,.757f},.468f,.664f,graphite);
        bar(m,{s*1.516f,.506f,1.945f},{s*1.721f,2.726f,1.096f},.229f,.114f,orange);
        const V lower{s*2.115f,2.014f,1.375f};
        const V joint{s*2.071f,3.603f,.682f};
        bar(m,lower,joint,.569f,.445f,orange);
        bar(m,lower+V{s*.277f,.178f,-.039f},joint+V{s*.277f,0,0},.154f,.181f,graphite);
        rod(m,joint-V{.343f,0,0},joint+V{.343f,0,0},.356f,graphite,10);
        rod(m,joint+V{s*.328f,0,0},joint+V{s*.411f,0,0},.234f,amber,10);
        loft({s*2.049f,3.672f,.657f},.645f,.592f,
             {s*1.956f,4.100f,.429f},.437f,.565f,orange);
        bar(m,{s*1.462f,2.531f,-1.472f},{s*1.876f,3.406f,.653f},.383f,.318f,enamel);
        bar(m,{s*1.462f,2.684f,-1.496f},{s*1.876f,3.612f,.644f},.298f,.116f,orange);
        for (int i=0;i<3;++i)
            box(m,{s*(.637f+i*.308f),2.653f,-1.336f},{.169f,.066f,.856f},i==2?amber:orange,.449f*s);
    }
    slab({0,2.193f,.157f},{3.287f,.317f,.714f},carbon,.212f,.049f);
    box(m,{0,2.234f,.516f},{2.029f,.102f,.061f},amber);
    // A box girder, travelling trolley and hanging jaws keep the bay open.
    slab({0,3.522f,.653f},{4.157f,.518f,.767f},orange,.155f,.069f);
    box(m,{0,3.541f,1.038f},{3.467f,.148f,.065f},enamel);
    for(float t:pair)
        box(m,{0,3.779f,.653f+.24f*t},{3.514f,.051f,.086f},graphite);
    slab({0,3.597f,.677f},{1.166f,.783f,1.018f},graphite,.185f,.095f);
    box(m,{0,3.541f,1.186f},{.706f,.201f,.067f},amber);
    box(m,{0,3.981f,.661f},{.562f,.047f,.393f},orange);
    rod(m,{0,3.311f,.654f},{0,2.981f,.654f},.183f,silver,8);
    for (float s:pair) {
        bar(m,{0,3.076f,.657f},{s*.537f,2.807f,.817f},.238f,.221f,orange);
        bar(m,{s*.519f,2.89f,.793f},{s*.342f,2.457f,.873f},.214f,.144f,gold);
        louvres({s*.914f,1.226f,-2.158f},1.592f,1.667f,7);
        bar(m,{s*1.936f,.322f,-1.989f},{s*1.593f,2.164f,-2.124f},.234f,.285f,c.team);
    }
    slab({0,2.676f,-1.276f},{1.047f,.127f,1.172f},c.team,.207f,.045f);
    wings({0,2.748f,-1.281f},.641f);
}

// A field repair cradle with a recessed turntable, luminous wrench jaws
// above each rail, and a cross that is unobstructed from overhead.
void Yard::service() {
    deck(4,4);
    shaft(.265f,.443f,1.442f,1.407f,silver);
    shaft(.413f,.514f,1.366f,1.305f,lagoon);
    shaft(.485f,.544f,1.241f,1.214f,turquoise);
    box(m,{0,.557f,0},{.547f,.064f,1.842f},bone);
    for (float s : pair) {
        box(m,{s*.576f,.555f,0},{.669f,.061f,.538f},bone);
        arc({0,.519f,0},1.097f,1.209f,.045f,s*pi*.5f-.871f,1.742f,bone,10);
        for(int i=0;i<5;++i)
            box(m,{s*(-.387f+.194f*i),.331f,s*1.611f},{.094f,.074f,.414f},i==2?gold:alloy);
        const float x=s*1.449f;
        loft({x,.271f,0},.795f,2.763f,{s*1.492f,.976f,-.109f},.694f,2.312f,c.dark);
        slab({s*1.466f,.988f,-.117f},{.818f,.181f,2.616f},c.team,.205f,.047f);
        for(float t : pair) {
            const float z=.889f*t;
            drum(x,z,1.007f,1.217f,.316f,bone,10);
            drum(x,z,1.196f,1.275f,.236f,carbon,10);
            drum(x,z,1.239f,1.304f,.179f,mint,10);
            box(m,{x,.726f,t*1.263f-.046f},{.438f,.139f,.229f},gold);
        }
        loft({x,1.056f,-.008f},.631f,1.277f,{s*1.619f,2.417f,-.542f},.596f,.752f,lagoon);
        bar(m,{s*1.424f,1.094f,.594f},{s*1.626f,2.438f,-.127f},.148f,.127f,bone);
        const V joint{s*1.493f,2.335f,-.466f};
        const V wrist{s*1.182f,2.566f,.841f};
        rod(m,joint-V{.353f,0,0},joint+V{.353f,0,0},.332f,carbon,10);
        rod(m,joint+V{s*.332f,0,0},joint+V{s*.393f,0,0},.213f,gold,10);
        bar(m,joint,wrist,.473f,.353f,bone);
        bar(m,joint+V{0,.194f,0},wrist+V{0,.174f,0},.262f,.114f,turquoise);
        loft(joint,.524f,.742f,{s*1.632f,3.393f,-1.054f},.221f,.403f,bone);
        box(m,{s*1.638f,3.376f,-1.053f},{.25f,.148f,.435f},turquoise);
        slab(wrist,{.637f,.502f,.602f},c.team,.103f,.081f);
        cone(m,wrist-V{0,.174f,0},wrist-V{0,.511f,0},.171f,.109f,alloy,8);
        rod(m,wrist-V{0,.471f,0},wrist-V{0,.652f,0},.093f,mint,8);
        for (float t : pair) {
            bar(m,wrist+V{t*.207f,0,0},wrist+V{t*.243f,-.424f,0},.158f,.129f,amber);
            bar(m,wrist+V{t*.245f,-.387f,0},wrist+V{t*.139f,-.615f,0},.126f,.098f,bone);
        }
    }
}


// A forked floating dock. +X opens to the sea, with both pontoons crossing
// the local y=.28 waterline. No geometry closes the water in the slip itself.
void Yard::pier() {
    auto pontoon=[&](float x,float z,float w,float d,float lift) {
        slab({x,.208f+lift,z},{w-.123f,.416f,d-.105f},ink,.342f,.054f);
        slab({x,.447f+lift,z},{w,.254f,d},marine,.298f,.054f);
        slab({x,.574f+lift,z},{w-.072f,.164f,d-.088f},bone,.301f,.045f);
        slab({x,.673f+lift,z},{w-.184f,.187f,d-.181f},alloy,.273f,.038f);
    };
    pontoon(-2.647f,0,1.706f,5.846f,.021f);
    for(float s : pair) {
        const float z=s*2.224f;
        pontoon(.749f,z,5.502f,1.552f,0);
        slab({.721f,.791f,z},{5.121f,.149f,1.181f},marine,.216f,.038f);
        bar(m,{-1.817f,.859f,s*1.757f},{3.109f,.859f,s*1.757f},.211f,.087f,bone);
        bar(m,{-1.517f,.857f,s*2.665f},{2.947f,.857f,s*2.665f},.243f,.079f,c.team);
        for (int i=0;i<6;++i) {
            const float x=-1.426f+.854f*i;
            rod(m,{x,.533f,1.532f*s},{x,.533f,1.344f*s},.223f,ink,10);
            rod(m,{x,.533f,1.388f*s},{x,.533f,1.322f*s},.121f,alloy,10);
            box(m,{x,.563f,2.921f*s},{.269f,.496f,.131f},silver);
            box(m,{x,.663f,2.982f*s},{.162f,.114f,.034f},gold);
            box(m,{x,.867f,1.94f*s},{.431f,.055f,.078f},mint);
        }
        for (int i=0;i<3;++i) {
            const float x=1.084f+.632f*i;
            for (float t:pair)
                bar(m,{x,.876f,z},{x-.306f,.876f,z+t*.285f},.131f,.044f,bone);
        }
        slab({2.943f,.904f,z},{.501f,.208f,.837f},carbon,.115f,.038f);
        beacon({2.966f,.975f,z},.478f,.133f);
        slab({-2.109f,.862f,z},{1.378f,.313f,1.271f},c.dark,.255f,.057f);
        fan({-2.141f,1.007f,z},.494f);
        // Pairs of raked ribs reach over the drydock. Their tips carry a
        // hoist track instead of a solid roof so the water stays visible.
        loft({-.728f,.734f,z},2.188f,.983f,
             {-1.488f,2.135f,s*2.113f},1.492f,.872f,c.team);
        loft({-1.366f,2.006f,2.119f*s},1.853f,.958f,
             {-.893f,3.626f,1.443f*s},.971f,.642f,bone);
        loft({-1.142f,1.974f,2.265f*s},1.557f,.791f,
             {-.801f,3.504f,1.593f*s},.821f,.611f,marine);
        bar(m,{-.652f,2.117f,s*2.639f},{-.596f,3.424f,s*1.946f},.163f,.151f,ore);
        bar(m,{.482f,.832f,z},{-.757f,3.381f,1.614f*s},.196f,.207f,silver);
        bar(m,{.498f,.821f,z},{-.301f,2.405f,1.846f*s},.264f,.298f,carbon);
        foil({-.952f,3.499f,s*1.323f},{-2.115f,4.193f,2.521f*s},
            1.149f,.459f,.558f,.247f,ore,bone);
        beacon({-2.024f,4.049f,2.425f*s},.551f);
        slab({-.911f,3.546f,1.421f*s},{1.081f,.367f,.684f},c.team,.172f,.045f);
        box(m,{-.916f,3.749f,1.424f*s},{.702f,.084f,.183f},gold);
    }
    loft({-2.623f,.687f,0},1.457f,3.137f,{-2.812f,1.915f,0},1.085f,2.784f,c.dark);
    loft({-2.802f,1.878f,0},1.137f,2.833f,{-2.581f,2.323f,0},1.473f,3.257f,glass);
    for(int i=-3;i<=3;++i)
        bar(m,{-2.171f,1.981f,.341f*i},{-1.930f,2.226f,.341f*i},.252f,.072f,mint);
    slab({-2.591f,2.336f,0},{1.576f,.192f,3.347f},bone,.302f,.052f);
    slab({-2.603f,2.499f,0},{1.332f,.238f,2.955f},marine,.321f,.062f);
    box(m,{-2.141f,2.611f,0},{.177f,.065f,2.145f},bone);
    wings({-2.602f,2.626f,0},.849f);
    for(float s : pair) {
        vents({-2.581f,2.601f,.891f*s},.703f,.652f,4);
        box(m,{-.931f+s*.208f,3.531f,0},{.227f,.286f,2.961f},s>0?ore:graphite);
        for(int i=0;i<4;++i) {
            const float z=(.154f+i*.281f)*s;
            bar(m,{-3.311f,.837f,z},{-3.359f,1.851f,z*.829f},.119f,.147f,c.team);
            box(m,{-3.413f,1.604f,z*.871f},{.062f,.138f,.098f},mint);
        }
    }
    slab({-.924f,3.592f,.038f},{1.032f,.484f,1.026f},graphite,.236f,.066f);
    slab({-.924f,3.853f,.038f},{.943f,.181f,.919f},ore,.225f,.043f);
    for(float s:pair)
        rod(m,{-.924f,3.438f,s*.237f},{-.924f,2.866f,s*.237f},.041f,silver,6);
    slab({-.924f,2.831f,0},{.437f,.196f,.737f},amber,.096f,.046f);
    for(float s:pair)
        box(m,{-.924f,2.731f,s*.308f},{.204f,.187f,.127f},carbon);
}

// The raised markings stop at y=.48. All tall structures stand outside the
// 3.30-unit turning circle of the bomber, even at intermediate parking yaws.
void Yard::runway() {
    slab({0,.102f,0},{7,.204f,6},carbon,.407f,.062f);
    slab({0,.204f,0},{6.925f,.174f,5.931f},bone,.414f,.039f);
    slab({0,.288f,0},{6.782f,.148f,5.814f},c.team,.437f,.047f);
    slab({0,.366f,0},{6.591f,.097f,5.571f},alloy,.685f,.026f);
    slab({0,.407f,0},{6.412f,.069f,3.501f},graphite,.167f,.013f);
    // Longitudinal runway markings, clear of the illuminated side strips.
    for(int i=-3;i<=3;++i)
        box(m,{.754f*i,.458f,0},{.493f,.044f,.161f},bone);
    for (float s : pair) {
        const float z=s*1.649f;
        box(m,{0,.449f,z},{6.027f,.026f,.129f},bone);
        for(int i=-5;i<=5;++i)
            box(m,{.531f*i,.438f,1.833f*s},{.316f,.069f,.112f},i%2?mint:gold);
        slab({0,.413f,s*2.267f},{4.671f,.082f,.689f},c.dark,.152f,.027f);
        for(int i=-3;i<=3;++i) {
            const float x=i*.623f;
            box(m,{x,.451f,s*2.273f},{.566f,.043f,.497f},c.team,.089f*s);
            box(m,{x,.464f,s*2.385f},{.282f,.026f,.049f},i%2?silver:bone);
        }
        for(int i=-3;i<=3;++i)
            box(m,{s*2.858f,.448f,.401f*i},{.494f,.028f,.189f},bone);
        for(int i=-2;i<=2;++i)
            box(m,{s*3.274f,.391f,.464f*i},{.093f,.157f,.238f},s>0?mint:amber);
        for(float t:pair) {
            bar(m,{s*2.261f,.449f,t*.337f},{s*1.803f,.449f,t*1.183f},.167f,.026f,gold);
            box(m,{s*1.249f,.451f,t*.941f},{.727f,.029f,.254f},bone);
        }
        for(float t : pair) {
            const V q{3.037f*t,.341f,s*2.441f};
            slab(q,{.826f,.234f,.871f},carbon,.236f,.061f);
            if (t<0 && s<0) continue;
            loft(q,.741f,.781f,q+V{0,.353f,0},.610f,.712f,c.team);
            fan(q+V{0,.346f,0},.261f,6);
        }
    }
    // Narrow, overhanging observation tower entirely in one aft corner.
    constexpr float x=-3.037f,z=-2.441f;
    loft({x,.418f,z},.720f,.816f,{x,1.917f,z},.511f,.571f,c.dark);
    loft({x,1.702f,z},.579f,.642f,{x,2.152f,z},.735f,.793f,bone);
    loft({x,2.104f,z},.729f,.794f,{x,2.633f,z},.814f,.835f,c.team);
    loft({x,2.574f,z},.806f,.838f,{x,2.895f,z},.859f,.873f,glass);
    slab({x,2.954f,z},{.895f,.199f,.899f},bone,.207f,.041f);
    slab({x,3.117f,z},{.788f,.191f,.811f},c.team,.196f,.051f);
    for(float s:pair) {
        box(m,{x+s*.414f,2.731f,z},{.039f,.138f,.451f},mint);
        box(m,{x,2.743f,z+s*.424f},{.433f,.141f,.057f},mint);
        bar(m,{x+s*.322f,.452f,z+.226f},{x+s*.217f,2.094f,z+.158f},.089f,.112f,bone);
        box(m,{x+.291f,1.319f,z+.103f*s},{.096f,.851f,.094f},mint);
    }
    beacon({x,3.167f,z},.833f,.097f);
    box(m,{x,3.572f,z},{.588f,.072f,.085f},gold);
    for (int i=0; i<3; ++i) {
        const float t=.184f+i*.187f;
        const V a{3.059f-t*.285f,.611f+t,2.391f};
        bar(m,a,a+V{.288f,.127f,0},.099f,.087f,i==1?gold:bone);
    }
    rod(m,{3.024f,.548f,2.391f},{2.876f,1.231f,2.391f},.047f,c.dark,8);
}


// Both emplacements use the same hardpoints as the combat simulation. Long
// guns sit on a high neck. Missile rails pivot on a wider, much lower race.
void Yard::watch(bool sam) {
    deck(3,3);
    const float y=sam?1.558f:2.046f;
    shaft(.253f,.558f,1.309f,1.227f,c.dark,12);
    shaft(.504f,.661f,1.209f,1.131f,bone,12);
    shaft(.628f,y-.335f,1.118f,sam?.926f:.681f,sam?graphite:c.team,12);
    shaft(y-.421f,y-.211f,.904f,1.012f,carbon,12);
    shaft(y-.249f,y-.137f,.991f,1.032f,sam?amber:mint,12);
    shaft(y-.161f,y,.997f,.886f,alloy,16);
    for (int i=0;i<4;++i) {
        const float a=i*pi*.5f+(sam?0.f:pi*.25f);
        loft(radial(a,1.138f,.266f),.597f,.819f,
             radial(a,.962f,y-.227f,.196f),.412f,.397f,bone,a);
        loft(radial(a,1.221f,.301f),.468f,.583f,
             radial(a,1.062f,y-.315f,.213f),.343f,.295f,sam?c.team:c.dark,a);
        bar(m,radial(a,1.438f,.376f),radial(a,1.212f,y-.354f,.211f),.111f,.063f,sam?gold:mint);
        for(int j=0;j<3;++j) {
            const float t=.177f+.192f*j;
            const float r=sam?1.304f:1.282f-.144f*t;
            box(m,radial(a,r,.354f+(y-.825f)*t,.033f+.198f*t),{.153f,.051f,.328f},alloy,a);
        }
    }
}

void Yard::guns() {
    shaft(2.008f,2.215f,.792f,.904f,c.dark,12);
    loft({-.092f,2.144f,0},1.632f,1.404f,{-.181f,2.642f,0},1.913f,1.704f,carbon);
    loft({-.089f,2.588f,0},1.816f,1.709f,{-.197f,2.919f,0},1.533f,1.222f,alloy);
    for (float s : pair) {
        const float z=.351f*s;
        const V muzzle{1.762f,2.581f,z};
        auto pos=[&](float d){return muzzle-V{d,0,0};};
        loft({.572f,2.281f,z},.912f,.612f,{.522f,2.843f,z},1.004f,.532f,bone);
        rod(m,pos(.844f),pos(.576f),.224f,alloy,10);
        rod(m,pos(.639f),pos(.529f),.233f,gold,10);
        rod(m,pos(.563f),pos(.018f),.151f,carbon,10);
        cone(m,pos(.238f),pos(.009f),.205f,.171f,silver,10);
        rod(m,pos(.042f),muzzle,.129f,ink,10);
        for(float t:pair)
            bar(m,pos(.681f)+V{0,.158f*t,0},pos(.191f)+V{0,.149f*t,0},.162f,.071f,mint);
        foil({.069f,2.628f,.613f*s},{-.915f,2.493f,1.056f*s},
             1.609f,.638f,.776f,.499f,c.team,bone);
        foil({-.041f,2.532f,.664f*s},{-.691f,2.273f,1.101f*s},
             1.164f,.464f,.454f,.216f,bone,mint);
        bar(m,{.396f,2.914f,.614f*s},{-.779f,2.735f,1.038f*s},.105f,.066f,bone);
        box(m,{-.917f,2.549f,.378f*s},{.229f,.114f,.211f},gold);
        loft({-.561f,2.741f,.276f*s},.605f,.344f,
             {-.918f,3.316f,.436f*s},.269f,.143f,c.team);
    }
    slab({-.094f,2.949f,0},{.898f,.235f,.788f},bone,.137f,.074f);
    slab({-.070f,3.169f,0},{.749f,.322f,.711f},graphite,.122f,.065f);
    box(m,{.296f,3.158f,0},{.066f,.158f,.338f},mint);
    box(m,{-.086f,3.348f,0},{.326f,.104f,.226f},gold);
}

void Yard::missiles() {
    shaft(1.526f,1.813f,.837f,1.001f,c.dark,12);
    loft({-.033f,1.761f,0},1.457f,1.201f,{-.179f,2.731f,0},.914f,.714f,bone);
    loft({.121f,1.743f,0},1.344f,.686f,{.239f,2.994f,0},.499f,.502f,c.team);
    rod(m,{-.125f,2.628f,-.934f},{-.125f,2.628f,.934f},.253f,carbon,12);
    for (float s:pair) {
        const V endpoint{1.273f,4.006f,.629f*s};
        const V dir{.7431448f,.6691306f,0},up{-.6691306f,.7431448f,0};
        const auto pos=[&](float back,float h=0,float z=0) {
            return endpoint-dir*back+up*h+V{0,0,z*s};
        };
        bar(m,pos(2.915f,-.103f),pos(.792f,-.103f),.581f,.404f,graphite);
        bar(m,pos(2.862f,.128f),pos(1.283f,.128f),.487f,.236f,c.team);
        for(float t:pair) {
            bar(m,pos(2.841f,.021f,t*.268f),pos(.754f,-.093f,t*.268f),.118f,.286f,bone);
            bar(m,pos(2.415f,.023f,t*.334f),pos(1.084f,-.074f,t*.334f),.064f,.13f,amber);
        }
        rod(m,pos(2.843f),pos(2.993f),.246f,alloy,10);
        rod(m,pos(2.952f),pos(3.014f),.164f,ink,10);
        rod(m,pos(1.51f),pos(.408f),.228f,bone,10);
        rod(m,pos(.815f),pos(.638f),.246f,graphite,10);
        cone(m,pos(.446f),pos(.263f),.233f,.151f,amber,10);
        cone(m,pos(.265f),endpoint,.152f,.013f,orange,10);
        for(float t:pair)
            bar(m,pos(1.583f,.104f,.389f*t),pos(.888f,.097f,.148f*t),.157f,.124f,bone);
        const V hub=pos(2.004f);
        rod(m,hub+V{0,0,s*.173f},hub+V{0,0,s*.449f},.316f,carbon,10);
        rod(m,hub+V{0,0,s*.417f},hub+V{0,0,s*.478f},.220f,c.team,10);
        rod(m,hub+V{0,0,s*.465f},hub+V{0,0,s*.510f},.108f,gold,10);
        foil(pos(2.488f,.037f,.205f),pos(2.672f,.145f,.511f),
             .713f,.285f,.459f,.194f,c.team,bone);
        const V joint{.524f,1.823f,.539f*s};
        bar(m,joint,pos(1.411f,-.181f),.196f,.159f,silver);
        bar(m,joint,pos(1.614f,-.568f),.258f,.214f,c.team);
    }
    // An aft-facing split stabilizer leaves a sight-line between the missiles.
    loft({-.479f,2.274f,0},.411f,.372f,{-.953f,3.256f,0},.308f,.378f,alloy);
    slab({-.956f,3.222f,0},{.379f,.526f,1.126f},orange,.113f,.053f);
    for (float s:pair) {
        box(m,{-1.149f,3.224f,s*.239f},{.056f,.256f,.362f},mint);
        box(m,{-.765f,3.224f,s*.239f},{.058f,.310f,.359f},carbon);
    }
}


// Four observatory wings are split by radial light wells. The receiver is a
// real concave surface in a tilted frame, clear of the fixed optical housings.
void Yard::observatory() {
    deck(5,5);
    shaft(.271f,1.221f,2.242f,1.932f,c.dark);
    shaft(1.181f,1.341f,1.963f,2.011f,bone);
    shaft(1.302f,1.613f,1.872f,1.591f,ocean);
    shaft(1.593f,1.794f,1.377f,1.302f,ink);
    shaft(1.758f,1.862f,1.298f,1.316f,sky);
    shaft(1.837f,1.942f,1.352f,1.267f,alloy);
    gate(0,1.917f,1.317f,.902f);
    for(int i=0;i<4;++i) {
        const float a=pi*(.25f+.5f*i);
        loft(radial(a,1.942f,.274f),1.613f,1.688f,
             radial(a,2.014f,1.211f,-.154f),1.339f,1.458f,c.team,a);
        loft(radial(a,2.012f,1.159f,-.158f),1.504f,1.563f,
             radial(a,2.051f,1.341f,-.178f),1.387f,1.436f,bone,a);
        loft(radial(a,2.073f,1.303f,-.171f),1.235f,1.367f,
             radial(a,2.208f,1.684f,-.292f),.924f,1.124f,c.team,a);
        box(m,radial(a,2.202f,1.693f,-.274f),{.571f,.059f,.85f},navy,a);
        for(int j=0;j<3;++j)
            box(m,radial(a,2.198f,1.727f,-.504f+.231f*j),{.402f,.068f,.112f},sky,a);
        for(float s:pair)
            bar(m,radial(a,2.716f,.339f,.418f*s),radial(a,2.653f,1.167f,.299f*s-.133f),.173f,.145f,bone);
    }
    for(float s:pair) {
        for(int i=-1;i<=1;++i) {
            const float z=i*.353f;
            bar(m,{s*2.173f,.423f,z},{s*1.962f,1.106f,z},.236f,.151f,glass);
            box(m,{s*2.057f,.902f,z},{.087f,.132f,.184f},mint);
        }
    }
    louvres({0,.811f,-2.095f},1.974f,.858f,4);
}

void Yard::scanningHead() {
    shaft(1.911f,2.119f,1.136f,1.262f,c.dark);
    shaft(2.062f,2.317f,1.221f,.773f,bone);
    rod(m,{-.191f,2.343f,-.921f},{-.191f,2.343f,.921f},.307f,alloy,12);
    const V dir{.470588235f,.882352941f,0}, upper{-.882352941f,.470588235f,0};
    const V base{-.221f,2.727f,0};
    constexpr int segments=24;
    auto point=[&](int i,float r,float depth) {
        const float t=tau*float(i%segments)/segments;
        return base+dir*depth+upper*(r*std::cos(t))+V{0,0,r*std::sin(t)};
    };
    // The front and back share the lip but use different curvature.
    for(int i=0;i<segments;++i) {
        const int j=i+1;
        auto panel=[&](float r,float d,float next,float h,Color paint) {
            quad(m,point(i,r,d),point(i,next,h),point(j,next,h),point(j,r,d),paint);
        };
        // Concentric ceramic panels read as a bowl as it swings past edge-on.
        panel(0,0,.564f,.071f,marine);
        panel(.564f,.071f,1.191f,.223f,i%6?bone:silver);
        panel(1.191f,.223f,1.524f,.381f,i%6?sky:ocean);
        panel(1.524f,.381f,1.733f,.493f,bone);
        panel(1.733f,.493f,1.806f,.482f,sky);
        panel(1.806f,.482f,1.789f,.303f,marine);
        panel(1.789f,.303f,1.239f,-.021f,i%6?bone:sky);
        panel(1.239f,-.021f,.570f,-.286f,ocean);
        panel(.570f,-.286f,0,-.298f,alloy);
        if(i%8==4)
            rod(m,point(i,1.569f,.364f),base+dir*1.259f,.066f,alloy,7);
        if(i%6==0)
            rod(m,point(i,.614f,.056f),point(i,1.577f,.412f),.043f,marine,6);
    }
    rod(m,base-dir*.389f,base+dir*.224f,.282f,c.dark,10);
    rod(m,base+dir*.133f,base+dir*1.367f,.129f,graphite,8);
    cone(m,base+dir*1.083f,base+dir*1.466f,.221f,.264f,ocean,10);
    rod(m,base+dir*1.438f,base+dir*1.627f,.229f,gold,10);
    cone(m,base+dir*1.586f,base+dir*1.726f,.181f,.085f,ice,10);
    for(float s:pair) {
        bar(m,{-.217f,2.169f,.783f*s},{-.532f,2.856f,1.007f*s},.231f,.258f,c.team);
        rod(m,{-.201f,2.382f,.896f*s},{-.201f,2.382f,1.024f*s},.258f,bone,10);
    }
}

void Yard::prismLab() {
    deck(6,5);
    loft({0,.254f,0},5.391f,4.206f,{0,1.348f,-.118f},4.954f,3.823f,c.dark);
    loft({0,1.278f,-.082f},5.162f,4.081f,{0,1.483f,-.087f},5.286f,4.188f,bone);
    loft({0,1.418f,-.089f},5.013f,4.042f,{0,1.782f,-.206f},4.502f,3.701f,indigo);
    gate(0,1.876f,1.536f,1.049f);
    for(float s:pair) {
        loft({s*2.131f,.281f,.064f},1.291f,3.626f,
             {s*2.327f,1.369f,-.178f},.991f,3.235f,c.team);
        for(float t:pair) {
            const V centre{s*2.223f,0,t*1.017f};
            cone(m,centre+V{0,1.069f,0},centre+V{0,1.712f,0},.562f,.464f,c.dark,10);
            rod(m,centre+V{0,1.661f,0},centre+V{0,1.826f,0},.489f,bone,10);
            rod(m,centre+V{0,1.773f,0},centre+V{0,1.935f,0},.401f,plum,10);
            cone(m,centre+V{0,1.891f,0},centre+V{0,2.045f,0},.326f,.246f,lilac,10);
            bar(m,{s*1.346f,.351f,t*1.954f},{s*1.676f,1.371f,t*1.777f},.343f,.361f,bone);
            bar(m,{s*1.383f,.479f,t*2.131f},{s*1.639f,1.273f,t*1.961f},.198f,.151f,prism);
        }
        for(int i=0;i<4;++i) {
            const float z=-.988f+i*.589f;
            bar(m,{s*2.797f,.374f,z},{s*2.849f,1.284f,z-.254f},.208f,.136f,bone);
            box(m,{s*2.896f,.825f,z-.131f},{.079f,.278f,.131f},lilac);
        }
        vents({s*2.285f,1.422f,-.012f},.744f,.702f,4);
    }
    shaft(1.514f,1.906f,1.839f,1.752f,alloy);
    shaft(1.862f,2.012f,1.758f,1.791f,lilac);
    shaft(1.966f,2.168f,1.841f,1.647f,c.dark);
    louvres({0,.821f,-2.053f},2.139f,.936f,4);
}

// A faceted light crystal held in a rotating split magnetic cradle. The
// crooked rear edge of each vane reveals the core between adjacent clamps.
void Yard::prismHead() {
    shaft(2.132f,2.383f,1.483f,1.697f,carbon);
    shaft(2.332f,2.567f,1.647f,1.452f,plum);
    shaft(2.549f,2.651f,1.109f,.903f,bone);
    shaft(2.619f,3.023f,.721f,.451f,indigo,8);
    // Alternating facets keep the pointed crystal visible in plan. Matching
    // radial segments leave room for the three independent magnetic fingers.
    for(int i=0;i<8;++i) {
        const float a=i*pi*.25f,b=(i+1)*pi*.25f;
        const auto facet=[&](float y,float r,float top,float tip,Color col) {
            quad(m,radial(a,r,y),radial(b,r,y),radial(b,tip,top),radial(a,tip,top),col);
        };
        facet(2.983f,.423f,3.783f,1.042f,i%2?indigo:plum);
        facet(3.783f,1.042f,4.325f,1.003f,i%2?prism:plum);
        facet(4.325f,1.003f,5.062f,.378f,i%2?violet:prism);
        tri(m,radial(a,.378f,5.062f),radial(b,.378f,5.062f),{0,5.40f,0},i%2?ice:lilac);
        tri(m,{0,2.983f,0},radial(b,.423f,2.983f),radial(a,.423f,2.983f),indigo);
        if(i%2==0) {
            bar(m,radial(a,.44f,3.011f),radial(a,1.045f,3.791f),.057f,.071f,lilac);
            bar(m,radial(a,1.045f,3.779f),radial(a,1.013f,4.341f),.059f,.067f,lilac);
            bar(m,radial(a,1.013f,4.323f),radial(a,.377f,5.066f),.054f,.065f,lilac);
        }
    }
    for(int i=0;i<3;++i) {
        const float a=tau*i/3.f;
        loft(radial(a,1.224f,2.256f,-.236f),.942f,1.123f,
             radial(a,1.746f,3.551f,.278f),.529f,.751f,c.team,a);
        loft(radial(a,1.602f,3.064f,.053f),.681f,.848f,
             radial(a,1.328f,4.805f,.718f),.317f,.399f,bone,a);
        loft(radial(a,1.791f,3.278f,.214f),.527f,.668f,
             radial(a,1.501f,4.688f,.692f),.228f,.346f,plum,a);
        bar(m,radial(a,1.984f,3.449f,.364f),radial(a,1.594f,4.528f,.668f),.097f,.076f,gold);
        arc({0,3.218f,0},1.238f,1.408f,.122f,a-.374f,1.675f,silver,10);
        arc({0,3.298f,0},1.304f,1.446f,.127f,a-.278f,1.527f,lilac,10);
        arc({0,4.406f,0},1.199f,1.647f,.101f,a-.929f,.873f,indigo,6);
        arc({0,4.457f,0},1.212f,1.494f,.158f,a-.767f,.613f,violet,5);
    }
}


// Four power skids frame an open bore. Each side bank is independently
// stepped, with paired transfer conduits returning to the central bus.
void Yard::sunwell() {
    deck(7,7);
    shaft(.272f,1.154f,3.241f,2.924f,c.dark);
    shaft(1.117f,1.296f,2.966f,3.084f,bone);
    shaft(1.252f,1.571f,3.028f,2.781f,c.team);
    shaft(1.541f,1.932f,2.627f,2.406f,graphite);
    shaft(1.898f,2.023f,2.438f,2.504f,solar);
    shaft(1.994f,2.211f,2.521f,2.384f,carbon);
    for (int i=0;i<4;++i) {
        const float a=pi*(.25f+.5f*i);
        loft(radial(a,2.992f,.267f),1.796f,2.543f,
             radial(a,2.862f,1.022f,-.197f),1.864f,2.061f,carbon,a);
        loft(radial(a,2.896f,.985f,-.189f),1.932f,2.221f,
             radial(a,2.828f,1.168f,-.173f),1.886f,2.133f,bone,a);
        loft(radial(a,2.856f,1.102f,-.163f),1.744f,1.986f,
             radial(a,3.063f,1.687f,-.415f),1.451f,1.437f,c.team,a);
        for(float s:pair) {
            const V from=radial(a,3.848f,.378f,s*.581f);
            const V to=radial(a,3.671f,1.557f,s*.424f-.326f);
            bar(m,from,to,.171f,.161f,silver);
            const V bus=radial(a,3.358f,1.714f,.271f*s-.379f);
            const V end=radial(a,2.156f,1.892f,.262f*s-.106f);
            rod(m,bus,end,.14f,corona,8);
            rod(m,bus+(end-bus)*.343f,bus+(end-bus)*.501f,.147f,alloy,8);
        }
        const V hub=radial(a,3.297f,1.725f,-.381f);
        drum(hub.x,hub.z,1.613f,1.899f,.492f,graphite,12);
        drum(hub.x,hub.z,1.867f,1.966f,.436f,solar,12);
        drum(hub.x,hub.z,1.916f,2.033f,.326f,corona,12);
        drum(hub.x,hub.z,2.019f,2.071f,.203f,pale,10);
        // The portal occupies the forward bank.
        if (i!=2) for(int j=-2;j<=2;++j) {
            const float ang=a+pi*.25f+.086f*j;
            bar(m,radial(ang,3.201f,.371f),radial(ang,2.921f,1.129f),.161f,.147f,j%2?alloy:carbon);
            box(m,radial(ang,3.091f,.869f),{.152f,.159f,.118f},j==0?corona:solar,ang);
        }
        arc({0,1.512f,0},2.536f,2.761f,.121f,a+.528f,.512f,gold,6);
    }
    gate(0,2.883f,1.751f,.946f);
}

void Yard::sunHead() {
    shaft(2.171f,2.389f,2.264f,2.406f,graphite);
    shaft(2.332f,2.613f,2.391f,2.196f,bronze);
    shaft(2.588f,2.812f,1.779f,1.641f,ink);
    shaft(2.749f,2.921f,1.489f,1.415f,solar);
    shaft(2.862f,3.045f,1.315f,1.403f,bronze);
    shaft(3.021f,3.173f,1.397f,1.269f,corona);
    shaft(3.118f,3.188f,.996f,.963f,ink);
    shaft(3.171f,3.214f,.793f,.799f,solar);
    shaft(3.196f,3.247f,.647f,.621f,pale);
    shaft(3.232f,3.288f,.437f,.386f,bone);
    for(int i=0;i<8;++i) {
        const float a=pi*(.125f+.25f*i);
        arc({0,2.539f,0},1.709f,2.169f,.241f,a-.326f,.634f,graphite,5);
        arc({0,2.695f,0},1.769f,2.099f,.148f,a-.268f,.519f,i%2?corona:solar,4);
    }
    // The split vanes form an open, vertically directed focusing lens. Each
    // vane has an outer white shield and a separate inner pair of gold rails.
    for(float s:pair) {
        const float x=s*1.986f;
        loft({x,2.258f,0},1.182f,2.427f,{s*2.444f,3.851f,-.141f},1.397f,1.873f,graphite);
        loft({s*2.305f,3.209f,-.093f},1.505f,2.186f,{s*1.694f,5.866f,-.513f},.862f,1.174f,bone);
        loft({s*2.602f,3.427f,-.137f},1.083f,1.829f,{s*1.891f,5.964f,-.555f},.543f,.853f,solar);
        loft({s*1.836f,5.749f,-.507f},.949f,1.28f,{s*1.741f,6.150f,-.633f},.719f,1.018f,corona);
        for(float t:pair) {
            const V root{s*1.685f,2.979f,.588f*t};
            const V middle{s*1.817f,3.756f,-.097f+.428f*t};
            const V end{s*1.298f,5.934f,-.492f+.266f*t};
            bar(m,root,middle,.201f,.195f,bronze);
            bar(m,middle-V{0,.061f,0},end,.294f,.258f,corona);
            bar(m,middle-V{s*.096f,.034f,0},end-V{s*.086f,0,0},.102f,.126f,pale);
            foil({s*2.266f,3.356f,.616f*t},{s*2.499f,4.817f,-.286f+1.654f*t},
                 1.071f,.396f,.882f,.347f,c.team,bone);
            bar(m,{s*3.098f,3.628f,.423f*t-.157f},
                  {s*2.204f,5.783f,.208f*t-.546f},.202f,.166f,carbon);
            bar(m,{s*3.177f,3.753f,.421f*t-.168f},
                  {s*2.226f,5.689f,.207f*t-.529f},.105f,.117f,pale);
        }
        for(int i=0;i<4;++i) {
            const float y=3.962f+i*.428f;
            const float a=2.927f-.158f*i;
            bar(m,{s*a,y,-1.009f},{s*a,y,.642f-.168f*i},.176f,.121f,graphite);
        }
        // A partial halo leaves the firing aperture and both sides open.
        const float a=s>0?0:pi;
        arc({0,4.306f,0},1.612f,2.012f,.208f,a-1.244f,2.488f,bronze,12);
        arc({0,4.474f,0},1.648f,1.989f,.101f,a-1.221f,2.443f,solar,12);
        arc({0,4.517f,0},1.711f,1.921f,.117f,a-1.134f,2.268f,corona,12);
    }
}

void Yard::tempest() {
    deck(6,6);
    shaft(.261f,1.136f,2.623f,2.293f,c.dark,12);
    shaft(1.092f,1.369f,2.377f,2.186f,bone,12);
    shaft(1.307f,1.831f,2.217f,1.532f,navy,12);
    shaft(1.746f,2.202f,1.561f,1.224f,flux);
    shaft(2.141f,2.346f,1.292f,1.347f,plasma);
    shaft(2.302f,3.061f,1.329f,.791f,carbon);
    shaft(3.009f,3.391f,.846f,1.164f,c.team);
    shaft(3.312f,3.544f,1.166f,1.356f,bone);
    shaft(3.487f,3.744f,1.299f,1.324f,c.dark);
    for (int i=0;i<4;++i) {
        const float a=pi*(.25f+.5f*i);
        loft(radial(a,2.324f,.262f),1.896f,1.751f,
             radial(a,2.503f,1.116f,.119f),1.263f,1.456f,c.team,a);
        loft(radial(a,2.437f,1.074f,.116f),1.489f,1.557f,
             radial(a,2.249f,1.476f,.038f),1.302f,1.281f,bone,a);
        loft(radial(a,2.201f,1.408f,.041f),1.328f,1.169f,
             radial(a,1.384f,2.926f,.224f),.584f,.629f,c.team,a);
        bar(m,radial(a,2.774f,1.463f),radial(a,1.583f,2.949f,.216f),.363f,.244f,flux);
        bar(m,radial(a,2.852f,1.535f),radial(a,1.649f,2.998f,.226f),.201f,.144f,plasma);
        const V p=radial(a,2.901f,1.132f,.059f);
        drum(p.x,p.z,.934f,1.453f,.356f,carbon,10);
        drum(p.x,p.z,1.418f,1.577f,.319f,flux,10);
        drum(p.x,p.z,1.513f,1.634f,.251f,plasma,10);
        for(float s:pair)
            bar(m,radial(a,3.156f,.309f,s*.478f),radial(a,3.061f,1.129f,.097f+s*.408f),
                .171f,.182f,alloy);
        const float q=a+.7854f;
        for(int j=-1;j<=1;++j) {
            bar(m,radial(q,2.601f,.389f,j*.343f),radial(q,2.296f,1.157f,j*.256f),
                .223f,.184f,alloy);
            box(m,radial(q,2.493f,.828f,.291f*j),{.114f,.208f,.141f},j?mint:gold,q);
        }
    }
    for(int i=0;i<3;++i) {
        const float y=2.439f+i*.268f,r=1.281f-.155f*i;
        shaft(y,y+.124f,r,r-.033f,plasma);
    }
}

// Four swept inductors and a broken return ring leave the dark channels
// between the arms open. A cold core distinguishes the pulse from the sunwell.
void Yard::stormHead() {
    shaft(3.711f,3.945f,1.194f,1.216f,navy);
    shaft(3.911f,4.233f,1.199f,.852f,flux);
    shaft(4.202f,4.518f,.819f,.674f,bone);
    shaft(4.461f,5.301f,.694f,.584f,navy,12);
    shaft(5.216f,5.503f,.694f,.729f,flux,12);
    shaft(5.477f,5.695f,.712f,.531f,plasma,12);
    shaft(5.667f,6.f,.552f,.132f,ice,12);
    for(int i=0;i<4;++i) {
        const float a=pi*.5f*i;
        const V foot=radial(a,.563f,4.244f,-.217f);
        const V elbow=radial(a,1.827f,4.536f,-.496f);
        const V tip=radial(a,2.319f,5.513f,.997f);
        foil(foot,elbow,.884f,1.203f,.764f,.534f,c.team,bone,a+.5f*pi);
        foil(elbow,tip,1.314f,.403f,.634f,.297f,flux,bone,a);
        bar(m,radial(a,.789f,4.592f,-.218f),radial(a,1.806f,4.793f,-.477f),.371f,.178f,navy);
        bar(m,radial(a,.814f,4.654f,-.208f),radial(a,1.748f,4.881f,-.454f),.215f,.105f,plasma);
        bar(m,radial(a,1.812f,4.784f,-.518f),radial(a,2.342f,5.639f,.963f),.352f,.152f,plasma);
        bar(m,radial(a,1.838f,4.843f,-.448f),radial(a,2.334f,5.679f,.958f),.129f,.119f,ice);
        const V hub=radial(a,1.812f,4.801f,-.471f);
        drum(hub.x,hub.z,4.613f,4.976f,.309f,c.dark,10);
        drum(hub.x,hub.z,4.931f,5.056f,.239f,bone,10);
        drum(hub.x,hub.z,5.019f,5.117f,.178f,sky,10);
        arc({0,4.191f,0},1.96f,2.253f,.189f,a+.025f,.945f,navy,8);
        arc({0,4.327f,0},1.996f,2.217f,.105f,a+.036f,.867f,plasma,8);
        bar(m,radial(a,2.077f,4.242f,-.185f),radial(a,1.737f,4.568f,-.145f),.209f,.191f,alloy);
        bar(m,radial(a,.668f,4.323f),radial(a,.573f,5.237f),.172f,.147f,mint);
    }
}

} // namespace

Mesh wingBase(K k, int side, int pose) {
    if (!forge::building(k)) return {};
    Yard yard(side);
    if (pose==0) {
        yard.m.vertices.reserve(14400);
        switch(k) {
            case K::Base: yard.castle(); break;
            case K::Plant: yard.plant(); break;
            case K::Refinery: yard.refinery(); break;
            case K::Barracks: yard.barracks(); break;
            case K::Factory: yard.forgeHall(); break;
            case K::Turret: yard.watch(false); break;
            case K::Depot: yard.service(); break;
            case K::Shipyard: yard.pier(); break;
            case K::Airfield: yard.runway(); break;
            case K::Sam: yard.watch(true); break;
            case K::Academy: yard.observatory(); break;
            case K::Lab: yard.prismLab(); break;
            case K::Orbital: yard.sunwell(); break;
            case K::Pulse: yard.tempest(); break;
            default: return {};
        }
    } else if (pose==5) {
        yard.m.vertices.reserve(9600);
        switch(k) {
            case K::Turret: yard.guns(); break;
            case K::Sam: yard.missiles(); break;
            case K::Academy: yard.scanningHead(); break;
            case K::Lab: yard.prismHead(); break;
            case K::Orbital: yard.sunHead(); break;
            case K::Pulse: yard.stormHead(); break;
            default: return {};
        }
    }
    return std::move(yard.m);
}

} // namespace forge::art
