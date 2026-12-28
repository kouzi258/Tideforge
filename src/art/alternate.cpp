#include "mesh.hpp"

namespace forge::art {
namespace {

constexpr float both[]{-1.f,1.f};
constexpr V up{0,1,0},forward{1,0,0};
constexpr Color recess=0x0b1924, carbon=0x253544, steel=0x485f72, alloy=0x8ca7b4;
constexpr Color chrome=0xc4d6d9, ivory=0xf3f1e3, ceramic=0xe9e5d6, mint=0x4ef1ce;
constexpr Color blue=0x116cfd, arc=0x53dcff, ice=0xd2ffff;
constexpr Color hot=0xf54319, orange=0xff8c17, gold=0xffdc5b;

// Convex cross sections, ordered about +X. Each corner can move as the
// armour tapers, so the spine and flanks need no seams at a change of slope.
struct Frame {
    float x,y,z,w,h;
    V rim(int i) const {
        constexpr float height[]{1,1,.38f,-.51f,-1,-1,-.51f,.38f};
        constexpr float width[]{-.54f,.54f,1,1,.71f,-.71f,-1,-1};
        return {x,y+h*height[i],z+w*width[i]};
    }
};

template<int N>
void casing(Mesh& m,Color top,Color edge,Color side,Color base,const Frame (&path)[N]) {
    const Color colors[]{top,edge,side,base,base,base,side,edge};
    for(int i=1;i<7;++i) {
        tri(m,path[0].rim(0),path[0].rim(i+1),path[0].rim(i),base);
        tri(m,path[N-1].rim(0),path[N-1].rim(i),path[N-1].rim(i+1),side);
    }
    for(int n=1;n<N;++n) {
        const Frame a=path[n-1],b=path[n];
        for(int i=0;i<8;++i) {
            const int j=(i+1)%8;
            quad(m,a.rim(i),a.rim(j),b.rim(j),b.rim(i),colors[i]);
        }
    }
}

// A turned lip with a real recessed opening. Clock the radial basis with
// the axis when facing aft so the inner and outer walls keep their winding.
void bell(Mesh& m,V mouth,float r,float dir,float pitch,Color body,Color rim,Color throat,Color core) {
    constexpr float cs[]{1,.8660254f,.5f,0,-.5f,-.8660254f,-1,-.8660254f,-.5f,0,.5f,.8660254f};
    auto ring=[&](int i,float distance,float radius) {
        const float dx=dir*r*distance;
        return mouth+V{dx,pitch*dx+r*radius*cs[i],dir*r*radius*cs[(i+9)%12]};
    };
    constexpr float x[]{-1.27f,-.79f,-.18f,0,0,-.13f,-.83f};
    constexpr float w[]{.74f,.976f,1,.922f,.699f,.62f,.573f};
    const Color colors[]{steel,body,rim,rim,throat,throat};
    for(int i=0;i<12;++i) {
        const int j=(i+1)%12;
        tri(m,ring(i,x[0],0),ring(j,x[0],w[0]),ring(i,x[0],w[0]),carbon);
        for(int k=0;k<6;++k) {
            quad(m,ring(i,x[k],w[k]),ring(j,x[k],w[k]),
                 ring(j,x[k+1],w[k+1]),ring(i,x[k+1],w[k+1]),colors[k]);
        }
        tri(m,ring(i,x[6],0),ring(i,x[6],w[6]),ring(j,x[6],w[6]),core);
    }
}

void gunHouse(Mesh& m,Paint p) {
    // The Seawall hull's upper bearing ends at 1.061.
    rod(m,{0,1.043f,0},{0,1.131f,0},.517f,carbon,16);
    bevel(m,{-.048f,1.169f,0},{1.522f,.168f,1.222f},.213f,p.dark,.037f);
    casing(m,p.team,p.light,p.team,p.dark,{
        {-.924f,1.343f,0,.463f,.153f},{-.614f,1.399f,0,.655f,.239f},
        {.299f,1.402f,0,.613f,.236f},{.669f,1.381f,0,.462f,.173f}});
    for(float s:both) {
        const V out{0,0,s};
        // Side trunnions, armour cheeks and bustle ammunition lockers.
        const V axle{.314f,1.389f,.58f*s};
        rod(m,axle-out*.106f,axle+out*.101f,.223f,carbon,10);
        cone(m,axle+out*.087f,axle+out*.149f,.205f,.158f,ivory,10);
        rod(m,axle+out*.135f,axle+out*.167f,.098f,p.dark,8);
        box(m,axle+out*.167f,{.11f,.052f,.027f},p.trim);
        bar(m,{.251f,1.53f,.478f*s},{.669f,1.441f,.323f*s},.174f,.124f,ivory);
        bevel(m,{-.345f,1.385f,.607f*s},{.656f,.317f,.298f},.069f,p.team,.05f);
        for(float dx:both)
            box(m,{-.345f+.167f*dx,1.389f,.612f*s},{.076f,.343f,.313f},p.dark);
        box(m,{-.345f,1.392f,.755f*s},{.171f,.068f,.027f},p.trim);
        box(m,{-.916f,1.36f,.282f*s},{.041f,.139f,.211f},steel);
        box(m,{-.943f,1.38f,.282f*s},{.034f,.041f,.12f},orange);
        // Wide identification bands flank the elevated breech.
        bar(m,{-.031f,1.637f,.279f*s},{.262f,1.637f,.166f*s},.114f,.038f,ivory);
    }
    // Offset commander hatch and paired rangefinder windows.
    const V hatch{-.361f,1.621f,.143f};
    rod(m,hatch,hatch+up*.083f,.218f,carbon,12);
    cone(m,hatch+up*.076f,hatch+up*.132f,.194f,.158f,p.light,12);
    box(m,hatch+up*.128f,{.074f,.041f,.197f},chrome);
    bevel(m,{-.313f,1.68f,-.228f},{.451f,.212f,.254f},.052f,p.dark,.036f);
    box(m,{-.083f,1.69f,-.228f},{.033f,.104f,.204f},recess);
    for(float s:both)box(m,{-.065f,1.695f,-.228f+.047f*s},{.022f,.061f,.068f},p.glass);
    box(m,{-.699f,1.585f,0},{.119f,.053f,.561f},carbon);
    for(int i=-2;i<=2;++i)box(m,{-.698f,1.609f,i*.105f},{.101f,.035f,.047f},alloy);

    // Short, broad HE tube. Muzzle centre in turret space (1.82, 1.62, 0).
    auto axis=[](float x){return V{x,1.62f+.169f*(x-1.82f),0};};
    bevel(m,axis(.58f),{.459f,.471f,.642f},.082f,p.dark,.054f);
    cone(m,axis(.728f),axis(1.018f),.271f,.212f,alloy,12);
    rod(m,axis(.98f),axis(1.504f),.19f,carbon,12);
    rod(m,axis(1.055f),axis(1.182f),.223f,ivory,12);
    rod(m,axis(1.277f),axis(1.376f),.217f,p.trim,12);
    bell(m,axis(1.82f),.293f,1,.169f,steel,chrome,carbon,recess);
    for(float s:both) {
        const V track{0,.137f,.194f*s};
        rod(m,axis(.707f)+track,axis(1.009f)+track,.068f,p.team,8);
        rod(m,axis(.975f)+track,axis(1.173f)+track,.04f,chrome,8);
    }
}

void missilePod(Mesh& m,Paint p,float s) {
    const float z=.55f*s;
    casing(m,p.team,ceramic,p.team,p.dark,{
        {-.681f,1.498f,z,.211f,.178f},{-.346f,1.534f,z,.304f,.264f},
        {.775f,1.583f,z,.333f,.311f},{1.062f,1.588f,z,.319f,.297f}});
    casing(m,carbon,alloy,carbon,recess,{
        {1.036f,1.588f,z,.309f,.292f},{1.128f,1.588f,z,.305f,.284f}});
    // Triangular three-cell pack. Primary launch point (1.22,1.74,+/- .55).
    for(int i=-1;i<=1;++i) {
        const V tip{1.22f,i==0?1.74f:1.48f,z+i*.145f};
        rod(m,tip-forward*.119f,tip-forward*.037f,.133f,ceramic,8);
        rod(m,tip-forward*.045f,tip-forward*.027f,.107f,recess,8);
        cone(m,tip-forward*.033f,tip,.073f,.028f,i==0?mint:p.trim,8);
    }
    // A ceramic fin carries the launcher pivot and sweeps behind the turret.
    casing(m,ceramic,p.team,p.dark,carbon,{
        {-1.054f,1.806f,.953f*s,.063f,.044f},{-.513f,1.679f,.793f*s,.176f,.124f},
        {.116f,1.586f,.786f*s,.154f,.121f},{.702f,1.552f,.782f*s,.072f,.063f}});
    bar(m,{-.906f,1.814f,.917f*s},{-.254f,1.768f,.794f*s},.061f,.05f,mint);
    const V axle{-.151f,1.553f,.905f*s},out{0,0,s};
    rod(m,axle-out*.074f,axle+out*.054f,.143f,carbon,10);
    cone(m,axle+out*.039f,axle+out*.079f,.122f,.089f,ceramic,10);
    rod(m,axle+out*.076f,axle+out*.091f,.062f,mint,8);
    bar(m,{-.315f,1.8f,z},{.569f,1.881f,z},.132f,.034f,p.dark);
    bar(m,{-.251f,1.819f,z},{.377f,1.879f,z},.066f,.027f,mint);
    for(float x:{.658f,.803f})
        box(m,{x,1.892f,z},{.072f,.029f,.314f},ceramic,s*.159f);
    // Hot-gas vents at the aft end of each pack.
    for(int i=-1;i<=1;++i) {
        box(m,{-.679f,1.501f+.084f*i,z},{.041f,.052f,.271f},recess);
        box(m,{-.702f,1.511f+.084f*i,z},{.019f,.024f,.209f},alloy);
    }
}

void missileHead(Mesh& m,Paint p) {
    // The matching Gale hull has a 1.056 high turntable and a .535 bearing.
    rod(m,{0,1.036f,0},{0,1.149f,0},.436f,recess,12);
    cone(m,{0,1.139f,0},{0,1.236f,0},.45f,.51f,p.dark,12);
    casing(m,p.team,ceramic,p.dark,carbon,{
        {-.918f,1.437f,0,.142f,.096f},{-.521f,1.451f,0,.486f,.252f},
        {.296f,1.424f,0,.494f,.236f},{.856f,1.391f,0,.148f,.091f}});
    rod(m,{0,1.419f,-.686f},{0,1.419f,.686f},.156f,steel,10);
    for(float s:both)missilePod(m,p,s);
    // Exposed targeting spine keeps the gap between the launchers legible.
    casing(m,ceramic,p.light,p.dark,carbon,{
        {-.726f,1.646f,0,.099f,.073f},{-.293f,1.739f,0,.219f,.169f},
        {.131f,1.741f,0,.179f,.144f},{.454f,1.671f,0,.115f,.102f}});
    bar(m,{-.306f,1.901f,0},{.106f,1.886f,0},.104f,.037f,p.team);
    box(m,{.458f,1.679f,0},{.052f,.132f,.182f},recess);
    box(m,{.489f,1.681f,0},{.034f,.082f,.139f},mint);
}

void shieldStrut(Mesh& m,Paint p,float x,float s) {
    const V out{0,0,s},root{1.107f*x,.942f,1.366f*s},heel{1.701f*x,.197f,1.829f*s};
    // Separate ram and hinge links, with a little clearance under the skid
    // so the operating shield does not plant the moving tank in the ground.
    bevel(m,root,{.563f,.436f,.337f},.079f,p.dark,.048f);
    bar(m,root,heel,.202f,.221f,steel);
    bar(m,root+out*.094f,heel+out*.094f,.114f,.154f,p.team);
    rod(m,root-out*.036f,root+out*.244f,.185f,carbon,8);
    cone(m,root+out*.235f,root+out*.292f,.16f,.11f,p.trim,8);
    rod(m,root+out*.283f,root+out*.312f,.076f,steel,8);
    const V a{1.74f*x,.918f,1.321f*s},b=heel+V{.064f*x,.091f,.042f*s};
    const V joint=a+(b-a)*.526f;
    rod(m,a,joint,.112f,p.dark,8);
    rod(m,joint-up*.015f,b,.07f,chrome,8);
    rod(m,joint+(a-joint)*.24f,joint+(b-joint)*.068f,.118f,p.trim,8);
    bevel(m,heel-up*.039f,{.554f,.192f,.398f},.093f,carbon,.044f);
    box(m,heel+out*.191f,{.362f,.058f,.052f},arc);
    // The emitter is cantilevered above the outer end of the skid. Both the
    // crystal and its guard rails stay below the rotating twin cannon bores.
    const V mast{1.588f*x,1.11f,1.831f*s};
    bar(m,heel+up*.012f,mast,.218f,.265f,p.dark);
    bar(m,root+up*.137f,mast,.212f,.145f,alloy);
    bar(m,root+up*.219f,mast+up*.073f,.123f,.073f,ivory);
    bar(m,heel+out*.128f+up*.116f,mast+out*.128f,.072f,.061f,blue);
    cone(m,mast-up*.136f,mast+up*.088f,.172f,.263f,p.team,8);
    rod(m,mast+up*.071f,mast+up*.167f,.27f,steel,8);
    rod(m,mast+up*.153f,mast+up*.21f,.238f,arc,8);
    cone(m,mast+up*.195f,mast+up*.342f,.204f,.158f,blue,8);
    cone(m,mast+up*.328f,mast+up*.512f,.162f,.062f,arc,8);
    rod(m,mast+up*.49f,mast+up*.532f,.063f,ice,6);
    for(float d:both) {
        const V jaw=mast+forward*(d*.203f);
        bar(m,jaw+up*.11f,jaw+forward*(d*.049f)+up*.374f,.139f,.077f,carbon);
        box(m,jaw+forward*(d*.044f)+up*.372f,{.112f,.072f,.151f},ivory);
    }
}

void shieldRig(Mesh& m,Paint p) {
    for(float s:both) {
        for(float x:both)shieldStrut(m,p,x,s);
        // Closed power bus bridges the gap between each pair of track units.
        bevel(m,{0,.913f,1.418f*s},{1.948f,.25f,.186f},.057f,carbon,.036f);
        box(m,{0,.919f,1.514f*s},{1.74f,.088f,.046f},blue);
        for(float x:both)
            box(m,{x*.527f,.923f,1.538f*s},{.502f,.049f,.025f},arc);
        bevel(m,{0,.925f,1.487f*s},{.421f,.355f,.258f},.071f,p.team,.038f);
        box(m,{0,.911f,1.619f*s},{.265f,.145f,.045f},p.dark);
        box(m,{0,.916f,1.646f*s},{.178f,.082f,.025f},ice);
    }
}

void booster(Mesh& m,Paint p,float s) {
    const float z=1.548f*s;
    // Sliding mounts and visible hydraulic rods under the opened cowl.
    for(float x:{-1.124f,.664f}) {
        bar(m,{x+.244f,.685f,.873f*s},{x,.785f,z},.304f,.219f,steel);
        rod(m,{x+.049f,.89f,1.124f*s},{x-.096f,.99f,z},.081f,chrome,8);
    }
    casing(m,carbon,steel,p.team,p.dark,{
        {-2.274f,.949f,z,.277f,.253f},{-1.584f,.967f,z,.342f,.326f},
        {-.343f,.869f,z,.323f,.277f},{.752f,.813f,z,.26f,.223f},
        {1.428f,.839f,z,.282f,.242f}});
    // A compact hot core deep inside the rear exhaust.
    const V jet{-2.553f,.949f,z};
    bell(m,jet,.337f,-1,0,carbon,ceramic,hot,gold);
    rod(m,jet+forward*.31f,jet+forward*.185f,.096f,orange,8);
    cone(m,jet+forward*.193f,jet+forward*.119f,.083f,.032f,gold,8);
    rod(m,{-1.962f,.96f,z},{-1.853f,.96f,z},.336f,hot,10);
    // Swept ceramic covers separate to uncover the orange heat exchanger.
    casing(m,ceramic,p.team,p.dark,carbon,{
        {-2.212f,1.483f,2.029f*s,.067f,.054f},{-1.466f,1.331f,1.927f*s,.149f,.164f},
        {-.282f,1.064f,1.827f*s,.154f,.158f},{.569f,.847f,1.762f*s,.049f,.073f}});
    bar(m,{-1.831f,1.504f,1.976f*s},{-.451f,1.264f,1.83f*s},.101f,.052f,p.team);
    bar(m,{-1.32f,1.439f,1.917f*s},{-.643f,1.319f,1.86f*s},.043f,.036f,mint);
    bar(m,{-1.597f,.924f,1.88f*s},{-.473f,.837f,1.864f*s},.074f,.131f,carbon);
    bar(m,{-1.542f,.92f,1.915f*s},{-.528f,.842f,1.898f*s},.041f,.075f,orange);
    for(int i=0;i<6;++i) {
        const V cell{-1.602f+.184f*i,1.291f-.021f*i,z};
        box(m,cell+up*.011f,{.161f,.11f,.387f},hot);
        box(m,cell+up*.06f,{.12f,.044f,.311f},i%3==2?gold:orange);
        box(m,cell+V{.082f,.036f,0},{.045f,.111f,.422f},steel);
    }
    // Ram-air scoops open forward. The painted lips and dark mesh are
    // visible between the two armour leaves at the strategic camera pitch.
    casing(m,p.team,ceramic,p.team,p.dark,{
        {-.433f,1.059f,z,.261f,.118f},{.406f,1.009f,z,.323f,.297f},
        {1.175f,.979f,z,.308f,.31f},{1.593f,.923f,z,.258f,.201f}});
    casing(m,ceramic,alloy,carbon,p.dark,{
        {1.525f,.932f,z,.256f,.187f},{1.669f,.939f,z,.278f,.209f}});
    bevel(m,{1.67f,.94f,z},{.066f,.32f,.429f},.021f,recess,.026f);
    for(int i=-1;i<=1;++i)
        box(m,{1.704f,.95f+.084f*i,z},{.051f,.032f,.381f},i==0?mint:alloy);
    bar(m,{.236f,1.28f,z},{1.091f,1.293f,z},.138f,.044f,ceramic);
    bar(m,{.504f,1.311f,z},{.989f,1.304f,z},.081f,.028f,mint);
    for(float x:{.529f,.727f,.925f})
        bar(m,{x,.87f,1.857f*s},{x+.096f,1.093f,1.857f*s},.053f,.085f,carbon);
}

} // namespace

Mesh alternateTankHead(bool wing,int side) {
    Mesh m;
    m.vertices.reserve(5000);
    if(wing)missileHead(m,paint(side));
    else gunHouse(m,paint(side));
    return m;
}

Mesh assaultRig(bool wing,int side) {
    Mesh m;
    m.vertices.reserve(wing?6000:8200);
    const Paint p=paint(side);
    if(wing) {
        for(float s:both)booster(m,p,s);
    } else shieldRig(m,p);
    return m;
}

} // namespace forge::art
