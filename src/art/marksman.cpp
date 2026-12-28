#include "mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace forge::art {
namespace {

constexpr Color mask = 0x11232d, suit = 0x263d48, mantle = 0x365264;
constexpr Color cheek = 0x476577, steel = 0x89a2ab, white = 0xeeeacf;
constexpr Color sight = 0xffb74b;
constexpr std::array<float, 2> sides{-1.f, 1.f};

struct Stance {
    bool placed;
    float stride;
    V hip, chest;
    V at(float x, float y, float z) const { return chest + V{x, y, z}; }
};

void boots(Mesh& m, Paint c, const Stance& p) {
    for (float s : sides) {
        const bool brace = p.placed && s > 0.f;
        const float phase = -s * p.stride;
        const float z = s * (p.placed ? .180f : .149f);
        const float lift = std::max(0.f, -phase) * .065f;
        const float x = p.placed ? (brace ? -.327f : .368f)
                      : phase != 0.f ? .247f * phase - .048f : -.022f - .102f * s;
        const V ankle{x, .141f + lift, z};
        const V knee = p.placed ? (brace ? V{.071f, .118f, z} : V{.314f, .453f, z})
                                : V{x * .48f + .062f + lift, .424f + .51f * lift, z};
        const V hip = p.hip + V{0.f, 0.f, .133f * s};
        if (brace) {
            bar(m, {x - .074f, .033f, z}, {x - .159f, .264f, z}, .183f, .072f, mask);
            bar(m, {x - .015f, .058f, z}, {x - .092f, .239f, z}, .175f, .133f, cheek);
            box(m, {x, .049f, z}, {.136f, .098f, .184f}, mask);
        } else {
            bevel(m, {x + .054f, .031f + lift, z}, {.348f, .062f, .187f}, .040f, mask);
            bevel(m, {x + .049f, .113f + lift, z}, {.310f, .132f, .179f}, .029f, suit, .024f);
            bevel(m, {x + .142f, .121f + lift, z}, {.142f, .119f, .183f}, .029f, c.dark, .019f);
        }
        bar(m, hip, knee, .168f, .198f, suit);
        bar(m, hip + (knee - hip) * .18f + V{0.f, 0.f, .086f * s},
               hip + (knee - hip) * .68f + V{0.f, 0.f, .086f * s}, .051f, .138f, c.dark);
        bar(m, ankle, knee, .149f, .145f, mask);
        const V guard = brace ? V{0.f, -.057f, 0.f} : V{.059f, 0.f, 0.f};
        bar(m, ankle + (knee - ankle) * .089f + guard,
               ankle + (knee - ankle) * .736f + guard, .152f, .099f, cheek);
        rod(m, knee - V{0, 0, .092f}, knee + V{0, 0, .092f}, .095f, mask, 8);
        bevel(m, knee + V{.071f, 0, 0}, {.110f, .186f, .172f}, .032f, c.team, .026f);
        box(m, knee + V{.127f, .017f, 0}, {.011f, .029f, .111f}, steel);
    }
}

// The brim projects beyond a recessed, dark face. Crown bands and a single large
// rangefinder keep this silhouette distinct from the line infantry's flat helmets.
void hood(Mesh& m, Paint c, const Stance& p) {
    const auto ring = [&](float x, float rear, float y, float w) {
        return std::array<V, 8>{{p.at(x, y, -.64f * w), p.at(x - .081f, y, -w),
            p.at(rear + .074f, y, -w), p.at(rear, y, -.57f * w), p.at(rear, y, .57f * w),
            p.at(rear + .074f, y, w), p.at(x - .081f, y, w), p.at(x, y, .64f * w)}};
    };
    auto a = ring(.183f, -.256f, 1.274f, .212f);
    auto join = [&](const auto& b, Color sidesColor, Color front, Color edge) {
        for (int i = 0; i < 8; ++i) {
            const int j = (i + 1) % 8;
            const Color color = i == 7 ? front : (i == 0 || i == 6) ? edge : sidesColor;
            quad(m, a[i], a[j], b[j], b[i], color);
        }
        a = b;
    };
    for (int i = 1; i < 7; ++i) tri(m, a[0], a[i + 1], a[i], suit);
    join(ring(.220f, -.282f, 1.411f, .257f), c.dark, mask, c.team);
    join(ring(.224f, -.222f, 1.571f, .264f), c.team, mask, c.dark);
    join(ring(.332f, -.216f, 1.606f, .252f), c.dark, mask, c.dark);
    join(ring(.298f, -.202f, 1.656f, .237f), c.light, c.light, c.light);
    join(ring(.092f, -.153f, 1.749f, .141f), c.team, c.team, c.team);
    for (int i = 1; i < 7; ++i) tri(m, a[0], a[i], a[i + 1], c.team);

    bar(m, p.at(-.132f, 1.750f, 0), p.at(.096f, 1.750f, 0), .065f, .015f, white);
    bar(m, p.at(.093f, 1.752f, 0), p.at(.290f, 1.662f, 0), .064f, .014f, white);
    rod(m, p.at(.214f, 1.492f, .076f), p.at(.257f, 1.492f, .076f), .077f, cheek, 9);
    rod(m, p.at(.252f, 1.492f, .076f), p.at(.270f, 1.492f, .076f), .059f, sight, 9);
    box(m, p.at(.230f, 1.494f, -.073f), {.026f, .041f, .092f}, c.glass);
    bevel(m, p.at(.119f, 1.328f, 0.f), {.236f, .143f, .320f}, .047f, suit, .020f);
    for (float s : sides)
        bar(m, p.at(.121f, 1.308f, s * .163f), p.at(.234f, 1.345f, 0.f), .047f, .055f, mantle);
}

void cape(Mesh& m, Paint c, const Stance& p) {
    // Folded panels fan out behind the knees and follow the trailing foot.
    using Pleat = std::array<V, 9>;
    auto pleats = [&](float t) {
        Pleat a;
        for (int i = 0; i < 9; ++i) {
            const float u = float(i - 4) * .25f, edge = std::abs(u);
            const float ripple = i % 2 ? .039f : -.024f;
            const float back = p.placed ? -.558f : -.435f - .038f * std::abs(p.stride);
            const float hem = .479f + .142f * edge + .053f * u + .034f * p.stride * u;
            const V neck = p.at(-.257f + .118f * edge, 1.280f - .032f * edge, .339f * u);
            const V lower = p.at(back + .151f * edge + ripple, hem, .411f * u - .031f * p.stride);
            a[i] = neck + (lower - neck) * t;
        }
        return a;
    };
    auto a = pleats(0);
    for (float t : {.47f, .78f, .850f, 1.f}) {
        const auto b = pleats(t);
        const Color stripe = t == .850f ? c.light : c.dark;
        for (int i = 0; i < 8; ++i) {
            const Color fabric = t == .850f ? c.team : (i % 2 ? suit : mantle);
            const Color fabricColor = i == 0 || i == 7 ? stripe : fabric;
            const V inner{.022f, 0.f, 0.f};
            quad(m, a[i], b[i], b[i + 1], a[i + 1], fabricColor);
            quad(m, a[i] + inner, a[i + 1] + inner, b[i + 1] + inner, b[i] + inner, suit);
            if (t == 1.f) quad(m, b[i], b[i] + inner, b[i + 1] + inner, b[i + 1], c.dark);
            if (t == .47f) quad(m, a[i], a[i + 1], a[i + 1] + inner, a[i] + inner, suit);
        }
        const V d{.022f, 0, 0};
        quad(m, a[0], a[0] + d, b[0] + d, b[0], stripe);
        quad(m, a[8], b[8], b[8] + d, a[8] + d, stripe);
        a = b;
    }
}

void jacket(Mesh& m, Paint c, const Stance& p) {
    bevel(m, p.hip, {.340f, .197f, .391f}, .054f, suit, .020f);
    bar(m, p.hip, p.at(-.010f, 1.152f, 0.f), .351f, .309f, mask);
    bevel(m, p.at(-.011f, 1.051f, 0.f), {.371f, .352f, .407f}, .041f, c.dark, .027f);
    bevel(m, p.at(.040f, 1.143f, 0.f), {.314f, .229f, .442f}, .053f, c.team, .032f);
    bevel(m, p.at(-.055f, 1.262f, 0), {.331f, .137f, .399f}, .059f, suit, .025f);
    bar(m, p.at(.203f, 1.212f, -.166f), p.at(.181f, .913f, .154f), .047f, .086f, suit);
    for (int i = -1; i <= 1; ++i)
        box(m, p.hip + V{.150f, .067f, float(i) * .127f}, {.104f, .127f, .118f}, cheek);
    for (float s : sides) {
        const V shoulder = p.at(0.f, 1.162f, s * .268f);
        const V elbow = s < 0.f ? p.at(.268f, .849f, -.175f) : p.at(.051f, .867f, .322f);
        const V hand = s < 0.f ? p.at(.572f, 1.069f, .117f) : p.at(.241f, 1.029f, .152f);
        bar(m, shoulder, elbow, .137f, .149f, suit);
        rod(m, elbow - V{0, 0, .072f}, elbow + V{0, 0, .072f}, .073f, cheek, 7);
        bar(m, elbow, hand, .117f, .115f, suit);
        bar(m, elbow + (hand - elbow) * .403f, elbow + (hand - elbow) * .873f, .136f, .144f, c.team);
        bevel(m, hand, {.151f, .142f, .140f}, .030f, mask, .028f);
        bevel(m, shoulder, {.302f, .213f, .235f}, .047f, mantle, .031f);
        bevel(m, shoulder + V{-.030f, .075f, s * .028f}, {.327f, .125f, .239f}, .042f, c.team, .022f);
        box(m, shoulder + V{-.013f, .137f, s * .036f}, {.077f, .019f, .171f}, white);
    }
}

void longRifle(Mesh& m, Paint c, const Stance& p) {
    const auto at = [&](float x, float y = 1.170f) { return p.at(x, y, .145f); };
    bar(m, at(.047f, 1.151f), at(.264f), .097f, .115f, suit);
    bar(m, at(.217f, .969f), at(.280f, 1.136f), .066f, .093f, mask);
    bevel(m, at(.370f), {.410f, .156f, .144f}, .031f, mask, .019f);
    box(m, at(.415f, 1.061f), {.117f, .183f, .101f}, cheek);
    box(m, at(.517f), {.329f, .115f, .150f}, c.dark);
    box(m, at(.537f), {.063f, .124f, .157f}, white);
    rod(m, at(.648f), at(1.258f), .037f, steel, 8);
    rod(m, at(.642f), at(.885f), .058f, suit, 8);
    rod(m, at(1.162f), at(1.478f), .071f, mask, 10);
    rod(m, at(1.177f), at(1.231f), .077f, c.team, 10);
    rod(m, at(1.429f), at(1.457f), .074f, steel, 10);
    rod(m, at(1.471f), at(1.483f), .039f, 0x070f18, 10);

    box(m, at(.447f, 1.263f), {.164f, .080f, .093f}, cheek);
    rod(m, at(.306f, 1.332f), at(.728f, 1.332f), .059f, mask, 9);
    cone(m, at(.547f, 1.332f), at(.674f, 1.332f), .065f, .098f, c.team, 10);
    rod(m, at(.670f, 1.332f), at(.753f, 1.332f), .096f, mask, 10);
    rod(m, at(.746f, 1.332f), at(.759f, 1.332f), .071f, sight, 10);
    box(m, at(.429f, 1.399f), {.076f, .066f, .081f}, steel);

    if (!p.placed) return;
    const V joint = at(.810f, 1.117f);
    rod(m, joint - V{0, 0, .082f}, joint + V{0, 0, .082f}, .041f, c.dark, 7);
    for (float s : sides) {
        const V top = joint + V{0, 0, s * .051f};
        const V pad{.999f, .034f, .145f + s * .237f};
        const V stop = top + (pad - top) * .665f;
        rod(m, top, stop, .028f, suit, 6);
        rod(m, stop + (top - stop) * .045f, pad, .017f, steel, 6);
        box(m, pad, {.111f, .068f, .081f}, mask);
    }
}

} // namespace

Mesh marksman(int side, int stride, bool kneel) {
    Mesh m;
    m.vertices.reserve(8700);
    const float phase = kneel ? 0.f : float(std::clamp(stride, -1, 1));
    const float walk = std::abs(phase);
    const Stance p{kneel, phase,
        {kneel ? -.087f : -.030f, kneel ? .438f : .738f - walk * .039f, 0.f},
        {kneel ? .071f : walk * .034f, kneel ? -.300f : -walk * .039f, -.016f * phase}};
    const Paint c = paint(side);
    boots(m, c, p);
    jacket(m, c, p);
    cape(m, c, p);
    hood(m, c, p);
    longRifle(m, c, p);
    return m;
}

} // namespace forge::art
