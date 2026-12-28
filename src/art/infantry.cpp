#include "mesh.hpp"

#include <algorithm>
#include <cmath>

namespace forge::art {
namespace {

// The same powered suit takes either a low carbine cradle or a raised launch rail.
// Sockets stay in upper-body space so both gloves remain on the weapon while moving.
constexpr Color fabric = 0x28394a;
constexpr Color rubber = 0x162332;
constexpr Color iron = 0x3d5061;
constexpr Color steel = 0x748697;
constexpr Color ivory = 0xf7f3da;
constexpr Color lens = 0xb8fbff;
constexpr Color bore = 0x0a1421;

struct Pose {
    float gait;
    bool low;
    V shift;
    V hip;
    V at(float x, float y, float z) const { return shift + V{x, y, z}; }
};

Pose poseFor(int stride, bool kneel) {
    const float gait = kneel ? 0.f : float(std::clamp(stride, -1, 1));
    const float moving = std::abs(gait);
    return {gait, kneel,
            {kneel ? .070f : moving * .034f, kneel ? -.300f : moving * -.039f, gait * -.016f},
            {kneel ? -.089f : -.026f, kneel ? .438f : .738f - moving * .039f, 0.f}};
}

void leg(Mesh& m, const Pose& p, Paint c, float side) {
    const bool trailing = p.low && side > 0.f;
    const float stride = -side * p.gait;
    const float z = side * (p.low ? .188f : .147f);
    const float lift = std::max(0.f, -stride) * .061f;
    const float x = p.low ? (trailing ? -.311f : .346f)
                          : (stride ? .240f * stride - .043f : -.021f - side * .083f);
    const V hip = p.hip + V{0.f, .008f, side * .124f};
    const V ankle{x, .150f + lift, z};
    const V knee = p.low ? (trailing ? V{.075f, .117f, z} : V{.300f, .466f, z})
                         : V{.046f + x * .47f + lift * 1.6f, .433f + lift * .60f, z};
    if (trailing) {
        // Heel up, toe braced into the ground. The opposite boot stays flat.
        bar(m, {x - .037f, .039f, z}, {x - .136f, .264f, z}, .195f, .065f, rubber);
        bar(m, {x + .005f, .047f, z}, {x - .088f, .253f, z}, .177f, .141f, iron);
        box(m, {x + .016f, .050f, z}, {.125f, .1f, .185f}, rubber);
    } else {
        bevel(m, {x + .051f, .032f + lift, z}, {.341f, .064f, .203f}, .038f, rubber);
        bevel(m, {x + .042f, .103f + lift, z}, {.312f, .112f, .196f}, .034f, iron, .025f);
        bevel(m, {x + .143f, .106f + lift, z}, {.133f, .111f, .202f}, .029f, c.dark, .019f);
        box(m, {x + .002f, .169f + lift, z}, {.185f, .067f, .190f}, rubber);
    }

    bar(m, hip, knee, .184f, .202f, fabric);
    bar(m, hip + (knee - hip) * .18f + V{0.f, 0.f, side * .083f},
           hip + (knee - hip) * .75f + V{0.f, 0.f, side * .083f}, .059f, .175f, c.dark);
    bar(m, ankle, knee, .151f, .152f, iron);
    const V guard = trailing ? V{0.f, -.054f, 0.f} : V{.047f, 0.f, 0.f};
    bar(m, ankle + (knee - ankle) * .18f + guard,
           ankle + (knee - ankle) * .87f + guard, .174f, .119f, c.team);
    rod(m, knee - V{0.f, 0.f, .094f}, knee + V{0.f, 0.f, .094f}, .093f, rubber, 8);
    bevel(m, knee + V{.061f, -.003f, 0.f}, {.129f, .186f, .179f}, .032f, c.dark, .024f);
    box(m, knee + V{.123f, .022f, 0.f}, {.018f, .038f, .121f}, steel);
}

void cuirass(Mesh& m, const Pose& p, Paint c, bool rocket) {
    const V belt = p.hip + V{0.f, .090f, 0.f};
    bevel(m, p.hip + V{0.f, .025f, 0.f}, {.328f, .204f, .418f}, .060f, fabric, .042f);
    bar(m, p.hip, p.at(-.025f, 1.131f, 0.f), .37f, .277f, rubber);
    bevel(m, belt, {.365f, .107f, .455f}, .046f, iron);
    box(m, belt + V{.185f, .001f, 0.f}, {.036f, .071f, .105f}, steel);
    for (float s : {-1.f, 1.f}) {
        bevel(m, belt + V{-.047f, -.022f, s * .232f}, {.174f, .137f, .088f}, .018f, c.dark);
        box(m, belt + V{-.047f, .013f, s * .279f}, {.145f, .034f, .016f}, iron);
    }
    bevel(m, p.at(-.014f, 1.065f, 0.f), {.380f, .400f, .462f}, .073f, c.dark, .035f);
    bevel(m, p.at(.036f, 1.110f, 0.f), {.360f, .286f, .499f}, .066f, c.team, .045f);
    box(m, p.at(.216f, 1.148f, 0.f), {.018f, .054f, .335f}, ivory);
    box(m, p.at(.215f, 1.055f, 0.f), {.020f, .092f, .180f}, c.dark);
    box(m, p.at(.227f, 1.064f, 0.f), {.014f, .031f, .109f}, c.trim);
    bevel(m, p.at(.005f, 1.264f, 0.f), {.339f, .115f, .368f}, .068f, rubber);

    const float packZ = rocket ? -.028f : 0.f;
    bevel(m, p.at(-.263f, 1.059f, packZ), {.231f, .427f, .405f}, .046f, iron, .030f);
    bevel(m, p.at(-.318f, 1.095f, packZ), {.158f, .311f, .366f}, .026f, c.team, .024f);
    for (float s : {-1.f, 1.f}) {
        box(m, p.at(-.400f, 1.105f, packZ + s * .109f), {.025f, .26f, .036f}, c.dark);
    }
    if (rocket) {
        // The off-axis spare capsule remains visible from directly above.
        const V mast = p.at(-.320f, 0.f, -.235f);
        rod(m, mast + V{0.f, .852f, 0.f}, mast + V{0.f, 1.427f, 0.f}, .097f, fabric, 8);
        for (float y : {.958f, 1.265f})
            rod(m, mast + V{0.f, y, 0.f}, mast + V{0.f, y + .063f, 0.f}, .111f, c.team, 8);
        cone(m, mast + V{0.f, 1.418f, 0.f}, mast + V{0.f, 1.518f, 0.f}, .091f, .058f, c.trim, 8);
    } else {
        for (float y : {.999f, 1.079f, 1.159f})
            box(m, p.at(-.401f, y, 0.f), {.016f, .029f, .137f}, rubber);
        rod(m, p.at(-.290f, 1.262f, -.132f), p.at(-.355f, 1.543f, -.126f), .014f, rubber, 5);
        rod(m, p.at(-.354f, 1.528f, -.126f), p.at(-.361f, 1.565f, -.126f), .019f, c.trim, 5);
    }
}

void helmet(Mesh& m, const Pose& p, Paint c, bool rocket) {
    // A continuous raised brow shades the visor. Twin amber optics distinguish the heavy suit.
    bevel(m, p.at(.023f, 1.450f, 0.f), {.462f, .281f, .437f}, .092f, rubber, .038f);
    bevel(m, p.at(.008f, 1.575f, 0.f), {.482f, .304f, .482f}, .100f, c.team, .078f);
    bevel(m, p.at(.112f, 1.573f, 0.f), {.377f, .070f, .490f}, .079f, c.dark, .015f);
    bevel(m, p.at(.240f, 1.482f, 0.f), {.108f, .130f, .399f}, .036f, bore, .017f);
    if (rocket) {
        for (float s : {-1.f, 1.f}) {
            rod(m, p.at(.277f, 1.482f, .085f * s), p.at(.306f, 1.482f, .085f * s), .063f, iron, 8);
            rod(m, p.at(.301f, 1.482f, .085f * s), p.at(.313f, 1.482f, .085f * s), .046f, c.trim, 8);
            box(m, p.at(-.015f, 1.725f, .069f * s), {.269f, .020f, .048f}, ivory);
        }
    } else {
        bevel(m, p.at(.282f, 1.488f, 0.f), {.054f, .073f, .357f}, .026f, c.glass, .006f);
        box(m, p.at(.309f, 1.505f, -.067f), {.008f, .017f, .129f}, lens);
        box(m, p.at(-.014f, 1.726f, 0.f), {.282f, .020f, .080f}, ivory);
    }
    bevel(m, p.at(.210f, 1.373f, 0.f), {.138f, .113f, .212f}, .035f, iron, .019f);
    for (float y : {1.354f, 1.383f})
        box(m, p.at(.281f, y, 0.f), {.009f, .014f, .108f}, rubber);
    for (float s : {-1.f, 1.f}) {
        rod(m, p.at(-.054f, 1.471f, .208f * s), p.at(-.054f, 1.471f, .254f * s), .096f, iron, 8);
        rod(m, p.at(-.054f, 1.471f, .246f * s), p.at(-.054f, 1.471f, .265f * s), .061f, c.light, 8);
    }
}

void arms(Mesh& m, const Pose& p, Paint c, bool rocket) {
    for (float s : {-1.f, 1.f}) {
        const bool trigger = s > 0.f;
        const V shoulder = p.at(.002f, 1.174f, .280f * s);
        const V elbow = trigger ? p.at(.020f, rocket ? .954f : .891f, .327f)
                                : p.at(.275f, rocket ? 1.004f : .909f, -.175f);
        const V hand = rocket ? (trigger ? p.at(.222f, 1.144f, .301f) : p.at(.487f, 1.185f, .208f))
                              : (trigger ? p.at(.204f, 1.006f, .159f) : p.at(.477f, 1.042f, .115f));
        bar(m, shoulder, elbow, .156f, .139f, fabric);
        bevel(m, shoulder, {.281f, .233f, .246f}, .051f, c.team, .045f);
        box(m, shoulder + V{-.030f, .116f, 0.f}, {.059f, .016f, .137f}, ivory);
        box(m, shoulder + V{0.f, -.022f, .122f * s}, {.179f, .042f, .018f}, c.dark);
        rod(m, elbow - V{0.f, 0.f, .076f}, elbow + V{0.f, 0.f, .076f}, .076f, rubber, 7);
        bar(m, elbow, hand, .119f, .125f, iron);
        bar(m, elbow + (hand - elbow) * .16f, elbow + (hand - elbow) * .74f,
            .148f, .149f, c.team);
        bevel(m, hand, {.151f, .143f, .139f}, .033f, rubber, .018f);
        box(m, hand + V{.021f, .041f, -.049f * s}, {.099f, .082f, .060f}, iron);
    }
}

// Recessed ring instead of a painted circle. The inner wall and seat face the open end.
void muzzle(Mesh& m, V tip, float radius, float length, Color shell, int count) {
    auto ring = [&](int i, float r, float depth) {
        const float a = 6.283185307f * float(i) / float(count);
        return tip + V{-depth, r * std::cos(a), r * std::sin(a)};
    };
    const float inner = radius * .703f;
    for (int i = 0; i < count; ++i) {
        const int j = (i + 1) % count;
        quad(m, ring(i, radius, length), ring(j, radius, length), ring(j, radius, 0.f), ring(i, radius, 0.f), shell);
        quad(m, ring(i, radius, 0.f), ring(j, radius, 0.f), ring(j, inner, 0.f), ring(i, inner, 0.f), steel);
        quad(m, ring(i, inner, 0.f), ring(j, inner, 0.f), ring(j, inner, length), ring(i, inner, length), rubber);
        tri(m, tip - V{length, 0.f, 0.f}, ring(i, inner, length), ring(j, inner, length), bore);
    }
}

void rifle(Mesh& m, const Pose& p, Paint c) {
    auto at = [&](float x, float y) { return p.at(x, y, .140f); };
    bar(m, at(.073f, 1.184f), at(.285f, 1.145f), .096f, .137f, fabric);
    bar(m, at(.210f, 1.092f), at(.177f, .951f), .085f, .066f, rubber);
    bar(m, at(.343f, 1.103f), at(.389f, .910f), .085f, .108f, iron);
    bevel(m, at(.357f, 1.154f), {.416f, .165f, .144f}, .026f, rubber, .019f);
    box(m, at(.424f, 1.155f), {.319f, .111f, .155f}, c.dark);
    box(m, at(.457f, 1.155f), {.053f, .119f, .159f}, ivory);
    box(m, at(.339f, 1.250f), {.126f, .047f, .072f}, iron);
    rod(m, at(.271f, 1.288f), at(.452f, 1.288f), .044f, rubber, 7);
    rod(m, at(.449f, 1.288f), at(.458f, 1.288f), .033f, c.glass, 7);
    rod(m, at(.551f, 1.150f), at(.898f, 1.150f), .041f, iron, 8);
    rod(m, at(.561f, 1.150f), at(.676f, 1.150f), .062f, steel, 8);
    rod(m, at(.804f, 1.150f), at(.862f, 1.150f), .060f, c.trim, 8);
    muzzle(m, at(.940f, 1.150f), .062f, .082f, rubber, 8);
}

void launcher(Mesh& m, const Pose& p, Paint c) {
    auto at = [&](float x) { return p.at(x, 1.400f, .307f); };
    rod(m, at(-.546f), at(.809f), .113f, iron, 10);
    cone(m, at(-.679f), at(-.479f), .143f, .111f, rubber, 10);
    rod(m, at(-.685f), at(-.675f), .095f, bore, 10);
    rod(m, at(-.478f), at(-.374f), .120f, c.trim, 10);
    rod(m, at(-.368f), at(.077f), .124f, c.team, 10);
    rod(m, at(.061f), at(.162f), .135f, c.dark, 10);
    rod(m, at(.438f), at(.670f), .127f, c.team, 10);
    rod(m, at(.664f), at(.731f), .128f, ivory, 10);
    cone(m, at(.727f), at(.813f), .123f, .140f, rubber, 10);
    muzzle(m, at(.920f), .141f, .109f, c.dark, 10);
    bar(m, p.at(.221f, 1.096f, .300f), p.at(.267f, 1.310f, .307f), .081f, .100f, rubber);
    bar(m, p.at(.484f, 1.150f, .206f), p.at(.510f, 1.319f, .307f), .083f, .102f, steel);
    box(m, p.at(.349f, 1.430f, .189f), {.126f, .090f, .079f}, c.dark);
    rod(m, p.at(.280f, 1.480f, .171f), p.at(.486f, 1.480f, .171f), .055f, rubber, 8);
    rod(m, p.at(.484f, 1.480f, .171f), p.at(.493f, 1.480f, .171f), .039f, c.glass, 8);
    // Only the braced ability deploys the telescoping feet. Stowed, the pivot
    // is flush with the lower clamp and does not change the moving silhouette.
    const V pivot = p.at(.624f, 1.274f, .307f);
    rod(m, pivot - V{0.f, 0.f, .079f}, pivot + V{0.f, 0.f, .079f}, .048f, iron, 7);
    if (p.low) {
        for (float s : {-1.f, 1.f}) {
            const V top = pivot + V{0.f, 0.f, .057f * s};
            const V foot = {.799f, .045f, .300f + .238f * s};
            const V extension = top + (foot - top) * .63f;
            rod(m, top, extension, .032f, fabric, 6);
            rod(m, extension, foot, .022f, steel, 6);
            rod(m, extension + (top - extension) * .059f,
                extension + (foot - extension) * .024f, .037f, c.trim, 6);
            box(m, foot, {.124f, .090f, .099f}, rubber);
        }
    }
}

} // namespace

Mesh soldier(bool rocket, int side, int stride, bool kneel) {
    Mesh m;
    m.vertices.reserve(rocket ? 8600 : 7300);
    const Pose p = poseFor(stride, kneel);
    const Paint c = paint(side);
    leg(m, p, c, -1.f);
    leg(m, p, c, 1.f);
    cuirass(m, p, c, rocket);
    Pose head = p;
    if (rocket) head.shift.z -= .067f; // Room beside the launch rail.
    helmet(m, head, c, rocket);
    arms(m, p, c, rocket);
    if (rocket) launcher(m, p, c);
    else rifle(m, p, c);
    return m;
}

} // namespace forge::art
