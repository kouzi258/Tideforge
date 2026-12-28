#include "coast.hpp"

#include <array>
#include <cmath>

namespace forge::art {
namespace {

constexpr std::array<float,2> signs{-1.f,1.f};
constexpr Color ink = 0x122535, iron = 0x354756, steel = 0x687f8d, zinc = 0xaac0c3;
constexpr Color cream = 0xefe9d5, sand = 0xd5c4a1, wood = 0x704839, oak = 0xba8050;
constexpr Color deep = 0x18495a, pane = 0x3c8e9a, sun = 0xffed9e;
constexpr Color suit = 0x253040, sole = 0x101d2b, jade = 0x4ef1ce, gold = 0xffbf47;

// Each quay has the same six-by-five footprint. Top of the paving is Y=.24.
void quay(Mesh& m, Color paving) {
    bevel(m,{0,.084f,0},{6,.168f,5},.32f,iron,.034f);
    bevel(m,{0,.188f,0},{5.94f,.104f,4.94f},.31f,paving,.031f);
    for (float s : signs) {
        for (float t : signs)
            box(m,{2.68f*s,.245f,1.97f*t},{.41f,.050f,.56f},zinc);
        box(m,{0,.108f,2.478f*s},{4.95f,.074f,.044f},steel);
    }
}

// A billowing swallowtail with an ivory hoist. The lower folds lean towards
// the viewer so the signal still has a broad coloured field from above.
void pennant(Mesh& m, Paint c, V base, float height) {
    const V cap{base.x,height,base.z};
    rod(m,base,cap,.050f,iron,7);
    rod(m,base,base+V{0,.196f,0},.122f,c.dark,8);
    cone(m,cap-V{0,.075f,0},cap+V{0,.056f,0},.102f,.046f,gold,7);
    constexpr std::array<V,5> folds{{{0,0,0},{.134f,.015f,-.045f},
        {.566f,.040f,-.198f},{1.041f,-.019f,-.144f},{1.502f,.014f,-.352f}}};
    auto fabric = [&](int i,float drop) {
        return cap+folds[i]+V{0,-.110f-.784f*drop,folds[i].x*.343f*drop};
    };
    for (int i=0;i<3;++i)
        quad(m,fabric(i,1),fabric(i+1,1),fabric(i+1,0),fabric(i,0),i==0 ? cream : c.team);
    auto mark = [&](float t,float h) {
        return fabric(1,h)*(1-t)+fabric(2,h)*t+V{0,.008f,.017f};
    };
    quad(m,mark(.50f,.884f),mark(.98f,.50f),mark(.50f,.116f),mark(.02f,.50f),cream);
    const V notch = fabric(3,.5f)+V{.185f,0,-.045f};
    tri(m,fabric(3,1),fabric(4,1),notch,c.team);
    tri(m,fabric(3,1),notch,fabric(3,0),c.team);
    tri(m,notch,fabric(4,0),fabric(3,0),c.team);
}

// Front/rear and side windows use the same recessed sill and overhanging lintel.
void window(Mesh& m,V o,float w,float h,Color frame,Color glazing,bool side=false,float face=1) {
    auto strip = [&](float x,float y,float z,float dx,float dy,float dz,Color col) {
        if (side) box(m,o+V{face*z,y,x},{dz,dy,dx},col);
        else box(m,o+V{x,y,face*z},{dx,dy,dz},col);
    };
    strip(0,0,.022f,w+.093f,h+.096f,.091f,frame);
    strip(0,0,.071f,w,h,.041f,glazing);
    strip(0,0,.098f,.048f,h,.029f,frame);
    strip(0,-h*.5f-.035f,.098f,w+.174f,.083f,.177f,cream);
    strip(0,h*.5f+.029f,.095f,w+.136f,.065f,.136f,frame);
}

// Short hip roof, with the ridge and the eaves running parallel to X.
// The same four slopes also cover the two dormers.
void tileRoof(Mesh& m,V o,float x,float z,float rise,float ridge,Color tile,Color cap,bool rows) {
    const V peak = o+V{0,rise,0};
    box(m,o-V{0,.070f,0},{2*x,.140f,2*z},wood);
    for (float s : signs) {
        const V a = o+V{-x*s,0,z*s}, b = o+V{x*s,0,z*s};
        const V h = peak+V{ridge*s,0,0}, l = peak-V{ridge*s,0,0};
        const V d = o+V{x*s,0,-z*s};
        quad(m,a,b,h,l,tile);
        tri(m,b,d,h,rows ? 0xb35236 : tile);
        if (rows) {
            for (float t : {.235f,.470f,.705f}) {
                const V lift{0,.011f,0};
                bar(m,a+(l-a)*t+lift,b+(h-b)*t+lift,.055f,.038f,0xb85432);
                bar(m,b+(h-b)*t+lift,d+(h-d)*t+lift,.055f,.038f,0x98432c);
            }
        }
        for (V v : {b,d})
            bar(m,v,h,rows ? .142f : .064f,rows ? .114f : .066f,cap);
    }
    box(m,peak,{2*ridge+.13f,rows ? .153f : .081f,rows ? .258f : .096f},cap);
}

void inn(Mesh& m, Paint c) {
    quay(m,sand);
    box(m,{0,1.33f,-.31f},{4.95f,2.18f,3.24f},cream);
    box(m,{0,.435f,-.31f},{5.03f,.387f,3.32f},0xbca27d);
    box(m,{0,2.185f,-.31f},{5.06f,.212f,3.36f},c.team);
    for (float s : signs) {
        for (float t : signs) {
            box(m,{2.408f*s,1.334f,-.31f+1.573f*t},{.202f,2.188f,.203f},wood);
            window(m,{2.475f*s,1.39f,-.31f+.776f*t},.769f,.85f,wood,pane,true,s);
        }
        window(m,{1.536f*s,1.318f,1.31f},.788f,.928f,wood,deep);
        window(m,{1.356f*s,1.344f,-1.93f},1.170f,.89f,wood,pane,false,-1);
        for (float t : signs)
            box(m,{1.536f*s+.577f*t,1.318f,1.387f},{.196f,.979f,.091f},c.team);
        box(m,{1.536f*s,.76f,1.453f},{1.045f,.221f,.292f},oak);
        bevel(m,{1.536f*s,.904f,1.489f},{.951f,.125f,.266f},.074f,0x558358,.041f);
    }
    // Recessed double door and a striped canvas canopy.
    box(m,{0,1.124f,1.355f},{1.275f,1.768f,.134f},wood);
    for (float s : signs) {
        box(m,{.269f*s,1.106f,1.449f},{.500f,1.621f,.088f},oak);
        box(m,{.269f*s,1.419f,1.506f},{.401f,.603f,.052f},deep);
        box(m,{.104f*s,.964f,1.527f},{.062f,.196f,.062f},sun);
        box(m,{.781f*s,1.062f,2.058f},{.108f,1.644f,.108f},wood);
        bar(m,{.781f*s,1.430f,2.047f},{.781f*s,2.006f,1.366f},.079f,.081f,wood);
    }
    box(m,{0,.297f,1.895f},{1.402f,.114f,.915f},cream);
    box(m,{0,.398f,1.725f},{1.296f,.106f,.582f},sand);
    for (int i=-3;i<=3;++i) {
        const float x = i*.271f;
        const Color stripe = i%2 ? c.team : cream;
        bar(m,{x,2.126f,1.34f},{x,1.847f,2.216f},.271f,.095f,stripe);
        box(m,{x,1.774f,2.213f},{.271f,.198f,.105f},stripe);
    }
    tileRoof(m,{0,2.493f,-.31f},2.771f,1.864f,1.016f,1.428f,0xd46c40,c.team,true);
    for (float s : signs) {
        const float x = 1.342f*s;
        box(m,{x,2.865f,1.007f},{.918f,.663f,.714f},cream);
        window(m,{x,2.935f,1.364f},.574f,.342f,wood,pane);
        tileRoof(m,{x,3.255f,.969f},.585f,.529f,.265f,.155f,c.team,c.dark,false);
    }
    box(m,{-1.96f,3.227f,-.971f},{.518f,1.305f,.492f},sand);
    box(m,{-1.96f,3.872f,-.971f},{.655f,.168f,.621f},wood);
    box(m,{-1.96f,3.957f,-.971f},{.371f,.026f,.341f},ink);
    pennant(m,c,{-.374f,3.534f,-.31f},4.528f);
}

void cargo(Mesh& m,V o) {
    box(m,o,{.717f,.610f,.659f},oak);
    for (float s : signs) {
        box(m,o+V{.249f*s,0,0},{.076f,.643f,.688f},wood);
        bar(m,o+V{-.231f,-.229f,.336f*s},o+V{.231f,.229f,.336f*s},.048f,.064f,sand);
    }
    box(m,o+V{0,.315f,0},{.414f,.030f,.077f},sand);
}

void warehouse(Mesh& m, Paint c) {
    quay(m,steel);
    box(m,{0,1.216f,-.363f},{5.142f,1.952f,3.397f},zinc);
    box(m,{0,.396f,-.363f},{5.235f,.309f,3.48f},iron);
    box(m,{0,2.046f,-.363f},{5.335f,.266f,3.515f},c.dark);
    for (float s : signs) {
        for (float z : {-1.911f,-.911f,.089f,1.089f})
            box(m,{s*2.593f,1.124f,z},{.143f,1.727f,.137f},iron);
        for (float z : {-1.411f,-.411f,.589f})
            window(m,{2.571f*s,1.546f,z},.682f,.335f,iron,deep,true,s);
        window(m,{1.947f*s,1.527f,1.336f},.760f,.396f,iron,pane);
        window(m,{1.362f*s,1.424f,-2.062f},1.833f,.539f,iron,pane,false,-1);
        box(m,{s*2.513f,1.118f,1.359f},{.195f,1.753f,.135f},c.team);
    }
    // A pair of sliding steel doors clears the centre of the loading apron.
    box(m,{0,1.120f,1.378f},{2.835f,1.753f,.122f},ink);
    for (float s : signs) {
        box(m,{.678f*s,1.083f,1.444f},{1.296f,1.611f,.092f},steel);
        for (float t : signs)
            bar(m,{.104f*s,1.082f-.717f*t,1.51f},{1.253f*s,1.082f+.717f*t,1.51f},
                .067f,.104f,zinc);
        box(m,{1.386f*s,1.131f,1.477f},{.136f,1.782f,.216f},iron);
        box(m,{1.386f*s,1.582f,1.599f},{.088f,.429f,.045f},sun);
        box(m,{.193f*s,1.083f,1.581f},{.128f,.315f,.083f},iron);
    }
    box(m,{0,2.012f,1.591f},{3.158f,.146f,.546f},c.team);
    box(m,{0,.264f,1.979f},{2.573f,.051f,.803f},iron);
    for (int i=-4;i<=4;++i)
        box(m,{.267f*i,.301f,2.224f},{.128f,.035f,.265f},gold,-.599f);
    cargo(m,{-2.011f,.562f,1.870f});
    cargo(m,{-2.087f,1.209f,1.846f});
    cargo(m,{2.008f,.562f,1.894f});

    // Segmented barrel vault with two bands of skylights between the ribs.
    constexpr float front = 1.556f, back = -2.253f;
    auto arc = [](int i,float z,float lift=0) {
        const float a = (i-4)*pi/8;
        return V{(2.746f+lift)*std::sin(a),2.148f+(1.067f+lift)*std::cos(a),z};
    };
    for (int i=0;i<8;++i) {
        const V a = arc(i,front), b = arc(i+1,front);
        const V d = arc(i,back), e = arc(i+1,back);
        quad(m,a,b,e,d,i==0 || i==7 ? c.team : 0x688996);
        tri(m,{0,2.148f,front},b,a,cream);
        tri(m,{0,2.148f,back},d,e,cream);
        if (i==2 || i==5) {
            quad(m,arc(i,1.29f,.028f),arc(i+1,1.29f,.028f),
                arc(i+1,-1.97f,.028f),arc(i,-1.97f,.028f),deep);
            for (int n=0;n<4;++n) {
                const float z = 1.193f-.799f*n;
                quad(m,arc(i,z,.042f),arc(i+1,z,.042f),
                    arc(i+1,z-.650f,.042f),arc(i,z-.650f,.042f),pane);
            }
        }
        for (float z : {front,back,-.366f})
            bar(m,arc(i,z,.038f),arc(i+1,z,.038f),.135f,.131f,z==-.366f ? zinc : c.team);
    }
    for (int i : {1,2,3,5,6,7})
        bar(m,arc(i,front,.058f),arc(i,back,.058f),.076f,.087f,zinc);
    window(m,{0,2.576f,front},2.144f,.402f,iron,deep);
    box(m,{0,2.577f,1.681f},{.177f,.382f,.059f},c.light);
    bevel(m,{0,3.235f,-.356f},{.735f,.286f,3.577f},.083f,c.dark,.044f);
    bevel(m,{0,3.400f,-.356f},{.917f,.137f,3.687f},.101f,c.team,.038f);
    for (float s : signs)
        for (int i=-2;i<=2;++i)
            box(m,{s*.371f,3.294f,-.356f+i*.674f},{.045f,.086f,.529f},ink);
    pennant(m,c,{0,3.43f,-.614f},4.416f);
}

void lookout(Mesh& m, Paint c) {
    quay(m,0x989c8f);
    // Low coastguard office. The broad terrace remains open around the tower.
    bevel(m,{1.306f,1.021f,-.442f},{2.410f,1.562f,2.992f},.163f,cream);
    bevel(m,{1.306f,.432f,-.442f},{2.539f,.381f,3.097f},.189f,steel,.037f);
    bevel(m,{1.306f,1.786f,-.442f},{2.684f,.201f,3.262f},.220f,c.team,.058f);
    bevel(m,{1.306f,1.919f,-.442f},{2.461f,.085f,3.084f},.177f,sand,.017f);
    window(m,{1.971f,1.141f,1.054f},.551f,.588f,iron,pane);
    window(m,{2.512f,1.141f,-.443f},1.859f,.579f,iron,pane,true);
    window(m,{1.305f,1.157f,-1.939f},1.512f,.646f,iron,pane,false,-1);
    box(m,{1.026f,1.036f,1.111f},{.924f,1.292f,.113f},iron);
    box(m,{1.026f,1.041f,1.177f},{.756f,1.177f,.057f},c.dark);
    box(m,{1.026f,1.343f,1.213f},{.637f,.365f,.036f},pane);
    box(m,{1.274f,.919f,1.238f},{.091f,.058f,.079f},sun);
    for (int i=0;i<3;++i)
        box(m,{1.026f,.284f+.113f*i,1.853f-.254f*i},{1.173f,.123f,.279f},zinc);
    box(m,{1.348f,2.019f,-1.232f},{1.293f,.193f,.821f},iron);
    for (int i=-2;i<=2;++i)
        box(m,{1.348f+.236f*i,2.131f,-1.232f},{.117f,.069f,.714f},zinc);
    // A split railing leaves a gap in front of the steps.
    for (float s : signs) {
        const float end = 1.026f+.699f*s;
        for (float x : {end,2.661f*s})
            box(m,{x,.509f,2.046f},{.091f,.541f,.091f},iron);
        bar(m,{end,.783f,2.046f},{2.661f*s,.783f,2.046f},.081f,.089f,cream);
    }
    box(m,{-1.079f,.509f,2.046f},{.091f,.541f,.091f},iron);
    // Ring buoy on the front rail.
    auto ring = [](int i) {
        const float a = i*pi/6;
        return V{-1.079f+.302f*std::cos(a),.687f+.302f*std::sin(a),2.121f};
    };
    for (int i=0;i<12;++i) bar(m,ring(i),ring(i+1),.151f,.139f,i%3 ? 0xe45d33 : cream);

    const V centre{-1.118f,0,-.340f};
    auto axis = [centre](float y) {return centre+V{0,y,0};};
    auto rim = [centre](int i,float y,float r) {
        const float a = (i+.5f)*pi/6;
        return centre+V{r*std::cos(a),y,r*std::sin(a)};
    };
    cone(m,axis(.237f),axis(.622f),1.469f,1.351f,iron,12);
    cone(m,axis(.608f),axis(2.436f),1.334f,1.027f,cream,12);
    cone(m,axis(1.187f),axis(1.801f),1.274f,1.169f,c.team,12);
    cone(m,axis(2.104f),axis(2.466f),1.096f,1.523f,steel,12);
    rod(m,axis(2.446f),axis(2.582f),1.591f,iron,12);
    rod(m,axis(2.556f),axis(2.641f),1.599f,cream,12);
    rod(m,axis(2.625f),axis(2.846f),1.179f,c.dark,12);
    for (int i=0;i<12;++i) {
        const V a = rim(i,2.829f,1.125f), b = rim(i,3.496f,1.250f);
        quad(m,a,b,rim(i+1,3.496f,1.250f),rim(i+1,2.829f,1.125f),i%3 ? deep : pane);
        bar(m,a,b,.104f,.096f,cream);
        bar(m,rim(i,2.632f,1.493f),rim(i,2.956f,1.493f),.052f,.052f,iron);
        bar(m,rim(i,2.956f,1.493f),rim(i+1,2.956f,1.493f),.059f,.052f,zinc);
        if (i%2==0)
            bar(m,rim(i,.973f,1.302f),rim(i,2.310f,1.112f),.109f,.112f,sand);
    }
    rod(m,axis(3.456f),axis(3.588f),1.406f,ink,12);
    cone(m,axis(3.573f),axis(3.972f),1.465f,.419f,c.team,12);
    for (int i=0;i<12;i+=2)
        bar(m,rim(i,3.588f,1.449f),rim(i,3.977f,.411f),.096f,.058f,c.light);
    rod(m,axis(3.957f),axis(4.076f),.447f,cream,10);
    rod(m,axis(4.061f),axis(4.367f),.281f,sun,10);
    cone(m,axis(4.351f),axis(4.507f),.366f,.144f,iron,10);
    pennant(m,c,{.944f,1.929f,.119f},4.089f);
}

// The spine runs along X, head to the right. Armour, helmet and boots all
// roll about that axis. Limbs have separate contacts on the paving.
struct Fallen {
    Paint c;
    bool wing,hero,rolled;
    bool heavy() const { return hero && !wing; }
    float breadth() const { return heavy() ? .362f : .278f; }
    float roll() const { return rolled ? (heavy() ? .917f : 1.084f) : -.063f; }
    float waistHeight() const { return rolled ? (heavy() ? .290f : .270f) : .174f; }
    V chest() const {
        const float y = rolled ? (heavy() ? .523f : .398f) : (heavy() ? .304f : .254f);
        return {0,y,0};
    }
};

V rolled(V p,float angle) {
    const float a = std::cos(angle), b = std::sin(angle);
    return {p.x,a*p.y-b*p.z,b*p.y+a*p.z};
}

void place(Mesh& m,std::size_t first,V centre,float angle) {
    for (std::size_t i=first;i<m.vertices.size();++i) {
        auto& v = m.vertices[i];
        v.p = centre+rolled(v.p,angle);
        v.n = rolled(v.n,angle);
    }
}

// Folded ceramic vanes have a raised spine and a narrow pale cutting edge.
void vane(Mesh& m,V a,V b,float w,Color finish,Color edge) {
    const V d = b-a;
    const V span = V{-d.z,0,d.x}*(w/std::sqrt(d.x*d.x+d.z*d.z));
    const V o = a+d*.337f, l = o+span, r = o-span;
    const V crest = o+V{0,.49f*w,0}, back = o-V{0,.37f*w,0};
    tri(m,a,l,crest,finish); tri(m,l,b,crest,edge);
    tri(m,a,crest,r,finish); tri(m,crest,b,r,finish);
    tri(m,a,back,l,suit); tri(m,l,back,b,finish);
    tri(m,a,r,back,suit); tri(m,back,r,b,finish);
}

void fallenHelmet(Mesh& m,const Fallen& f) {
    const Paint c = f.c;
    const std::size_t first = m.vertices.size();
    bevel(m,{-.046f,0,0},{.331f,.382f,.415f},.078f,suit,.051f);
    bevel(m,{.090f,-.019f,0},{.241f,.444f,.451f},.086f,c.team,.069f);
    bevel(m,{.052f,.069f,0},{.064f,.385f,.471f},.028f,f.wing ? cream : c.dark,.011f);
    bevel(m,{-.052f,.202f,0},{.148f,.081f,.399f},.040f,sole,.015f);
    box(m,{-.147f,.206f,0},{.092f,.077f,.206f},iron);
    if (!f.wing)
        box(m,{-.054f,.245f,0},{.057f,.020f,.331f},0x437387);
    for (float s : signs) {
        rod(m,{-.032f,-.004f,s*.187f},{-.032f,-.004f,s*.241f},.077f,c.dark,7);
        rod(m,{-.032f,-.004f,s*.234f},{-.032f,-.004f,s*.251f},.046f,f.hero ? gold : steel,7);
        if (f.wing) {
            bar(m,{-.074f,.247f,0},{-.019f,.243f,s*.171f},.036f,.029f,0x348d85);
            vane(m,{-.109f,.171f,s*.131f},{.139f,.081f,s*.258f},.045f,cream,c.team);
            if (f.hero)
                vane(m,{.027f,.214f,s*.038f},{.265f,.083f,s*.148f},.064f,c.team,gold);
        } else if (f.hero) {
            bar(m,{.062f,.275f,s*.145f},{.018f,.276f,0},.025f,.029f,gold);
            box(m,{.129f,.206f,s*.079f},{.130f,.032f,.042f},cream);
        }
    }
    place(m,first,{.650f,f.rolled ? .289f : .282f,f.rolled ? .051f : -.013f},
        f.rolled ? 1.269f : -.197f);
}

V shoulder(const Fallen& f,float s) {
    return {.286f,0,s*f.breadth()};
}

void fallenArmour(Mesh& m,const Fallen& f) {
    const bool heavy = f.heavy();
    const Paint c = f.c;
    const float w = heavy ? .596f : .453f;
    const std::size_t first = m.vertices.size();
    // A compressed equipment pack under the chest and a high gorget.
    bevel(m,{.177f,heavy ? -.182f : -.155f,0},{.377f,heavy ? .212f : .173f,w*.820f},.037f,iron);
    bevel(m,{.127f,0,0},{.502f,heavy ? .397f : .298f,w},.061f,c.dark,.037f);
    bevel(m,{.207f,.068f,0},{.315f,heavy ? .349f : .284f,w+.019f},.069f,c.team,.047f);
    bevel(m,{.356f,.022f,0},{.105f,.356f,w*.784f},.048f,suit);
    const float front = heavy ? .247f : .212f;
    for (float s : signs) {
        const V joint = shoulder(f,s);
        bevel(m,joint,heavy ? V{.325f,.377f,.284f} : V{.228f,.246f,.203f},
            heavy ? .070f : .044f,c.team,.039f);
        box(m,joint+V{.044f,heavy ? .189f : .123f,0},
            {.047f,.025f,heavy ? .182f : .132f},heavy ? gold : cream);
        if (f.wing) {
            vane(m,joint+V{-.071f,.083f,0},joint+V{.132f,.126f,s*.063f},.081f,c.team,cream);
            bar(m,{.294f,front,.169f*s},{.133f,front,0},.041f,.030f,cream);
        } else if (heavy) {
            rod(m,joint+V{0,0,.103f*s},joint+V{0,0,.148f*s},.118f,suit,8);
            rod(m,joint+V{0,0,.146f*s},joint+V{0,0,.157f*s},.077f,gold,8);
            bar(m,{.291f,front,.232f*s},{.181f,front,0},.054f,.044f,cream);
        }
    }
    if (!f.hero && !f.wing)
        box(m,{.253f,front,0},{.051f,.025f,.324f},cream);
    box(m,{.149f,front+.010f,0},{.046f,.026f,.108f},f.wing ? jade : gold);
    place(m,first,f.chest(),f.roll());

    const V waist{-.121f,f.waistHeight(),0};
    const float hipWidth = heavy ? .480f : .453f;
    const auto belt = m.vertices.size();
    bevel(m,{0,0,0},{.204f,.299f,hipWidth*.866f},.045f,suit,.022f);
    bevel(m,{.065f,.009f,0},{.091f,.332f,hipWidth*.953f},.034f,iron);
    box(m,{.064f,.184f,0},{.062f,.023f,.106f},f.hero ? gold : zinc);
    place(m,belt,waist,f.rolled ? .942f : -.052f);
    bar(m,waist,f.chest()+V{.148f,0,0},.252f,.207f,suit);
    bar(m,f.chest()+V{.315f,0,0},{.512f,.256f,.011f},.199f,.214f,suit);
}

void fallenArm(Mesh& m,const Fallen& f,float s) {
    const V socket = f.chest()+rolled(shoulder(f,s),f.roll());
    const bool lower = s>0;
    const V bent = f.chest()+rolled({.092f,.240f,-.228f},f.roll());
    const V elbow = f.rolled ? (lower ? V{.319f,.105f,.405f} : bent)
                             : (lower ? V{.091f,.114f,.433f} : V{.180f,.109f,-.514f});
    const V hand = f.rolled ? (lower ? V{.553f,.092f,.487f} : V{-.069f,bent.y-.210f,.312f})
                            : (lower ? V{-.146f,.092f,.354f} : V{.347f,.094f,-.698f});
    const V d = hand-elbow;
    const float w = f.heavy() ? .183f : .142f;
    bar(m,socket,elbow,w,w,suit);
    box(m,elbow,{w,w,w},sole,.32f*s);
    bar(m,elbow,hand,w*.807f,w*.793f,steel);
    bar(m,elbow+d*.152f,elbow+d*.758f,w+.013f,w*.948f,f.c.team);
    if (f.hero) bar(m,elbow+d*.591f,elbow+d*.731f,w+.023f,w+.005f,f.wing ? cream : gold);
    bevel(m,hand,{.153f,.144f,.132f},.034f,sole,.025f,.425f*s);
}

void fallenLeg(Mesh& m,const Fallen& f,float s) {
    const bool lower = s>0;
    const float spread = f.heavy() ? .157f : .116f;
    const V hip = V{-.133f,f.waistHeight(),0}+rolled({0,0,spread*s},f.rolled ? .942f : 0);
    const V knee = f.rolled ? (lower ? V{-.454f,.116f,.082f} : V{-.293f,.258f,.239f})
                            : (lower ? V{-.416f,.180f,.219f} : V{-.463f,.111f,-.193f});
    const V ankle = f.rolled ? (lower ? V{-.741f,.102f,-.064f} : V{-.588f,.106f,.323f})
                             : (lower ? V{-.662f,.146f,.373f} : V{-.743f,.146f,-.159f});
    const float w = f.heavy() ? .207f : .175f;
    const V shin = knee-ankle;
    bar(m,hip,knee,w,.189f,suit);
    bar(m,ankle,knee,w*.816f,.142f,iron);
    bar(m,ankle+shin*.126f,ankle+shin*.780f,w,.158f,f.c.team);
    if (f.wing || f.hero)
        bar(m,ankle+shin*.214f,ankle+shin*.349f,w+.018f,.178f,cream);
    bevel(m,knee,{.191f,.192f,w+.014f},.042f,f.c.dark,.033f,.156f*s);
    const std::size_t first = m.vertices.size();
    box(m,{-.072f,.049f,0},{.054f,.325f,.189f},sole);
    bevel(m,{.010f,.042f,0},{.136f,.303f,.185f},.032f,iron,.027f);
    box(m,{.007f,.153f,0},{.143f,.102f,.190f},f.wing ? f.c.team : f.c.dark);
    place(m,first,ankle,f.rolled ? pi/2 : .499f*s);
}

void foldedWings(Mesh& m,const Fallen& f) {
    // Both pairs splay across the ground when supine. On one side the
    // upper pair overlaps the lower one behind the shoulder sockets.
    for (float s : signs) {
        const float z = f.rolled ? -1 : s;
        const bool upper = f.rolled && s<0;
        const V base{.188f,upper ? .168f : .097f,.246f*z};
        const V tip = upper ? V{.747f,.058f,-.811f} : V{.819f,.042f,.542f*z};
        const V tail = upper ? V{-.089f,.044f,-.824f} : V{-.301f,.046f,.498f*z};
        bar(m,{.181f,.155f,.071f*z},base,.115f,.096f,iron);
        vane(m,base,tip,.148f,f.c.team,cream);
        vane(m,base,tip+V{-.164f,.011f,.120f*z},.084f,cream,jade);
        vane(m,base,tail,.114f,f.c.dark,jade);
        rod(m,base-V{0,.057f,0},base+V{0,.049f,0},.091f,gold,7);
    }
}

void droppedWeapon(Mesh& m,const Fallen& f) {
    Mesh gun;
    const Paint c = f.c;
    if (f.heavy()) {
        // The two parallel rails stay on a common cradle.
        box(gun,{-.221f,.086f,0},{.354f,.172f,.567f},iron);
        for (float s : signs) {
            const float z = s*.182f;
            bevel(gun,{-.173f,.125f,z},{.541f,.246f,.239f},.041f,c.dark,.029f);
            box(gun,{-.153f,.240f,z},{.367f,.064f,.203f},c.team);
            box(gun,{-.127f,.273f,z},{.169f,.027f,.072f},gold);
            rod(gun,{.068f,.121f,z},{.609f,.121f,z},.083f,steel,8);
            box(gun,{.301f,.199f,z},{.465f,.043f,.078f},zinc);
            rod(gun,{.455f,.121f,z},{.514f,.121f,z},.108f,gold,8);
            rod(gun,{.526f,.121f,z},{.630f,.121f,z},.121f,iron,8);
            rod(gun,{.625f,.121f,z},{.636f,.121f,z},.079f,sole,8);
        }
    } else {
        bar(gun,{-.418f,.063f,.053f},{-.163f,.067f,0},.116f,.089f,suit);
        bar(gun,{-.155f,.062f,.024f},{-.193f,.062f,.186f},.072f,.092f,sole);
        bar(gun,{-.029f,.062f,.044f},{.027f,.062f,.231f},.087f,.102f,iron);
        bevel(gun,{-.053f,.069f,0},{.417f,.138f,.174f},.031f,sole,.019f);
        box(gun,{.030f,.139f,0},{.282f,.046f,.117f},c.dark);
        box(gun,{.062f,.163f,0},{.045f,.024f,.119f},f.wing ? jade : cream);
        box(gun,{-.066f,.064f,-.107f},{.089f,.074f,.112f},steel);
        rod(gun,{-.144f,.072f,-.147f},{.076f,.072f,-.147f},.049f,iron,6);
        rod(gun,{.106f,.067f,0},{.447f,.067f,0},.044f,steel,6);
        rod(gun,{.403f,.067f,0},{.495f,.067f,0},.058f,sole,6);
        if (f.wing) {
            for (float s : signs)
                vane(gun,{.072f,.088f,s*.043f},{f.hero ? .571f : .426f,.081f,s*.057f},
                    .044f,cream,c.team);
            rod(gun,{.184f,.071f,0},{.351f,.071f,0},.051f,0x31847e,6);
        } else rod(gun,{.349f,.067f,0},{.392f,.067f,0},.054f,gold,6);
    }
    const float z = f.rolled ? (f.wing && f.hero ? -1.024f : -.728f) : (f.hero ? .933f : .748f);
    append(m,gun,{f.rolled ? -.181f : -.034f,0,z},f.rolled ? -.218f : .265f);
}

} // namespace

Mesh civilianHouse(int variant,int side) {
    Mesh m;
    m.vertices.reserve(6800);
    const Paint c = side<0 ? Paint{0xf59a1e,0xffd451,0x99502a,0xffdb6a,0x7feafa} : paint(side);
    if (variant==1) warehouse(m,c);
    else if (variant==2) lookout(m,c);
    else inn(m,c);
    return m;
}

Mesh fallenSoldier(bool wing,int side,bool hero,int variant) {
    Mesh m;
    m.vertices.reserve(hero ? 5760 : 4680);
    const Fallen f{paint(side),wing,hero,variant==1};
    if (wing && hero) foldedWings(m,f);
    fallenArmour(m,f);
    fallenHelmet(m,f);
    for (float s : signs) {
        fallenArm(m,f,s);
        fallenLeg(m,f,s);
    }
    droppedWeapon(m,f);
    if (hero)
        for (auto& vertex : m.vertices) vertex.p = vertex.p*1.236f;
    return m;
}

Mesh parkingPad(int side,bool occupied) {
    Mesh m;
    m.vertices.reserve(840);
    const Paint c = paint(side);
    const Color lamp = occupied ? 0xffb32e : 0x4ffbce;
    bevel(m,{0,.015f,0},{2.05f,.030f,1.25f},.153f,c.dark);
    bevel(m,{0,.037f,0},{1.986f,.023f,1.186f},.132f,0x263946);
    // The outer lamps remain visible when an aircraft covers the stop bars.
    for (float s : signs) {
        box(m,{0,.053f,s*.516f},{.877f,.018f,.092f},c.team);
        for (float t : signs) {
            box(m,{.679f*t,.055f,s*.486f},{.388f,.023f,.071f},cream);
            box(m,{.901f*t,.056f,s*.387f},{.069f,.024f,.241f},cream);
            box(m,{.672f*t,.065f,s*.373f},{.295f,.030f,.105f},lamp);
        }
        if (occupied)
            box(m,{.119f*s,.058f,0},{.115f,.023f,.668f},lamp);
        else for (float x : {-.294f,.164f})
            bar(m,{x,.058f,.287f*s},{x+.268f,.058f,0},.092f,.022f,lamp);
    }
    return m;
}

} // namespace forge::art
