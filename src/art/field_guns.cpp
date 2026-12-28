#include "mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>

namespace forge::art {
namespace {

constexpr Color shadow = 0x0b1624, rubber = 0x162735, cloth = 0x293d50;
constexpr Color alloy = 0x41586b, steel = 0x849cab, pearl = 0xf1f0dc;
constexpr Color amber = 0xffb138, aqua = 0x76ecf7, ice = 0xd0ffff;
constexpr std::array<float, 2> sides{-1.f, 1.f};
constexpr V lateral{0, 0, 1};

struct Stance {
    bool low;
    float phase;
    V hips, lift;
    V at(float x, float y, float z) const { return lift + V{x, y, z}; }
};

Stance pose(int stride, bool low) {
    const float phase = low ? 0.f : float(std::clamp(stride, -1, 1));
    const float walk = std::abs(phase);
    return {low, phase,
            {low ? -.091f : -.030f, low ? .438f : .738f - .039f * walk, 0},
            {low ? .068f : .034f * walk, low ? -.300f : -.039f * walk, -.016f * phase}};
}

void legs(Mesh& m, Paint c, const Stance& p) {
    for (float s : sides) {
        const bool back = p.low && s > 0;
        const float step = -s * p.phase;
        const float lift = std::max(0.f, -step) * .064f;
        const float z = s * (p.low ? .183f : .149f);
        const float x = p.low ? (back ? -.327f : .349f)
                      : step != 0.f ? .247f * step - .048f : -.021f - .088f * s;
        const V hip = p.hips + lateral * (.124f * s);
        const V knee = p.low ? (back ? V{.052f, .121f, z} : V{.296f, .459f, z})
                            : V{.056f + .48f * x + lift, .433f + .54f * lift, z};
        const V ankle{x, .147f + lift, z};
        if (back) {
            bar(m, {x - .052f, .041f, z}, {x - .145f, .253f, z}, .198f, .064f, rubber);
            bar(m, {x + .004f, .051f, z}, {x - .095f, .232f, z}, .177f, .137f, alloy);
            box(m, {x, .050f, z}, {.151f, .100f, .191f}, rubber);
        } else {
            bevel(m, {x + .052f, .032f + lift, z}, {.344f, .064f, .197f}, .031f, rubber);
            bevel(m, {x + .047f, .106f + lift, z}, {.316f, .121f, .193f}, .037f, alloy, .026f);
            bevel(m, {x + .142f, .118f + lift, z}, {.134f, .105f, .199f}, .024f, c.dark, .020f);
            box(m, {x, .168f + lift, z}, {.186f, .058f, .185f}, rubber);
        }
        bar(m, hip, knee, .182f, .198f, cloth);
        const V thigh = hip + lateral * (.083f * s);
        bar(m, thigh + (knee - hip) * .17f, thigh + (knee - hip) * .73f, .051f, .147f, c.dark);
        bar(m, ankle, knee, .151f, .157f, rubber);
        const V guard = ankle + (back ? V{0, -.054f, 0} : V{.047f, 0, 0});
        bar(m, guard + (knee - ankle) * .12f, guard + (knee - ankle) * .81f,
            .165f, .120f, c.team);
        rod(m, knee - lateral * .097f, knee + lateral * .097f, .094f, cloth, 8);
        bevel(m, knee + V{.068f, 0, 0}, {.117f, .181f, .178f}, .028f, c.dark, .026f);
        box(m, knee + V{.126f, .012f, 0}, {.016f, .033f, .116f}, steel);
    }
}

void jacket(Mesh& m, Paint c, const Stance& p, bool sky) {
    bevel(m, p.hips, {.334f, .200f, .410f}, .054f, cloth, .034f);
    bar(m, p.hips, p.at(-.021f, 1.134f, 0), .368f, .291f, rubber);
    const V belt = p.hips + V{0, .091f, 0};
    bevel(m, belt, {.358f, .110f, .443f}, .048f, alloy);
    box(m, belt + V{.176f, 0, 0}, {.042f, .073f, .133f}, steel);
    for (float s : sides) {
        box(m, belt + V{-.043f, -.020f, .238f * s}, {.173f, .154f, .095f}, c.dark);
        box(m, belt + V{-.043f, .017f, .285f * s}, {.169f, .040f, .022f}, alloy);
    }
    bevel(m, p.at(-.014f, 1.064f, 0), {.381f, .393f, .446f}, .060f, c.dark, .036f);
    bevel(m, p.at(.035f, 1.133f, 0), {.357f, .267f, .477f}, .065f, c.team, .043f);
    bevel(m, p.at(.001f, 1.269f, 0), {.348f, .121f, .375f}, .065f, rubber);
    for (float s : sides) {
        bar(m, p.at(.214f, 1.184f, .150f * s), p.at(.214f, 1.121f, 0), .039f, .043f, sky ? pearl : amber);
        box(m, p.at(.183f, 1.002f, .086f * s), {.080f, .146f, .140f}, cloth);
        box(m, p.at(.222f, 1.034f, .086f * s), {.024f, .047f, .132f}, alloy);
    }
    // The search fins and the ammunition rack rise above the backpack so
    // both silhouettes remain legible at a steep camera angle.
    bevel(m, p.at(-.278f, 1.078f, -.034f), {.239f, .441f, .427f}, .043f, cloth, .024f);
    if (sky) {
        bevel(m, p.at(-.358f, 1.087f, -.068f), {.146f, .364f, .387f}, .026f, c.team, .024f);
        for (float y : {1.027f, 1.108f, 1.189f})
            box(m, p.at(-.434f, y, -.066f), {.022f, .032f, .232f}, c.dark);
        for (float z : {-.184f, .058f}) {
            bar(m, p.at(-.310f, 1.235f, z), p.at(-.476f, 1.558f, z), .065f, .089f, c.dark);
            bar(m, p.at(-.421f, 1.429f, z), p.at(-.508f, 1.594f, z), .078f, .097f, pearl);
            bar(m, p.at(-.507f, 1.587f, z), p.at(-.531f, 1.633f, z), .079f, .093f, aqua);
        }
    } else {
        bevel(m, p.at(-.359f, .996f, 0), {.231f, .301f, .614f}, .050f, c.team, .025f);
        for (float z : {-.201f, 0.f, .201f}) {
            const V base = p.at(-.384f, 1.106f, z);
            const V dir{-.077f, .387f, 0};
            rod(m, base, base + dir * .77f, .088f, alloy, 8);
            rod(m, base + dir * .49f, base + dir * .65f, .093f, c.dark, 8);
            cone(m, base + dir * .765f, base + dir, .089f, .045f, amber, 8);
        }
        box(m, p.at(-.474f, 1.031f, 0), {.034f, .055f, .529f}, c.dark);
    }
}

void helmet(Mesh& m, Paint c, const Stance& p, bool sky) {
    const V h = p.at(sky ? -.015f : .022f, 1.483f, sky ? -.050f : -.025f);
    bevel(m, h + V{0, -.038f, 0}, {.426f, .293f, .417f}, .080f, rubber, .046f);
    bevel(m, h + V{-.002f, .082f, 0}, {.482f, .310f, .476f}, .097f, c.team, .078f);
    bevel(m, h + V{.078f, .076f, 0}, {.397f, .069f, .489f}, .072f, c.dark, .020f);
    bevel(m, h + V{.223f, -.004f, 0}, {.105f, .134f, .399f}, .034f, shadow, .020f);
    bevel(m, h + V{.174f, -.115f, 0}, {.148f, .117f, .226f}, .031f, alloy, .018f);
    for (float y : {-.135f, -.102f})
        box(m, h + V{.249f, y, 0}, {.014f, .016f, .142f}, shadow);
    for (float s : sides) {
        const V e = h + V{-.047f, -.015f, 0};
        rod(m, e + lateral * (.194f * s), e + lateral * (.255f * s), .108f, cloth, 8);
        rod(m, e + lateral * (.248f * s), e + lateral * (.277f * s), .078f, sky ? pearl : c.light, 8);
    }
    if (sky) {
        bevel(m, h + V{.270f, .003f, 0}, {.068f, .094f, .349f}, .021f, aqua, .012f);
        box(m, h + V{.305f, .026f, -.057f}, {.009f, .019f, .157f}, ice);
        for (float s : sides) {
            // A forward-pointing chevron remains visible beyond the shoulder tube.
            box(m, h + V{-.003f, .241f, s * .058f}, {.222f, .021f, .062f}, pearl, s * .559f);
        }
        box(m, h + V{.084f, .239f, 0}, {.073f, .025f, .070f}, pearl);
    } else {
        // Amber slit inside a broad rim and a single transverse roof band.
        bevel(m, h + V{.269f, -.010f, 0}, {.046f, .058f, .345f}, .017f, amber, .008f);
        box(m, h + V{.295f, .003f, .066f}, {.010f, .018f, .113f}, 0xffeb8c);
        bevel(m, h + V{.099f, .113f, 0}, {.416f, .063f, .527f}, .070f, c.team, .016f);
        box(m, h + V{-.015f, .239f, 0}, {.105f, .020f, .310f}, amber);
        box(m, h + V{-.014f, .249f, 0}, {.043f, .011f, .313f}, c.dark);
    }
}

void sleeve(Mesh& m, Paint c, const Stance& p, float s, V elbow, V hand, bool sky) {
    const V shoulder = p.at(.002f, 1.173f, s * .271f);
    bar(m, shoulder, elbow, .156f, .145f, cloth);
    bevel(m, shoulder, {.274f, .237f, .242f}, .044f, c.team, .045f);
    box(m, shoulder + V{-.006f, .116f, 0}, {.079f, .020f, .155f}, sky ? pearl : amber);
    box(m, shoulder + V{0, -.015f, s * .122f}, {.192f, .052f, .026f}, c.dark);
    rod(m, elbow - lateral * .079f, elbow + lateral * .079f, .079f, rubber, 7);
    bar(m, elbow, hand, .119f, .129f, alloy);
    bar(m, elbow + (hand - elbow) * .171f, elbow + (hand - elbow) * .764f, .148f, .157f, c.team);
    bevel(m, hand, {.150f, .154f, .144f}, .031f, rubber, .022f);
    box(m, hand + V{.022f, .033f, -.048f * s}, {.095f, .085f, .065f}, alloy);
}

// A barrel is a profile in its own frame. Each ring shares its vertices with
// the next segment, including both lips and the dark recess inside the muzzle.
struct Barrel {
    V origin, axis;
    V at(float distance, float height = 0, float side = 0) const {
        return origin + axis * distance + V{-axis.y * height, axis.x * height, side};
    }
    struct Step {
        float x, radius;
        Color color;
    };
    void shell(Mesh& m, float start, std::initializer_list<Step> profile) const {
        constexpr int count = 12;
        std::array<V, count> radial, previous, next;
        previous.fill(at(start));
        for (int i = 0; i < count; ++i) {
            const float t = 6.283185307f * float(i) / count;
            const float h = std::cos(t);
            radial[i] = {-axis.y * h, axis.x * h, std::sin(t)};
        }
        for (const auto& [x, r, paint] : profile) {
            for (int i = 0; i < count; ++i) next[i] = at(x) + radial[i] * r;
            for (int i = 0; i < count; ++i) {
                const int j = (i + 1) % count;
                quad(m, previous[i], previous[j], next[j], next[i], paint);
            }
            previous = next;
        }
    }
};

void interceptor(Mesh& m, Paint c, const Stance& p) {
    // The long white seeker fairing and a canted fin pair read as an upward
    // arrow from above, distinct from the horizontal anti-armour launcher.
    const Barrel b{p.at(.014f, 1.423f, .369f), {.8320503f, .5547002f, 0}};
    b.shell(m, -.587f, {
        {-.587f, .093f, shadow}, {-.665f, .103f, rubber}, {-.665f, .143f, steel},
        {-.593f, .143f, c.dark}, {-.559f, .125f, alloy}, {-.471f, .125f, pearl},
        {-.458f, .114f, c.dark}, {-.128f, .114f, c.team}, {-.109f, .129f, c.dark},
        {.135f, .129f, cloth}, {.148f, .115f, alloy}, {.395f, .115f, c.team},
        {.414f, .145f, rubber}, {.476f, .145f, c.dark}, {.530f, .156f, steel},
        {.799f, .156f, pearl}, {.829f, .162f, c.dark}, {.902f, .162f, aqua},
        {.914f, .177f, rubber}, {.980f, .177f, c.dark}, {.980f, .127f, pearl},
        {.881f, .122f, alloy}, {.879f, .088f, rubber}, {.879f, 0, shadow}
    });
    for (float s : sides) {
        bar(m, b.at(.389f, 0, .124f * s), b.at(.688f, 0, .144f * s), .044f, .088f, c.dark);
        bar(m, b.at(.511f, 0, .144f * s), b.at(.375f, 0, .223f * s), .045f, .065f, c.team);
        bar(m, b.at(.371f, 0, .223f * s), b.at(.306f, 0, .245f * s), .050f, .060f, pearl);
    }
    bar(m, b.at(.294f, .113f), b.at(.670f, .157f), .077f, .056f, c.team);
    const V trigger = p.at(.217f, 1.238f, .357f);
    const V steady = p.at(.477f, 1.277f, .141f);
    bar(m, trigger + V{-.020f, -.092f, 0}, b.at(.145f, -.084f), .084f, .099f, rubber);
    bar(m, steady + V{.018f, -.067f, -.027f}, b.at(.321f, -.101f, -.042f), .084f, .091f, alloy);
    bar(m, b.at(.238f, .028f, -.056f), b.at(.298f, .019f, -.185f), .096f, .103f, c.dark);
    rod(m, b.at(.178f, .023f, -.182f), b.at(.428f, .023f, -.182f), .061f, rubber, 8);
    rod(m, b.at(.412f, .023f, -.182f), b.at(.469f, .023f, -.182f), .077f, alloy, 8);
    rod(m, b.at(.467f, .023f, -.182f), b.at(.486f, .023f, -.182f), .057f, aqua, 8);
    sleeve(m, c, p, 1, p.at(.039f, .935f, .378f), trigger, true);
    sleeve(m, c, p, -1, p.at(.301f, 1.047f, -.141f), steady, true);
}

void baseplate(Mesh& m, Paint c, const Stance& p, const Barrel& b) {
    // The entire foot hinge pivots up beside the tube during a march.
    const V centre = p.low ? b.origin + V{0, -.069f, 0} : b.at(.076f, 0, .143f);
    const V normal = p.low ? V{0, 1, 0} : V{0, 0, -1};
    const auto layer = [&](float a, float d, float r, Color k) {
        rod(m, centre + normal * a, centre + normal * d, r, k, 8);
    };
    layer(-.043f, .010f, .222f, rubber);
    layer(.006f, .047f, .200f, c.team);
    layer(.044f, .084f, .143f, alloy);
    if (p.low) {
        for (float s : sides) {
            box(m, centre + lateral * (.187f * s), {.152f, .082f, .107f}, c.dark);
            box(m, centre + V{0, .044f, .204f * s}, {.086f, .023f, .048f}, amber);
        }
    } else {
        layer(-.058f, -.039f, .117f, c.dark);
        box(m, centre + V{0, 0, .064f}, {.261f, .051f, .028f}, amber);
        box(m, centre + V{0, 0, .065f}, {.054f, .249f, .029f}, c.dark);
    }

    const V pivot = b.at(.567f, -.101f);
    rod(m, pivot - lateral * .181f, pivot + lateral * .181f, .059f, alloy, 8);
    for (float s : sides) {
        const V top = pivot + lateral * (.142f * s);
        const V pad = p.low ? V{.998f, .040f, .323f + .361f * s} : b.at(.108f, -.145f, .091f * s);
        const V joint = top + (pad - top) * .550f;
        rod(m, top, joint, .042f, cloth, 6);
        rod(m, joint, pad, .029f, steel, 6);
        rod(m, joint + (top - joint) * .094f, joint + (pad - joint) * .072f, .046f, amber, 6);
        box(m, pad, {.118f, .080f, .105f}, rubber);
    }
}

void highAngle(Mesh& m, Paint c, const Stance& p) {
    const Barrel b{p.low ? V{.414f, .112f, .323f} : p.at(.202f, .555f, .337f),
                   {5.f / 13.f, 12.f / 13.f, 0}};
    baseplate(m, c, p, b);
    b.shell(m, -.031f, {
        {-.031f, .098f, rubber}, {.034f, .126f, alloy}, {.154f, .126f, c.dark},
        {.171f, .113f, steel}, {.376f, .113f, cloth}, {.397f, .141f, alloy},
        {.474f, .141f, c.team}, {.488f, .133f, rubber}, {.603f, .133f, rubber},
        {.617f, .141f, alloy}, {.703f, .141f, c.team}, {.723f, .125f, c.dark},
        {.913f, .125f, alloy}, {.944f, .139f, rubber}, {.986f, .139f, amber},
        {1.047f, .139f, rubber}, {1.108f, .139f, amber}, {1.124f, .164f, alloy},
        {1.203f, .164f, cloth}, {1.222f, .153f, steel}, {1.222f, .117f, pearl},
        {1.147f, .117f, rubber}, {1.078f, .106f, shadow}, {1.078f, 0, shadow}
    });
    const V crank = b.at(.502f, .032f, .145f);
    rod(m, crank - lateral * .060f, crank + lateral * .064f, .100f, c.dark, 10);
    rod(m, crank + lateral * .056f, crank + lateral * .077f, .068f, steel, 8);
    rod(m, crank + lateral * .076f, crank + lateral * .095f, .041f, amber, 8);
    const V grip = b.at(.571f, .132f, .145f);
    const V hand = b.at(.698f, .019f, -.252f);
    bar(m, crank, grip, .079f, .073f, alloy);
    bar(m, hand - lateral * .067f, b.at(.698f, .019f, -.077f), .087f, .085f, alloy);
    sleeve(m, c, p, 1, p.at(.104f, .875f, .403f), grip, false);
    sleeve(m, c, p, -1, p.at(.318f, .952f, -.178f), hand, false);
}

Mesh fieldCrew(bool sky, int side, int stride, bool kneel) {
    Mesh m;
    m.vertices.reserve(sky ? 8400 : 9900);
    const Paint c = paint(side);
    const Stance p = pose(stride, kneel);
    legs(m, c, p);
    jacket(m, c, p, sky);
    helmet(m, c, p, sky);
    if (sky) interceptor(m, c, p);
    else highAngle(m, c, p);
    return m;
}

} // namespace

Mesh skyguard(int side, int stride, bool kneel) {
    return fieldCrew(true, side, stride, kneel);
}

Mesh mortar(int side, int stride, bool kneel) {
    return fieldCrew(false, side, stride, kneel);
}

} // namespace forge::art
