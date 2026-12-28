#include "mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace forge::art {
namespace {

constexpr float tau = 6.28318530718f;
constexpr V up{0.f, 1.f, 0.f};
V spoke(float angle) { return {std::cos(angle), 0.f, std::sin(angle)}; }
float turn(int i, int n) { return tau * float(i) / float(n); }

// Folded blades share a high central vein and have independent left and right facets.
// A small cut in the leading edge of each palm leaflet opens the silhouette.
void blade(Mesh& m, V root, float angle, float reach, float rise, float bow,
           float width, Color bright, Color shade, int segments, bool split = false) {
    const V dir = spoke(angle);
    const V lateral{-dir.z, 0.f, dir.x};
    auto ridge = [&](float t) { return root + dir * (reach * t) + up * (t * (rise + 4.f * bow * (1.f - t))); };
    auto edge = [&](float t, float s, float f) {
        const float extent = width * std::sqrt(std::max(0.f, 4.f * t * (1.f - t))) * f;
        return ridge(t) + (lateral * s - up * .35f + dir * .29f) * extent;
    };
    for (int i = 0; i < segments; ++i) {
        const float a = float(i) / float(segments), b = float(i + 1) / float(segments);
        const float notch = split && i != 0 ? .59f : 1.f;
        quad(m, ridge(a), edge(a, 1.f, notch), edge(b, 1.f, 1.f), ridge(b), bright);
        quad(m, ridge(a), ridge(b), edge(b, -1.f, 1.f), edge(a, -1.f, notch), shade);
    }
}

void palm(Mesh& m, int variant) {
    const float v = float(variant);
    const float angle = .61f + 2.21f * v;
    const V lean = spoke(angle);
    const float height = 2.91f - .087f * v;
    auto spine = [&](float t) {
        return up * (t * height) + lean * (t * (.805f - .536f * t + .051f * v));
    };
    for (int i = 0; i < 6; ++i) {
        const float a = float(i) / 6.f, b = float(i + 1) / 6.f;
        const float r = .156f - .077f * a;
        cone(m, spine(a), spine(b + .003f), r, r - .017f, (i % 2) ? 0xad835e : 0xbc976b, 7);
        if (i > 0) cone(m, spine(a - .020f), spine(a + .011f), r + .015f, r + .005f, 0x805e46, 7);
    }
    for (int i = 0; i < 5; ++i)
        cone(m, spoke(angle + turn(i, 5)) * .213f + up * .029f, spine(.116f), .069f, .100f, 0x947151, 5);

    const V crown = spine(1.f);
    cone(m, spine(.901f), crown + up * .087f, .114f, .157f, 0x456c44, 7);
    for (int i = 0; i < 3; ++i) {
        const V fruit = crown + spoke(turn(i, 3) + angle) * .165f - up * .117f;
        orb(m, fruit, {.103f, .147f, .103f}, i == 1 ? 0x936441 : 0xb98b41, 5, 3);
    }

    // Long hanging fronds, a fresher upper whorl, then the narrow growing tips.
    for (int i = 0; i < 7; ++i) {
        const float a = angle + turn(i, 7);
        blade(m, crown, a, 1.39f + .146f * std::sin(4.f * a),
            -.615f - .202f * std::cos(3.f * a), .446f, .247f,
            i % 2 ? 0x3e9964 : 0x308b61, i % 2 ? 0x1a674c : 0x206d4d, 6, true);
    }
    for (int i = 0; i < 5; ++i) {
        const float a = angle + turn(i, 5) + .377f;
        blade(m, crown + up * .027f, a, 1.017f + .099f * std::sin(a),
            .131f + .145f * std::cos(2.f * a), .435f, .197f,
            i % 2 ? 0x75b65a : 0x5eaf67, 0x368759, 5, true);
    }
    for (int i = 0; i < 3; ++i)
        blade(m, crown + up * .036f, angle + turn(i, 3) + 1.f,
            .536f, .628f, .149f, .108f, 0x92c964, 0x509d54, 3);
}

void pine(Mesh& m, int variant) {
    const float v = float(variant);
    const float height = 3.69f - v * .155f;
    cone(m, {}, up * (height * .61f), .184f, .099f, 0x775943, 8);
    constexpr Color light[]{0x246553, 0x26785c, 0x368e67, 0x59a364};
    constexpr Color shade[]{0x1c5549, 0x21664f, 0x297b58, 0x3c9058};
    for (int level = 0; level < 4; ++level) {
        const float l = float(level);
        const float radius = (1.002f - l * .166f) * (1.f + .045f * v);
        const float h = height * (.167f + .157f * l);
        const V start = up * h;
        const V tip = up * (level == 3 ? height : h + height * .405f);
        const float phase = .741f * v + .384f * l;
        auto layer = [&](int i, bool shoulder) {
            const float a = phase + turn(i, 14);
            const float r = (i % 2 ? .745f : 1.f) + .059f * std::cos(a * 3.f);
            const float noise = .077f * std::sin(a * 2.f) + (i % 2 ? .121f : 0.f);
            const V radial = spoke(a) * (r * radius);
            return shoulder ? start + radial * .613f + up * (noise * .49f + .490f)
                            : start + radial + up * noise;
        };
        for (int i = 0; i < 14; ++i) {
            const int j = (i + 1) % 14;
            const V a = layer(i, false), b = layer(j, false), c = layer(i, true), d = layer(j, true);
            tri(m, start + up * .19f, a, b, 0x1b5044);
            quad(m, a, c, d, b, i % 2 ? shade[level] : light[level]);
            tri(m, c, tip, d, i % 3 ? light[level] : shade[level]);
        }
    }
}

void shrub(Mesh& m, int variant) {
    const float v = float(variant);
    cone(m, {}, up * .113f, .086f, .047f, 0x2d6245, 6);
    for (int layer = 0; layer < 3; ++layer) {
        const float h = float(layer);
        const int count = 8 - layer * 2;
        for (int i = 0; i < count; ++i) {
            const float a = turn(i, count) + v + h * .493f;
            blade(m, {0.f, .041f, 0.f}, a, .531f - h * .143f + .057f * std::sin(a * 3.f),
                .143f + h * .222f + .064f * std::cos(a * 2.f), .149f, .134f - h * .016f,
                layer == 0 ? 0x2d7556 : layer == 1 ? 0x499d65 : 0x87b959,
                layer == 0 ? 0x175744 : layer == 1 ? 0x277352 : 0x509154, 3);
        }
    }
    if (variant == 1) {
        for (int i = 0; i < 3; ++i) {
            const V center = up * (.48f + .086f * float(i)) + spoke(turn(i, 3)) * .157f;
            rod(m, {}, center, .014f, 0x567e45, 4);
            orb(m, center, {.051f, .093f, .051f}, 0xf69241, 5, 3);
        }
    }
}

// Broken rings of weathered limestone. Shared shoulders keep the upper facets planar
// while alternating heights create the stepped horizon of the coastal outcrops.
struct RockColors { Color foot, face, shade, rim, cap; };
constexpr RockColors limestone{0x80604f, 0xa88d77, 0x95816e, 0xc1a78b, 0xd8c6a8};
constexpr RockColors basalt{0x645449, 0x8f8078, 0x7a6d62, 0xada293, 0xc4b9a6};
constexpr RockColors ochre{0x775442, 0xab7754, 0x966648, 0xc99060, 0xe4b17b};
constexpr RockColors oreBed{0x514136, 0x735743, 0x614734, 0x977050, 0xb48653};
constexpr RockColors richBed{0x382e35, 0x574448, 0x473740, 0x81513f, 0x9e694c};

void rock(Mesh& m, V base, float rx, float rz, float height, float phase,
          const RockColors& colors, int count = 7) {
    auto point = [&](int index, int level) {
        constexpr float scales[]{1.f, .979f, .868f, .697f};
        constexpr float heights[]{0.f, .216f, .786f, .965f};
        const float a = turn(index, count) + phase;
        const float r = scales[level] * (.966f + .065f * std::sin(3.f * a + phase));
        const float y = heights[level] + (level == 0 ? 0.f :
            (level == 3 ? .034f * std::sin(a) : .057f * std::cos(a * 2.f + float(level))));
        return base + V{rx * r * std::cos(a), height * y, rz * r * std::sin(a)};
    };
    for (int i = 0; i < count; ++i) {
        const int j = (i + 1) % count;
        const V a = point(i, 0), b = point(j, 0), c = point(i, 1), d = point(j, 1);
        const V e = point(i, 2), f = point(j, 2), g = point(i, 3), h = point(j, 3);
        quad(m, a, c, d, b, colors.foot);
        quad(m, c, e, f, d, i % 3 ? colors.face : colors.shade);
        quad(m, e, g, h, f, i % 4 ? colors.rim : colors.face);
        tri(m, g, base + up * height, h, colors.cap);
    }
}

void outcrop(Mesh& m, int variant) {
    const float a = float(variant) * 1.533f;
    const V x = spoke(a), z = spoke(a + tau * .25f);
    const auto& main = variant == 1 ? basalt : limestone;
    const auto& secondary = variant == 2 ? ochre : basalt;
    rock(m, x * -.231f - z * .168f, .643f, .621f, .832f, a + .269f, main, 8);
    rock(m, x * .439f + z * .128f, .480f, .479f, .605f, a + .816f, main);
    rock(m, x * -.135f + z * .528f, .403f, .396f, .376f, a + .112f, secondary);
    rock(m, x * .363f - z * .457f, .330f, .337f, .484f, a + .313f, secondary, 6);
    rock(m, x * -.653f + z * .294f, .235f, .252f, .305f, a + .391f, main, 6);
    for (int i = 0; i < 6; ++i) {
        const float theta = a + .223f + turn(i, 6);
        const float radius = i % 2 ? .125f : .183f;
        rock(m, spoke(theta) * (1.f - radius), radius, radius, radius * 1.18f,
             theta, i % 2 ? secondary : main, 5);
    }
}

void stone(Mesh& m, int variant) {
    const float v = float(variant);
    rock(m, {}, .388f + v * .033f, .351f - v * .034f, .289f + v * .051f,
         .207f + v, variant == 1 ? basalt : limestone);
    rock(m, {-.238f, 0.f, .232f}, .176f, .135f, .135f, .82f + v, basalt, 5);
    rock(m, {.239f, 0.f, -.204f}, .150f, .148f, .191f, .209f + v, limestone, 5);
}

// Gold veins have a deep amber root, bright body and sharply terminated white-gold tips.
// Lean and an asymmetric crown keep the individual facets legible in an overhead view.
void crystal(Mesh& m, V base, float radius, float height, float phase, float lean, bool rich) {
    constexpr Color normalFaces[]{0xf0a21a, 0xffc430, 0xdb7510, 0xf79b13, 0xffbf1e, 0xbb5f13};
    constexpr Color richFaces[]{0xffba08, 0xffe049, 0xf59010, 0xffcb0c, 0xffdf27, 0xe4880a};
    const V axis = spoke(phase);
    const V tip = base + up * height + axis * (lean + .19f * radius);
    const V shoulder = base + up * (.715f * height) + axis * (.735f * lean);
    auto low = [&](int i) { return base + spoke(phase + turn(i, 6)) * (.827f * radius); };
    auto mid = [&](int i) {
        const float a = turn(i, 6);
        return shoulder + spoke(phase + a) * radius + up * (.110f * height * std::sin(a));
    };
    for (int i = 0; i < 6; ++i) {
        const int j = (i + 1) % 6;
        const Color face = rich ? richFaces[i] : normalFaces[i];
        const Color cap = i % 3 == 0 ? (rich ? 0xfffce7 : 0xffef92)
                        : i % 2 ? (rich ? 0xffed82 : 0xffcf30) : (rich ? 0xffdb2f : 0xffae13);
        quad(m, low(i), mid(i), mid(j), low(j), face);
        tri(m, mid(i), tip, mid(j), cap);
    }
}

void deposit(Mesh& m, int variant, bool rich) {
    const float phase = .261f + float(variant) * 2.191f;
    const RockColors& bed = rich ? richBed : oreBed;
    rock(m, {}, .985f, .998f, .157f, phase, bed, 11);
    const int count = rich ? 9 : 7;
    for (int i = 0; i < count; ++i) {
        const float a = turn(i, count) + phase;
        const float r = .191f + .039f * std::cos(3.f * a + phase);
        const V base = spoke(a) * (.511f + .052f * std::cos(a * 3.f));
        crystal(m, base + up * .038f, r, .374f + .106f * std::sin(a * 2.f) + (rich ? .054f : 0.f),
                a, .221f, rich);
        const float gap = a + turn(1, count) * .5f;
        rock(m, spoke(gap) * .773f, .185f, .178f, .162f + .036f * std::sin(gap), gap, bed, 5);
        if (rich)
            crystal(m, spoke(gap) * .694f + up * .075f, .098f, .232f, gap, .168f, true);
    }
    for (int i = 0; i < 3; ++i) {
        const float a = phase + turn(i, 3) + .376f;
        crystal(m, spoke(a) * .226f + up * .075f, rich ? .220f : .204f,
                .435f + float(i) * .057f, a, .116f, rich);
    }
    crystal(m, up * .102f, rich ? .259f : .208f, rich ? .627f : .555f, phase, .047f, rich);
}

void reeds(Mesh& m, int variant) {
    const float v = float(variant);
    for (int i = 0; i < 13; ++i) {
        const float a = turn(i, 13) + v;
        const V root = spoke(a) * (.128f + .058f * std::sin(a * 3.f));
        blade(m, root, a, .195f + .118f * std::sin(a * 4.f),
              .475f + .187f * std::cos(5.f * a), .159f, .043f,
              i % 2 ? 0x82b95e : 0x539952, 0x39794b, 2);
        if (i % 4 == 1) {
            const V tip = root + spoke(a) * .089f + up * (.662f + .129f * std::cos(a));
            rod(m, root, tip, .015f, 0x688f4d, 4);
            cone(m, tip - up * .015f, tip + up * .183f, .036f, .024f, 0xb68046, 5);
        }
    }
}

void cargo(Mesh& m, int variant) {
    constexpr Color panels[]{0x596672, 0x2f7379, 0xc9772c};
    constexpr Color frame = 0x364655;
    constexpr Color latch = 0xffc653;
    bevel(m, {0.f, .050f, 0.f}, {.946f, .100f, .676f}, .051f, frame);
    bevel(m, {0.f, .279f, 0.f}, {.896f, .420f, .631f}, .039f, panels[variant]);
    bevel(m, {0.f, .490f, 0.f}, {.950f, .099f, .677f}, .045f, frame, .024f);
    bevel(m, {0.f, .543f, 0.f}, {.790f, .028f, .553f}, .041f, panels[variant]);
    for (float s : {-1.f, 1.f}) {
        const float x = s * .318f;
        box(m, {x, .295f, 0.f}, {.099f, .558f, .691f}, frame);
        for (float f : {-1.f, 1.f})
            box(m, {x, .435f, .354f * f}, {.121f, .091f, .030f}, latch);
        box(m, {s * .450f, .282f, 0.f}, {.022f, .144f, .329f}, frame);
        box(m, {s * .462f, .261f, 0.f}, {.024f, .053f, .231f}, 0x192832);
    }
    box(m, {0.f, .559f, 0.f}, {.275f, .016f, .093f}, 0xffecb0);
    box(m, {0.f, .420f, .323f}, {.177f, .046f, .038f}, 0xd1c7ac);
}

void beacon(Mesh& m, int variant) {
    constexpr Color steel = 0x344958;
    constexpr Color stripe = 0xf9ebce;
    constexpr Color orange = 0xe96c2c;
    constexpr Color lamps[]{0x72fff0, 0xffc345, 0xff7151};
    cone(m, {}, up * .166f, .361f, .323f, steel, 8);
    rod(m, up * .162f, up * .246f, .302f, 0x83909a, 8);
    cone(m, up * .241f, up * 1.057f, .191f, .115f, orange, 8);
    cone(m, up * .465f, up * .699f, .179f, .156f, stripe, 8);
    cone(m, up * .893f, up * 1.034f, .141f, .126f, stripe, 8);
    cone(m, up * 1.014f, up * 1.142f, .162f, .243f, steel, 8);
    rod(m, up * 1.136f, up * 1.205f, .235f, orange, 8);
    rod(m, up * 1.200f, up * 1.455f, .157f, lamps[variant], 8);
    rod(m, up * 1.302f, up * 1.349f, .165f, 0xfffce1, 8);
    for (int i = 0; i < 4; ++i) {
        const V center = spoke(turn(i, 4) + .782f) * .186f;
        rod(m, center + up * 1.191f, center + up * 1.474f, .022f, steel, 5);
    }
    cone(m, up * 1.448f, up * 1.568f, .259f, .098f, steel, 8);
    rod(m, up * 1.557f, up * 1.629f, .071f, orange, 6);
}

} // namespace

Mesh scenery(Scenery kind, int variant) {
    Mesh m;
    m.vertices.reserve(2400);
    variant = (variant % 3 + 3) % 3;
    switch (kind) {
        case Scenery::Palm: palm(m, variant); break;
        case Scenery::Pine: pine(m, variant); break;
        case Scenery::Bush: shrub(m, variant); break;
        case Scenery::Outcrop: outcrop(m, variant); break;
        case Scenery::Stone: stone(m, variant); break;
        case Scenery::Ore: deposit(m, variant, false); break;
        case Scenery::RichOre: deposit(m, variant, true); break;
        case Scenery::Reeds: reeds(m, variant); break;
        case Scenery::Crate: cargo(m, variant); break;
        case Scenery::Beacon: beacon(m, variant); break;
    }
    return m;
}

} // namespace forge::art
