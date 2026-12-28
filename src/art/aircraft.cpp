#include "mesh.hpp"

#include <array>
#include <cmath>
#include <initializer_list>

namespace forge::art {
namespace {

// All fuselage sections run aft to fore. Wing planforms run root to tip.
// Shoulder panels and livery are facets of the mesh so they hold up at low altitude.
constexpr Color ink = 0x10212d, carbon = 0x223341, graphite = 0x354957;
constexpr Color alloy = 0x62788a, silver = 0xa4b6bc, porcelain = 0xf1f0db;
constexpr Color glassEdge = 0x154052, glass = 0x247994, ice = 0x5bc3dd;
constexpr Color amber = 0xff9027, hot = 0xffd674, navGreen = 0x73ffd4, navRed = 0xff5839;
constexpr float tau = 6.28318530718f;
constexpr std::array<float, 2> sides{-1.f, 1.f};

void face(Mesh& m, float sign, V a, V b, V c, V d, Color color) {
    if (sign > 0.f) quad(m, a, b, c, d, color);
    else quad(m, a, d, c, b, color);
}

template<std::size_t N>
void closeRing(Mesh& m, const std::array<V, N>& ring, float sign, Color color) {
    for (std::size_t i = 1; i + 1 < N; ++i) {
        if (sign > 0.f) tri(m, ring[0], ring[i], ring[i + 1], color);
        else tri(m, ring[0], ring[i + 1], ring[i], color);
    }
}

struct Frame {
    float x, bottom, top, half;
    float roof = .58f;
};

struct Skin {
    Color belly, flank, shoulder, spine;
};
constexpr Skin canopy{ink, glassEdge, glass, ice};

std::array<V, 8> fuselageSection(Frame p, float z) {
    const float h = p.top - p.bottom, r = p.half;
    return {{{p.x, p.bottom, z - .58f * r},
             {p.x, p.bottom + .214f * h, z - r},
             {p.x, p.bottom + .665f * h, z - r},
             {p.x, p.top, z - p.roof * r},
             {p.x, p.top, z + p.roof * r},
             {p.x, p.bottom + .665f * h, z + r},
             {p.x, p.bottom + .214f * h, z + r},
             {p.x, p.bottom, z + .58f * r}}};
}

void shell(Mesh& m, float z, Skin colors, std::initializer_list<Frame> sections) {
    auto i = sections.begin();
    auto a = fuselageSection(*i++, z);
    closeRing(m, a, -1.f, colors.flank);
    const Color band[]{colors.belly, colors.flank, colors.shoulder, colors.spine,
                       colors.shoulder, colors.flank, colors.belly, colors.belly};
    for (; i != sections.end(); ++i) {
        const auto b = fuselageSection(*i, z);
        for (int j = 0; j < 8; ++j) {
            const int n = (j + 1) % 8;
            quad(m, a[j], a[n], b[n], b[j], band[j]);
        }
        a = b;
    }
    closeRing(m, a, 1.f, colors.flank);
}

struct Foil { float span, nose, back, height, thick; };
struct Panel {
    Foil edge;
    Color top, leading, flap;
};
std::array<V, 6> airfoil(Foil w, float s) {
    const float chord = w.nose - w.back, z = w.span * s;
    return {{{w.nose, w.height - .47f * w.thick, z},
             {w.nose - chord * .12f, w.height, z},
             {w.back + chord * .168f, w.height, z},
             {w.back, w.height - .75f * w.thick, z},
             {w.back + chord * .22f, w.height - w.thick, z},
             {w.nose - chord * .19f, w.height - w.thick, z}}};
}

void wing(Mesh& m, float s, Foil root, std::initializer_list<Panel> panels) {
    auto a = airfoil(root, s);
    closeRing(m, a, -s, graphite);
    for (const Panel& p : panels) {
        const auto b = airfoil(p.edge, s);
        const Color colors[]{p.leading, p.top, p.flap, graphite, alloy, p.leading};
        for (int i = 0; i < 6; ++i) {
            const int j = (i + 1) % 6;
            face(m, s, a[i], a[j], b[j], b[i], colors[i]);
        }
        a = b;
    }
    closeRing(m, a, s, graphite);
}

// Canted stabilizers have a contrasting cap separated from the team color by one pale band.
struct Spar { float y, fore, aft, z, half; };
void fin(Mesh& m, Spar root, Spar tip, Color main, Color cap) {
    auto rib = [&](float t) {
        const float y = root.y + (tip.y - root.y) * t;
        const float fore = root.fore + (tip.fore - root.fore) * t;
        const float aft = root.aft + (tip.aft - root.aft) * t;
        const float z = root.z + (tip.z - root.z) * t;
        const float w = root.half + (tip.half - root.half) * t;
        return std::array<V, 4>{{{fore, y, z + w}, {fore, y, z - w},
                                 {aft, y, z - w}, {aft, y, z + w}}};
    };
    auto a = rib(0.f);
    closeRing(m, a, -1.f, graphite);
    for (float end : {.645f, .796f, 1.f}) {
        const auto b = rib(end);
        const Color paint = end < .7f ? main : end < .9f ? porcelain : cap;
        for (int j = 0; j < 4; ++j) {
            const int n = (j + 1) % 4;
            quad(m, a[j], a[n], b[n], b[j], j == 2 ? graphite : paint);
        }
        a = b;
    }
    closeRing(m, a, 1.f, cap);
}

// Recessed intakes and exhausts share a machined ring. The positive axis faces the nose.
void port(Mesh& m, V center, float radius, float depth, float sign, Color rim, Color inner) {
    constexpr int n = 12;
    auto pt = [&](int i, float scale, float x) {
        const float a = tau * float(i % n) / float(n);
        return center + V{x * sign, radius * scale * std::cos(a), radius * scale * std::sin(a)};
    };
    const float seat = -.66f * depth;
    for (int i = 0; i < n; ++i) {
        const int j = i + 1;
        face(m, sign, pt(i, 1.045f, -depth), pt(j, 1.045f, -depth), pt(j, 1.f, 0), pt(i, 1.f, 0), graphite);
        face(m, sign, pt(i, 1.f, 0), pt(j, 1.f, 0), pt(j, .770f, 0), pt(i, .770f, 0), rim);
        face(m, sign, pt(i, .770f, 0), pt(j, .770f, 0), pt(j, .652f, seat), pt(i, .652f, seat), ink);
        face(m, sign, pt(i, .652f, seat), pt(j, .652f, seat),
             pt(j, .412f, seat), pt(i, .412f, seat), inner);
        const int a = sign > 0.f ? i : j, b = sign > 0.f ? j : i;
        tri(m, pt(i, 0, seat), pt(a, .412f, seat), pt(b, .412f, seat), ink);
        tri(m, pt(i, 0, -depth), pt(b, 1.045f, -depth), pt(a, 1.045f, -depth), graphite);
    }
    if (inner == ink) {
        for (int i = 0; i < 6; ++i)
            bar(m, pt(0, 0, -.368f * depth), pt(i * 2, .73f, -.54f * depth),
                .065f * radius, .116f * radius, alloy);
        cone(m, pt(0, 0, -.923f * depth), pt(0, 0, -.176f * depth), radius * .263f, radius * .124f, silver, 8);
    }
}

// The three fixed-wing craft launch off a short pad. Sink the shroud into the
// nacelle, with the vanes slightly below its lower lip.
void liftJet(Mesh& m, V root, float r) {
    cone(m, root, root + V{0, .127f, 0}, r * .913f, r, graphite, 10);
    rod(m, root - V{0, .013f, 0}, root + V{0, .020f, 0}, r * .835f, alloy, 10);
    rod(m, root - V{0, .023f, 0}, root + V{0, .003f, 0}, r * .712f, ink, 10);
    for (int i = -2; i <= 2; ++i) {
        const float x = float(i) * .237f;
        const float span = 2.f * r * std::sqrt(.448f - x * x);
        box(m, root + V{r * x, -.025f, 0.f}, {r * .096f, .017f, span}, i == 0 ? amber : alloy);
    }
}

void vents(Mesh& m, V pos, float length, float width) {
    box(m, pos, {length, .024f, width}, ink);
    for (int i = 0; i < 4; ++i)
        box(m, pos + V{(.222f * float(i) - .333f) * length, .017f, 0.f},
            {.097f * length, .021f, width * .86f}, alloy);
}

void store(Mesh& m, V nose, float length, float radius, bool round) {
    auto p = [&](float t) { return nose - V{t * length, 0.f, 0.f}; };
    rod(m, p(.974f), p(.173f), radius, round ? silver : porcelain, 8);
    cone(m, p(.178f), p(.061f), radius * 1.018f, radius * (round ? .84f : .44f), graphite, 8);
    cone(m, p(.065f), p(0), radius * (round ? .853f : .482f), radius * .171f, round ? glass : alloy, 8);
    rod(m, p(.290f), p(.222f), radius * 1.044f, amber, 8);
    rod(m, p(1), p(.938f), radius * 1.018f, carbon, 8);
    box(m, p(.846f), {length * .204f, radius * .423f, radius * 3.47f}, graphite);
    box(m, p(.835f), {length * .222f, radius * 3.10f, radius * .435f}, graphite);
}

void interceptor(Mesh& m, Paint p) {
    // Narrow keel, paired turbines and inset fins leave the aft centerline open.
    shell(m, 0.f, {graphite, p.dark, p.team, p.light}, {
        {-1.471f, .202f, .475f, .103f}, {-1.196f, .135f, .527f, .230f},
        {-.505f, .077f, .652f, .314f}, {.419f, .068f, .697f, .304f},
        {1.141f, .138f, .543f, .227f}, {1.459f, .193f, .442f, .158f}});
    shell(m, 0.f, {carbon, graphite, alloy, silver}, {
        {1.442f, .187f, .454f, .161f}, {1.682f, .237f, .353f, .084f},
        {1.839f, .262f, .302f, .027f}});
    bevel(m, {.238f, .074f, 0.f}, {.720f, .148f, .253f}, .071f, graphite, .036f);

    // Teardrop canopy and the transverse armored hoop behind its forward pane.
    shell(m, 0.f, canopy, {
        {-.078f, .563f, .713f, .089f}, {.229f, .543f, .881f, .193f},
        {.596f, .533f, .914f, .182f}, {.873f, .495f, .826f, .146f},
        {1.156f, .469f, .554f, .070f}});
    shell(m, 0.f, {graphite, ink, graphite, alloy}, {
        {.530f, .546f, .918f, .191f}, {.582f, .539f, .924f, .188f}});
    bevel(m, {-.357f, .642f, 0.f}, {.414f, .066f, .277f}, .049f, p.dark, .013f);
    vents(m, {-.357f, .677f, 0.f}, .382f, .248f);
    box(m, {-.688f, .632f, 0.f}, {.153f, .064f, .145f}, porcelain);

    for (float s : sides) {
        wing(m, s, {.179f, 1.003f, -.917f, .488f, .199f}, {
            {{.651f, .444f, -.819f, .450f, .142f}, p.team, porcelain, p.dark},
            {{1.057f, -.121f, -.900f, .421f, .121f}, p.team, porcelain, p.dark},
            {{1.256f, -.424f, -.983f, .414f, .102f}, porcelain, p.light, graphite},
            {{1.487f, -.768f, -1.077f, .399f, .085f}, p.team, p.light, p.dark},
            {{1.551f, -.827f, -1.065f, .419f, .068f}, p.dark, p.dark, p.dark}});
        // A separate pair of foreplanes is visible between the radome and the main wings.
        wing(m, s, {.144f, 1.243f, .881f, .400f, .081f}, {
            {{.558f, .824f, .686f, .422f, .052f}, p.team, porcelain, p.dark},
            {{.629f, .755f, .670f, .426f, .040f}, p.dark, p.dark, p.dark}});
        wing(m, s, {.155f, -.804f, -1.473f, .370f, .118f}, {
            {{.739f, -1.241f, -1.650f, .408f, .086f}, p.team, p.light, p.dark},
            {{.920f, -1.494f, -1.712f, .432f, .060f}, p.dark, porcelain, graphite}});
        const float z = s * .349f;
        shell(m, z, {carbon, p.dark, p.team, p.team}, {
            {-1.620f, .184f, .555f, .187f}, {-1.050f, .149f, .610f, .201f},
            {-.612f, .152f, .633f, .203f}, {-.035f, .133f, .531f, .182f},
            {.307f, .166f, .480f, .150f}});
        port(m, {-1.784f, .373f, z}, .179f, .175f, -1.f, alloy, amber);
        port(m, {.402f, .320f, z}, .158f, .125f, 1.f, silver, ink);
        liftJet(m, {-.090f, .095f, z}, .152f);
        fin(m, {.515f, -.483f, -1.523f, z, .060f},
               {1.133f, -1.159f, -1.608f, .591f * s, .035f}, p.team, p.dark);
        box(m, {-.385f, .594f, z}, {.140f, .052f, .151f}, porcelain);
        bar(m, {-.440f, .345f, 1.130f * s}, {-.420f, .260f, 1.130f * s},
            .094f, .174f, graphite);
        store(m, {.220f, .250f, 1.130f * s}, .952f, .054f, false);
        box(m, {-.912f, .412f, 1.512f * s}, {.093f, .038f, .040f}, s < 0.f ? navGreen : navRed);
        box(m, {1.212f, .349f, .209f * s}, {.157f, .052f, .032f}, p.trim);
    }
}

// A shrouded anti-torque fan is built into the aft boom. Only the separate main rotor spins.
void tailDuct(Mesh& m, Paint p) {
    constexpr int count = 16;
    auto point = [](int i, float radius, float z) {
        const float a = tau * float(i % count) / float(count);
        return V{-1.598f + radius * std::cos(a), .934f + radius * std::sin(a), z};
    };
    for (int i = 0; i < count; ++i) {
        const int j = i + 1;
        const Color color = (i == 3 || i == 4 || i == 8) ? p.trim : p.team;
        quad(m, point(i, .338f, -.066f), point(j, .338f, -.066f),
             point(j, .338f, .066f), point(i, .338f, .066f), color);
        quad(m, point(i, .246f, .066f), point(j, .246f, .066f),
             point(j, .246f, -.066f), point(i, .246f, -.066f), graphite);
        for (float s : sides) {
            const float z = s * .066f;
            face(m, s, point(i, .338f, z), point(j, .338f, z),
                 point(j, .246f, z), point(i, .246f, z), color);
        }
    }
    rod(m, point(0, 0, -.079f), point(0, 0, .079f), .089f, p.dark, 8);
    for (int i = 0; i < count; i += 2)
        bar(m, point(i, .054f, -.017f), point(i, .261f, .009f), .029f, .052f, alloy);
    rod(m, point(0, 0, -.092f), point(0, 0, .092f), .049f, p.trim, 8);
}

void gunship(Mesh& m, Paint p) {
    // Low slung tandem cockpit and faceted cheek plates above two longitudinal skids.
    shell(m, 0.f, {graphite, p.dark, p.team, p.team}, {
        {-.911f, .557f, .891f, .156f}, {-.583f, .326f, 1.081f, .331f},
        {-.120f, .264f, 1.175f, .424f}, {.363f, .228f, 1.024f, .415f},
        {.947f, .242f, .891f, .352f}, {1.345f, .302f, .715f, .246f},
        {1.508f, .392f, .594f, .174f}});
    shell(m, 0.f, canopy, {
        {.224f, .771f, 1.229f, .275f}, {.580f, .699f, 1.226f, .346f},
        {.890f, .639f, 1.047f, .322f}, {1.213f, .603f, .938f, .248f},
        {1.399f, .506f, .657f, .157f}});
    shell(m, 0.f, {carbon, p.dark, graphite, carbon}, {
        {.713f, .657f, 1.171f, .347f}, {.782f, .649f, 1.122f, .343f}});
    bar(m, {.577f, 1.229f, 0.f}, {.889f, 1.057f, 0.f}, .044f, .027f, graphite);
    bar(m, {.862f, 1.066f, 0.f}, {1.217f, .947f, 0.f}, .044f, .025f, graphite);
    bar(m, {1.203f, .953f, 0.f}, {1.405f, .648f, 0.f}, .044f, .023f, graphite);

    // Chin gun, sensor turret and an armored sighting window.
    bevel(m, {1.232f, .290f, 0.f}, {.282f, .216f, .340f}, .062f, graphite, .043f);
    rod(m, {1.237f, .245f, -.162f}, {1.237f, .245f, .162f}, .120f, p.dark, 10);
    rod(m, {1.282f, .255f, 0.f}, {1.820f, .255f, 0.f}, .050f, carbon, 8);
    rod(m, {1.575f, .255f, 0.f}, {1.663f, .255f, 0.f}, .067f, alloy, 8);
    rod(m, {1.763f, .255f, 0.f}, {1.814f, .255f, 0.f}, .063f, graphite, 8);
    box(m, {1.495f, .501f, 0.f}, {.104f, .134f, .241f}, carbon);
    box(m, {1.555f, .503f, 0.f}, {.025f, .077f, .153f}, p.glass);

    shell(m, 0.f, {carbon, p.team, p.light, p.team}, {
        {-1.498f, .616f, .767f, .082f}, {-1.211f, .587f, .811f, .117f},
        {-.855f, .483f, .916f, .163f}, {-.512f, .487f, 1.014f, .239f}});
    tailDuct(m, p);
    for (float s : sides) {
        // Short outriggers, rocket pods, and high-mounted twin turbine intakes.
        wing(m, s, {.274f, .456f, -.269f, .705f, .168f}, {
            {{.850f, .317f, -.240f, .623f, .123f}, p.team, p.light, p.dark},
            {{1.029f, .258f, -.216f, .621f, .100f}, porcelain, graphite, p.dark},
            {{1.127f, .206f, -.182f, .655f, .073f}, p.dark, p.team, p.dark}});
        wing(m, s, {.038f, -.940f, -1.350f, .762f, .088f}, {
            {{.535f, -1.156f, -1.411f, .790f, .050f}, p.team, porcelain, p.dark}});
        const float z = .873f * s;
        rod(m, {-.326f, .433f, z}, {.458f, .433f, z}, .178f, graphite, 10);
        rod(m, {-.204f, .433f, z}, {.263f, .433f, z}, .189f, p.team, 10);
        rod(m, {.289f, .433f, z}, {.358f, .433f, z}, .181f, p.trim, 10);
        for (int i = 0; i < 6; ++i) {
            const float a = tau * float(i) / 6.f;
            const V socket{.453f, .433f + .110f * std::cos(a), z + .110f * std::sin(a)};
            rod(m, socket, socket + V{.019f, 0.f, 0.f}, .045f, ink, 6);
        }
        rod(m, {.456f, .433f, z}, {.475f, .433f, z}, .042f, hot, 6);
        const float turbine = .348f * s;
        shell(m, turbine, {graphite, p.dark, p.team, p.light}, {
            {-.704f, .819f, 1.134f, .147f}, {-.436f, .796f, 1.216f, .179f},
            {.089f, .822f, 1.219f, .185f}, {.305f, .881f, 1.175f, .159f}});
        port(m, {.373f, 1.022f, turbine}, .155f, .074f, 1.f, silver, ink);
        port(m, {-.830f, .994f, turbine}, .139f, .130f, -1.f, alloy, amber);
        vents(m, {-.201f, 1.218f, turbine}, .315f, .190f);
        bevel(m, {.636f, .599f, .345f * s}, {.560f, .196f, .125f}, .049f, p.team, .033f);
        box(m, {.673f, .605f, .411f * s}, {.124f, .088f, .017f}, porcelain);
        for (float x : {-.427f, .626f})
            bar(m, {x, .452f, .213f * s}, {x - .075f, .041f, .423f * s}, .075f, .083f, alloy);
        rod(m, {-.903f, .042f, .423f * s}, {.961f, .042f, .423f * s}, .042f, graphite, 8);
        rod(m, {.944f, .043f, .423f * s}, {1.129f, .110f, .423f * s}, .042f, graphite, 8);
    }
    cone(m, {0.f, 1.072f, 0.f}, {0.f, 1.327f, 0.f}, .257f, .152f, graphite, 10);
    rod(m, {0.f, 1.317f, 0.f}, {0.f, 1.511f, 0.f}, .089f, silver, 10);
    rod(m, {0.f, 1.364f, 0.f}, {0.f, 1.417f, 0.f}, .133f, p.trim, 10);
}

void bomber(Mesh& m, Paint p) {
    // A single deep flying wing with a broken trailing edge. The paired lower doors
    // flank the centerline and remain visible in the underside of the exported model.
    shell(m, 0.f, {carbon, p.dark, p.team, p.team}, {
        {-1.491f, .350f, .690f, .233f}, {-.930f, .137f, .781f, .471f},
        {-.292f, .049f, .912f, .562f}, {.576f, .053f, .959f, .504f},
        {1.188f, .179f, .865f, .415f}, {1.819f, .374f, .676f, .230f},
        {2.104f, .446f, .553f, .059f}});
    shell(m, 0.f, canopy, {
        {.268f, .856f, .969f, .171f}, {.644f, .855f, 1.190f, .301f},
        {.989f, .801f, 1.205f, .293f}, {1.393f, .696f, .885f, .236f},
        {1.510f, .681f, .762f, .146f}});
    shell(m, 0.f, {p.dark, p.dark, p.team, p.team}, {
        {.373f, .858f, 1.062f, .251f}, {.650f, .987f, 1.217f, .303f},
        {.863f, 1.077f, 1.226f, .291f}});
    bar(m, {.836f, 1.211f, 0.f}, {.992f, 1.216f, 0.f}, .048f, .024f, carbon);
    bar(m, {.985f, 1.215f, 0.f}, {1.415f, .882f, 0.f}, .057f, .025f, carbon);
    bevel(m, {-.155f, .910f, 0.f}, {.651f, .074f, .460f}, .096f, p.dark, .027f);
    vents(m, {-.124f, .951f, 0.f}, .466f, .291f);
    for (float s : sides) {
        wing(m, s, {.198f, 1.814f, -1.231f, .717f, .492f}, {
            {{.635f, 1.376f, -1.319f, .658f, .467f}, p.team, p.light, graphite},
            {{1.056f, .798f, -1.039f, .580f, .365f}, p.team, porcelain, p.dark},
            {{1.451f, .278f, -1.622f, .496f, .259f}, p.team, porcelain, p.dark},
            {{1.789f, -.172f, -1.537f, .451f, .211f}, p.team, p.light, p.dark},
            {{1.959f, -.399f, -1.443f, .437f, .172f}, porcelain, silver, graphite},
            {{2.296f, -.829f, -1.936f, .396f, .132f}, p.dark, p.team, graphite},
            {{2.500f, -1.102f, -2.103f, .425f, .096f}, p.team, p.light, p.dark}});
        const float inner = .610f * s, outer = 1.418f * s;
        // Inboard and outboard jets are staggered along the trailing edge.
        shell(m, inner, {graphite, p.dark, p.dark, p.team}, {
            {-1.264f, .291f, .709f, .205f}, {-.516f, .303f, .850f, .250f},
            {.361f, .455f, .855f, .202f}, {.531f, .502f, .768f, .165f}});
        port(m, {-1.461f, .496f, inner}, .194f, .202f, -1.f, alloy, hot);
        vents(m, {-.312f, .852f, inner}, .543f, .251f);
        bevel(m, {.413f, .804f, inner}, {.232f, .177f, .304f}, .042f, graphite, .021f);
        box(m, {.532f, .815f, inner}, {.033f, .115f, .241f}, ink);
        shell(m, outer, {graphite, p.dark, p.team, p.light}, {
            {-1.605f, .249f, .569f, .166f}, {-1.052f, .261f, .645f, .182f},
            {-.438f, .348f, .672f, .169f}, {-.120f, .400f, .548f, .136f}});
        port(m, {-1.773f, .403f, outer}, .153f, .172f, -1.f, alloy, amber);
        vents(m, {-.619f, .662f, outer}, .302f, .171f);
        box(m, {-1.023f, .635f, outer}, {.127f, .046f, .219f}, porcelain);
        bar(m, {.622f, .596f, 1.015f * s}, {-.287f, .472f, 1.692f * s},
            .066f, .023f, p.dark);
        bar(m, {-.403f, .599f, 1.020f * s}, {-.741f, .579f, 1.121f * s},
            .091f, .021f, p.light);
        box(m, {-1.302f, .425f, 2.453f * s}, {.148f, .034f, .072f}, s > 0.f ? navRed : navGreen);
        liftJet(m, {-.211f, .126f, .774f * s}, .193f);
        liftJet(m, {-.930f, .166f, outer}, .184f);
        bevel(m, {.130f, .088f, .268f * s}, {1.521f, .176f, .401f}, .079f, carbon, .059f);
        bevel(m, {.130f, .039f, .268f * s}, {1.447f, .069f, .333f}, .055f, graphite);
        for (float x : {-.370f, .590f})
            box(m, {x, .031f, .432f * s}, {.159f, .042f, .078f}, alloy);
    }
}

void seeker(Mesh& m, Paint p) {
    // Wide, nearly straight wings and an H-tail leave room above the cabin for
    // the rotating search array. The two long sonar cases hang outside the engines.
    shell(m, 0.f, {alloy, porcelain, p.team, p.team}, {
        {-1.694f, .393f, .577f, .093f}, {-1.308f, .292f, .659f, .172f},
        {-.635f, .123f, .802f, .308f}, {.484f, .086f, .818f, .319f},
        {1.066f, .130f, .747f, .308f}, {1.467f, .259f, .622f, .245f},
        {1.652f, .354f, .522f, .161f}});
    bevel(m, {.568f, .092f, 0.f}, {.788f, .184f, .325f}, .110f, graphite, .048f);
    shell(m, 0.f, canopy, {
        {.530f, .662f, .914f, .217f}, {.835f, .622f, .981f, .301f},
        {1.071f, .529f, .977f, .313f}, {1.315f, .517f, .818f, .259f},
        {1.487f, .488f, .602f, .199f}});
    shell(m, 0.f, {p.dark, p.team, p.team, p.light}, {
        {.513f, .715f, .921f, .226f}, {.854f, .850f, 1.000f, .275f},
        {1.049f, .893f, .998f, .255f}});
    bar(m, {1.052f, .982f, 0.f}, {1.316f, .823f, 0.f}, .043f, .027f, graphite);
    bar(m, {1.304f, .824f, 0.f}, {1.498f, .592f, 0.f}, .041f, .023f, graphite);
    orb(m, {1.497f, .362f, 0.f}, {.208f, .196f, .201f}, carbon, 10, 5);
    rod(m, {1.650f, .350f, 0.f}, {1.715f, .350f, 0.f}, .084f, p.glass, 10);

    for (float s : sides) {
        wing(m, s, {.153f, .704f, -.502f, .683f, .228f}, {
            {{.823f, .618f, -.461f, .747f, .201f}, p.team, p.light, p.dark},
            {{1.305f, .489f, -.438f, .672f, .148f}, porcelain, p.team, alloy},
            {{1.610f, .366f, -.434f, .609f, .122f}, p.team, p.dark, p.dark},
            {{1.852f, .221f, -.432f, .627f, .088f}, p.team, porcelain, p.dark},
            {{1.975f, .104f, -.423f, .679f, .070f}, p.trim, p.dark, p.dark}});
        wing(m, s, {.084f, -1.033f, -1.548f, .564f, .114f}, {
            {{.706f, -1.103f, -1.655f, .618f, .070f}, p.team, porcelain, p.dark},
            {{.920f, -1.303f, -1.653f, .626f, .068f}, p.dark, p.trim, graphite}});
        fin(m, {.509f, -1.020f, -1.548f, .641f * s, .069f},
               {1.220f, -1.332f, -1.649f, .739f * s, .034f}, p.team, p.dark);
        const float z = .873f * s;
        shell(m, z, {graphite, p.dark, porcelain, p.team}, {
            {-.567f, .305f, .613f, .146f}, {-.258f, .257f, .696f, .200f},
            {.491f, .233f, .763f, .236f}, {.784f, .238f, .734f, .218f}});
        port(m, {.923f, .488f, z}, .230f, .145f, 1.f, silver, ink);
        port(m, {-.690f, .460f, z}, .140f, .128f, -1.f, alloy, graphite);
        liftJet(m, {.057f, .168f, z}, .172f);
        box(m, {.646f, .745f, z}, {.094f, .043f, .254f}, p.trim);
        bar(m, {-.051f, .600f, 1.410f * s}, {.037f, .207f, 1.410f * s},
            .099f, .259f, graphite);
        store(m, {.730f, .145f, 1.410f * s}, 1.265f, .091f, true);
        box(m, {-.014f, .663f, 1.951f * s}, {.106f, .043f, .051f}, s > 0.f ? navRed : navGreen);
        // A four-point mast carries the revolving dish above the lift surfaces.
        for (float x : {-.344f, .338f})
            bar(m, {x, .696f, .158f * s}, {x * .334f, 1.227f, .073f * s}, .088f, .114f, alloy);
    }
    cone(m, {0, 1.148f, 0}, {0, 1.221f, 0}, .189f, .238f, graphite, 12);
    rod(m, {0, 1.207f, 0}, {0, 1.318f, 0}, .139f, silver, 12);
}

void mainRotor(Mesh& m, Paint p) {
    rod(m, {0, 1.457f, 0}, {0, 1.571f, 0}, .191f, graphite, 12);
    cone(m, {0, 1.560f, 0}, {0, 1.643f, 0}, .168f, .114f, p.team, 12);
    rod(m, {0, 1.630f, 0}, {0, 1.661f, 0}, .080f, p.trim, 10);
    for (int i = 0; i < 4; ++i) {
        const float angle = tau * float(i) * .25f;
        const V axis{std::cos(angle), 0, std::sin(angle)};
        const V perpendicular{axis.z, 0, -axis.x};
        const V origin{0.f, 1.517f, 0.f};
        bar(m, origin + axis * .105f, origin + axis * .392f, .083f, .073f, silver);
        rod(m, origin + axis * .309f - V{0, .050f, 0},
            origin + axis * .309f + V{0, .058f, 0}, .052f, graphite, 6);
        const V base = origin + axis * .356f;
        const V elbow = origin + axis * 1.505f - perpendicular * .061f + V{0, .038f, 0};
        const V tip = origin + axis * 1.790f - perpendicular * .147f + V{0, .039f, 0};
        bar(m, base, elbow, .148f, .043f, carbon);
        bar(m, elbow - axis * .035f, tip, .139f, .047f, p.team);
        bar(m, elbow + (tip - elbow) * .516f, elbow + (tip - elbow) * .794f,
            .146f, .053f, p.trim);
        bar(m, base + axis * .137f, base + axis * .264f - perpendicular * .016f,
            .155f, .066f, graphite);
    }
}

void searchArray(Mesh& m, Paint p) {
    // Radial sector colors and an asymmetric marker make the sweep readable from above.
    cone(m, {0, 1.261f, 0}, {0, 1.340f, 0}, .237f, .676f, graphite, 24);
    cone(m, {0, 1.328f, 0}, {0, 1.425f, 0}, .666f, .701f, p.dark, 24);
    constexpr int n = 24;
    auto pos = [](int i, float radius, float y) {
        const float a = tau * float(i % n) / float(n);
        return V{radius * std::cos(a), y, radius * std::sin(a)};
    };
    for (int i = 0; i < n; ++i) {
        const int j = i + 1;
        const Color sector = (i == 23 || i == 0) ? p.trim :
                             (i == 11 || i == 12) ? porcelain : p.team;
        quad(m, pos(i, .178f, 1.517f), pos(j, .178f, 1.517f),
             pos(j, .568f, 1.492f), pos(i, .568f, 1.492f), sector);
        quad(m, pos(i, .568f, 1.492f), pos(j, .568f, 1.492f),
             pos(j, .704f, 1.418f), pos(i, .704f, 1.418f), (i % 6 == 2 ? p.trim : porcelain));
    }
    cone(m, {0, 1.485f, 0}, {0, 1.535f, 0}, .210f, .160f, p.dark, 12);
    rod(m, {0, 1.523f, 0}, {0, 1.552f, 0}, .080f, p.glass, 10);
}

} // namespace

Mesh aircraft(Aircraft kind, int side) {
    Mesh result;
    result.vertices.reserve(9000);
    const Paint p = paint(side);
    switch (kind) {
        case Aircraft::Interceptor: interceptor(result, p); break;
        case Aircraft::Gunship: gunship(result, p); break;
        case Aircraft::Bomber: bomber(result, p); break;
        case Aircraft::Seeker: seeker(result, p); break;
    }
    return result;
}

Mesh rotor(Aircraft kind, int side) {
    Mesh result;
    if (kind == Aircraft::Gunship) mainRotor(result, paint(side));
    else if (kind == Aircraft::Seeker) searchArray(result, paint(side));
    return result;
}

} // namespace forge::art
