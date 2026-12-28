#include "mesh.hpp"

#include <array>
#include <cmath>
#include <initializer_list>
#include <numbers>

namespace forge::art {
namespace {

constexpr Color ink = 0x10212d, carbon = 0x223341, graphite = 0x354957;
constexpr Color alloy = 0x62788a, steel = 0x8298a8, silver = 0xadc1c8, ivory = 0xf1f0db;
constexpr Color glass = 0x124158, blue = 0x257997, ice = 0x64d8ea;
constexpr Color orange = 0xff9027, yellow = 0xffcd59, mint = 0x73ffd4, red = 0xff5839;
constexpr std::array<float, 2> sides{-1.f, 1.f};
constexpr float tau = std::numbers::pi_v<float> * 2.f;

// Section loft shared by the hull, airframes and rudders. The material of
// each strip can change at every station without stacking decals on top.
template<std::size_t N> using Ring = std::array<V, N>;

template<std::size_t N>
void cap(Mesh& m, const Ring<N>& edge, Color color, float sign) {
    for (std::size_t i = 1; i + 1 < N; ++i) {
        if (sign > 0.f) tri(m, edge[0], edge[i], edge[i + 1], color);
        else tri(m, edge[0], edge[i + 1], edge[i], color);
    }
}

template<std::size_t N>
void loft(Mesh& m, Ring<N>& a, const Ring<N>& b, const std::array<Color, N>& paint, float sign = 1.f) {
    for (std::size_t i = 0; i < N; ++i) {
        const auto j = (i + 1) % N;
        if (sign > 0.f) quad(m, a[i], a[j], b[j], b[i], paint[i]);
        else quad(m, a[i], b[i], b[j], a[j], paint[i]);
    }
    a = b;
}

struct CrossSection { float x, low, high, half; };
void pod(Mesh& m, float z, Color flank, Color shoulder, Color roof,
         std::initializer_list<CrossSection> stations) {
    auto ring = [&](CrossSection f) {
        const auto [x, lo, hi, r] = f;
        const float a = lo + .19f * (hi - lo), b = lo + .68f * (hi - lo);
        return Ring<8>{{{x, lo, z - r * .56f}, {x, a, z - r}, {x, b, z - r},
            {x, hi, z - r * .62f}, {x, hi, z + r * .62f}, {x, b, z + r},
            {x, a, z + r}, {x, lo, z + r * .56f}}};
    };
    auto i = stations.begin();
    auto a = ring(*i++);
    cap(m, a, carbon, -1.f);
    for (; i != stations.end(); ++i)
        loft(m, a, ring(*i), {graphite, flank, shoulder, roof, shoulder, flank, graphite, graphite});
    cap(m, a, flank, 1.f);
}

struct Panel {
    float z, nose, tail, top, thickness;
    Color color, leading, flap;
};

void wing(Mesh& m, float s, std::initializer_list<Panel> panels) {
    auto section = [&](const Panel& f) {
        const float z = f.z * s, y = f.top, t = f.thickness, c = f.nose - f.tail;
        return Ring<6>{{{f.nose, y - .48f * t, z}, {f.nose - .14f * c, y, z},
            {f.tail + .24f * c, y, z}, {f.tail, y - t * .72f, z},
            {f.tail + .21f * c, y - t, z}, {f.nose - .21f * c, y - t, z}}};
    };
    auto i = panels.begin();
    auto a = section(*i++);
    cap(m, a, graphite, -s);
    for (; i != panels.end(); ++i)
        loft(m, a, section(*i), {i->leading, i->color, i->flap, carbon, alloy, i->leading}, s);
    cap(m, a, graphite, s);
}

struct Spar { float y, fore, aft, z, half; };

void rudder(Mesh& m, Paint p, Spar root, Spar tip) {
    auto section = [](Spar f) {
        return Ring<4>{{{f.fore, f.y, f.z + f.half}, {f.fore, f.y, f.z - f.half},
                        {f.aft, f.y, f.z - f.half}, {f.aft, f.y, f.z + f.half}}};
    };
    auto a = section(root);
    const auto high = section(tip), low = a;
    cap(m, a, graphite, -1.f);
    for (float t : {.643f, .791f, 1.f}) {
        Ring<4> b;
        for (int i = 0; i < 4; ++i) b[i] = low[i] + (high[i] - low[i]) * t;
        const Color tint = t < .7f ? p.team : t < .9f ? ivory : p.dark;
        loft(m, a, b, {tint, tint, graphite, tint});
    }
    cap(m, a, p.light, 1.f);
}

void vent(Mesh& m, V base, float x, float z, int slots) {
    box(m, base, {x, .031f, z}, ink);
    const float dx = x / slots;
    for (int i = 0; i < slots; ++i)
        box(m, base + V{(i + .5f) * dx - .5f * x, .019f, 0},
            {dx * .52f, .030f, z * .853f}, alloy);
}

// The waterline lies at local y=.28, matching the other surface ships.
// A narrow stem and flared sides leave a wide, level working deck.
void hull(Mesh& m, Paint p, float length, float beam, float deck) {
    constexpr std::array<float, 7> station{0.f, .055f, .172f, .681f, .857f, .949f, 1.f};
    constexpr std::array<float, 7> breadth{.669f, .938f, 1.f, 1.f, .801f, .441f, .064f};
    auto contour = [&](float y, float width, float stern, float stem) {
        Ring<14> edge;
        for (int i = 0; i < 7; ++i) {
            const float x = -.5f * length + stern + station[i] * (length - stem - stern);
            const float z = .5f * beam * width * breadth[i];
            edge[i] = {x, y, z};
            edge[13 - i] = {x, y, -z};
        }
        return edge;
    };
    auto a = contour(0.f, .529f, .194f, .519f);
    cap(m, a, carbon, -1.f);
    auto rise = [&](float y, float width, float stern, float stem, Color c) {
        std::array<Color, 14> colors;
        colors.fill(c);
        loft(m, a, contour(y, width, stern, stem), colors);
    };
    rise(.228f, .869f, .071f, .211f, carbon);
    rise(.325f, .919f, .044f, .102f, p.dark);
    rise(deck - .122f, 1.f, 0, 0, p.team);
    rise(deck - .063f, 1.f, .001f, .002f, ivory);
    rise(deck, .953f, .034f, .066f, steel);
    cap(m, a, graphite, 1.f);
}

void wheelhouse(Mesh& m, Paint p, V o, float l, float w, float h) {
    auto at = [&](float x, float y, float z) { return o + V{x*l, y*h, z*w}; };
    auto layer = [&](float x, float y, float dx, float dy, float dz, Color c, float bevelY) {
        bevel(m, at(x, y, 0), {l*dx, h*dy, w*dz}, .154f*w, c, h*bevelY);
    };
    layer(-.034f, .152f, .966f, .349f, .918f, p.team, .062f);
    layer(0, .466f, .979f, .351f, .949f, glass, 0);
    layer(0, .714f, 1.044f, .168f, 1.024f, ivory, .026f);
    layer(-.049f, .875f, .809f, .204f, .874f, p.team, .051f);
    for (float s : sides) {
        for (int i = -1; i <= 1; ++i)
            box(m, at(i * .209f, .481f, s * .474f), {l*.177f, h*.168f, .024f}, ice);
        box(m, at(.491f, .483f, s*.156f), {.034f, h*.206f, w*.272f}, p.glass);
        box(m, at(-.311f, .991f, s*.298f), {l*.152f, .041f, w*.121f}, s < 0 ? red : mint);
    }
}

void beacon(Mesh& m, V base, float h, Color lamp) {
    rod(m, base, base + V{0, h - .054f, 0}, .032f, alloy, 7);
    cone(m, base + V{0, h - .095f, 0}, base + V{0, h, 0}, .055f, .044f, lamp, 7);
}

} // namespace

Mesh drone(int side) {
    Mesh m;
    m.vertices.reserve(2388);
    const Paint p = paint(side);
    // Manta planform with a cut-away tail and two enclosed propulsion slots.
    pod(m, 0.f, p.dark, p.team, p.light, {
        {-.604f, .154f, .293f, .112f}, {-.355f, .064f, .392f, .256f},
        {.161f, .081f, .409f, .220f}, {.641f, .137f, .276f, .098f},
        {.800f, .184f, .242f, .027f}});
    pod(m, 0.f, ink, glass, ice, {
        {.015f, .327f, .409f, .082f}, {.282f, .276f, .442f, .122f},
        {.546f, .231f, .305f, .066f}});
    for (float s : sides) {
        wing(m, s, {
            {.113f, .605f, -.411f, .306f, .153f, p.team, ivory, graphite},
            {.394f, .318f, -.603f, .258f, .129f, p.team, p.dark, alloy},
            {.555f, .072f, -.682f, .216f, .092f, p.team, p.dark, graphite},
            {.632f, -.035f, -.707f, .207f, .084f, ivory, ivory, ivory},
            {.825f, -.379f, -.756f, .222f, .059f, p.team, p.light, graphite}});
        const float z = s * .268f;
        pod(m, z, graphite, p.dark, p.team, {
            {-.644f, .096f, .259f, .087f}, {-.242f, .041f, .336f, .129f},
            {.253f, .133f, .278f, .061f}});
        box(m, {-.655f, .170f, z}, {.040f, .097f, .144f}, ink);
        box(m, {-.680f, .170f, z}, {.014f, .050f, .117f}, orange);
        rudder(m, p, {.192f, -.205f, -.659f, z, .038f},
                     {.550f, -.604f, -.800f, z + s*.166f, .018f});
        box(m, {-.176f, .053f, z}, {.389f, .106f, .076f}, carbon);
    }
    return m;
}

namespace {

void chevron(Mesh& m, V root, float length, float width, Color c) {
    for (float s : sides) {
        auto at = [&](float y) {
            const V point = root + V{length, y, 0};
            const V end = root + V{0, y, width*s};
            const V stroke{-.110f, 0, 0};
            return Ring<4>{point, point + stroke, end + stroke, end};
        };
        auto a = at(-.008f);
        cap(m, a, c, -s);
        loft(m, a, at(.008f), {c, c, c, c}, s);
        cap(m, a, c, s);
    }
}

void flightDeck(Mesh& m, Paint p) {
    // Raised deck with a stepped bow and a full-length port-side launch rail.
    auto course = [](float y, float inset) {
        return Ring<9>{{{-4.10f + inset, y, 1.185f - inset}, {-3.69f, y, 1.60f - inset},
            {2.44f, y, 1.60f - inset}, {3.292f, y, 1.236f - inset}, {4.10f - inset, y, .464f - inset},
            {4.10f - inset, y, -1.013f + inset}, {3.48f, y, -1.60f + inset},
            {-3.69f, y, -1.60f + inset}, {-4.10f + inset, y, -1.168f + inset}}};
    };
    auto a = course(.917f, .114f);
    cap(m, a, carbon, -1.f);
    auto rise = [&](float y, float inset, Color c) {
        std::array<Color, 9> fill;
        fill.fill(c);
        loft(m, a, course(y, inset), fill);
    };
    rise(1.119f, .013f, p.dark);
    rise(1.201f, .0f, p.team);
    rise(1.250f, .045f, silver);
    cap(m, a, graphite, 1.f);
    constexpr float rail = -.72f;
    box(m, {.046f, 1.251f, rail}, {7.932f, .009f, .229f}, carbon);
    for (float s : sides) {
        const float z = rail + s * .555f;
        box(m, {-.074f, 1.254f, z}, {7.343f, .012f, .040f}, ivory);
        box(m, {.153f, 1.255f, rail + s * .097f}, {7.565f, .012f, .033f}, steel);
        box(m, {-.559f, 1.251f, s * 1.422f}, {5.949f, .011f, .184f}, p.team);
        for (int i = 0; i < 7; ++i)
            box(m, {-3.120f + .835f * i, 1.259f, s * 1.409f}, {.225f, .012f, .051f}, ivory);
    }
    for (int i = 0; i < 3; ++i)
        chevron(m, {2.655f + .365f*i, 1.266f, rail}, .180f, .316f, i == 2 ? yellow : ivory);
    for (int i = 0; i < 12; ++i)
        box(m, {-3.743f + i * .528f, 1.258f, rail}, {.295f, .014f, .046f}, yellow);
    for (float x : {-2.915f, -1.657f, 1.878f}) {
        box(m, {x, 1.251f, .614f}, {1.195f, .010f, 1.105f}, carbon);
        box(m, {x, 1.256f, .614f}, {1.128f, .009f, 1.022f}, 0x415968);
        for (float s : sides)
            box(m, {x + .443f * s, 1.263f, .614f}, {.046f, .012f, .789f}, steel);
    }
    for (int i = 0; i < 4; ++i)
        box(m, {2.622f + .151f*i, 1.251f, .617f}, {.072f, .014f, .629f}, yellow, .487f);
    // Forward directional marking at the taper of the bow.
    chevron(m, {3.385f, 1.253f, .293f}, .296f, .256f, ivory);
}

void hangar(Mesh& m, Paint p) {
    for (float s : sides) {
        const float z = s * 1.199f;
        for (float x : {-2.629f, -1.247f, .135f, 1.517f}) {
            bevel(m, {x, .813f, z}, {1.225f, .429f, .449f}, .078f, p.dark, .044f);
            box(m, {x, .823f, s * 1.429f}, {.984f, .322f, .046f}, carbon);
            for (int j = 0; j < 3; ++j)
                box(m, {x, .747f + j*.079f, s * 1.454f}, {.860f, .040f, .038f}, alloy);
            box(m, {x, .645f, s * 1.451f}, {.956f, .041f, .062f}, p.light);
            box(m, {x, 1.033f, s * 1.545f}, {.288f, .036f, .047f}, p.glass);
            bar(m, {x - .656f, .582f, s*1.140f}, {x - .656f, 1.038f, s*1.512f}, .135f, .168f, steel);
        }
        for (float x : {-3.567f, 2.462f}) {
            bevel(m, {x, .927f, s*1.246f}, {.514f, .285f, .512f}, .114f, p.team);
            box(m, {x, .954f, s*1.507f}, {.217f, .079f, .034f}, s < 0 ? red : mint);
        }
        bevel(m, {-3.834f, .684f, s*.756f}, {.352f, .516f, .332f}, .053f, p.dark);
        box(m, {-4.014f, .744f, s*.756f}, {.025f, .113f, .224f}, yellow);
    }
    box(m, {-4.016f, .685f, 0}, {.113f, .568f, 1.197f}, carbon);
    for (int j = 0; j < 5; ++j)
        box(m, {-4.073f, .501f + .092f*j, 0}, {.033f, .059f, 1.057f}, steel);
}

void island(Mesh& m, Paint p) {
    bevel(m, {-.070f, 1.426f, .788f}, {2.202f, .372f, 1.078f}, .195f, p.dark, .082f);
    bevel(m, {-.092f, 1.647f, .820f}, {1.739f, .370f, .906f}, .157f, steel, .071f);
    wheelhouse(m, p, {.168f, 1.758f, .842f}, 1.239f, 1.008f, .555f);
    for (float s : sides) {
        const float z = .807f + s * .221f;
        bar(m, {-.707f, 1.515f, z}, {-.895f, 2.198f, z}, .330f, .345f, p.team);
        bevel(m, {-.891f, 2.204f, z}, {.448f, .134f, .396f}, .057f, graphite);
        vent(m, {-.891f, 2.266f, z}, .339f, .280f, 3);
    }
    // The scanner axis is the ship origin, even though the island is off centre.
    for (float s : sides) {
        bar(m, {s*.230f, 2.109f, .647f}, {s*.111f, 2.526f, -.020f}, .142f, .162f, alloy);
        bar(m, {s*.243f, 1.522f, .353f}, {s*.081f, 2.534f, .013f}, .108f, .102f, p.dark);
    }
    bevel(m, {0, 2.509f, .379f}, {.553f, .137f, 1.143f}, .089f, ivory, .020f);
    cone(m, {0, 2.544f, 0}, {0, 2.687f, 0}, .245f, .183f, carbon, 12);
    beacon(m, {.271f, 2.253f, 1.051f}, .389f, orange);
    beacon(m, {.468f, 2.216f, 1.115f}, .312f, mint);
    box(m, {-.100f, 1.474f, 1.334f}, {1.405f, .099f, .044f}, p.team);
    for (int i = 0; i < 3; ++i)
        bar(m, {-.377f + i*.183f, 1.382f, 1.365f}, {-.251f + i*.183f, 1.578f, 1.365f},
            .032f, .072f, ivory);
}

} // namespace

Mesh carrier(int side) {
    Mesh m;
    m.vertices.reserve(19700);
    const Paint p = paint(side);
    hull(m, p, 8.014f, 2.562f, .994f);
    hangar(m, p);
    flightDeck(m, p);
    island(m, p);
    const Mesh aircraft = drone(side);
    for (float x : {-2.915f, -1.657f, 1.878f})
        append(m, aircraft, {x, 1.260f, .614f}, 0, {.602f, .602f, .602f});
    append(m, aircraft, {.941f, 1.249f, -.720f}, 0, {.649f, .649f, .649f});
    return m;
}

Mesh carrierRadar(int side) {
    Mesh m;
    m.vertices.reserve(1440);
    const Paint p = paint(side);
    rod(m, {0, 2.655f, 0}, {0, 2.861f, 0}, .128f, p.team, 10);
    bevel(m, {0, 2.888f, 0}, {.308f, .370f, 1.429f}, .070f, p.dark, .052f);
    box(m, {0, 3.071f, 0}, {.189f, .058f, 1.246f}, ivory);
    for (float s : sides) {
        box(m, {s*.149f, 2.885f, 0}, {.035f, .231f, 1.191f}, ink);
        for (int i = -3; i <= 3; ++i)
            box(m, {s*.166f, 2.896f, i*.155f}, {.027f, .158f, .124f}, i == 0 ? p.glass : blue);
        box(m, {0, 2.889f, s*.709f}, {.182f, .138f, .037f}, orange);
    }
    return m;
}

namespace {

// Open jaws and a ring end form a maintenance emblem on the tender's roof.
void spanner(Mesh& m, V o) {
    const auto at = [&](float x, float z) { return o + V{x, 0, z}; };
    box(m, at(-.027f, 0), {.507f, .032f, .108f}, mint, -.562f);
    rod(m, at(-.243f, -.137f) - V{0,.018f,0}, at(-.243f, -.137f) + V{0,.019f,0}, .128f, mint, 10);
    rod(m, at(-.243f, -.137f), at(-.243f, -.137f) + V{0,.022f,0}, .055f, carbon, 8);
    bar(m, at(.114f,.214f), at(.243f,-.012f), .108f, .038f, mint);
    bar(m, at(.116f,.201f), at(.277f,.299f), .075f, .034f, mint);
    bar(m, at(.231f,.001f), at(.392f,.099f), .075f, .034f, mint);
}

void containers(Mesh& m, Paint p) {
    for (float s : sides) {
        const float z = s * .427f;
        for (int i = 0; i < 2; ++i) {
            const float x = -.975f + i * .835f;
            const bool fuel = (i == 1) == (s < 0);
            const Color panel = fuel ? orange : p.team;
            const Color rim = fuel ? yellow : silver;
            bevel(m, {x, 1.044f, z}, {.770f, .523f, .633f}, .042f, panel, .042f);
            for (float end : sides) {
                box(m, {x + end*.316f, 1.052f, z}, {.060f, .546f, .650f}, rim);
                box(m, {x + end*.293f, .866f, z + s*.333f}, {.160f, .147f, .042f}, carbon);
            }
            for (int j = -2; j <= 2; ++j) {
                box(m, {x + j*.104f, 1.307f, z}, {.041f, .027f, .499f}, rim);
                box(m, {x + j*.104f, 1.053f, z + s*.316f}, {.042f, .430f, .026f}, rim);
            }
        }
        bevel(m, {-.586f, .839f, s*.828f}, {1.782f, .144f, .107f}, .038f, graphite);
        for (float x : {-1.692f, -.587f, .481f}) {
            bevel(m, {x, .512f, s*.912f}, {.193f, .395f, .106f}, .046f, carbon);
            box(m, {x, .576f, s*.966f}, {.134f, .079f, .018f}, yellow);
        }
    }
}

void crane(Mesh& m, Paint p) {
    constexpr V hinge{-1.833f, 1.663f, .227f}, upper{-.914f, 1.888f, -.043f};
    constexpr V end{-.462f, 1.811f, -.374f};
    cone(m, {-1.839f, .744f, .227f}, {-1.839f, 1.076f, .227f}, .308f, .231f, graphite, 10);
    rod(m, {-1.839f, 1.056f, .227f}, {-1.839f, 1.126f, .227f}, .240f, silver, 10);
    bevel(m, {-1.834f, 1.376f, .227f}, {.329f, .582f, .317f}, .048f, orange);
    box(m, {-2.021f, 1.352f, .227f}, {.177f, .265f, .373f}, p.dark);
    bar(m, hinge, upper, .193f, .166f, yellow);
    bar(m, upper, end, .143f, .143f, orange);
    bar(m, {-1.743f, 1.212f, .227f}, {-1.329f, 1.711f, .091f}, .088f, .093f, steel);
    bar(m, {-1.742f, 1.205f, .227f}, {-1.508f, 1.487f, .152f}, .120f, .112f, carbon);
    for (V joint : {hinge, upper}) {
        rod(m, joint - V{0,0,.124f}, joint + V{0,0,.124f}, .111f, graphite, 8);
        rod(m, joint - V{0,0,.137f}, joint + V{0,0,.137f}, .056f, yellow, 8);
    }
    rod(m, end + V{0,.027f,0}, end - V{0,.292f,0}, .024f, ink, 6);
    bevel(m, end - V{0,.300f,0}, {.227f, .111f, .206f}, .047f, orange, .034f);
    box(m, end - V{0,.372f,0}, {.218f, .057f, .196f}, carbon);
}

} // namespace

Mesh tender(int side) {
    Mesh m;
    m.vertices.reserve(8800);
    const Paint p = paint(side);
    hull(m, p, 4.70f, 1.903f, .801f);
    containers(m, p);
    crane(m, p);
    bevel(m, {.987f, 1.013f, 0}, {1.203f, .490f, 1.242f}, .168f, p.dark, .063f);
    wheelhouse(m, p, {.969f, 1.152f, 0}, 1.260f, 1.279f, .572f);
    bevel(m, {.934f, 1.715f, 0}, {.887f, .062f, .779f}, .102f, carbon);
    spanner(m, {.934f, 1.752f, .0f});
    for (float s : sides) {
        beacon(m, {.541f, 1.660f, s*.454f}, .34f, orange);
        box(m, {.997f, 1.008f, s*.621f}, {.655f, .089f, .029f}, mint);
        bar(m, {1.453f, .856f, s*.688f}, {1.974f, .856f, s*.379f}, .084f, .140f, p.team);
        box(m, {1.620f, .929f, s*.587f}, {.114f, .049f, .076f}, s < 0 ? red : mint);
    }
    rod(m, {1.884f, .776f, 0}, {1.884f, .880f, 0}, .186f, graphite, 10);
    rod(m, {1.884f, .854f, 0}, {1.884f, .952f, 0}, .108f, silver, 10);
    box(m, {1.884f, .955f, 0}, {.131f, .057f, .312f}, orange);
    return m;
}

namespace {

// Recess the compressor in a flared lip. Keep a dark opening around the hub
// so that the jet inlets still read when the aircraft is only a few pixels wide.
void inlet(Mesh& m, V center, float r, Paint p) {
    constexpr int count = 12;
    auto at = [&](int i, float x, float radius) {
        const float a = tau * float(i % count) / count;
        return center + V{x, radius * std::cos(a), radius * std::sin(a)} * r;
    };
    for (int i = 0; i < count; ++i) {
        const int j = i + 1;
        quad(m, at(i,-.61f,1.10f), at(j,-.61f,1.10f), at(j,.0f,1), at(i,.0f,1), p.dark);
        quad(m, at(i,.0f,1), at(j,.0f,1), at(j,.0f,.804f), at(i,.0f,.804f), silver);
        quad(m, at(i,.0f,.804f), at(j,.0f,.804f), at(j,-.29f,.766f), at(i,-.29f,.766f), carbon);
        tri(m, at(i,-.29f,.766f), at(j,-.29f,.766f), at(i,-.29f,0), ink);
        if (i % 2)
            quad(m, at(i,-.284f,.210f), at(j,-.284f,.169f),
                 at(j+1,-.273f,.753f), at(j,-.273f,.687f), alloy);
    }
    cone(m, at(0,-.445f,0), center, .226f*r, .104f*r, steel, 8);
}

void turbine(Mesh& m, Paint p, float s) {
    const float z = .538f*s;
    pod(m, z, p.dark, p.team, p.team, {
        {-1.211f,.403f,.758f,.195f}, {-.713f,.329f,.916f,.266f},
        {.111f,.348f,.920f,.285f}, {.799f,.413f,.816f,.212f}});
    inlet(m, {.907f,.605f,z}, .221f, p);
    cone(m, {-1.164f,.578f,z}, {-1.363f,.578f,z}, .198f, .162f, alloy, 10);
    rod(m, {-1.308f,.578f,z}, {-1.379f,.578f,z}, .139f, ink, 10);
    rod(m, {-1.361f,.578f,z}, {-1.391f,.578f,z}, .086f, orange, 10);
    rod(m, {-1.378f,.578f,z}, {-1.395f,.578f,z}, .044f, yellow, 8);
    vent(m, {-.411f,.915f,z}, .379f, .206f, 4);
    box(m, {-.113f,.918f,z}, {.096f,.036f,.271f}, ivory);
    bevel(m, {-.187f,.327f,z}, {.639f,.133f,.427f}, .063f, graphite);
    box(m, {-.187f,.259f,z}, {.497f,.038f,.312f}, ink);
    for (int i = -2; i <= 2; ++i)
        box(m, {-.187f+i*.091f,.236f,z}, {.049f,.027f,.243f}, steel);
}

void marinerWings(Mesh& m, Paint p, float s) {
    // An inverted gull wing places the ordnance at the lowest part of the fold.
    wing(m, s, {
        {.16f,  .675f, -1.167f, .820f, .304f, p.team, p.dark, graphite},
        {.77f,  .735f, -1.009f, .729f, .211f, p.team, p.dark, alloy},
        {1.23f, .511f,  -.740f, .619f, .151f, p.team, ivory, alloy},
        {1.47f, .242f,  -.812f, .701f, .143f, p.dark, p.light, graphite},
        {1.86f,-.091f,  -.949f, .817f, .119f, p.team, p.dark, steel},
        {1.99f,-.202f,  -.995f, .857f, .111f, ivory, ivory, ivory},
        {2.28f,-.484f, -1.101f, .953f, .087f, p.team, p.dark, graphite},
        {2.40f,-.742f, -1.121f, 1.162f,.064f, p.dark, p.light, p.team}});
    box(m, {-.839f,1.126f,s*2.379f}, {.131f,.058f,.037f}, s < 0 ? red : mint);
    wing(m, s, {
        {.069f, -1.002f, -1.966f, .748f, .108f, p.team, p.dark, graphite},
        {.834f, -1.579f, -2.030f, .914f, .077f, p.team, ivory, graphite},
        {1.052f,-1.853f, -2.076f, .986f, .058f, p.dark, p.light, p.dark}});
    const float z = 1.25f*s;
    bevel(m, {-.084f,.458f,z}, {.890f,.230f,.131f}, .042f, graphite);
    for (float x : {-.309f,.209f})
        box(m, {x,.390f,z}, {.115f,.104f,.188f}, p.trim);
}

} // namespace

Mesh mariner(int side) {
    Mesh m;
    m.vertices.reserve(11520);
    const Paint p = paint(side);
    pod(m, 0, p.dark, p.team, p.team, {
        {-1.968f, .499f, .756f, .115f}, {-1.172f, .371f, .867f, .251f},
        {-.108f, .216f, .918f, .353f}, {.732f, .213f, .914f, .373f},
        {1.239f, .280f, .847f, .343f}, {1.885f, .369f, .691f, .196f},
        {2.178f, .470f, .551f, .066f}});
    pod(m, 0, glass, blue, ice, {
        {-.032f,.829f,.912f,.146f}, {.406f,.784f,1.117f,.245f},
        {.869f,.776f,1.137f,.256f}, {1.428f,.674f,.802f,.183f}});
    pod(m, 0, carbon, graphite, steel, {
        {.577f,.800f,1.138f,.261f}, {.629f,.795f,1.141f,.260f}});
    pod(m, 0, graphite, ivory, ivory, {
        {1.730f,.383f,.748f,.252f}, {1.882f,.364f,.707f,.211f},
        {2.200f,.447f,.595f,.081f}});
    rod(m, {1.722f,.420f,0}, {1.722f,.239f,0}, .126f, carbon, 9);
    rod(m, {1.722f,.326f,0}, {1.855f,.326f,0}, .068f, p.glass, 8);
    rudder(m, p, {.707f,-.742f,-1.928f,0,.091f}, {1.60f,-1.751f,-2.20f,0,.041f});
    vent(m, {-.418f,.903f,0}, .431f, .238f, 5);

    // Use the in-flight torpedo profile, stretched along its axis to fill the
    // marine racks. Both nose centres lie at (1.4, .22, +/-1.25).
    const auto torpedo = heavyTorpedo(side);
    for (float s : sides) {
        marinerWings(m, p, s);
        turbine(m, p, s);
        append(m, torpedo, {.110f,.220f,s*1.250f}, 0, {1.72f, .220f/.262f, 1.03f});
    }
    return m;
}

namespace {

void boom(Mesh& m, Paint p, float s) {
    const float z = s * 1.014f;
    pod(m, z, p.dark, p.team, p.team, {
        {-2.086f,.586f,.833f,.111f}, {-1.019f,.320f,.781f,.148f},
        {-.652f,.227f,.841f,.207f}, {.035f,.136f,.961f,.279f},
        {.659f,.227f,.897f,.295f}, {1.087f,.365f,.784f,.213f}});
    inlet(m, {1.211f,.566f,z}, .230f, p);
    box(m, {-.331f,.832f,z}, {.114f,.141f,.347f}, silver);
    rudder(m, p, {.703f,-1.267f,-2.048f,z,.071f},
                 {1.533f,-1.806f,-2.200f,s*1.255f,.044f});
    // Twin booms carry the tail. Thrust is vectored out through slots beneath them.
    bevel(m, {-.403f,.238f,z}, {.527f,.208f,.357f}, .059f, graphite);
    box(m, {-.416f,.130f,z}, {.374f,.032f,.276f}, ink);
    for (int i = -1; i <= 1; ++i)
        box(m, {-.417f+i*.107f,.107f,z}, {.056f,.030f,.207f}, i == 0 ? orange : steel);
    box(m, {-1.090f,.549f,z+s*.138f}, {.490f,.113f,.062f}, ivory);
    box(m, {-1.229f,.551f,z+s*.175f}, {.105f,.125f,.015f}, p.team);

    // Outboard electronic receivers form long contrasting wing fences.
    pod(m, 2.446f*s, alloy, silver, ivory, {
        {-1.030f,.697f,.831f,.045f}, {-.792f,.621f,.902f,.133f},
        {-.149f,.598f,.909f,.133f}, {.114f,.683f,.836f,.072f}});
    box(m, {-.295f,.775f,s*2.574f}, {.334f,.116f,.031f}, p.dark);
    box(m, {-.204f,.776f,s*2.591f}, {.111f,.074f,.018f}, s < 0 ? red : mint);
    box(m, {-.607f,.899f,s*2.446f}, {.116f,.043f,.184f}, p.team);
}

void sensorWing(Mesh& m, Paint p, float s) {
    wing(m, s, {
        {.212f, 1.137f, -1.237f, .895f, .352f, p.team, p.dark, graphite},
        {.976f,  .738f,  -.771f, .811f, .243f, p.team, silver, p.dark},
        {1.350f, .787f,  -.659f, .821f, .211f, p.light, p.team, graphite},
        {1.816f, .434f,  -.731f, .813f, .160f, p.team, p.dark, silver},
        {1.960f, .334f,  -.759f, .806f, .144f, ivory, ivory, ivory},
        {2.435f,-.057f,  -.817f, .791f, .113f, p.team, graphite, p.dark}});
    // Splayed support legs meet the centre bearing above the fuselage.
    for (float t : sides) {
        bar(m, {t*.491f,.873f,s*.267f}, {t*.122f,1.455f,s*.091f}, .112f,.152f, graphite);
        bar(m, {t*.467f,.907f,s*.261f}, {t*.241f,1.278f,s*.166f}, .143f,.164f, silver);
    }
}

} // namespace

Mesh sentinel(int side) {
    Mesh m;
    m.vertices.reserve(9680);
    const Paint p = paint(side);
    pod(m, 0, p.dark, p.team, p.team, {
        {-1.472f,.458f,.644f,.133f}, {-.913f,.136f,.870f,.351f},
        {-.212f,.058f,.988f,.419f}, {.674f,.058f,1.012f,.439f},
        {1.335f,.126f,.946f,.398f}, {1.806f,.253f,.794f,.300f},
        {2.116f,.368f,.696f,.179f}});
    pod(m, 0, silver, ivory, ivory, {
        {1.726f,.246f,.743f,.325f}, {1.950f,.273f,.756f,.268f},
        {2.200f,.412f,.621f,.107f}});
    pod(m, 0, glass, blue, ice, {
        {.705f,.880f,1.019f,.230f}, {1.098f,.727f,1.171f,.301f},
        {1.420f,.702f,1.172f,.312f}, {1.879f,.658f,.770f,.241f}});
    bar(m, {1.421f,1.169f,0}, {1.862f,.781f,0}, .047f,.041f,carbon);
    for (float s : sides) {
        sensorWing(m, p, s);
        boom(m, p, s);
        for (int i = 0; i < 3; ++i)
            box(m, {.536f+i*.165f,.561f,s*(.430f-i*.008f)}, {.093f,.091f,.032f}, ice);
    }
    bevel(m, {-1.850f,.791f,0}, {.542f,.155f,2.641f}, .139f, p.team, .049f);
    box(m, {-1.989f,.862f,0}, {.092f,.021f,1.929f}, ivory);
    box(m, {-1.809f,.872f,0}, {.197f,.027f,.424f}, p.light);
    bevel(m, {.411f,.084f,0}, {1.334f,.168f,.428f}, .109f, graphite);
    box(m, {.427f,.034f,0}, {1.047f,.055f,.288f}, glass);
    cone(m, {0,1.376f,0}, {0,1.477f,0}, .283f, .220f, p.team, 12);
    rod(m, {0,1.461f,0}, {0,1.617f,0}, .174f, steel, 12);
    return m;
}

Mesh sentinelRadar(int side) {
    Mesh m;
    m.vertices.reserve(2700);
    const Paint p = paint(side);
    // A ceramic radome with a wide asymmetric sweep stripe. The annular panels
    // meet at shared radii so the sector and the index marks rotate as one solid.
    constexpr int count = 32;
    auto point = [](int i, float r, float y) {
        const float a = tau * float(i % count) / count;
        return V{r * std::cos(a), y, r * std::sin(a)};
    };
    for (int i = 0; i < count; ++i) {
        const int j = i + 1;
        const bool index = i < 2 || i >= count-2;
        const bool sector = i < 4 || i >= count-4;
        const bool rear = i == 15 || i == 16;
        auto section = [&](float r, float y, float r2, float y2, Color color) {
            quad(m, point(i,r,y), point(i,r2,y2), point(j,r2,y2), point(j,r,y), color);
        };
        tri(m, {0,1.552f,0}, point(i,.329f,1.552f), point(j,.329f,1.552f), carbon);
        section(.329f,1.552f, 1.124f,1.661f, graphite);
        section(1.124f,1.661f, 1.197f,1.722f, silver);
        section(1.197f,1.722f, 1.197f,1.810f, index ? p.glass : i%4==2 ? blue : ink);
        section(1.197f,1.810f, 1.095f,1.879f, rear ? orange : index ? yellow : p.team);
        section(1.095f,1.879f, .922f,1.934f, index ? p.trim : i%4==1 ? steel : ivory);
        section(.922f,1.934f, .806f,1.948f, index ? yellow : rear ? blue : p.dark);
        section(.806f,1.948f, .351f,1.962f, index ? p.team : sector ? p.dark : ivory);
        section(.351f,1.962f, .258f,1.995f, p.team);
        tri(m, {0,2.f,0}, point(j,.258f,1.995f), point(i,.258f,1.995f), p.dark);
    }
    return m;
}

} // namespace forge::art
