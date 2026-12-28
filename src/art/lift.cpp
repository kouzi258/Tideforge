#include "mesh.hpp"

#include <array>
#include <cmath>
#include <initializer_list>

namespace forge::art {
namespace {

// Twin lift ducts fit around the entire cabin. No weapons or weapon sockets.
constexpr Color black = 0x0d202c, carbon = 0x233440, iron = 0x405868;
constexpr Color graphite = 0x354957, amber = 0xff9027;
constexpr Color steel = 0x728b9b, pearl = 0xd0d9d7, cream = 0xfff2d5;
constexpr Color yellow = 0xffb637, orange = 0xf47429, beacon = 0xffe586;
constexpr Color lit = 0x57ffd3, dim = 0x355468;
constexpr float circle = 6.28318530718f;
constexpr std::array<float, 2> mirror{-1.f, 1.f};

struct Station { float x, half, floor, ceiling; };
using Rim = std::array<V, 8>;

Rim profile(Station f) {
    const float h = f.ceiling - f.floor, x = f.x, z = f.half;
    return {{{x, f.floor, -.71f * z}, {x, f.floor + h * .191f, -z},
             {x, f.floor + h * .724f, -z}, {x, f.ceiling, -.689f * z},
             {x, f.ceiling, .689f * z}, {x, f.floor + h * .724f, z},
             {x, f.floor + h * .191f, z}, {x, f.floor, .71f * z}}};
}

void body(Mesh& m, std::initializer_list<Station> sections, Color skirt,
          Color flank, Color shoulder, Color roof) {
    const Color colors[]{skirt, flank, shoulder, roof, shoulder, flank, skirt, skirt};
    auto cut = sections.begin();
    Rim a = profile(*cut++);
    for (int j = 1; j < 7; ++j) tri(m, a[0], a[j + 1], a[j], flank);
    for (; cut != sections.end(); ++cut) {
        const auto b = profile(*cut);
        for (int j = 0; j < 8; ++j) {
            const int k = (j + 1) % 8;
            quad(m, a[j], a[k], b[k], b[j], colors[j]);
        }
        a = b;
    }
    for (int j = 1; j < 7; ++j) tri(m, a[0], a[j], a[j + 1], flank);
}

// The leading edge of each blade pitches up, with opposite handedness in the other duct.
void impeller(Mesh& m, V axis, float s) {
    for (int i = 0; i < 10; ++i) {
        const float phase = circle * float(i) / 10.f;
        auto crossSection = [&](float radius, float sweep, float width, float pitch) {
            auto point = [&](float side, float lift) {
                const float a = phase + sweep * s + side * width;
                return axis + V{radius * std::cos(a), 1.462f + lift - side * pitch * s,
                                radius * std::sin(a)};
            };
            return std::array<V, 4>{{point(-1, 0), point(1, 0), point(1, -.032f), point(-1, -.032f)}};
        };
        auto a = crossSection(.106f, 0.f, .273f, .015f);
        quad(m, a[3], a[2], a[1], a[0], carbon);
        for (int j = 0; j < 2; ++j) {
            const auto b = j ? crossSection(.597f, -.287f, .166f, .054f)
                             : crossSection(.398f, -.093f, .222f, .041f);
            quad(m, a[0], a[1], b[1], b[0], j ? steel : iron);
            quad(m, a[1], a[2], b[2], b[1], s < 0 ? pearl : carbon);
            quad(m, a[2], a[3], b[3], b[2], iron);
            quad(m, a[3], a[0], b[0], b[3], s > 0 ? pearl : carbon);
            a = b;
        }
        quad(m, a[0], a[1], a[2], a[3], yellow);
    }
    for (int i = 0; i < 3; ++i) {
        const float a = circle * float(i) / 3.f;
        const V radial{std::cos(a), 0, std::sin(a)};
        bar(m, axis + radial * .095f + V{0, 1.237f, 0},
            axis + radial * .656f + V{0, 1.198f, 0}, .091f, .071f, iron);
    }
}

void duct(Mesh& m, Paint p, float s) {
    const V axis{.056f, 0.f, 1.520f * s};
    constexpr int segments = 24;
    // Circular cross section sweeps continuously around a genuinely open duct.
    constexpr float radius[]{.617f, .759f, .830f, .830f, .783f, .666f, .611f, .611f};
    constexpr float level[]{1.112f, 1.143f, 1.246f, 1.488f, 1.601f, 1.645f, 1.556f, 1.212f};
    auto at = [&](int index, int ring) {
        const float a = circle * float(index % segments) / float(segments);
        return axis + V{radius[ring] * std::cos(a), level[ring], radius[ring] * std::sin(a)};
    };
    for (int i = 0; i < segments; ++i) {
        const int j = i + 1;
        const int k = i % 12;
        const bool white = k == 1 || k == 10;
        const bool caution = k == 0 || k == 11;
        const Color stripe = white ? cream : caution ? p.dark : p.team;
        const Color crown = white ? cream : caution ? yellow : p.team;
        const Color pattern[]{iron, p.dark, stripe, white ? pearl : p.light,
                              crown, pearl, black, iron};
        for (int r = 0; r < 8; ++r) {
            const int n = (r + 1) % 8;
            quad(m, at(i, r), at(i, n), at(j, n), at(j, r), pattern[r]);
        }
    }
    impeller(m, axis, s);
    const auto hub = [&](float y) { return axis + V{0, y, 0}; };
    cone(m, hub(1.106f), hub(1.264f), .104f, .172f, iron, 10);
    rod(m, hub(1.246f), hub(1.544f), .182f, carbon, 10);
    cone(m, hub(1.536f), hub(1.645f), .166f, .112f, p.team, 10);
    rod(m, hub(1.639f), hub(1.663f), .089f, p.trim, 10);

    // Twin shoulder spars, hydraulic mandrels and position lights.
    for (float q : mirror) {
        const float x = axis.x + .337f * q;
        bar(m, {x, 1.375f, .488f * s}, {x + .058f * q, 1.376f, .915f * s},
            .261f, .272f, p.dark);
        bar(m, {x, 1.507f, .529f * s}, {x + .023f * q, 1.512f, .861f * s},
            .167f, .059f, steel);
        box(m, {x, 1.540f, .616f * s}, {.177f, .044f, .098f}, cream);
        box(m, {axis.x + .085f * q, 1.606f, 2.261f * s}, {.133f, .081f, .088f},
            q > 0.f ? beacon : orange);
    }
}

void landingFoot(Mesh& m, Paint p, float x, float s) {
    const float z = .700f * s;
    bevel(m, {x, .060f, z}, {.591f, .120f, .277f}, .062f, black, .021f);
    bevel(m, {x, .120f, z}, {.480f, .087f, .236f}, .052f, steel, .025f);
    bar(m, {x - .070f, .127f, z}, {x + .105f, .423f, .564f * s}, .119f, .119f, pearl);
    bar(m, {x + .103f, .141f, z}, {x - .118f, .363f, .648f * s}, .125f, .127f, carbon);
    bevel(m, {x, .387f, .633f * s}, {.602f, .260f, .365f}, .081f, p.dark, .054f);
    box(m, {x, .389f, .818f * s}, {.207f, .052f, .018f}, yellow);
}

void stern(Mesh& m, Paint p) {
    // Upper and lower doors separate at the cream line on the reinforced rear ramp.
    bevel(m, {-2.248f, .822f, 0}, {.184f, .723f, 1.057f}, .048f, carbon, .040f);
    box(m, {-2.346f, .807f, 0}, {.048f, .537f, .854f}, steel);
    for (float y : {.623f, .750f, .966f})
        box(m, {-2.371f, y, 0}, {.039f, .072f, .808f}, graphite);
    box(m, {-2.376f, .864f, 0}, {.035f, .049f, .827f}, cream);
    for (float s : mirror) {
        const float z = .563f * s;
        bevel(m, {-2.165f, .890f, z}, {.362f, .687f, .177f}, .041f, p.team, .047f);
        box(m, {-2.353f, 1.031f, z}, {.041f, .074f, .110f}, orange);
        bar(m, {-1.577f, 1.068f, .462f * s}, {-1.914f, 1.169f, 1.065f * s},
            .469f, .197f, p.dark);

        // Twin canted fins cap the rear corners of the lift platform.
        auto cut = [&](float t) {
            const float fore = -1.389f - .535f * t;
            const float back = -2.066f - .382f * t;
            const float y = 1.057f + 1.041f * t;
            const float center = (.893f + .177f * t) * s;
            const float half = .087f - .028f * t;
            return std::array<V, 4>{{{fore, y, center + half}, {fore, y, center - half},
                                     {back, y, center - half}, {back, y, center + half}}};
        };
        auto a = cut(0);
        quad(m, a[3], a[2], a[1], a[0], carbon);
        for (float t : {.628f, .802f, 1.f}) {
            auto b = cut(t);
            const Color color = t < .7f ? p.team : t < .91f ? cream : p.dark;
            for (int i = 0; i < 4; ++i) {
                const int j = (i + 1) % 4;
                quad(m, a[i], a[j], b[j], b[i], i == 2 ? iron : color);
            }
            a = b;
        }
        quad(m, a[0], a[1], a[2], a[3], p.light);
    }
}

void bridge(Mesh& m, Paint p) {
    body(m, {{.877f, .487f, 1.078f, 1.739f}, {1.302f, .697f, .969f, 1.832f},
             {1.701f, .679f, .899f, 1.745f}, {2.115f, .544f, .808f, 1.467f},
             {2.354f, .376f, .801f, 1.011f}},
         carbon, 0x154559, 0x297f97, 0x5ac5dd);
    body(m, {{.793f, .562f, 1.352f, 1.723f}, {1.291f, .639f, 1.588f, 1.871f},
             {1.559f, .591f, 1.676f, 1.810f}},
         p.dark, p.team, p.light, p.team);
    bar(m, {1.514f, 1.798f, 0}, {1.700f, 1.751f, 0}, .092f, .049f, carbon);
    bar(m, {1.698f, 1.751f, 0}, {2.112f, 1.477f, 0}, .092f, .051f, carbon);
    bar(m, {2.106f, 1.485f, 0}, {2.358f, 1.011f, 0}, .092f, .051f, carbon);
    bevel(m, {2.303f, .773f, 0}, {.288f, .211f, .853f}, .077f, carbon, .041f);
    for (float s : mirror) {
        // Recessed twin landing lamps, a protective cheek and a yellow service latch.
        box(m, {2.441f, .782f, .236f * s}, {.031f, .102f, .186f}, beacon);
        bevel(m, {1.607f, .762f, .658f * s}, {.829f, .307f, .266f}, .081f, p.team, .066f);
        box(m, {1.571f, .745f, .803f * s}, {.333f, .131f, .047f}, cream);
        box(m, {1.882f, .756f, .792f * s}, {.092f, .083f, .032f}, orange);
        bar(m, {1.650f, 1.068f, .691f * s}, {1.548f, 1.548f, .697f * s},
            .056f, .077f, carbon);
    }
}

void sideHatch(Mesh& m, Paint p, float s, bool loaded) {
    // The side hatch is flanked by armored vertical ribs and sits below the duct hinges.
    bevel(m, {-.140f, .861f, .756f * s}, {1.611f, .865f, .145f}, .051f, carbon, .034f);
    for (float q : mirror) {
        const float center = -.140f + q * .344f;
        box(m, {center, .875f, .822f * s}, {.677f, .710f, .085f}, p.team);
        box(m, {center, 1.008f, .865f * s}, {.498f, .250f, .027f}, black);
        box(m, {center, 1.012f, .877f * s}, {.408f, .163f, .025f}, loaded ? 0x309b96 : 0x245669);
        box(m, {center, .687f, .868f * s}, {.660f, .104f, .021f}, pearl);
        box(m, {center - .258f * q, .810f, .880f * s}, {.057f, .120f, .043f}, iron);
        bevel(m, {-.140f + .808f * q, .852f, .802f * s}, {.130f, .926f, .133f}, .031f,
              p.dark, .028f);
    }
    box(m, {-.140f, .465f, .838f * s}, {1.443f, .087f, .159f}, steel);
    box(m, {-.140f, .463f, .919f * s}, {.922f, .041f, .026f}, loaded ? lit : amber);
    for (int i = 0; i < 3; ++i)
        box(m, {-.422f + .275f * float(i), 1.219f, .873f * s}, {.197f, .055f, .027f}, loaded ? lit : dim);
}

void boardingPanel(Mesh& m, Paint p, bool loaded) {
    // One signal split into three lenses, lit together regardless of passenger count.
    bevel(m, {-.132f, 1.619f, 0}, {1.514f, .156f, 1.078f}, .132f, p.dark, .042f);
    bevel(m, {-.132f, 1.704f, 0}, {1.253f, .075f, .884f}, .074f, carbon, .027f);
    for (int i = -1; i <= 1; ++i) {
        const float x = -.132f + .362f * float(i);
        bevel(m, {x, 1.742f, 0}, {.301f, .052f, .744f}, .051f, loaded ? 0x27a887 : black, .014f);
        bevel(m, {x, 1.767f, 0}, {.223f, .036f, .661f}, .039f, loaded ? lit : dim, .013f);
    }
    for (float s : mirror) {
        bar(m, {-.784f, 1.704f, .406f * s}, {.523f, 1.704f, .406f * s}, .041f, .054f, steel);
        box(m, {.420f, 1.697f, .475f * s}, {.168f, .057f, .065f}, p.trim);
        box(m, {-.705f, 1.697f, .475f * s}, {.168f, .057f, .065f}, cream);
        bevel(m, {-1.248f, 1.555f, .286f * s}, {.473f, .159f, .293f}, .048f, carbon, .033f);
        for (int j = 0; j < 4; ++j)
            box(m, {-1.396f + .096f * float(j), 1.638f, .286f * s},
                {.044f, .040f, .234f}, steel);
        rod(m, {.759f, 1.532f, .412f * s}, {.759f, 1.694f, .412f * s}, .109f, iron, 8);
        cone(m, {.759f, 1.682f, .412f * s}, {.759f, 1.793f, .412f * s}, .091f, .065f, orange, 8);
        rod(m, {.759f, 1.787f, .412f * s}, {.759f, 1.814f, .412f * s}, .058f, beacon, 8);
    }
}

} // namespace

Mesh lift(int side, bool loaded) {
    Mesh m;
    m.vertices.reserve(15000);
    const Paint p = paint(side);
    body(m, {{-2.279f, .542f, .491f, 1.208f}, {-1.566f, .744f, .318f, 1.456f},
             {-1.048f, .775f, .278f, 1.601f}, {.909f, .775f, .288f, 1.609f},
             {1.357f, .759f, .318f, 1.424f}, {1.997f, .697f, .390f, 1.143f},
             {2.374f, .394f, .500f, 1.019f}},
         graphite, p.dark, p.team, p.team);
    bevel(m, {-.203f, .286f, 0}, {2.951f, .266f, 1.246f}, .171f, graphite, .058f);
    bevel(m, {-.169f, .172f, 0}, {2.397f, .073f, .899f}, .121f, carbon);
    // Recessed cargo floor rails follow the two sides of the reinforced belly.
    for (float s : mirror) {
        box(m, {-.169f, .139f, .233f * s}, {2.175f, .038f, .310f}, iron);
        box(m, {-.169f, .121f, .314f * s}, {2.082f, .026f, .044f}, steel);
        for (float x : {-.943f, -.169f, .605f})
            box(m, {x, .119f, .171f * s}, {.111f, .030f, .092f}, loaded ? lit : amber);
    }
    bridge(m, p);
    stern(m, p);
    boardingPanel(m, p, loaded);
    for (float s : mirror) {
        sideHatch(m, p, s, loaded);
        landingFoot(m, p, 1.267f, s);
        landingFoot(m, p, -1.396f, s);
        duct(m, p, s);
    }
    return m;
}

} // namespace forge::art
