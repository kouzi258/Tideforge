#include "mesh.hpp"
#include "../rules.hpp"

#include <array>
#include <cmath>
#include <utility>

namespace forge::art {
namespace {

constexpr Color rubber=0x13232f, carbon=0x253040, iron=0x44596b, zinc=0x96aeb8;
constexpr Color ivory=0xe9e5d6, mint=0x4ef1ce, bronze=0xf8b53b, lamp=0xffecac;
constexpr float flanks[]{-1.f,1.f};
constexpr V up{0,1,0};

// All dimensions are relative to the existing chassis or the rider's soles.
// Water crosses each float between its keel and its painted belt at y=0.
struct Float {
    float aft,fore,offset,beam,top,draft;
    float x(float t) const {return aft+t*(fore-aft);}
};

void floatHull(Mesh& m,const Float& f,float s,Paint p,bool wing) {
    using Rib=std::array<V,8>;
    auto frame=[&](float t,float breadth,float sweep,float roof,float keel)->Rib {
        const float x=f.x(t),z=s*(f.offset+f.beam*sweep),w=breadth*f.beam;
        const float y=roof*f.top,b=-keel*f.draft,h=y-b;
        return {{{x,y,z-w*.67f},{x,y,z+w*.67f},
                 {x,y-h*.18f,z+w},{x,b+h*.28f,z+w*.95f},
                 {x,b,z+w*.48f},{x,b,z-w*.48f},
                 {x,b+h*.28f,z-w*.95f},{x,y-h*.18f,z-w}}};
    };
    auto a=frame(0,.76f,wing?.17f:0,.88f,.67f);
    for(int j=1;j<7;++j)tri(m,a[0],a[j+1],a[j],carbon);
    auto run=[&](const Rib& b,Color deck,Color chine,Color belt) {
        const Color palette[]{deck,chine,belt,p.dark,rubber,p.dark,belt,chine};
        for(int i=0;i<8;++i) {
            const int j=(i+1)%8;
            quad(m,a[i],a[j],b[j],b[i],palette[i]);
        }
        a=b;
    };
    run(frame(.14f,1,0,1,1),wing?ivory:iron,p.light,p.dark);
    run(frame(.65f,1,0,1,1),p.team,wing?ivory:p.light,p.team);
    if(wing) {
        run(frame(.86f,.63f,-.19f,1.11f,.39f),ivory,mint,p.team);
        run(frame(1,.13f,-.43f,1.17f,-.23f),p.team,ivory,mint);
    } else {
        run(frame(.86f,.97f,0,1,.58f),p.team,p.light,p.team);
        run(frame(1,.46f,0,1.08f,-.22f),ivory,bronze,p.team);
    }
    for(int j=1;j<7;++j)tri(m,a[0],a[j],a[j+1],p.dark);
}

// The shaft, recessed screw and contrasting tips are visible from astern.
void screw(Mesh& m,V hub,float r,bool wing) {
    auto axis=[&](float x){return hub+V{r*x,0,0};};
    cone(m,axis(.91f),axis(-.35f),r*.81f,r,carbon,8);
    rod(m,axis(-.31f),axis(-.57f),r*1.025f,wing?ivory:zinc,8);
    rod(m,axis(-.54f),axis(-.62f),r*.86f,rubber,8);
    for(int i=0;i<3;++i) {
        const float a=2*pi*i/3+.32f;
        const V d{0,r*std::cos(a),r*std::sin(a)},t{0,-d.z,d.y};
        const V root=axis(-.69f)+d*.16f,tip=axis(-.73f)+d*.72f+t*.13f;
        const V blade[]{root-t*.08f,root+t*.09f,tip+t*.18f,tip-t*.13f};
        const V back{r*.13f,0,0};
        quad(m,blade[0],blade[1],blade[2],blade[3],wing?mint:bronze);
        quad(m,blade[3]+back,blade[2]+back,blade[1]+back,blade[0]+back,iron);
        for(int j=0;j<4;++j) {
            const V u=blade[j],v=blade[(j+1)%4];
            quad(m,u,u+back,v+back,v,zinc);
        }
    }
    cone(m,axis(-.60f),axis(-.92f),r*.29f,r*.145f,zinc,6);
}

// A swept planing surface, widest at its root. Build the prism in increasing
// Z order on both sides so the top of either foil catches the same light.
void foil(Mesh& m,V root,V end,float chord,Paint p,bool wing) {
    auto section=[&](V o,float w,float h) {
        return std::array<V,4>{{o+V{-.52f*w,0,0},o+V{.24f*w,-h,0},
                                 o+V{.48f*w,0,0},o+V{.18f*w,h,0}}};
    };
    auto a=section(root,chord,.052f),b=section(end,chord*.4f,.029f);
    if(end.z<root.z)std::swap(a,b);
    const Color colors[]{carbon,p.dark,wing?mint:bronze,wing?ivory:p.team};
    for(int i=0;i<4;++i) {
        const int j=(i+1)%4;
        quad(m,a[i],a[j],b[j],b[i],colors[i]);
    }
    quad(m,a[3],a[2],a[1],a[0],p.light);
    quad(m,b[0],b[1],b[2],b[3],p.light);
}

void skiff(Mesh& m,Paint p,bool wing,bool hero) {
    m.vertices.reserve(2400);
    Float f=hero?Float{-.826f,1.013f,.56f,.15f,.117f,.135f}
                :Float{-.665f,.876f,.408f,.126f,.106f,.122f};
    if(wing) {f.fore+=.125f; f.offset-=hero?.109f:.008f;}
    const float length=hero?1.33f:1.067f;
    bevel(m,{0,-.058f,0},{length,.148f,2*f.offset},.107f,iron,.027f);
    bevel(m,{0,.016f,0},{length*.86f,.022f,2*f.offset-.164f},.069f,rubber);
    for(float s:flanks) {
        const float z=s*f.offset;
        floatHull(m,f,s,p,wing);
        screw(m,{f.aft,.003f,z},f.beam*.78f,wing);
        for(float u:{.227f,.602f}) {
            const float x=f.x(u);
            bar(m,{x,.005f,z*.60f},{x+(wing?.074f:0),f.top*.87f,z},
                .079f,.065f,wing?ivory:zinc);
        }
        box(m,{f.x(.445f),f.top,z},{length*.316f,.027f,f.beam*.55f},hero?bronze:ivory);
        if(hero) {
            foil(m,{-.29f,.056f,z},{wing?-.691f:-.53f,.099f,z+s*.32f},.392f,p,wing);
        } else {
            bevel(m,{-.5f,.119f,z},{.201f,.103f,.174f},.024f,bronze,.019f);
            box(m,{-.5f,.17f,z},{.044f,.019f,.151f},carbon);
        }
    }
    // Keep the footwell clear even for the hero's staggered stance.
    bevel(m,{length*.439f,.04f,0},{.195f,.092f,f.offset*1.6f},.061f,p.team,.023f);
    box(m,{length*.464f,.085f,0},{.075f,.023f,f.offset*.86f},wing?mint:lamp);
}

void vehicleFloats(Mesh& m,Float f,K k,Paint p,bool wing) {
    m.vertices.reserve(3900);
    if(wing) {
        f.fore+=.136f;
        f.offset+=k==K::MCV?.053f:.02f;
    }
    for(float s:flanks) {
        const float z=s*f.offset,w=f.beam,h=f.top;
        floatHull(m,f,s,p,wing);
        screw(m,{f.aft,h*.17f,z},w*.865f,wing);
        // Hinged chassis brackets and their exposed deck straps.
        for(float t:{.28f,.59f}) {
            const float x=f.x(t);
            const float attach=wing&&k==K::Scout?.273f:.56f;
            bar(m,{x+(wing?.228f:0),h*1.19f,z*attach},{x,h*.96f,z},w*.8f,w*.56f,iron);
            box(m,{x,h,z},{w*.685f,.072f,w*1.62f},wing?ivory:carbon);
            box(m,{x,h+.035f,z+s*w*.26f},{w*.44f,.024f,w*.683f},wing?mint:zinc);
        }
        // Rub rail on the exposed belt, above the hydrofoil roots.
        const float rail=z+s*w*.985f;
        bar(m,{f.x(.166f),h*.51f,rail},{f.x(.631f),h*.51f,rail},
            w*.245f,h*.217f,p.dark);
        bar(m,{f.x(.21f),h*.51f,rail+s*w*.126f},{f.x(wing?.538f:.412f),h*.51f,rail+s*w*.126f},
            .025f,h*.103f,wing?mint:zinc);
        for(float t:{.549f,.589f})
            box(m,{f.x(t),h*.51f,rail+s*w*.122f},{w*.239f,h*.242f,.044f},wing?ivory:bronze);
        // Intake grille above the water screw.
        bevel(m,{f.x(.157f),h,z},{w*2.34f,.135f,w*1.28f},w*.28f,p.dark,.029f);
        for(int i=-1;i<=1;++i)
            box(m,{f.x(.157f)+i*.54f*w,h+.068f,z},{w*.285f,.028f,w*.94f},wing?mint:zinc);
        const float bow=f.x(.765f);
        if(k==K::Scout) {
            foil(m,{f.x(.38f),.114f,z},{f.x(wing?.131f:.232f),.145f,z+s*.45f},.681f,p,wing);
            foil(m,{bow,.065f,z},{bow-.166f,.093f,z+s*.327f},.33f,p,wing);
            bar(m,{f.x(.35f),h,z},{f.x(.524f),h,z},w*.62f,.029f,wing?mint:ivory);
        } else if(k==K::Hauler) {
            // Flared guide vanes funnel floating ore towards the existing teeth.
            const V elbow{f.x(.83f),h*1.092f,z},tip{f.fore+.139f,.171f,z*.821f};
            bar(m,{f.x(.66f),h+.017f,z},elbow,.177f,.105f,bronze);
            bar(m,elbow,tip,.169f,.166f,bronze);
            bar(m,tip,{1.448f,.233f,.685f*s},.122f,.143f,iron);
            rod(m,elbow-V{0,0,w*.43f},elbow+V{0,0,w*.43f},.121f,carbon,8);
            for(int i=-1;i<=1;++i)
                box(m,{f.x(.43f)+i*.151f,h,z},{.081f,.032f,.289f},bronze,s*.32f);
        } else if(k==K::MCV) {
            // Spud legs lock the transporter in place while the base unfolds.
            for(float t:{.352f,.722f}) {
                const V c{f.x(t),h,z+s*w*(wing&&t>.65f?-.04f:.17f)};
                rod(m,c-up*.45f,c+up*.108f,.212f,carbon,8);
                cone(m,c+up*.095f,c+up*.174f,.194f,.15f,wing?ivory:p.trim,8);
                rod(m,c+up*.166f,c+up*.198f,.103f,wing?mint:iron,6);
            }
        } else {
            // Recovery cable reel and a mint service mark.
            const V c{f.x(.714f),h+.068f,z},r{0,0,.135f*s};
            rod(m,c-r,c+r,.127f,iron,8);
            for(float end:flanks)rod(m,c+r*end*.79f,c+r*end*1.19f,.154f,bronze,8);
            box(m,{f.x(.438f),h,z},{.316f,.025f,.086f},mint);
            box(m,{f.x(.438f),h+.005f,z},{.094f,.031f,.29f},mint);
        }
    }
}

// One edge of a six-unit foundation, including its clockwise corner. The
// steel frame sits below the building, with the water at local y=-.33.
void quay(Mesh& m,Paint p,bool wing) {
    bevel(m,{0,-.317f,2.596f},{5.08f,.466f,.59f},.13f,p.dark,.033f);
    for(float s:flanks) {
        const float x=s*1.37f;
        bevel(m,{x,-.264f,2.722f},{1.929f,.425f,.472f},wing?.197f:.095f,p.team,.05f);
        box(m,{x,-.052f,2.754f},{1.315f,.036f,.138f},wing?ivory:p.light);
        box(m,{x,-.178f,2.951f},{1.389f,.067f,.038f},wing?mint:p.light);
        for(float u:flanks) {
            const float at=x+u*.642f;
            box(m,{at,-.28f,2.95f},{.136f,.439f,.1f},rubber);
            box(m,{at,-.092f,2.784f},{.134f,.147f,.29f},iron);
        }
    }
    // A recessed double bitt between two independently sealed float cells.
    bevel(m,{0,-.293f,2.728f},{.711f,.278f,.479f},.081f,iron,.035f);
    for(float s:flanks) {
        const V foot{.138f*s,-.178f,2.771f};
        rod(m,foot,foot+up*.12f,.064f,rubber,6);
        rod(m,foot+up*.109f,foot+up*.15f,.092f,zinc,6);
    }
    box(m,{0,-.222f,2.964f},{.399f,.065f,.041f},wing?mint:p.trim);
    // Angled corners carry a protected harbour lamp and two warning stripes.
    const V corner{2.559f,-.285f,2.559f};
    bevel(m,corner,{.806f,.493f,.479f},.078f,wing?ivory:iron,.05f,pi*.25f);
    box(m,corner+V{.034f,.244f,.034f},{.352f,.048f,.183f},carbon,pi*.25f);
    box(m,corner+V{.043f,.268f,.043f},{.247f,.025f,.113f},wing?mint:lamp,pi*.25f);
    for(float s:flanks)
        box(m,corner+V{.149f+s*.181f,.038f,.149f-s*.181f},{.099f,.271f,.095f},
            wing?p.team:p.trim,pi*.25f);
}

V radial(float a) {return {std::cos(a),0,std::sin(a)};}

// The water-worn lower shelf and the dry ochre cap are separate colour
// bands on the same irregular outline. Smaller pieces break up the shore.
template<int N>
void basalt(Mesh& m,V o,float radius,float height,float phase,bool rich) {
    std::array<V,N> bottom,edge,crest;
    for(int i=0;i<N;++i) {
        const float a=2*pi*i/N;
        const V d=radial(a+phase)*(radius*(1+.054f*std::sin(3*a+phase)+.064f*std::cos(5*a)));
        bottom[i]=o+d*.883f-up*(height*.84f);
        edge[i]=o+d+up*(height*(.47f+.114f*std::sin(a*2)));
        crest[i]=o+d*(.81f+.074f*std::cos(3*a))+up*(height*(.88f+.12f*std::cos(a*4+phase)));
    }
    for(int i=0;i<N;++i) {
        const int j=(i+1)%N;
        tri(m,o-up*(height*.84f),bottom[i],bottom[j],carbon);
        quad(m,bottom[i],edge[i],edge[j],bottom[j],i%3?0x254752:0x438377);
        quad(m,edge[i],crest[i],crest[j],edge[j],i%2?0x514136:0x67504a);
        tri(m,o+up*height,crest[j],crest[i],rich?0x574448:0x876345);
    }
}

void nugget(Mesh& m,V foot,float width,float height,float angle,float lean,bool rich) {
    constexpr Color faces[]{0xf0a21a,0xffc430,0xdb7510,0xf79b13,0xffbf1e,0xbb5f13};
    constexpr Color richFaces[]{0xffba08,0xffe049,0xf59010,0xffcb0c,0xffdf27,0xe4880a};
    const V tilt=radial(angle)*lean,apex=foot+up*height+tilt;
    std::array<V,6> low,high;
    for(int i=0;i<6;++i) {
        const float a=i*pi/3;
        const V d=radial(a+angle)*width;
        low[i]=foot+d*.71f;
        high[i]=foot+d+tilt*.56f+up*(height*(.65f+.09f*std::sin(a)));
    }
    for(int i=0;i<6;++i) {
        const int j=(i+1)%6;
        tri(m,foot,low[i],low[j],0xa05b25);
        quad(m,low[i],high[i],high[j],low[j],rich?richFaces[i]:faces[i]);
        const Color cap=rich?(i%3==0?0xfffce7:i%2?0xffed82:0xffdb2f)
                            :(i%3==0?0xffef92:i%2?0xffcf30:0xffae13);
        tri(m,high[i],apex,high[j],cap);
    }
}

void buoy(Mesh& m,float angle,bool rich) {
    const V out=radial(angle),o=out*2.056f;
    bar(m,out*1.54f+up*.124f,o+up*.056f,.078f,.081f,zinc);
    rod(m,o-up*.141f,o+up*.107f,.22f,rubber,8);
    cone(m,o+up*.087f,o+up*.24f,.201f,.133f,0xe96c2c,8);
    rod(m,o+up*.217f,o+up*.294f,.138f,ivory,8);
    cone(m,o+up*.284f,o+up*.479f,.114f,.069f,0xe96c2c,6);
    rod(m,o+up*.465f,o+up*.51f,.115f,carbon,6);
    rod(m,o+up*.502f,o+up*.61f,.079f,rich?lamp:mint,6);
}

} // namespace

Mesh swimKit(K k,bool wing,int side) {
    Mesh m;
    const auto p=paint(side);
    switch(k) {
        case K::Hero:case K::Engineer:skiff(m,p,wing,k==K::Hero);break;
        case K::Scout:vehicleFloats(m,{-1.21f,1.44f,.881f,.19f,.35f,.176f},k,p,wing);break;
        case K::Hauler:vehicleFloats(m,{-1.54f,1.805f,1.14f,.25f,.487f,.237f},k,p,wing);break;
        case K::MCV:vehicleFloats(m,{-2.058f,2.29f,1.541f,.337f,.589f,.29f},k,p,wing);break;
        case K::Mechanic:vehicleFloats(m,{-1.57f,1.736f,1.166f,.232f,.434f,.21f},k,p,wing);break;
        default:break;
    }
    return m;
}

Mesh pontoon(bool wing,int side) {
    Mesh m,edge;
    const auto p=paint(side);
    edge.vertices.reserve(1620);
    quay(edge,p,wing);
    m.vertices.reserve(4*edge.vertices.size()+300);
    bevel(m,{0,-.379f,0},{5.231f,.463f,5.231f},.39f,rubber,.046f);
    bevel(m,{0,-.137f,0},{5.377f,.274f,5.377f},.32f,wing?zinc:iron,.069f);
    for(int i=0;i<4;++i)append(m,edge,{},pi*.5f*i);
    return m;
}

Mesh offshoreOre(bool rich) {
    Mesh m;
    m.vertices.reserve(4800);
    basalt<15>(m,{},1.838f,.226f,.216f,rich);
    // A crown of broad hexagonal prisms, with small satellite crystals only
    // on rich deposits. The two navigation buoys flank the approach channel.
    nugget(m,{-.067f,.157f,-.12f},rich?.502f:.445f,rich?1.301f:1.235f,4.37f,.146f,rich);
    for(int i=0;i<5;++i) {
        const float a=.278f+2*pi*i/5;
        nugget(m,radial(a)*.58f+up*.15f,.367f+.04f*std::sin(2*a),
               .88f+.157f*std::cos(a*3)+(rich?.096f:0),a,.269f,rich);
    }
    for(int i=0;i<9;++i) {
        const float a=.15f+2*pi*i/9,b=a+.353f;
        nugget(m,radial(a)*1.148f+up*.118f,.276f+.043f*std::cos(3*a),
               .539f+.118f*std::sin(a*4)+(rich?.131f:0),a,.304f,rich);
        basalt<6>(m,radial(b)*1.637f,.317f,.251f+.1f*std::sin(b*3),b,rich);
        if(rich)nugget(m,radial(b)*1.442f+up*.097f,.179f,.494f,b,.194f,true);
    }
    buoy(m,.157f,rich);
    buoy(m,2.947f,rich);
    return m;
}

} // namespace forge::art
