#include "wing.hpp"

#include <array>
#include <cmath>

namespace forge::art {
namespace {

constexpr Color ceramic = 0xe9e5d6, frame = 0x253040, dark = 0x0b1b2b;
constexpr Color slate = 0x466075, silver = 0x99b5c0, trim = 0xffbf39;
constexpr Color cyan = 0x4ef1ce, green = 0x0cb58d, ice = 0xc4fffa;
constexpr std::array<float,2> sides{-1.f,1.f};

struct Pose {
    K kind;
    bool low;
    float gait;
    V hip, chest;
    V at(float x, float y, float z = 0) const { return chest + V{x,y,z}; }
    bool heavy() const { return kind == K::Warden; }
    bool shoulder() const { return kind == K::Skyguard || kind == K::Rocket; }
};

Pose stance(K k, int step, bool low) {
    const float stride = low ? 0.f : float(bound(step, -1, 1));
    const float walk = std::abs(stride);
    const float lean = k == K::Warden ? .074f : k == K::Skyguard ? .068f : .070f;
    return {k, low, stride, {low ? -.080f : -.029f, low ? .443f : .738f-.039f*walk, 0},
            {low ? lean : .034f*walk, low ? (k == K::Warden ? -.308f : -.300f) : -.039f*walk, -.016f*stride}};
}

// An asymmetric double wedge. The two ridges are biased towards the root,
// giving the swept fins a long trailing face even at a high camera angle.
void blade(Mesh& m, V a, V b, V span, V crown, Color root, Color fin, Color edge) {
    const V axis = b-a;
    const V base = a + axis*.287f;
    const V u = base - span, v = base + span;
    const V peak = base + crown, back = base - crown*.54f;
    auto face = [&](V x, V y, V z, Color paint) {
        const V r = y-x, s = z-x, t = x-base;
        const V n{r.y*s.z-r.z*s.y, r.z*s.x-r.x*s.z, r.x*s.y-r.y*s.x};
        if (n.x*t.x + n.y*t.y + n.z*t.z > 0.f) tri(m,x,y,z,paint);
        else tri(m,x,z,y,paint);
    };
    face(a,u,peak,root); face(a,peak,v,root);
    face(u,b,peak,fin); face(peak,b,v,edge);
    face(u,a,back,frame); face(a,v,back,frame);
    face(b,u,back,fin); face(v,b,back,fin);
}

struct Section { float y, front, aft, radius; };

// Octagonal shoulder and brow lines taper into a pointed central keel.
void cuirass(Mesh& m, V o, Section a, Section b, Color sidesColor, Color front, Color lip) {
    auto ring = [o](Section f) {
        const auto [y,x,back,r] = f;
        const float dx = x-back;
        return std::array<V,8>{o+V{x,y,.265f*r},o+V{x,y,-.265f*r},
            o+V{x-.242f*dx,y,-r},o+V{back+.257f*dx,y,-r},o+V{back,y,-.485f*r},
            o+V{back,y,.485f*r},o+V{back+.257f*dx,y,r},o+V{x-.242f*dx,y,r}};
    };
    const auto lower = ring(a), upper = ring(b);
    for (int i = 0; i < 8; ++i) {
        const int j = (i+1)%8;
        const Color color = (i == 0 || i == 1 || i == 7) ? front : sidesColor;
        quad(m,lower[i],lower[j],upper[j],upper[i],color);
    }
    for (int i = 1; i < 7; ++i) {
        tri(m,lower[0],lower[i+1],lower[i],sidesColor);
        tri(m,upper[0],upper[i],upper[i+1],lip);
    }
}

void legs(Mesh& m, const Pose& p, Paint c) {
    const bool large = p.heavy();
    const float width = large ? .211f : .171f;
    bevel(m,p.hip,{.312f,.194f,.391f},.059f,frame,.031f);
    for (float s : sides) {
        const bool down = p.low && s > 0.f;
        const float phase = -s*p.gait, lift = std::max(0.f,-phase)*.064f;
        const float x = p.low ? (down ? -.314f : .362f)
                      : phase ? phase*.252f-.049f : -.018f-.100f*s;
        const float z = s*(p.low ? .189f : .148f)*(large ? 1.19f : 1.f);
        const V hip = p.hip + V{0,.011f,s*.128f};
        const V knee = p.low ? (down ? V{.060f,.112f,z} : V{.316f,.448f,z})
                             : V{.067f+x*.47f+lift,.421f+lift*.6f,z};
        const V ankle{x,.145f+lift,z};
        if (down) {
            bar(m,{x-.066f,.046f,z},{x-.181f,.264f,z},width+.018f,.063f,dark);
            bar(m,{x,.048f,z},{x-.123f,.246f,z},width-.008f,.151f,slate);
            box(m,{x,.043f,z},{.143f,.086f,width+.011f},frame);
        } else {
            bevel(m,{x+.034f,.033f+lift,z},{.356f,.066f,width+.021f},.050f,dark);
            bevel(m,{x+.034f,.105f+lift,z},{.328f,.116f,width+.014f},.043f,c.dark,.032f);
            bevel(m,{x+.153f,.113f+lift,z},{.147f,.114f,width+.018f},.039f,c.team,.021f);
            box(m,{x+.226f,.123f+lift,z},{.015f,.031f,.105f},ceramic);
        }
        const V outer{0,0,s*width*.430f};
        const V d = knee-hip, h = knee-ankle;
        bar(m,hip,knee,width,.191f,frame);
        bar(m,hip+d*.127f+outer,hip+d*.736f+outer,.054f,.148f,c.dark);
        bar(m,hip+d*.274f+outer*1.223f,hip+d*.483f+outer*1.223f,.041f,.165f,c.team);
        bar(m,ankle,knee,width*.819f,.134f,slate);
        const V guard = down ? V{0,-.045f,0} : V{.046f,0,0};
        bar(m,ankle+h*.127f+guard,ankle+h*.84f+guard,width,.125f,c.team);
        bar(m,ankle+h*.259f+guard,ankle+h*.381f+guard,width+.006f,.134f,ceramic);
        rod(m,knee-outer*1.18f,knee+outer*1.18f,.089f,dark,7);
        bevel(m,knee+V{.069f,0,0},{.098f,.153f,.166f},.037f,c.dark,.022f);
        blade(m,knee+V{.091f,.105f,0},knee+V{.088f,-.101f,0},
              {0,0,.101f},{.081f,0,0},ceramic,c.team,ceramic);
    }
}

void shell(Mesh& m, const Pose& p, Paint c) {
    const float w = p.heavy() ? .285f : .231f;
    bar(m,p.hip,p.at(-.011f,1.159f),.332f,.305f,frame);
    bevel(m,p.hip+V{0,.069f,0},{.355f,.106f,.431f},.057f,c.dark);
    box(m,p.hip+V{.184f,.082f,0},{.045f,.051f,.111f},trim);
    cuirass(m,p.chest,{.879f,.162f,-.164f,w*.8f},{1.196f,.229f,-.223f,w},c.dark,c.team,c.team);
    cuirass(m,p.chest,{1.184f,.232f,-.221f,w},{1.263f,.155f,-.145f,w*.782f},c.team,c.team,ceramic);
    rod(m,p.at(0,1.224f),p.at(0,1.377f),.154f,frame,8);
    for (float s : sides) {
        bevel(m,p.hip+V{-.025f,.039f,.215f*s},{.173f,.148f,.091f},.025f,c.dark,.016f);
        box(m,p.hip+V{-.015f,.058f,.260f*s},{.114f,.038f,.016f},silver);
        bar(m,p.at(.153f,1.209f,s*w*.855f),p.at(.236f,1.125f),.064f,.056f,ceramic);
        bar(m,p.at(.199f,1.082f,.115f*s),p.at(.210f,1.045f),.026f,.032f,cyan);
        const V end = p.at(p.low ? -.356f : -.307f, .609f, .254f*s);
        blade(m,p.at(-.013f,.976f,.151f*s),end,{.106f,0,.036f*s},
              {0,0,.068f*s},c.team,c.team,ceramic);
    }
}

void helmet(Mesh& m, const Pose& p, Paint c) {
    const bool care = p.kind == K::Medic, repair = p.kind == K::Engineer;
    const bool optics = p.kind == K::Marksman;
    const V o = p.chest + V{0,p.heavy() ? .078f : 0.f,p.shoulder() ? -.072f : 0.f};
    const bool breacher = p.kind == K::Sapper, tube = p.kind == K::Mortar;
    const bool missile = p.kind == K::Rocket;
    const Color crown = care || tube ? ceramic : repair ? trim : optics ? c.dark : c.team;
    const Color stripe = repair || breacher ? trim : care ? green : tube ? c.dark : ceramic;
    cuirass(m,o,{1.292f,.159f,-.147f,.120f},{1.490f,.267f,-.211f,.213f},frame,dark,dark);
    cuirass(m,o,{1.478f,.261f,-.205f,.210f},{1.583f,.296f,-.242f,.226f},dark,dark,dark);
    cuirass(m,o,{1.564f,.315f,-.253f,.244f},{1.624f,.275f,-.241f,.244f},stripe,stripe,stripe);
    cuirass(m,o,{1.616f,.277f,-.243f,.239f},{1.726f,.113f,-.124f,.144f},crown,crown,crown);
    for (float s : sides) {
        bar(m,o+V{.285f,1.493f,.011f*s},o+V{.191f,1.536f,.183f*s},
            .044f,.048f,missile || tube ? trim : cyan);
        blade(m,o+V{.182f,1.489f,s*.185f},o+V{.241f,1.295f,s*.076f},
              {.055f,0,-.053f*s},{.048f,0,.048f*s},c.dark,ceramic,silver);
        blade(m,o+V{.073f,1.458f,.187f*s},o+V{-.356f,1.613f,.258f*s},
              {0,.099f,0},{0,0,.082f*s},c.team,c.team,ceramic);
        rod(m,o+V{-.038f,1.505f,.189f*s},o+V{-.038f,1.505f,.258f*s},.073f,c.dark,7);
        rod(m,o+V{-.038f,1.505f,.247f*s},o+V{-.038f,1.505f,.272f*s},.046f,trim,7);
    }
    if (care) {
        box(m,o+V{0,1.724f,0},{.203f,.019f,.067f},green);
        box(m,o+V{0,1.726f,0},{.067f,.021f,.223f},green);
    } else if (optics) {
        for (float s : sides)
            blade(m,o+V{.159f,1.640f,.064f*s},o+V{-.380f,1.692f,.225f*s},
                  {0,0,.081f*s},{0,.089f,0},c.team,c.team,c.dark);
        rod(m,o+V{.228f,1.501f,.088f},o+V{.313f,1.501f,.088f},.072f,frame,8);
        rod(m,o+V{.302f,1.501f,.088f},o+V{.325f,1.501f,.088f},.055f,trim,8);
    } else if (repair) {
        bevel(m,o+V{.032f,1.731f,0},{.327f,.045f,.091f},.021f,ceramic);
        if (p.low) {
            bevel(m,o+V{.293f,1.451f,0},{.083f,.249f,.380f},.038f,frame,.027f);
            box(m,o+V{.334f,1.504f,0},{.012f,.071f,.288f},trim);
        }
    } else if (breacher) {
        for (int i=-1; i<=1; ++i)
            box(m,o+V{.058f*i,1.727f,0},{.031f,.022f,.199f},trim,.304f);
        bevel(m,o+V{.221f,1.392f,0},{.124f,.122f,.190f},.041f,slate);
        box(m,o+V{.281f,1.396f,0},{.018f,.036f,.123f},trim);
    } else if (p.heavy() || p.shoulder() || tube) {
        const Color color = p.heavy() ? cyan : tube ? c.team : ceramic;
        for (float s : sides)
            bar(m,o+V{.085f,1.726f,.063f*s},o+V{-.114f,1.726f,.088f*s},.037f,.018f,color);
        bevel(m,o+V{.193f,1.383f,0},{.154f,.131f,.162f},.042f,c.dark,.024f);
        for (int i=-1; i<=1; ++i)
            box(m,o+V{.269f,1.373f,.036f*i},{.018f,.055f,.014f},color);
    } else {
        blade(m,o+V{.174f,1.676f,0},o+V{-.226f,1.744f,0},{0,0,.074f},
              {0,.042f,0},trim,stripe,stripe);
    }
}

void arms(Mesh& m, const Pose& p, Paint c, V trigger, V support) {
    const bool large = p.heavy();
    const bool nearMine = p.low && p.kind == K::Sapper;
    for (float s : sides) {
        const bool rear = s > 0;
        const V shoulder = p.at(.005f,large ? 1.207f : 1.167f,s*(large ? .333f : .269f));
        const V hand = rear ? trigger : support;
        const V elbow = nearMine && !rear ? V{.414f,.503f,-.316f}
            : rear ? p.at(.051f,p.shoulder() ? .949f : .877f,large ? .393f : .335f)
                   : p.at(.270f,p.shoulder() ? 1.008f : .887f,-.181f);
        const V d = hand-elbow;
        bar(m,shoulder,elbow,.137f,.144f,frame);
        bevel(m,shoulder,{.264f,.193f,.206f},.042f,c.dark,.026f);
        bevel(m,shoulder+V{-.017f,.028f,s*.025f},{.281f,.165f,.217f},.063f,c.team,.041f);
        box(m,shoulder+V{-.012f,.014f,s*.133f},{.116f,.032f,.018f},p.heavy()?cyan:ceramic);
        const float span = large ? .184f : .148f;
        blade(m,shoulder+V{.171f,.025f,0},shoulder+V{-.267f,.132f,.090f*s},
              {0,0,s*span},{0,.109f,0},c.team,c.team,ceramic);
        rod(m,elbow-V{0,0,.067f},elbow+V{0,0,.067f},.073f,dark,7);
        bar(m,elbow,hand,.138f,.126f,slate);
        bar(m,elbow+d*.217f,elbow+d*.756f,.154f,.151f,c.team);
        bar(m,elbow+d*.665f,elbow+d*.788f,.163f,.159f,ceramic);
        bevel(m,hand,{.143f,.142f,.138f},.029f,frame,.023f);
    }
}

void disc(Mesh& m, Paint c) {
    const auto y = [](float h) { return V{0,h,0}; };
    cone(m,y(0),y(.075f),.269f,.317f,frame,9);
    cone(m,y(.066f),y(.140f),.304f,.216f,c.team,9);
    rod(m,y(.135f),y(.166f),.167f,dark,9);
    cone(m,y(.157f),y(.195f),.145f,.109f,cyan,9);
    rod(m,y(.183f),y(.217f),.061f,trim,6);
    for (int i = 0; i < 3; ++i) {
        const float a = 2.f*pi*i/3.f;
        const V r{std::cos(a),0,-std::sin(a)}, t{-r.z,0,r.x};
        blade(m,r*.126f+y(.132f),r*.394f+t*.125f+y(.063f),t*.142f,y(.074f),c.team,ceramic,c.team);
        bar(m,r*.180f-t*.053f+y(.157f),r*.314f+t*.039f+y(.125f),.062f,.054f,trim);
    }
}

void rearKit(Mesh& m, const Pose& p, Paint c) {
    const bool rifle = p.kind == K::Rifle, medic = p.kind == K::Medic;
    const bool engineer = p.kind == K::Engineer, sniper = p.kind == K::Marksman;
    const bool sapper = p.kind == K::Sapper, sky = p.kind == K::Skyguard;
    bevel(m,p.at(-.240f,1.106f),{.184f,.411f,.354f},.052f,c.dark,.028f);
    if (sapper) {
        Mesh mine;
        disc(mine,c);
        for (const auto& v : mine.vertices) {
            const auto turn = [](V a) { return V{-a.y,a.x,a.z}; };
            m.vertices.push_back({p.at(-.313f,1.119f)+turn(v.p)*.687f,turn(v.n),v.color});
        }
        if (p.low) append(m,mine,{.773f,0,-.239f},0,{.663f,.663f,.663f});
        return;
    }
    if (engineer) {
        bevel(m,p.at(-.347f,1.119f),{.213f,.493f,.462f},.059f,trim,.040f);
        for (float y : {1.001f,1.135f,1.269f}) {
            box(m,p.at(-.451f,y),{.026f,.059f,.304f},frame);
            box(m,p.at(-.464f,y,-.061f),{.021f,.034f,.118f},cyan);
        }
    } else if (medic) {
        bevel(m,p.at(-.352f,1.085f),{.211f,.418f,.390f},.057f,ceramic,.042f);
        box(m,p.at(-.456f,1.099f),{.023f,.261f,.085f},green);
        box(m,p.at(-.457f,1.099f),{.026f,.087f,.255f},green);
    } else {
        bar(m,p.at(-.333f,.988f),p.at(-.333f,1.266f),.132f,.138f,c.team);
        box(m,p.at(-.399f,1.126f),{.024f,.191f,.058f},cyan);
    }
    for (float s : sides) {
        if (sniper) {
            // Splayed pieces of the split camouflage mantle clear both heels.
            const auto tip = p.at(-.524f,.439f+.032f*s,.329f*s);
            blade(m,p.at(-.208f,1.285f,.151f*s),tip,{.022f,0,.184f*s},
                  {-.127f,0,0},c.dark,c.team,frame);
            bar(m,p.at(-.265f,1.208f,.230f*s),tip,.042f,.034f,ceramic);
        } else if (p.heavy()) {
            const V foot = p.at(-.279f,1.008f,.231f*s);
            const V crest = p.at(-.410f,1.838f,.429f*s);
            blade(m,foot,crest,{.163f,0,0},{0,0,.100f*s},ceramic,c.team,cyan);
            bar(m,foot,crest,.114f,.134f,c.dark);
            for (int j = 0; j < 3; ++j) {
                const float t = .51f + .135f*j;
                bar(m,foot+(crest-foot)*t,foot+(crest-foot)*(t+.058f),.171f,.174f,cyan);
            }
            rod(m,crest-V{0,.081f,0},crest+V{0,.062f,0},.065f,ice,7);
        } else if (medic || engineer) {
            const V a = p.at(-.334f,.929f,.174f*s), b = p.at(-.379f,1.422f,.285f*s);
            bar(m,a,b,.117f,.112f,medic ? green : slate);
            bar(m,a+(b-a)*.53f,a+(b-a)*.814f,.124f,.123f,medic ? cyan : trim);
            blade(m,a,b+V{-.112f,.041f,.032f*s},{.094f,0,0},
                  {0,0,.124f*s},c.team,medic ? ceramic : trim,ceramic);
        } else if (rifle || sky) {
            const V end = sky ? p.at(-.458f,1.723f,.310f*s) : p.at(-.512f,1.367f,.379f*s);
            blade(m,p.at(-.215f,1.024f,.123f*s),end,{.123f,0,0},
                  {0,0,.110f*s},c.team,c.team,ceramic);
            if (sky) bar(m,p.at(-.272f,1.217f,s*.204f),end,.052f,.051f,trim);
        } else {
            // Reserve rocket or high-angle ordnance in a swept carrier.
            const V a = p.at(-.314f,.889f,s*.154f), b = p.at(-.433f,1.338f,s*.182f);
            rod(m,a,b,.079f,c.team,7);
            rod(m,a+(b-a)*.616f,a+(b-a)*.797f,.086f,ceramic,7);
            cone(m,b-V{0,.018f,0},b+V{-.028f,.118f,0},.078f,.026f,trim,7);
        }
    }
}

// The front rings run across the bore rather than perpendicular to world X.
// This also places the angled launchers' seats behind their raised lips.
void aperture(Mesh& m, V tip, V axis, float r, Color lip, Color seat) {
    const V side{0,0,1};
    const V up{-axis.y,axis.x,0};
    auto pt = [&](int i, float scale, float depth) {
        const float a = float(i%8)*pi*.25f;
        return tip-axis*(r*depth)+(up*std::cos(a)+side*std::sin(a))*(scale*r);
    };
    for (int i = 0; i < 8; ++i) {
        const int j = i+1;
        quad(m,pt(i,1,.837f),pt(j,1,.837f),pt(j,1,0),pt(i,1,0),frame);
        tri(m,tip-axis*(r*.837f),pt(j,1,.837f),pt(i,1,.837f),frame);
        quad(m,pt(i,1,0),pt(j,1,0),pt(j,.741f,0),pt(i,.741f,0),lip);
        quad(m,pt(i,.741f,0),pt(j,.741f,0),pt(j,.666f,.438f),pt(i,.666f,.438f),dark);
        tri(m,tip-axis*(r*.441f),pt(i,.666f,.438f),pt(j,.666f,.438f),seat);
    }
}

void legsOut(Mesh& m, V joint, V pad, float spread, Paint c) {
    for (float s : sides) {
        const V root = joint+V{0,0,s*.042f}, foot = pad+V{0,0,s*spread};
        const V mid = root+(foot-root)*.583f;
        rod(m,root,mid,.029f,frame,6);
        rod(m,mid+(root-mid)*.075f,foot,.019f,silver,6);
        rod(m,mid+(root-mid)*.116f,mid+(foot-mid)*.031f,.034f,c.team,6);
        box(m,foot,{.115f,foot.y*2.f,.081f},dark);
    }
}

void smallArms(Mesh& m, const Pose& p, Paint c) {
    const bool longGun = p.kind == K::Marksman, shortGun = p.kind == K::Sapper;
    const bool placing = shortGun && p.low;
    const V muzzle = longGun ? p.at(1.483f,1.170f,.145f)
        : !shortGun ? p.at(.940f,1.150f,.140f) : placing ? V{.894f,.565f,.364f}
        : p.at(.792f,1.114f,.156f);
    const V axis = placing ? V{.960f,-.280f,0} : V{1,0,0};
    const float length = longGun ? 1.483f : shortGun ? .792f : .940f;
    auto at = [&](float x,float y=0.f) {
        return muzzle + axis*(x-length) + V{-axis.y*y,axis.x*y,0};
    };
    const V grip = at(.237f,-.117f);
    const V steady = placing ? V{.739f,.188f,-.238f} : at(longGun ? .567f : .443f,-.085f)-V{0,0,.042f};
    arms(m,p,c,grip,steady);
    bar(m,grip-V{0,.044f,0},at(.276f),.078f,.077f,frame);
    bar(m,at(.069f,.021f),at(.286f),.097f,.129f,c.dark);
    bar(m,at(.223f),at(.566f),.140f,.152f,frame);
    bar(m,at(.381f),at(.576f),.154f,.121f,c.team);
    bar(m,at(.434f),at(.482f),.161f,.131f,cyan);
    bar(m,at(.411f,.081f),at(.518f,.114f),.065f,.061f,ceramic);
    if (shortGun) {
        rod(m,at(.537f),at(.750f),.051f,slate,8);
        rod(m,at(.596f),at(.686f),.072f,trim,8);
        box(m,at(.329f,-.094f),{.136f,.118f,.169f},c.dark);
        aperture(m,muzzle,axis,.072f,ceramic,dark);
        return;
    }
    bar(m,at(.275f,.049f),at(.414f,.112f),.101f,.070f,ceramic);
    bar(m,at(.367f,-.027f),at(.295f,-.246f),.088f,.089f,c.dark);
    if (longGun) {
        rod(m,at(.316f,.151f),at(.752f,.151f),.057f,dark,8);
        cone(m,at(.559f,.151f),at(.711f,.151f),.058f,.093f,ceramic,8);
        rod(m,at(.701f,.151f),at(.757f,.151f),.091f,c.dark,8);
        rod(m,at(.744f,.151f),at(.769f,.151f),.069f,trim,8);
        rod(m,at(.563f),at(1.437f),.038f,slate,8);
        for (float s : sides) {
            const V off{0,0,s*.053f};
            bar(m,at(.560f)+off,at(1.180f)+off,.035f,.095f,ceramic);
            bar(m,at(.624f)+off*1.321f,at(.984f)+off*1.321f,.019f,.034f,cyan);
        }
        rod(m,at(1.122f),at(1.346f),.078f,c.dark,8);
        rod(m,at(1.337f),at(1.430f),.083f,c.team,8);
        aperture(m,muzzle,axis,.081f,ceramic,dark);
        if (p.low) legsOut(m,at(.793f,-.037f),{.977f,.031f,.145f},.228f,c);
    } else {
        rod(m,at(.529f),at(.897f),.041f,slate,7);
        for (float s : sides)
            blade(m,at(.528f),at(.860f,.034f)+V{0,0,.053f*s},
                  {0,.075f,0},{0,0,.111f*s},c.dark,ceramic,c.team);
        rod(m,at(.755f),at(.847f),.065f,cyan,8);
        rod(m,at(.844f),at(.912f),.064f,c.dark,8);
        aperture(m,muzzle,axis,.067f,ceramic,dark);
    }
}

void tools(Mesh& m, const Pose& p, Paint c) {
    const bool repair = p.kind == K::Engineer;
    const V tip = p.low ? V{.980f,.730f,.130f} : p.at(.830f,1.090f,.130f);
    const Color accent = repair ? trim : green;
    const V grip = tip - V{.528f,.096f,0};
    const V other = tip - V{.291f,.105f,.069f};
    arms(m,p,c,grip,other);
    bar(m,grip-V{0,.038f,0},tip-V{.473f,0,0},.071f,.099f,frame);
    bar(m,other,tip-V{.231f,0,0},.071f,.072f,frame);
    auto at = [tip](float x) { return tip-V{x,0,0}; };
    bevel(m,at(.410f),{.350f,.173f,.177f},.039f,ceramic,.024f);
    for (float x : {.327f,.447f})
        box(m,at(x),{.049f,.179f,.187f},accent);
    bevel(m,at(.349f)+V{0,.107f,0},{.103f,.071f,.124f},.023f,frame,.012f);
    box(m,at(.349f)+V{0,.142f,0},{.076f,.016f,.088f},cyan);
    rod(m,at(.270f),at(.104f),.076f,frame,8);
    cone(m,at(.166f),at(.049f),.091f,repair ? .029f : .057f,accent,8);
    rod(m,at(.071f),tip,repair ? .028f : .051f,p.low ? ice : cyan,8);
    for (float s : sides) {
        const float z = repair ? .066f : p.low ? .176f : .131f;
        const V end = at(.032f)+V{0,0,s*z};
        blade(m,at(.312f),end,{0,.116f,0},{0,0,.137f*s},c.team,accent,ceramic);
        bar(m,at(.189f)+V{0,0,.095f*s},end,.052f,.048f,repair ? trim : cyan);
    }
}

void shoulderTube(Mesh& m, const Pose& p, Paint c) {
    const bool sky = p.kind == K::Skyguard;
    const V axis = sky ? V{.8f,.6f,0} : V{1,0,0};
    const V up{-axis.y,axis.x,0};
    const V muzzle = sky ? p.at(.8294f,1.9666f,.369f) : p.at(.920f,1.4f,.307f);
    auto at = [&](float x,float y=0.f,float z=0.f) { return muzzle-axis*x+up*y+V{0,0,z}; };
    const V trigger = p.at(.248f,sky ? 1.230f : 1.127f,sky ? .356f : .292f);
    const V other = p.at(.483f,sky ? 1.249f : 1.169f,.165f);
    arms(m,p,c,trigger,other);
    bar(m,trigger-V{0,.049f,0},at(.731f,-.045f),.097f,.093f,frame);
    bar(m,other-V{0,.043f,0},at(.432f,-.032f,-.058f),.089f,.095f,slate);
    const float end = sky ? 1.332f : 1.493f;
    rod(m,at(end),at(.396f),.124f,c.dark,8);
    rod(m,at(1.157f),at(.727f),.136f,c.team,8);
    rod(m,at(.815f),at(.763f),.147f,ceramic,8);
    cone(m,at(end+.037f),at(end-.120f),.158f,.128f,slate,8);
    rod(m,at(end+.025f),at(end+.051f),.096f,dark,8);
    rod(m,at(end-.045f),at(end-.088f),.153f,trim,8);
    bar(m,at(1.133f,.012f,.128f),at(.860f,.012f,.128f),.045f,.093f,c.dark);
    bar(m,at(1.106f,.011f,.151f),at(.918f,.011f,.151f),.025f,.041f,cyan);
    bar(m,at(.586f,.008f,-.043f),at(.560f,.032f,-.159f),.080f,.103f,frame);
    rod(m,at(.686f,.021f,-.162f),at(.405f,.021f,-.162f),.064f,slate,8);
    rod(m,at(.409f,.021f,-.162f),at(.383f,.021f,-.162f),.050f,cyan,8);
    if (sky) {
        for (float s : sides) {
            const float offset = .099f*s;
            rod(m,at(.667f,offset),at(.061f,offset),.098f,ceramic,8);
            rod(m,at(.382f,offset),at(.225f,offset),.106f,c.team,8);
            aperture(m,at(0,offset),axis,.103f,slate,trim);
            const V peak = at(.617f,.143f*s,.165f);
            blade(m,at(.430f),peak,up*.079f,{0,0,.121f},trim,c.team,c.dark);
        }
        if (p.low) legsOut(m,at(.593f,-.149f),{.706f,.033f,.369f},.192f,c);
    } else {
        cone(m,at(.589f),at(.108f),.133f,.155f,ceramic,9);
        rod(m,at(.309f),at(.235f),.155f,c.team,9);
        bar(m,at(.591f,0,.141f),at(.329f,0,.141f),.050f,.103f,frame);
        for (int i=0;i<3;++i) {
            const float x = .387f + .067f*i;
            bar(m,at(x,.035f,.163f),at(x+.038f,-.035f,.163f),.028f,.027f,trim);
        }
        for (float s : sides)
            blade(m,at(.373f),at(.063f,.143f*s),{0,0,.123f},{0,.134f*s,0},c.team,c.dark,cyan);
        aperture(m,muzzle,axis,.168f,slate,dark);
        if (p.low) legsOut(m,at(.324f,-.087f),{.801f,.034f,.307f},.241f,c);
    }
}

void lobber(Mesh& m, const Pose& p, Paint c) {
    const V tip = p.low ? V{.884f,1.240f,.323f} : p.at(.732f,1.662f,.338f);
    const V axis{5.f/13.f,12.f/13.f,0};
    auto at = [&](float x) { return tip-axis*x; };
    const V handle = at(.601f)+V{-.057f,.023f,.145f};
    const V steady = at(.445f)+V{-.043f,.011f,-.214f};
    arms(m,p,c,handle,steady);
    bar(m,handle,at(.564f),.092f,.081f,frame);
    bar(m,steady,at(.439f),.082f,.089f,slate);
    rod(m,at(1.231f),at(.087f),.114f,slate,9);
    rod(m,at(1.080f),at(.769f),.139f,c.team,9);
    rod(m,at(.542f),at(.183f),.132f,ceramic,9);
    rod(m,at(.469f),at(.289f),.141f,c.dark,9);
    rod(m,at(.286f),at(.236f),.143f,trim,9);
    aperture(m,tip,axis,.164f,ceramic,dark);
    for (float s : sides)
        blade(m,at(.511f),at(.099f)+V{0,0,.159f*s},{.090f,-.038f,0},
              {0,0,.132f*s},c.dark,c.team,ceramic);
    if (p.low) {
        bevel(m,{.421f,.059f,.323f},{.422f,.118f,.311f},.089f,c.dark,.034f);
        legsOut(m,at(.600f),{.980f,.038f,.323f},.293f,c);
    } else {
        const V base = at(1.078f)+V{0,0,.135f};
        rod(m,base-V{0,0,.088f},base+V{0,0,.042f},.171f,frame,7);
        rod(m,base+V{0,0,.024f},base+V{0,0,.061f},.128f,c.team,7);
        for (float s : sides)
            bar(m,at(.569f),at(1.202f)+V{.119f,0,.100f*s},.059f,.052f,trim);
    }
}

void discharge(Mesh& m, const Pose& p, Paint c) {
    const V tip = p.at(1.120f,p.low ? 1.246f : 1.182f,.183f);
    auto at = [tip](float x) { return tip - V{x,0,0}; };
    arms(m,p,c,at(.809f)-V{0,.120f,0},at(.552f)-V{0,.109f,.074f});
    bevel(m,at(.699f),{.526f,.218f,.224f},.046f,c.dark,.035f);
    bevel(m,at(.610f),{.212f,.243f,.239f},.041f,c.team,.035f);
    bar(m,at(.869f)-V{0,.165f,0},at(.751f),.084f,.119f,dark);
    rod(m,at(.474f),at(.106f),.079f,cyan,8);
    for (int i = 0; i < 3; ++i) {
        const float x = .421f-i*.107f;
        rod(m,at(x),at(x-.052f),.122f,i == 1 ? c.team : ceramic,8);
    }
    cone(m,at(.157f),tip,.103f,.039f,p.low ? ice : cyan,8);
    for (float s : sides) {
        const V end = at(.022f)+V{.0f,.022f,s*.120f};
        blade(m,at(.372f),end,{0,.097f,0},{0,0,s*.162f},frame,c.team,ceramic);
        bar(m,at(.226f)+V{0,0,.122f*s},end,.049f,.041f,cyan);
        if (p.low) rod(m,end,at(.037f),.020f,ice,6);
    }
}
} // namespace

Mesh wingMine(int side) {
    Mesh m;
    m.vertices.reserve(1032);
    disc(m,paint(side));
    return m;
}

Mesh wingInfantry(K k, int side, int stride, bool kneel) {
    if (!infantry(k) || k == K::Hero) return {};
    Mesh m;
    m.vertices.reserve(9000);
    const Pose p = stance(k,stride,kneel);
    const Paint c = paint(side);
    legs(m,p,c);
    shell(m,p,c);
    rearKit(m,p,c);
    helmet(m,p,c);
    switch (k) {
        case K::Rifle: case K::Marksman: case K::Sapper: smallArms(m,p,c); break;
        case K::Medic: case K::Engineer: tools(m,p,c); break;
        case K::Rocket: case K::Skyguard: shoulderTube(m,p,c); break;
        case K::Mortar: lobber(m,p,c); break;
        case K::Warden: discharge(m,p,c); break;
        default: break;
    }
    return m;
}

} // namespace forge::art
