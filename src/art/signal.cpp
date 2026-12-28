#include "mesh.hpp"
#include <cmath>
#include <numbers>

namespace forge::art {
namespace {

constexpr Color ink=0x101d2b, graphite=0x253040, iron=0x374d5d, steel=0x657e8f;
constexpr Color silver=0xa0b7c1, ceramic=0xebeadd, brass=0xba7624, gold=0xffbe33;
constexpr Color amber=0xff8231, lamp=0xffec9a, white=0xfffce5, mint=0x4ef1ce;
constexpr Color plum=0x453065, violet=0x8448e2, lilac=0xbe75ff, spark=0xf7cdff;
constexpr float root=.866025404f, sixth=1.047197551f, quarter=1.570796327f;

// All sectors share their end points, including the seam at twelve o'clock.
constexpr V compass[] = {
    {1,0,0},{root,0,.5f},{.5f,0,root},{0,0,1},{-.5f,0,root},{-root,0,.5f},
    {-1,0,0},{-root,0,-.5f},{-.5f,0,-root},{0,0,-1},{.5f,0,-root},{root,0,-.5f}
};
constexpr V radial(int i,float r,float y) {
    const V d=compass[i%12];
    return {r*d.x,y,r*d.z};
}

// Each tier carries the colour of the band below it. Only the two ends are
// capped, keeping the profile inexpensive when several projectiles fall at once.
struct Tier { float y,r; Color colour; };
template<unsigned N>
void spindle(Mesh& m,const Tier (&profile)[N],Color top) {
    const Tier low=profile[0], high=profile[N-1];
    for(int i=0;i<12;++i) {
        V a=radial(i,low.r,low.y), b=radial(i+1,low.r,low.y);
        tri(m,{0,low.y,0},a,b,low.colour);
        for(unsigned j=1;j<N;++j) {
            const Tier t=profile[j];
            const V u=radial(i,t.r,t.y), v=radial(i+1,t.r,t.y);
            quad(m,a,u,v,b,t.colour);
            a=u; b=v;
        }
        tri(m,{0,high.y,0},b,a,top);
    }
}

// A polygonal rail with independently lit upper and inner surfaces. Nothing
// spans the aperture, even on the underside of the orbital focusing frame.
void rail(Mesh& m,int step,float inner,float outer,float bottom,float top,
          Color face,Color outside,Color inside) {
    for(int i=0;i<12;i+=step) {
        const int j=i+step;
        const V a=radial(i,inner,bottom), b=radial(j,inner,bottom);
        const V c=radial(j,outer,bottom), d=radial(i,outer,bottom);
        const V lift{0,top-bottom,0};
        quad(m,a+lift,b+lift,c+lift,d+lift,face);
        quad(m,a,d,c,b,outside);
        quad(m,d,d+lift,c+lift,c,outside);
        quad(m,b,b+lift,a+lift,a,inside);
    }
}

void flare(Mesh& m,Paint p) {
    m.vertices.reserve(1920);
    // The canopy trails slightly behind the payload. Twelve inflated fabric
    // gores meet at the vent and terminate in a scalloped double hem.
    constexpr V drift{0,0,-.690f};
    auto seam=[](int i,float r,float y) { return radial(i,r,y)+drift; };
    auto crown=[](int i,float r,float y) {
        return (compass[i]+compass[(i+1)%12])*(r*.51763809f)+V{0,y,drift.z};
    };
    for(int i=0;i<12;++i) {
        const int j=i+1;
        const Color cloth=i%3==0 ? ceramic : p.team;
        const Color edge=i%3==0 ? gold : p.dark;
        const V u=seam(i,.148f,1.60f), v=seam(j,.148f,1.60f);
        const V a=seam(i,.245f,1.584f), b=seam(j,.245f,1.584f);
        const V c=seam(i,.675f,1.481f), d=seam(j,.675f,1.481f);
        const V e=seam(i,1.019f,1.208f), f=seam(j,1.019f,1.208f);
        const V g=seam(i,1.042f,1.127f), h=seam(j,1.042f,1.127f);
        const V mid=crown(i,.727f,1.536f), skirt=crown(i,1.073f,1.156f);
        const V hem=crown(i,1.10f,1.070f);
        tri(m,a,b,mid,cloth);
        tri(m,a,mid,c,cloth); tri(m,b,d,mid,cloth);
        quad(m,c,mid,skirt,e,cloth); quad(m,mid,d,f,skirt,cloth);
        quad(m,e,skirt,hem,g,edge); quad(m,skirt,f,h,hem,edge);
        quad(m,u,v,b,a,gold);
        quad(m,u,seam(i,.128f,1.526f),seam(j,.128f,1.526f),v,p.dark);
        if(i%2==0) {
            const V attachment=radial(i,.106f,.443f);
            rod(m,g,attachment,.014f,graphite,5);
            rod(m,g,g+(attachment-g)*.123f,.024f,ceramic,5);
        }
    }
    const Tier capsule[]={
        {0,.086f,white},{.061f,.167f,lamp},{.222f,.197f,white},
        {.287f,.182f,amber},{.314f,.203f,brass},{.371f,.203f,gold},
        {.394f,.166f,ink},{.455f,.146f,p.team},{.492f,.089f,silver}
    };
    spindle(m,capsule,iron);
}

void focus(Mesh& m,Paint p) {
    m.vertices.reserve(6300);
    rail(m,2,3.361f,4.239f,-.158f,.092f,iron,p.dark,brass);
    rail(m,2,3.234f,3.529f,-.098f,.151f,gold,brass,lamp);
    rail(m,2,4.141f,4.329f,-.096f,.153f,silver,steel,ink);
    // A short bore, insulated socket and double bus on each of the six
    // corners. The innermost face of the bore is 2.72 units from the axis.
    Mesh socket;
    bevel(socket,{3.8295f,0,0},{1.322f,.550f,1.036f},.226f,p.dark,.062f);
    bevel(socket,{3.867f,.217f,0},{1.141f,.284f,.899f},.143f,p.team,.061f);
    box(socket,{4.263f,.356f,0},{.117f,.046f,.598f},ceramic);
    box(socket,{3.758f,.358f,0},{.574f,.059f,.296f},ink);
    for(float side : {-1.f,1.f}) {
        box(socket,{3.756f,.394f,.079f*side},{.497f,.047f,.085f},gold);
        box(socket,{3.895f,-.099f,.518f*side},{.437f,.148f,.077f},steel);
    }
    cone(socket,{3.314f,.008f,0},{2.939f,.008f,0},.354f,.298f,brass,8);
    rod(socket,{2.972f,.008f,0},{2.774f,.008f,0},.269f,gold,8);
    cone(socket,{2.794f,.008f,0},{2.720f,.008f,0},.232f,.182f,lamp,8);
    for(int i=0;i<6;++i) {
        append(m,socket,{},-sixth*i);
        const V a=radial(2*i,3.831f,.151f), b=radial(2*i+2,3.831f,.151f);
        const V d=b-a;
        bar(m,a+d*.126f,b-d*.126f,.481f,.137f,p.team);
        for(float t : {.169f,.789f})
            bar(m,a+d*t,a+d*(t+.042f),.610f,.186f,ceramic);
        const V lift{0,.076f,0};
        bar(m,a+d*.272f+lift,b-d*.272f+lift,.182f,.052f,p.dark);
        bar(m,a+d*.304f+lift*1.43f,b-d*.304f+lift*1.43f,.093f,.039f,lamp);
    }
}

// A tapered, swept ceramic airfoil. The relay carries a horizontal blade.
// The entry vehicle rolls the same section through a quarter turn about X
// so that its long chord follows the descending spindle.
struct Rib { float x,nose,tail,lift,depth; Color skin; };
template<unsigned N>
void foil(Mesh& m,const Rib (&ribs)[N],bool vertical,Color edge,Color back) {
    struct Section { V p[6]; };
    const auto section=[vertical](Rib r) {
        auto point=[&](float u,float v) {
            const float span=r.nose+(r.tail-r.nose)*u;
            const float rise=r.lift+r.depth*v;
            return vertical ? V{r.x,span,-rise} : V{r.x,rise,span};
        };
        return Section{{point(0,0),point(.083f,.595f),point(.365f,1),
                         point(1,0),point(.365f,-1),point(.083f,-.595f)}};
    };
    auto a=section(ribs[0]);
    for(int j=1;j<5;++j) tri(m,a.p[0],a.p[j+1],a.p[j],graphite);
    for(unsigned i=1;i<N;++i) {
        const auto b=section(ribs[i]);
        const Color paint=ribs[i].skin;
        const Color bands[]{edge,ceramic,paint,vertical ? paint : back,back,edge};
        for(int k=0;k<6;++k) {
            const int j=(k+1)%6;
            quad(m,a.p[k],a.p[j],b.p[j],b.p[k],bands[k]);
        }
        a=b;
    }
    for(int j=1;j<5;++j) tri(m,a.p[0],a.p[j],a.p[j+1],edge);
}

void sunDart(Mesh& m,Paint p) {
    m.vertices.reserve(1700);
    // Like the other airborne munitions the pivot is halfway along the hull.
    const Tier hull[]={
        {-2.50f,.026f,white},{-2.174f,.143f,lamp},{-1.605f,.248f,gold},
        {-1.384f,.277f,ceramic},{-1.231f,.286f,p.dark},{-.576f,.316f,p.team},
        {-.434f,.320f,mint},{.081f,.339f,graphite},{.941f,.336f,ceramic},
        {1.456f,.278f,p.team},{1.722f,.246f,gold},{1.872f,.275f,p.dark},
        {2.172f,.279f,graphite},{2.331f,.232f,gold},{2.500f,.113f,lamp}
    };
    spindle(m,hull,white);
    Mesh fin;
    const Rib spine[]={
        {.211f,-1.468f,1.883f,0,.092f,p.dark},
        {.376f,-.868f,1.812f,.012f,.117f,p.dark},
        {.492f,-.103f,1.913f,.031f,.106f,p.team},
        {.733f,1.034f,2.247f,.049f,.062f,p.team},
        {.776f,1.282f,2.336f,.047f,.056f,mint},
        {.8468f,1.766f,2.446f,.044f,.030f,gold}
    };
    foil(fin,spine,true,gold,ceramic);
    for(int i=0;i<3;++i) append(m,fin,{},(i*2+.5f)*sixth);
}

void stormRelay(Mesh& m,Paint p) {
    m.vertices.reserve(3100);
    // The triangular bus hangs below the three raised wings. A second,
    // circular rail cradles the violet projector without closing the slots.
    rail(m,4,1.564f,1.914f,-.186f,-.051f,plum,graphite,violet);
    rail(m,4,1.662f,1.813f,-.061f,.009f,spark,lilac,lilac);
    rail(m,1,.537f,.709f,-.104f,.087f,p.dark,iron,violet);
    rail(m,1,.604f,.683f,.069f,.126f,mint,ceramic,ceramic);
    const Tier prism[]={
        {-.459f,.049f,spark},{-.196f,.263f,lilac},{-.143f,.322f,violet},
        {-.071f,.344f,plum},{.063f,.344f,p.team},{.119f,.366f,gold},
        {.163f,.301f,plum},{.268f,.266f,violet},{.430f,.079f,spark}
    };
    spindle(m,prism,white);
    Mesh wing;
    const Rib ribs[]={
        {.586f,-.131f,.134f,.006f,.089f,graphite},
        {.852f,-.312f,.428f,.047f,.147f,p.dark},
        {1.098f,-.340f,.685f,.151f,.184f,p.team},
        {1.302f,-.298f,.533f,.198f,.149f,p.team},
        {1.794f,-.156f,.148f,.302f,.098f,ceramic},
        {1.996f,-.069f,.055f,.334f,.025f,lilac}
    };
    foil(wing,ribs,false,lilac,p.dark);
    bar(wing,{.916f,-.009f,.019f},{1.489f,-.102f,0},.158f,.129f,iron);
    bar(wing,{1.318f,.339f,.047f},{1.867f,.393f,-.009f},.090f,.065f,violet);
    bar(wing,{1.321f,.369f,.046f},{1.833f,.419f,-.009f},.049f,.034f,spark);
    rod(wing,{1.098f,.243f,.047f},{1.098f,.365f,.047f},.186f,plum,8);
    rod(wing,{1.098f,.351f,.047f},{1.098f,.411f,.047f},.116f,lilac,8);
    for(int i=0;i<3;++i) {
        append(m,wing,{},i*2*sixth);
        bar(m,radial(4*i,.282f,-.014f),radial(4*i,.606f,-.014f),.126f,.122f,plum);
        bar(m,radial(4*i,.307f,.052f),radial(4*i,.545f,.052f),.065f,.046f,lilac);
    }
}

void jammer(Mesh& m,Paint p) {
    m.vertices.reserve(7200);
    // Deployed landing struts support the mast while four insulated panels
    // hinge away from the central pulse column.
    const Tier mast[]={
        {0,.428f,ink},{.146f,.513f,graphite},{.219f,.505f,silver},
        {.634f,.426f,p.team},{.723f,.461f,p.dark},{.804f,.478f,ceramic},
        {.867f,.371f,iron},{1.419f,.371f,plum},{1.532f,.493f,p.dark},
        {1.679f,.477f,p.team},{1.772f,.318f,silver},{1.808f,.243f,ink},
        {2.283f,.243f,violet},{2.334f,.306f,spark},{2.391f,.343f,plum},
        {2.528f,.321f,p.team},{2.613f,.271f,ceramic},{2.674f,.211f,iron},
        {2.834f,.214f,lilac},{3,.063f,spark}
    };
    spindle(m,mast,white);
    for(float y : {.914f,1.091f,1.268f}) {
        rod(m,{0,y,0},{0,y+.089f,0},.414f,violet,12);
        rod(m,{0,y+.062f,0},{0,y+.101f,0},.420f,lilac,12);
    }
    Mesh bay;
    // Each ground shoe has its own hydraulic ram and two load-bearing forks.
    bevel(bay,{1.218f,.093f,0},{.543f,.186f,.502f},.094f,graphite,.033f);
    bevel(bay,{1.214f,.207f,0},{.474f,.137f,.426f},.071f,p.team,.027f);
    box(bay,{1.359f,.278f,0},{.074f,.029f,.284f},gold);
    for(float s : {-1.f,1.f}) {
        bar(bay,{.349f,.535f,.155f*s},{1.162f,.205f,.155f*s},.106f,.175f,iron);
        bar(bay,{.277f,1.733f,.158f*s},{1.045f,2.356f,.169f*s},.070f,.076f,silver);
    }
    rod(bay,{.393f,.719f,0},{1.187f,.237f,0},.066f,silver,7);
    rod(bay,{.413f,.712f,0},{.789f,.479f,0},.105f,p.dark,7);
    box(bay,{.474f,.626f,0},{.284f,.229f,.466f},p.team);
    // A lower gimbal, a hinged blade and a pale emitter tip form one panel.
    rod(bay,{.451f,1.556f,-.269f},{.451f,1.556f,.269f},.152f,iron,8);
    for(float s : {-1.f,1.f})
        rod(bay,{.451f,1.556f,.254f*s},{.451f,1.556f,.302f*s},.086f,gold,7);
    const V pivot{.453f,1.553f,0}, elbow{.962f,1.944f,0}, tip{1.253f,2.631f,0};
    const V reach=tip-elbow;
    bar(bay,pivot,elbow,.363f,.263f,p.dark);
    bar(bay,elbow-reach*.107f,tip,.448f,.217f,p.team);
    bar(bay,elbow+reach*.576f,elbow+reach*.719f,.461f,.232f,ceramic);
    bar(bay,elbow+reach*.885f,tip+reach*.035f,.482f,.256f,plum);
    bar(bay,tip+reach*.015f,tip+reach*.121f,.397f,.195f,lilac);
    bar(bay,elbow+V{-.083f,.057f,0},tip+V{-.108f,.025f,0},.179f,.072f,graphite);
    bar(bay,elbow+V{-.139f,.097f,0},tip+V{-.146f,.027f,0},.097f,.056f,spark);
    box(bay,{.238f,2.031f,0},{.062f,.423f,.070f},spark);
    for(int i=0;i<4;++i) append(m,bay,{},i*quarter);
}

} // namespace

// Procedural fabric panels with raised seams, two risers and suspension lines.
Mesh parachute(int side){
    constexpr float pi=std::numbers::pi_v<float>;
    Mesh m;auto colors=paint(side);
    auto rib=[](float turn,float angle){
        float span=std::sin(angle*1.38f);
        float r=span*(1.24f+.09f*std::pow(std::sin(turn*6),2.f));
        return V{r*std::cos(turn),3.58f+std::cos(angle*1.38f)-.075f*std::abs(std::sin(turn*6))*angle,r*std::sin(turn)};
    };
    for(int i=0;i<24;++i){
        float a=i*pi/12,b=(i+1)*pi/12;
        for(int n=1;n<=5;++n){
            auto pigment=n==5?colors.dark:n==1?colors.trim:(i/2%2?colors.team:0xfaf4da);
            auto p=rib(a,(n-1)*.2f),q=rib(b,(n-1)*.2f);
            auto r=rib(b,n*.2f),s=rib(a,n*.2f);
            if(n==1)tri(m,p,r,s,pigment);
            else quad(m,p,q,r,s,pigment);
        }
        if(!(i%2)){
            V end=rib(a,1);rod(m,end,{0,1.02f,std::copysign(.25f,end.z)},.014f,0xf0eee1,4);
        }
    }
    return m;
}
Mesh signalProp(int type,int side) {
    Mesh m;
    const Paint p=paint(side);
    switch(type) {
        case 0: flare(m,p); break;
        case 1: focus(m,p); break;
        case 2: sunDart(m,p); break;
        case 3: stormRelay(m,p); break;
        case 4: jammer(m,p); break;
    }
    return m;
}

} // namespace forge::art
