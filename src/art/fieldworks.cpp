#include "mesh.hpp"

namespace forge::art {
namespace {

constexpr Color ink=0x0d1b29, carbon=0x213342, iron=0x3c5261, steel=0x6a8593;
constexpr Color zinc=0xa7bcc0, concrete=0xb3bcb4, bone=0xeeeada, bronze=0xbc6a29;
constexpr Color amber=0xffab2d, lamp=0xffeeac, mint=0x4ff3ce, ice=0xcaffef;
constexpr Color teal=0x117675, cloth=0x273a4e;
constexpr float signs[]{-1.f,1.f};

// Raked plates for the bunker walls and the two styles of beacon housing.
struct Level {
    V at;
    float x,z,clip; // Half extents and corner cut.
    V corner(int i) const {
        const V rim[]{{-x+clip,0,-z},{x-clip,0,-z},{x,0,-z+clip},{x,0,z-clip},
                      {x-clip,0,z},{-x+clip,0,z},{-x,0,z-clip},{-x,0,-z+clip}};
        return at+rim[i];
    }
};
void casting(Mesh& m,Level a,Level b,Color panel,Color edge) {
    for(int i=0;i<8;++i) {
        const int j=(i+1)%8;
        quad(m,a.corner(i),b.corner(i),b.corner(j),a.corner(j),i%2?edge:panel);
        tri(m,a.at,a.corner(i),a.corner(j),edge);
        tri(m,b.at,b.corner(j),b.corner(i),panel);
    }
}

void drum(Mesh& m,float x,float low,float high,float r,Color color,int sides=12) {
    rod(m,{x,low,0},{x,high,0},r,color,sides);
}

// Each firing slit sits back from the armoured lip. The rear face has its
// own entrance instead. The dark recess remains legible at gameplay scale.
void ports(Mesh& m,Paint p,bool manned,float dx,float dz,int count,float pitch) {
    const float plane=dx?1.689f:1.277f;
    auto strip=[&](float inset,float y,float t,float depth,float h,float width,Color c) {
        const V pos{dx*(plane+inset)-dz*t,y,dz*(plane+inset)+dx*t};
        box(m,pos,dx?V{depth,h,width}:V{width,h,depth},c);
    };
    strip(.018f,1.29f,0,.067f,.392f,count*pitch+.063f,ink);
    for(int i=0;i<count;++i) {
        const float z=(i-.5f*(count-1))*pitch;
        strip(.056f,1.217f,z,.065f,.144f,pitch-.047f,iron);
        strip(.093f,1.241f,z,.042f,.069f,pitch-.208f,manned?p.glass:steel);
        strip(.095f,1.417f,z,.194f,.084f,pitch-.058f,p.dark);
    }
    for(int i=0;i<=count;++i)
        strip(.116f,1.303f,(i-.5f*count)*pitch,.298f,.478f,.101f,steel);
}

void bunkerShell(Mesh& m,Paint p,bool manned) {
    bevel(m,{0,.101f,0},{4.4f,.202f,3.6f},.499f,carbon,.046f);
    bevel(m,{0,.219f,0},{4.31f,.142f,3.505f},.465f,zinc,.03f);
    casting(m,{{0,.266f,0},2.07f,1.651f,.412f},{{0,1.061f,0},1.731f,1.323f,.359f},concrete,steel);
    bevel(m,{0,1.052f,0},{3.656f,.222f,2.862f},.367f,p.dark,.053f);
    bevel(m,{0,1.289f,0},{3.382f,.475f,2.558f},.219f,carbon);
    ports(m,p,manned,1,0,2,.761f);
    for(float s:signs) {
        ports(m,p,manned,0,s,3,.744f);
        // Four steel props run from bolted shoes up to the roof corners.
        for(float f:signs) {
            const V foot{1.744f*f,.294f,1.317f*s},top{1.39f*f,1.563f,1.01f*s};
            bevel(m,foot,{.556f,.232f,.561f},.101f,iron,.031f);
            bar(m,foot,top,.424f,.364f,p.dark);
            const V out{.121f*f,0,.121f*s};
            bar(m,foot+out,top+out,.273f,.134f,zinc);
            bar(m,foot+out*1.45f,top+out*1.45f,.122f,.076f,iron);
            box(m,{1.957f*f,.413f,1.331f*s},{.115f,.058f,.242f},p.trim);
            box(m,{1.504f*f,1.528f,1.114f*s},{.34f,.134f,.298f},p.team);
        }
        // The folded armour plates retain a clear seam at the hinge.
        for(int i=-1;i<=1;++i) {
            const float x=.836f*i;
            bar(m,{x,.338f,1.647f*s},{x,.996f,1.381f*s},.779f,.133f,p.team);
            bar(m,{x,.401f,1.689f*s},{x,.493f,1.653f*s},.578f,.061f,p.dark);
            box(m,{x,.768f,1.551f*s},{.274f,.093f,.078f},zinc);
            box(m,{x,1.067f,1.437f*s},{.451f,.104f,.105f},steel);
        }
        bar(m,{2.067f,.338f,.461f*s},{1.791f,.993f,.461f*s},.858f,.144f,p.team);
        bar(m,{2.115f,.426f,.471f*s},{1.897f,.947f,.471f*s},.143f,.062f,bone);
    }
    // Reinforced rear access, with a step and two recessed sliding leaves.
    bevel(m,{-1.855f,.855f,0},{.397f,1.156f,1.524f},.093f,iron,.057f);
    box(m,{-2.048f,.843f,0},{.091f,1.085f,1.206f},ink);
    for(float s:signs) {
        box(m,{-2.091f,.849f,s*.27f},{.072f,.985f,.502f},steel);
        box(m,{-2.136f,.859f,s*.126f},{.082f,.214f,.076f},carbon);
        box(m,{-2.078f,1.255f,s*.609f},{.103f,.175f,.083f},manned?mint:p.trim);
    }
    box(m,{-2.088f,.324f,0},{.214f,.135f,1.498f},iron);
    bevel(m,{-1.825f,1.448f,0},{.676f,.179f,1.755f},.081f,p.dark,.036f);
    box(m,{-2.156f,1.467f,0},{.048f,.079f,.729f},lamp);
    // Overhanging steel eaves and a chamfered, colour-coded roof.
    bevel(m,{0,1.539f,0},{3.877f,.205f,3.07f},.438f,iron,.042f);
    bevel(m,{0,1.661f,0},{3.931f,.157f,3.118f},.438f,bone,.035f);
    casting(m,{{0,1.708f,0},1.921f,1.509f,.421f},{{0,1.899f,0},1.681f,1.278f,.362f},p.team,p.dark);
    for(float s:signs) {
        // Twin bars are the same recognition mark as on Seawall wall caps.
        for(int i=0;i<2;++i)
            box(m,{.782f-.308f*i,1.902f,.974f*s},{.171f,.037f,.443f},bone);
        bar(m,{-.314f,1.914f,1.23f*s},{-1.303f,1.914f,1.23f*s},.123f,.083f,p.dark);
        for(float x:{-.445f,-1.171f})
            box(m,{x,1.937f,1.228f*s},{.116f,.094f,.16f},zinc);
        // Quick-release clamps on the leading roof panel.
        bevel(m,{1.384f,1.913f,.598f*s},{.272f,.09f,.453f},.052f,p.dark,.019f);
        box(m,{1.384f,1.961f,.598f*s},{.155f,.044f,.238f},p.trim);
        box(m,{1.803f,1.675f,.792f*s},{.375f,.115f,.358f},p.dark);
        box(m,{1.993f,1.681f,.791f*s},{.041f,.068f,.241f},manned?lamp:steel);
    }
    bevel(m,{-1.134f,1.924f,.365f},{.714f,.096f,1.113f},.098f,carbon,.027f);
    for(int i=-2;i<=2;++i)
        box(m,{-1.127f,1.975f,.366f+i*.184f},{.511f,.068f,.09f},steel);
    // Stub aerial is common to both poses, with a live cap when occupied.
    bevel(m,{-1.187f,1.963f,-.697f},{.712f,.186f,.532f},.116f,p.dark,.057f);
    const V antenna{-1.267f,2.038f,-.709f};
    cone(m,antenna,antenna+V{0,.184f,0},.148f,.085f,zinc,8);
    rod(m,antenna+V{0,.16f,0},antenna+V{0,.405f,0},.042f,carbon,6);
    rod(m,antenna+V{0,.372f,0},antenna+V{0,.462f,0},.067f,manned?mint:amber,6);
}

// Only the man's shoulders, arms and helmet project through the open hatch.
// Both gloves wrap the grips at the back of the pedestal gun.
void sentry(Mesh& m,Paint p) {
    bevel(m,{-.56f,2.167f,0},{.128f,.651f,1.036f},.051f,p.dark,.03f);
    bevel(m,{-.621f,2.212f,0},{.087f,.499f,.804f},.035f,steel,.021f);
    box(m,{-.663f,2.222f,0},{.041f,.089f,.599f},bone);
    bevel(m,{-.072f,2.05f,0},{.394f,.326f,.498f},.087f,p.dark,.052f);
    bevel(m,{-.036f,2.208f,0},{.424f,.192f,.416f},.083f,carbon,.038f);
    bevel(m,{-.048f,2.382f,0},{.515f,.303f,.489f},.098f,p.team,.073f);
    bevel(m,{.064f,2.357f,0},{.382f,.084f,.49f},.073f,p.dark,.018f);
    bevel(m,{.186f,2.292f,0},{.133f,.127f,.393f},.042f,ink,.02f);
    box(m,{.252f,2.302f,0},{.036f,.077f,.324f},p.glass);
    box(m,{-.074f,2.532f,0},{.309f,.03f,.086f},bone);
    for(float s:signs) {
        rod(m,{-.09f,2.294f,.198f*s},{-.09f,2.294f,.267f*s},.102f,iron,8);
        rod(m,{-.09f,2.294f,.251f*s},{-.09f,2.294f,.291f*s},.061f,p.light,8);
        const V elbow{.116f,2.044f,.393f*s},glove{.453f,2.158f,.151f*s};
        bar(m,{-.044f,2.112f,.218f*s},elbow,.146f,.158f,cloth);
        bevel(m,{-.031f,2.084f,.295f*s},{.247f,.189f,.211f},.041f,p.team,.041f);
        bar(m,elbow,glove,.124f,.145f,iron);
        box(m,glove,{.138f,.141f,.117f},ink);
        box(m,{.481f,2.197f,s*.118f},{.08f,.175f,.085f},steel);
    }
    drum(m,.816f,1.891f,2.174f,.151f,steel,8);
    bevel(m,{.761f,2.254f,0},{.651f,.232f,.302f},.046f,carbon,.043f);
    bevel(m,{.778f,2.374f,0},{.437f,.057f,.211f},.026f,iron,.012f);
    bevel(m,{.749f,2.212f,.233f},{.373f,.277f,.223f},.039f,p.dark,.031f);
    for(int i=0;i<4;++i)
        box(m,{.618f+i*.081f,2.349f,.199f},{.047f,.041f,.241f},p.trim);
    // Forward gun shield leaves the bore and the sight line unobstructed.
    for(float s:signs) {
        bar(m,{1.093f,2.129f,.224f*s},{.978f,2.436f,.224f*s},.208f,.091f,steel);
        box(m,{1.04f,2.27f,.149f*s},{.108f,.094f,.124f},p.team);
    }
    rod(m,{1.041f,2.28f,0},{1.913f,2.28f,0},.065f,ink,8);
    rod(m,{1.072f,2.28f,0},{1.476f,2.28f,0},.093f,steel,8);
    for(int i=0;i<3;++i) {
        const float x=1.171f+.117f*i;
        rod(m,{x,2.28f,0},{x+.049f,2.28f,0},.102f,carbon,8);
    }
    rod(m,{1.794f,2.28f,0},{1.957f,2.28f,0},.092f,iron,8);
    rod(m,{1.946f,2.28f,0},{1.98f,2.28f,0},.059f,ink,8);
}

// Each leg folds out from a chassis rail. The inner arm stays above the
// amphibious kit, then bends down outside its rub rail to the jack shoe.
void jack(Mesh& m,Paint p,bool wing,float f,float s) {
    auto at=[=](float x,float y,float z){return V{x*f,y,z*s};};
    const float k=wing?1.921f:1.89f;
    const V foot=at(k,0,k);
    auto up=[&](float y){return foot+V{0,y,0};};
    if(wing) {
        cone(m,up(0),up(.181f),.329f,.313f,carbon,8);
        cone(m,up(.139f),up(.261f),.324f,.267f,bone,8);
        rod(m,up(.247f),up(.303f),.242f,mint,8);
    } else {
        bevel(m,up(.092f),{.72f,.184f,.72f},.121f,carbon,.037f);
        bevel(m,up(.209f),{.695f,.125f,.695f},.132f,steel,.036f);
        box(m,at(k,.278f,k+.226f),{.372f,.062f,.1f},p.trim);
    }
    rod(m,up(.249f),up(.532f),.157f,zinc,8);
    cone(m,up(.425f),up(.782f),.224f,.201f,p.dark,8);
    rod(m,up(.72f),up(.839f),.221f,wing?bone:amber,8);
    rod(m,up(.816f),up(.887f),.157f,iron,8);
    rod(m,up(.872f),up(.914f),.102f,wing?mint:lamp,8);
    const V hinge=at(.904f,.922f,.998f);
    const V knee=at(wing?1.201f:1.388f,wing?1.263f:1.063f,1.511f);
    bar(m,hinge,knee,.356f,.263f,p.dark);
    bar(m,hinge+V{0,.102f,0},knee+V{0,.102f,0},.269f,.152f,wing?bone:p.team);
    bar(m,knee,up(.596f),.312f,.261f,wing?bone:steel);
    bar(m,knee+V{0,.116f,0},up(.713f),.17f,.097f,wing?p.team:p.trim);
    // Visible cross pin and a telescoping lower strut.
    const V pin=at(.13f,0,-.135f);
    rod(m,knee-pin,knee+pin,.176f,iron,8);
    rod(m,knee+pin*.91f,knee+pin*1.23f,.119f,wing?mint:p.trim,8);
    rod(m,knee-pin*.91f,knee-pin*1.23f,.119f,wing?mint:p.trim,8);
    const V a=at(.942f,.957f,.961f),b=up(.551f);
    rod(m,a,a+(b-a)*.582f,.099f,iron,8);
    rod(m,a+(b-a)*.551f,b,.063f,zinc,8);
}

void socket(Mesh& m,Paint p,bool wing) {
    // A removable cassette rests on the floor of the unladen ore bed.
    // There is no cab, cargo or wheel geometry in this overlay.
    bevel(m,{-.659f,1.267f,0},{1.109f,.521f,1.093f},.134f,iron,.057f);
    bevel(m,{-.662f,1.541f,0},{1.293f,.236f,1.329f},.143f,p.dark,.037f);
    bevel(m,{-.679f,1.677f,0},{1.386f,.216f,1.852f},wing?.332f:.173f,wing?bone:steel,.043f);
    for(float s:signs) {
        bevel(m,{-.079f,.88f,.949f*s},{2.418f,.243f,.298f},.061f,p.dark,.046f);
        box(m,{.032f,.927f,1.099f*s},{1.367f,.091f,.042f},wing?mint:p.trim);
        bar(m,{-.902f,.945f,1.02f*s},{-.679f,1.69f,.839f*s},.298f,.178f,wing?bone:steel);
        bar(m,{-.436f,.927f,1.04f*s},{-.679f,1.683f,.838f*s},.135f,.124f,p.team);
        box(m,{-.675f,1.715f,.919f*s},{.654f,.124f,.103f},p.team);
        for(float f:signs) jack(m,p,wing,f,s);
    }
}

void workLight(Mesh& m,Paint p) {
    // A broad amber Fresnel lantern sits in a steel roll cage. The signal
    // aerial is offset so the lens remains visible looking down the mast.
    constexpr float x=-.665f;
    drum(m,x,1.74f,1.917f,.609f,p.team);
    cone(m,{x,1.891f,0},{x,2.059f,0},.576f,.411f,carbon,12);
    drum(m,x,2.019f,2.157f,.463f,zinc);
    drum(m,x,2.122f,2.745f,.334f,bronze);
    for(int i=0;i<3;++i) {
        const float y=2.145f+i*.183f;
        drum(m,x,y,y+.149f,.359f,i==1?lamp:amber);
    }
    drum(m,x,2.659f,2.742f,.442f,carbon);
    cone(m,{x,2.71f,0},{x,2.849f,0},.468f,.356f,p.team,12);
    drum(m,x,2.832f,2.889f,.256f,p.trim,10);
    drum(m,x,2.874f,2.929f,.174f,lamp,10);
    for(float s:signs) {
        for(float f:signs) {
            const V guard{x+.278f*f,0,.278f*s};
            rod(m,guard+V{0,2.114f,0},guard+V{0,2.704f,0},.041f,iron,6);
        }
        // Two A-frames keep the mast rigid over the moving chassis.
        const V crown{x,2.619f,.632f*s};
        for(float f:signs)
            bar(m,{x+.445f*f,1.743f,.731f*s},crown,.164f,.138f,p.team);
        bar(m,{x,2.594f,.665f*s},{x,2.694f,.379f*s},.132f,.117f,zinc);
        rod(m,{x,2.573f,.58f*s},{x,2.573f,.727f*s},.139f,iron,8);
        rod(m,{x,2.573f,.718f*s},{x,2.573f,.778f*s},.091f,p.trim,8);
    }
    const V post{-1.21f,1.768f,-.541f};
    cone(m,post,post+V{0,.496f,0},.116f,.073f,p.dark,8);
    rod(m,post+V{0,.438f,0},post+V{0,1.516f,0},.042f,iron,7);
    for(float y:{2.784f,3.024f}) box(m,{-1.21f,y,-.541f},{.106f,.064f,.528f},zinc);
    rod(m,post+V{0,1.469f,0},post+V{0,1.582f,0},.068f,amber,8);
}

void wingSignal(Mesh& m,Paint p) {
    constexpr float x=-.687f;
    cone(m,{x,1.754f,0},{x,2.029f,0},.631f,.416f,p.team,12);
    drum(m,x,1.963f,2.071f,.463f,teal);
    drum(m,x,2.046f,2.134f,.445f,mint);
    cone(m,{x,2.092f,0},{x,2.266f,0},.461f,.286f,carbon,12);
    drum(m,x,2.228f,2.305f,.302f,p.trim,10);
    // A faceted emitter with a split, swept antenna on either side.
    cone(m,{x,2.284f,0},{x,2.645f,0},.151f,.283f,mint,8);
    cone(m,{x,2.627f,0},{x,3.102f,0},.28f,.045f,ice,8);
    for(float s:signs) {
        casting(m,{{x+.111f,1.757f,.638f*s},.453f,.185f,.091f},
                  {{x-.053f,2.606f,.891f*s},.366f,.138f,.079f},p.team,bone);
        casting(m,{{x-.046f,2.564f,.891f*s},.373f,.139f,.08f},
                  {{x-.384f,3.302f,.613f*s},.159f,.089f,.051f},bone,p.light);
        bar(m,{x+.43f,1.854f,.738f*s},{x+.223f,2.576f,.966f*s},.091f,.11f,mint);
        bar(m,{x+.235f,2.563f,.971f*s},{x-.293f,3.306f,.666f*s},.108f,.115f,p.team);
        bar(m,{x-.417f,3.288f,.617f*s},{x-.043f,3.251f,.383f*s},.112f,.103f,p.trim);
        rod(m,{x-.041f,2.474f,.937f*s},{x-.041f,2.474f,1.073f*s},.174f,carbon,10);
        rod(m,{x-.041f,2.474f,1.054f*s},{x-.041f,2.474f,1.104f*s},.116f,mint,8);
    }
}

} // namespace

Mesh fieldBunker(int side,int occupied) {
    Mesh m;
    m.vertices.reserve(occupied?11000:8000);
    const Paint p=paint(side);
    bunkerShell(m,p,occupied!=0);
    drum(m,.156f,1.871f,1.977f,.768f,steel,16);
    drum(m,.156f,1.96f,2.006f,.689f,ink,16);
    rod(m,{-.526f,1.986f,-.494f},{-.526f,1.986f,.494f},.083f,zinc,8);
    if(occupied) sentry(m,p);
    else {
        cone(m,{.156f,1.987f,0},{.156f,2.097f,0},.623f,.556f,p.dark,16);
        drum(m,.156f,2.073f,2.117f,.451f,steel,12);
        for(float s:signs) box(m,{.149f,2.128f,.142f*s},{.407f,.065f,.075f},bone);
        box(m,{.655f,2.097f,0},{.161f,.072f,.261f},p.trim);
    }
    return m;
}

Mesh fieldRelay(bool wing,int side) {
    Mesh m;
    m.vertices.reserve(9600);
    const Paint p=paint(side);
    socket(m,p,wing);
    if(wing) wingSignal(m,p);
    else workLight(m,p);
    return m;
}

} // namespace forge::art
