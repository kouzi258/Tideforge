#include "mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace forge::art {
namespace {

constexpr Color rubber = 0x13242f, carbon = 0x263949, plate = 0x465e71;
constexpr Color steel = 0x899fae, silver = 0xc4d3cf, pearl = 0xfff7df;
constexpr Color deep = 0x0d5d65, teal = 0x13b697, mint = 0x66ffcf, glow = 0xd4fffd;
constexpr Color ochre = 0xb76522, gold = 0xffae23, sun = 0xffdb57, copper = 0xef7d2c;
constexpr Color shade = 0x071724;
constexpr std::array<float, 2> sides{-1.f, 1.f};

struct Pose {
    bool low;
    float stride;
    V hip, chest;
    V at(float x, float y, float z) const { return chest + V{x, y, z}; }

    // Both tools work along +X. Offset the input sockets with the hands.
    V tip() const { return low ? at(.910f, 1.030f, .130f) : at(.830f, 1.090f, .130f); }
};

Pose stance(int stride, bool kneel) {
    const float phase = kneel ? 0.f : float(std::clamp(stride, -1, 1));
    const float walk = std::abs(phase);
    return {kneel, phase,
        {kneel ? -.089f : -.026f, kneel ? .438f : .738f - .039f*walk, 0},
        {kneel ? .070f : .034f*walk, kneel ? -.300f : -.039f*walk, -.016f*phase}};
}

void lowerBody(Mesh& m, const Pose& p, Paint c, Color accent) {
    bevel(m, p.hip, {.338f, .210f, .414f}, .058f, carbon, .024f);
    for (float s : sides) {
        const bool down = p.low && s > 0;
        const float step = -s*p.stride;
        const float lift = std::max(0.f, -step)*.062f;
        const float z = s*(p.low ? .184f : .147f);
        const float x = p.low ? (down ? -.320f : .354f)
                      : step ? .242f*step - .045f : -.022f - .089f*s;
        const V hip = p.hip + V{0, .007f, .130f*s};
        const V knee = p.low ? (down ? V{.068f, .112f, z} : V{.306f, .459f, z})
                             : V{x*.474f + .052f + lift, .429f + .51f*lift, z};
        const V ankle{x, .146f + lift, z};
        if (down) {
            // The trailing foot rests on the toe, with the knee pad at ground level.
            bar(m, {x - .055f, .035f, z}, {x - .146f, .263f, z}, .193f, .068f, rubber);
            bar(m, {x - .011f, .061f, z}, {x - .091f, .254f, z}, .175f, .131f, plate);
            box(m, {x, .051f, z}, {.130f, .102f, .188f}, rubber);
        } else {
            bevel(m, {x + .052f, .032f + lift, z}, {.346f, .064f, .198f}, .043f, rubber);
            bevel(m, {x + .049f, .110f + lift, z}, {.313f, .128f, .186f}, .039f, plate, .025f);
            box(m, {x + .165f, .112f + lift, z}, {.091f, .106f, .191f}, c.dark);
        }

        const V thigh = knee - hip, shin = knee - ankle;
        const V outer{0, 0, .085f*s};
        const V guard = down ? V{0, -.052f, 0} : V{.053f, 0, 0};
        bar(m, hip, knee, .183f, .203f, carbon);
        bar(m, hip + thigh*.21f + outer, hip + thigh*.73f + outer, .053f, .177f, c.dark);
        bar(m, ankle, knee, .158f, .159f, plate);
        bar(m, ankle + shin*.107f + guard, ankle + shin*.774f + guard, .169f, .112f, c.team);
        bar(m, ankle + shin*.249f + guard, ankle + shin*.344f + guard, .177f, .119f, silver);
        rod(m, knee - V{0,0,.096f}, knee + V{0,0,.096f}, .097f, rubber, 8);
        bevel(m, knee + V{.067f,0,0}, {.131f, .186f, .172f}, .028f, c.dark, .020f);
        box(m, knee + V{.131f,.009f,0}, {.019f, .046f, .122f}, accent);
    }
}

void uniform(Mesh& m, const Pose& p, Paint c, Color accent) {
    const V belt = p.hip + V{0,.095f,0};
    bar(m, p.hip, p.at(-.019f,1.124f,0), .363f,.303f,rubber);
    bevel(m, belt, {.367f,.121f,.432f}, .039f,plate);
    box(m, belt + V{.184f,.003f,0}, {.045f,.079f,.111f},silver);
    bevel(m, p.at(-.014f,1.046f,0), {.367f,.388f,.458f}, .068f,c.dark,.038f);
    bevel(m, p.at(.039f,1.100f,0), {.346f,.310f,.492f}, .060f,c.team,.041f);
    bevel(m, p.at(-.001f,1.254f,0), {.338f,.130f,.356f}, .066f,rubber,.026f);
    for (float s : sides) {
        bar(m, p.at(.205f,1.216f,.158f*s), p.at(.218f,.986f,.099f*s),
            .056f,.052f,carbon);
        box(m, p.at(.233f,1.140f,.139f*s), {.022f,.040f,.072f},accent);
        bevel(m, belt + V{-.027f,-.038f,.234f*s}, {.169f,.150f,.096f}, .018f,c.dark);
        box(m, belt + V{-.025f,-.007f,.282f*s}, {.149f,.041f,.019f},steel);
    }
}

void arms(Mesh& m, const Pose& p, Paint c, bool welder) {
    const Color trim = welder ? gold : pearl;
    for (float s : sides) {
        const bool left = s < 0.f;
        const V shoulder = p.at(.004f,1.168f,.275f*s);
        const V elbow = left ? p.at(.258f,p.low ? .879f : .897f,-.206f)
                             : p.at(p.low ? .139f : .056f,.887f,.314f);
        const V hand = p.tip() + (left ? V{-.306f,-.091f,-.069f} : V{-.522f,-.114f,.022f});
        const V forearm = hand - elbow;
        bar(m, shoulder, elbow, .155f,.146f,carbon);
        bevel(m, shoulder, {.291f,.228f,.244f}, .055f,c.team,.037f);
        bevel(m, shoulder + V{-.016f,.085f,.018f*s}, {.296f,.091f,.250f},
            .045f,c.team,.023f);
        box(m, shoulder + V{-.038f,.130f,.019f*s}, {.087f,.019f,.178f},trim);
        box(m, shoulder + V{0,-.004f,.121f*s}, {.208f,.053f,.019f},trim);
        rod(m, elbow - V{0,0,.074f}, elbow + V{0,0,.074f}, .081f,rubber,7);
        bar(m, elbow, hand, .119f,.131f,plate);
        bar(m, elbow + forearm*.253f, elbow + forearm*.768f, .152f,.152f,c.team);
        bar(m, elbow + forearm*.606f, elbow + forearm*.728f, .161f,.162f,trim);
        bevel(m, hand, {.147f,.139f,.144f}, .032f,rubber,.021f);
        box(m, hand + V{.024f,.043f,.054f*s}, {.105f,.078f,.052f},welder ? ochre : steel);
    }
}

// A broad, flat casing and a contrasting lid keep the treatment pack visible
// from a tactical camera. The green symbols are separate from the team paint.
void medicalPack(Mesh& m, const Pose& p, Paint c) {
    bevel(m, p.at(-.296f,1.094f,0), {.283f,.562f,.490f}, .045f,deep,.034f);
    bevel(m, p.at(-.352f,1.095f,0), {.282f,.502f,.487f}, .046f,pearl,.041f);
    bevel(m, p.at(-.494f,1.102f,0), {.056f,.331f,.337f}, .019f,teal,.013f);
    box(m, p.at(-.522f,1.103f,0), {.021f,.237f,.077f},pearl);
    box(m, p.at(-.523f,1.103f,0), {.024f,.078f,.238f},pearl);
    box(m, p.at(-.371f,1.361f,0), {.169f,.077f,.386f},teal);
    box(m, p.at(-.373f,1.398f,0), {.085f,.019f,.215f},mint);
    for (float s : sides) {
        const float z = .245f*s;
        rod(m, p.at(-.348f,.904f,z), p.at(-.348f,1.257f,z), .068f,teal,8);
        for (float y : {.914f,1.215f})
            rod(m, p.at(-.348f,y,z), p.at(-.348f,y+.069f,z), .075f,pearl,8);
        box(m, p.at(-.347f,1.106f,.310f*s), {.031f,.183f,.018f},mint);
        box(m, p.at(-.458f,.904f,.128f*s), {.091f,.053f,.075f},c.dark);
    }
}

void medicHelmet(Mesh& m, const Pose& p, Paint c) {
    bevel(m, p.at(.021f,1.444f,0), {.433f,.300f,.411f}, .090f,rubber,.041f);
    bevel(m, p.at(.018f,1.573f,0), {.466f,.294f,.479f}, .098f,pearl,.080f);
    bevel(m, p.at(.030f,1.558f,0), {.529f,.083f,.502f}, .098f,teal,.019f);
    box(m, p.at(.013f,1.720f,0), {.242f,.018f,.081f},teal);
    box(m, p.at(.013f,1.721f,0), {.081f,.021f,.242f},teal);
    bevel(m, p.at(.222f,1.471f,0), {.139f,.137f,.425f}, .057f,deep,.019f);
    bevel(m, p.at(.275f,1.478f,0), {.066f,.084f,.367f}, .031f,mint,.008f);
    box(m, p.at(.309f,1.494f,-.073f), {.008f,.021f,.103f},glow);
    bevel(m, p.at(.214f,1.354f,0), {.136f,.119f,.277f}, .049f,pearl,.026f);
    box(m, p.at(.279f,1.351f,0), {.019f,.051f,.122f},teal);
    for (float s : sides) {
        rod(m, p.at(-.071f,1.462f,.187f*s), p.at(-.071f,1.462f,.261f*s), .098f,c.team,9);
        rod(m, p.at(-.071f,1.462f,.257f*s), p.at(-.071f,1.462f,.277f*s), .061f,pearl,9);
    }
}

void toolPack(Mesh& m, const Pose& p, Paint c) {
    bevel(m, p.at(-.318f,1.074f,-.029f), {.339f,.543f,.461f}, .047f,carbon,.027f);
    bevel(m, p.at(-.389f,1.068f,-.053f), {.245f,.466f,.403f}, .033f,gold,.034f);
    box(m, p.at(-.370f,1.333f,-.039f), {.218f,.088f,.451f},gold);
    for (float s : sides) {
        box(m, p.at(-.365f,1.378f,-.056f+s*.119f), {.067f,.092f,.056f},plate);
        box(m, p.at(-.442f,.882f,-.047f+s*.173f), {.165f,.081f,.092f},c.dark);
    }
    box(m, p.at(-.365f,1.426f,-.056f), {.081f,.060f,.300f},rubber);
    // Exposed centre socket, wrench and striped catches on the back panel.
    box(m, p.at(-.503f,1.126f,-.073f), {.056f,.276f,.251f},c.dark);
    bar(m, p.at(-.529f,1.033f,-.140f), p.at(-.529f,1.169f,-.042f), .039f,.051f,silver);
    rod(m, p.at(-.517f,1.034f,-.140f), p.at(-.559f,1.034f,-.140f), .044f,silver,8);
    rod(m, p.at(-.544f,1.034f,-.140f), p.at(-.565f,1.034f,-.140f), .020f,carbon,7);
    bar(m, p.at(-.532f,1.207f,-.092f), p.at(-.532f,1.133f,.008f), .037f,.049f,silver);
    bar(m, p.at(-.532f,1.198f,-.086f), p.at(-.532f,1.242f,-.046f), .036f,.034f,silver);
    bar(m, p.at(-.532f,1.140f,.004f), p.at(-.532f,1.183f,.040f), .036f,.034f,silver);
    for (int i = -1; i <= 1; ++i)
        bar(m, p.at(-.511f,.874f,-.076f+.078f*i), p.at(-.511f,.958f,-.027f+.078f*i),
            .022f,.036f,carbon);

    // The gas bottle sits on the hose side. A second folded tool stands opposite.
    const auto bottle = [&](float y) { return p.at(-.355f,y,.241f); };
    rod(m, bottle(.853f), bottle(1.289f), .091f,steel,9);
    for (float y : {.897f,1.194f})
        rod(m, bottle(y), bottle(y+.072f), .102f,gold,9);
    cone(m, bottle(1.271f), bottle(1.362f), .091f,.052f,plate,9);
    rod(m, bottle(1.354f), bottle(1.423f), .036f,copper,7);
    box(m, bottle(1.425f), {.139f,.042f,.081f},sun);
    bar(m, p.at(-.343f,.877f,-.275f), p.at(-.343f,1.391f,-.275f), .069f,.071f,steel);
    box(m, p.at(-.344f,1.394f,-.275f), {.219f,.094f,.096f},carbon);
    box(m, p.at(-.436f,1.398f,-.275f), {.072f,.107f,.103f},silver);
    for (float y : {.952f,1.206f})
        box(m, p.at(-.341f,y,-.266f), {.129f,.080f,.119f},gold);
}

void hardHat(Mesh& m, const Pose& p, Paint c) {
    bevel(m, p.at(.015f,1.439f,0), {.429f,.293f,.433f}, .068f,carbon,.024f);
    bevel(m, p.at(.012f,1.602f,0), {.472f,.229f,.466f}, .099f,gold,.083f);
    bevel(m, p.at(.048f,1.567f,0), {.572f,.067f,.532f}, .104f,sun,.017f);
    bevel(m, p.at(.014f,1.711f,0), {.314f,.077f,.103f}, .024f,sun,.022f);
    for (float s : sides) {
        box(m, p.at(.003f,1.712f,.115f*s), {.240f,.030f,.047f},sun);
        rod(m, p.at(-.039f,1.452f,.199f*s), p.at(-.039f,1.452f,.264f*s), .098f,c.team,8);
        box(m, p.at(-.041f,1.452f,.267f*s), {.096f,.104f,.034f},c.dark);
    }
    bevel(m, p.at(.235f,1.475f,0), {.106f,.135f,.426f}, .037f,shade,.013f);
    for (float s : sides)
        bevel(m, p.at(.285f,1.483f,.094f*s), {.046f,.088f,.160f}, .021f,c.glass,.007f);
    bevel(m, p.at(.221f,1.355f,0), {.129f,.117f,.252f}, .029f,plate,.020f);
    for (int i = -1; i <= 1; ++i)
        box(m, p.at(.287f,1.350f,i*.045f), {.009f,.059f,.022f},rubber);

    // Side pivots carry the amber shield above the brim or over the goggles.
    for (float s : sides)
        bar(m, p.at(-.037f,1.491f,s*.246f), p.at(.289f,p.low ? 1.479f : 1.622f,s*.208f),
            .048f,.063f,plate);
    if (p.low) {
        bevel(m, p.at(.327f,1.432f,0), {.089f,.298f,.441f}, .032f,rubber,.018f);
        box(m, p.at(.372f,1.477f,0), {.020f,.130f,.360f},ochre);
        box(m, p.at(.383f,1.480f,0), {.015f,.074f,.313f},sun);
        box(m, p.at(.371f,1.331f,0), {.020f,.038f,.297f},gold);
    } else {
        bevel(m, p.at(.248f,1.641f,0), {.137f,.147f,.437f}, .033f,rubber,.030f);
        box(m, p.at(.319f,1.641f,0), {.026f,.078f,.332f},ochre);
        box(m, p.at(.331f,1.653f,0), {.021f,.038f,.294f},sun);
    }
}

void supplyLine(Mesh& m, const Pose& p, bool welder) {
    const V tip = p.tip();
    const Color tint = welder ? gold : teal;
    // Both hand grips are fixed relative to the nozzle. Route the flexible
    // line below the right elbow so it stays clear of the wrist in both poses.
    bar(m, tip + V{-.533f,-.162f,.020f}, tip + V{-.492f,.009f,0}, .090f,.093f,carbon);
    bar(m, tip + V{-.329f,-.126f,-.085f}, tip + V{-.277f,.017f,0}, .082f,.106f,steel);
    const std::array<V,10> hose{p.at(-.345f,.961f,.239f), p.at(-.345f,.849f,.288f),
        p.at(-.318f,.793f,.314f), p.at(-.245f,.747f,.350f),
        p.at(-.155f,.724f,.373f), p.at(.080f,.725f,.365f),
        tip + V{-.634f,-.325f,.159f}, tip + V{-.567f,-.282f,.097f},
        tip + V{-.536f,-.219f,.048f}, tip + V{-.531f,-.137f,.023f}};
    // Sweep a hexagonal tube around the bends. The two steel couplings share
    // boundary rings with the line instead of intersecting at each corner.
    auto ring = [&](int i) {
        const V d = hose[std::min(i+1,9)] - hose[std::max(i-1,0)];
        const float u = 1.f/std::sqrt(d.x*d.x + d.y*d.y);
        const float v = 1.f/std::sqrt(d.x*d.x + d.y*d.y + d.z*d.z);
        const float r = i <= 1 || i >= 8 ? .036f : .027f;
        const V a = V{-d.y,d.x,0} * (u*r);
        const V b = V{-d.x*d.z*u,-d.y*d.z*u,1.f/u} * (v*r);
        const V l = a*.5f + b*.8660254f, h = a*(-.5f) + b*.8660254f;
        const V o = hose[i];
        return std::array<V,6>{o+a,o+l,o+h,o-a,o-l,o-h};
    };
    auto a = ring(0);
    for (int i = 1; i < 5; ++i) tri(m,a[0],a[i+1],a[i],steel);
    for (int i = 1; i < 10; ++i) {
        const auto b = ring(i);
        const Color color = i == 1 || i == 9 ? steel : i == 5 ? tint : rubber;
        for (int j = 0; j < 6; ++j) {
            const int k = (j+1)%6;
            quad(m,a[j],a[k],b[k],b[j],color);
        }
        a = b;
    }
    for (int i = 1; i < 5; ++i) tri(m,a[0],a[i],a[i+1],steel);
}

void applicator(Mesh& m, const Pose& p) {
    const V tip = p.tip();
    const auto at = [tip](float x) { return tip + V{x,0,0}; };
    bevel(m, at(-.426f), {.355f,.189f,.189f}, .042f,pearl,.025f);
    box(m, at(-.462f), {.061f,.197f,.194f},teal);
    bevel(m, tip + V{-.332f,.103f,0}, {.172f,.093f,.127f}, .029f,deep,.019f);
    box(m, tip + V{-.332f,.147f,0}, {.102f,.021f,.081f},mint);
    // A broad applicator with a luminous centre and two swivelling side guides.
    cone(m, at(-.281f), at(-.135f), .079f,.119f,deep,10);
    rod(m, at(-.204f), at(-.147f), .114f,mint,10);
    cone(m, at(-.147f), at(-.052f), .143f,.124f,pearl,10);
    rod(m, at(-.060f), at(-.034f), .107f,teal,10);
    rod(m, at(-.040f), at(-.013f), .079f,mint,10);
    rod(m, at(-.024f), tip, .044f,glow,10);
    for (float s : sides) {
        const V hinge = tip + V{-.226f,0,.107f*s};
        const V guard = tip + V{-.038f,0,(p.low ? .205f : .146f)*s};
        bar(m, hinge, guard, .048f,.082f,teal);
        box(m, guard, {.061f,.078f,.049f},mint);
    }
}

void torch(Mesh& m, const Pose& p) {
    const V tip = p.tip();
    const auto at = [tip](float x) { return tip + V{x,0,0}; };
    bevel(m, at(-.424f), {.355f,.188f,.211f}, .037f,gold,.021f);
    box(m, at(-.537f), {.088f,.205f,.225f},plate);
    for (int i = 0; i < 3; ++i)
        box(m, at(-.447f + i*.058f), {.028f,.193f,.215f},carbon);
    bar(m, tip + V{-.469f,.077f,0}, tip + V{-.434f,.160f,0}, .071f,.068f,carbon);
    bar(m, tip + V{-.459f,.149f,0}, tip + V{-.237f,.149f,0}, .073f,.064f,gold);
    bar(m, tip + V{-.260f,.164f,0}, tip + V{-.285f,.059f,0}, .071f,.068f,carbon);
    rod(m, at(-.308f), at(-.206f), .106f,rubber,9);
    rod(m, at(-.230f), at(-.167f), .089f,steel,9);
    cone(m, at(-.175f), at(-.073f), .082f,.045f,copper,9);
    rod(m, at(-.079f), at(-.024f), .051f,ochre,8);
    rod(m, at(-.033f), tip, .028f,p.low ? glow : silver,8);
}

Mesh fieldCrew(int side, int stride, bool kneel, bool welder) {
    Mesh m;
    m.vertices.reserve(9120);
    const Pose p = stance(stride, kneel);
    const Paint c = paint(side);
    const Color accent = welder ? gold : mint;
    lowerBody(m, p, c, accent);
    uniform(m, p, c, accent);
    arms(m, p, c, welder);
    supplyLine(m, p, welder);
    if (welder) {
        toolPack(m, p, c);
        hardHat(m, p, c);
        torch(m, p);
    } else {
        medicalPack(m, p, c);
        medicHelmet(m, p, c);
        applicator(m, p);
    }
    return m;
}

} // namespace

Mesh medic(int side, int stride, bool kneel) {
    return fieldCrew(side, stride, kneel, false);
}

Mesh engineer(int side, int stride, bool kneel) {
    return fieldCrew(side, stride, kneel, true);
}

} // namespace forge::art
