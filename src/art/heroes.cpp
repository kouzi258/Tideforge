#include "wing.hpp"

#include <array>
#include <cmath>

namespace forge::art {
namespace {

constexpr Color shadow = 0x0a1825, coat = 0x253040, iron = 0x3c5569, silver = 0x91aebd;
constexpr Color enamel = 0xe9e5d6, gold = 0xffc04a;
constexpr Color jade = 0x4ef1ce, frost = 0xd3fff6, beam = 0x74deff;
constexpr std::array<float,2> sides{-1.f,1.f};

struct Pose {
    bool low;
    float gait;
    V hip, upper;
    V at(float x,float y,float z=0) const { return upper+V{x,y,z}; }
};

Pose position(int stride,bool low) {
    const float phase = low ? 0.f : float(bound(stride,-1,1));
    const float walk = std::abs(phase);
    return {low,phase,{low ? -.088f : -.041f,low ? .559f : .929f-.045f*walk,0},
            {low ? .080f : .040f*walk,low ? -.373f : -.045f*walk,-.021f*phase}};
}

V cross(V a,V b) {
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
V unitVector(V v) {
    return v*(1.f/std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z));
}

// The two edges of a folded blade meet along a ceramic ridge. Four stations
// carry the socket, the identification band, and a long tapered cutting edge.
void saber(Mesh& m,V socket,V end,V face,float width,float thick,
           Color finish,Color spine,Color strip) {
    const V axis = end-socket;
    const V u = unitVector(cross(face,axis));
    const V v = unitVector(cross(axis,u));
    const bool left = face.z < 0.f || (face.z == 0.f && axis.z < 0.f);
    auto ring = [&](float t,float radius,float depth,float skew) {
        const V o = socket + axis*t + u*((left ? -skew : skew)*width);
        const V w = u*(radius*width), h = v*(depth*thick);
        return std::array<V,6>{o+w, o+w*.51f+h*.86f, o-w*.48f+h,
                               o-w, o-w*.49f-h*.69f, o+w*.38f-h*.66f};
    };
    auto a = ring(0,.413f,.689f,0);
    for (int i=1;i<5;++i) tri(m,a[0],a[i+1],a[i],coat);
    auto add = [&](const auto& next,Color c,Color line,Color edge) {
        const Color color[]{edge,c,line,line,c,edge};
        for (int i=0;i<6;++i) {
            const int j = (i+1)%6;
            quad(m,a[i],a[j],next[j],next[i],color[left ? (8-i)%6 : i]);
        }
        a = next;
    };
    add(ring(.176f,.92f,.935f,.021f),coat,spine,finish);
    add(ring(.235f,1,1,.041f),strip,strip,strip);
    add(ring(.613f,.693f,.681f,.195f),finish,spine,enamel);
    const Color points[]{enamel,finish,spine,spine,finish,enamel};
    for (int i=0;i<6;++i) tri(m,a[i],a[(i+1)%6],end,points[left ? (8-i)%6 : i]);
}

void foundation(Mesh& m,const Pose& p,Paint c,bool light) {
    const float w = light ? .187f : .288f;
    const float body = light ? .454f : .636f;
    bevel(m,p.hip,{light ? .353f : .482f,.242f,body},.068f,coat,.042f);
    bar(m,p.hip,p.at(-.028f,1.412f),body*.884f,body*.691f,shadow);
    bevel(m,p.hip+V{0,.105f,0},{body*.822f,.134f,body+.062f},.048f,c.dark);
    box(m,p.hip+V{body*.406f,.104f,0},{.073f,.096f,.184f},gold);
    for (float s : sides) {
        const bool down = p.low && s>0;
        const float phase = -s*p.gait;
        const float lift = std::max(-phase,0.f)*.082f;
        const float x = p.low ? down ? -.420f : .459f
                      : phase ? .295f*phase-.038f : -.042f-.167f*s;
        const float z = s*(light ? .196f : .271f)*(p.low ? 1.13f : 1.f);
        const V ankle{x,.167f+lift,z};
        const V hip = p.hip+V{0,.028f,s*body*.286f};
        const V knee = p.low ? (down ? V{.079f,.158f,z} : V{.424f,.511f,z})
                             : V{.081f+x*.52f+lift,.533f+lift*.61f,z};
        if (down) {
            bar(m,{x-.058f,.049f,z},{x-.173f,.299f,z},w+.047f,.094f,shadow);
            bar(m,{x-.029f,.095f,z},{x-.121f,.291f,z},w+.024f,.150f,c.team);
            bevel(m,{x,.052f,z},{.184f,.104f,w+.031f},.034f,iron);
        } else {
            const float length = light ? .418f : .510f;
            bevel(m,{x+.069f,.044f+lift,z},{length,.088f,w+.042f},.054f,shadow);
            bevel(m,{x+.072f,.141f+lift,z},{length-.014f,.136f,w+.034f},.051f,c.dark,.043f);
            bevel(m,{x+length*.415f,.155f+lift,z},{length*.459f,.148f,w+.046f},
                .049f,c.team,.038f);
            box(m,{x+length*.644f,.152f+lift,z},{.026f,.041f,w*.731f},light ? jade : enamel);
        }
        const V d = knee-hip, h = knee-ankle;
        const V guard = down ? V{0,-.058f,0} : V{.054f,0,0};
        const V outside{0,0,s*w*.467f};
        bar(m,hip,knee,w,light ? .208f : .292f,coat);
        bar(m,hip+d*.086f+outside,hip+d*.628f+outside,.079f,w*.892f,c.dark);
        bar(m,hip+d*.21f+outside*1.183f,hip+d*.529f+outside*1.183f,.061f,w*.719f,c.team);
        bar(m,ankle,knee,w*.941f,light ? .161f : .218f,iron);
        bar(m,ankle+h*.080f+guard,ankle+h*.801f+guard,w+.006f,light ? .150f : .186f,c.team);
        bar(m,ankle+h*.196f+guard,ankle+h*.316f+guard,w+.019f,light ? .158f : .198f,enamel);
        const float r = light ? .109f : .137f;
        rod(m,knee-outside*1.170f,knee+outside*1.170f,r,shadow,8);
        if (light) {
            saber(m,knee+V{.061f,-.097f,0},knee+V{.168f,.177f,0},
                  {1,0,.39f*s},.119f,.060f,enamel,c.team,jade);
        } else {
            bevel(m,knee+V{.089f,0,0},{.202f,.285f,.290f},.062f,c.dark,.043f);
            bevel(m,knee+V{.143f,.006f,0},{.141f,.177f,.243f},.046f,c.team,.029f);
            box(m,knee+V{.212f,.032f,0},{.019f,.047f,.143f},gold);
            rod(m,knee+outside,knee+outside*1.289f,.081f,silver,8);
            bar(m,ankle+h*.141f+outside,ankle+h*.719f+outside,.061f,.128f,iron);
        }
    }
}

void grip(Mesh& m,V shoulder,V elbow,V hand,Paint c,bool heavy) {
    const float w = heavy ? .222f : .164f;
    const V d = hand-elbow;
    bar(m,shoulder,elbow,w,w+.017f,coat);
    const V side{0,0,w*.526f};
    rod(m,elbow-side,elbow+side,w*.544f,shadow,8);
    bar(m,elbow,hand,w*.80f,w*.957f,iron);
    bar(m,elbow+d*.115f,elbow+d*.773f,w+.026f,w+.041f,c.team);
    bar(m,elbow+d*.601f,elbow+d*.729f,w+.036f,w+.053f,heavy ? gold : enamel);
    bevel(m,hand,{w+.025f,w,w+.009f},.041f,shadow,.027f);
}

// Heavy hero. The two barrels share a recoil saddle, with an independent
// charging rail and hollow muzzle shroud on each side.
void rail(Mesh& m,const Pose& p,Paint c,float s) {
    const auto at = [&](float x,float y=0,float z=0) {
        return p.at(x,1.487f+y,s*(.243f+z));
    };
    bevel(m,at(.714f),{.761f,.325f,.315f},.056f,c.dark,.046f);
    bevel(m,at(.693f,.062f),{.593f,.252f,.334f},.051f,c.team,.047f);
    box(m,at(.717f,.188f),{.346f,.036f,.118f},shadow);
    for (int j=0;j<3;++j)
        box(m,at(.594f+j*.113f,.206f),{.059f,.023f,.104f},p.low ? beam : gold);
    rod(m,at(.978f),at(1.571f),.105f,iron,10);
    for (float sign : sides) {
        box(m,at(1.255f,.104f*sign),{.590f,.060f,.137f},silver);
        box(m,at(1.268f,.003f,sign*.096f),{.552f,.067f,.047f},p.low ? frost : beam);
    }
    for (float x : {1.094f,1.418f})
        rod(m,at(x-.032f),at(x+.035f),.146f,c.dark,8);
    rod(m,at(1.446f),at(1.520f),.145f,gold,8);
    const V muzzle = at(1.657f);
    auto point = [&](int i,float x,float radius) {
        const float a = 2.f*pi*float(i%10)/10.f;
        return muzzle+V{-x,std::cos(a)*radius,std::sin(a)*radius};
    };
    for (int i=0;i<10;++i) {
        const int j=i+1;
        tri(m,muzzle-V{.168f,0,0},point(j,.168f,.151f),point(i,.168f,.151f),iron);
        quad(m,point(i,.168f,.151f),point(j,.168f,.151f),point(j,.027f,.168f),point(i,.027f,.168f),coat);
        quad(m,point(i,.027f,.168f),point(j,.027f,.168f),point(j,0,.143f),point(i,0,.143f),silver);
        quad(m,point(i,0,.143f),point(j,0,.143f),point(j,0,.098f),point(i,0,.098f),iron);
        quad(m,point(i,0,.098f),point(j,0,.098f),point(j,.079f,.090f),point(i,.079f,.090f),shadow);
        tri(m,muzzle-V{.081f,0,0},point(i,.079f,.090f),point(j,.079f,.090f),p.low ? frost : beam);
    }
}

void heavyHead(Mesh& m,const Pose& p,Paint c) {
    bevel(m,p.at(.018f,1.823f),{.506f,.429f,.538f},.094f,coat,.044f);
    bevel(m,p.at(.031f,2.009f),{.560f,.300f,.577f},.121f,c.team,.080f);
    bevel(m,p.at(.053f,1.952f),{.597f,.100f,.588f},.098f,c.dark,.023f);
    bevel(m,p.at(.277f,1.844f),{.121f,.164f,.517f},.050f,shadow,.014f);
    bevel(m,p.at(.337f,1.851f),{.054f,.079f,.452f},.026f,p.low ? frost : beam,.011f);
    bevel(m,p.at(.299f,1.701f),{.123f,.151f,.297f},.027f,iron,.026f);
    for (int i=-1;i<=1;++i)
        box(m,p.at(.359f,1.695f,i*.058f),{.018f,.061f,.028f},shadow);
    for (float s : sides) {
        box(m,p.at(.008f,2.159f,s*.084f),{.307f,.038f,.055f},enamel);
        rod(m,p.at(-.026f,1.848f,s*.243f),p.at(-.026f,1.848f,s*.323f),.111f,c.dark,8);
        rod(m,p.at(-.026f,1.848f,s*.318f),p.at(-.026f,1.848f,s*.337f),.077f,gold,8);
        bar(m,p.at(.346f,1.974f,.173f*s),p.at(.357f,1.921f,.006f*s),.034f,.036f,gold);
    }
    box(m,p.at(.344f,1.963f),{.043f,.105f,.073f},gold);
}

void heavyArmor(Mesh& m,const Pose& p,Paint c) {
    bevel(m,p.at(-.026f,1.303f),{.569f,.567f,.760f},.086f,c.dark,.069f);
    bevel(m,p.at(.063f,1.432f),{.508f,.414f,.817f},.101f,c.team,.078f);
    bevel(m,p.at(.003f,1.605f),{.523f,.135f,.683f},.109f,iron,.028f);
    bevel(m,p.at(-.334f,1.383f),{.366f,.698f,.706f},.072f,iron,.071f);
    rod(m,p.at(-.455f,1.414f),p.at(-.591f,1.414f),.308f,coat,12);
    cone(m,p.at(-.576f,1.414f),p.at(-.619f,1.414f),.261f,.228f,c.team,12);
    rod(m,p.at(-.603f,1.414f),p.at(-.633f,1.414f),.163f,gold,8);
    rod(m,p.at(-.627f,1.414f),p.at(-.652f,1.414f),.129f,p.low ? frost : beam,8);
    for (float s : sides) {
        const auto shoulder = [&](float x,float y,float z) { return p.at(x,y,s*z); };
        bevel(m,shoulder(-.028f,1.492f,.514f),{.591f,.421f,.405f},.086f,c.dark,.058f);
        bevel(m,shoulder(-.069f,1.654f,.515f),{.634f,.288f,.443f},.096f,c.team,.071f);
        box(m,shoulder(-.059f,1.793f,.516f),{.332f,.031f,.101f},enamel);
        box(m,shoulder(.241f,1.643f,.516f),{.041f,.087f,.217f},gold);
        rod(m,shoulder(-.051f,1.519f,.674f),shoulder(-.051f,1.519f,.744f),.161f,coat,8);
        rod(m,shoulder(-.051f,1.519f,.735f),shoulder(-.051f,1.519f,.761f),.117f,gold,8);
        rod(m,shoulder(-.051f,1.519f,.749f),shoulder(-.051f,1.519f,.770f),.080f,beam,8);
        bar(m,shoulder(.247f,1.525f,.294f),p.at(.322f,1.383f),.065f,.084f,enamel);
        // Shield capacitors lift behind the shoulder plates during the pulse.
        const V lower = shoulder(-.426f,1.111f,.358f);
        const V top = shoulder(-.515f,p.low ? 2.156f : 1.903f,p.low ? .540f : .414f);
        const V d=top-lower;
        bar(m,lower,top,.187f,.207f,c.dark);
        bar(m,lower+d*.271f,lower+d*.732f,.202f,.227f,c.team);
        for (float t : {.604f,.756f,.916f})
            bar(m,lower+d*t,lower+d*(t+.053f),.220f,.246f,p.low ? frost : beam);
    }
}

void bastion(Mesh& m,const Pose& p,Paint c) {
    heavyArmor(m,p,c);
    heavyHead(m,p,c);
    bevel(m,p.at(.524f,1.398f),{.421f,.226f,.811f},.057f,iron,.032f);
    bevel(m,p.at(.782f,1.449f),{.377f,.312f,.294f},.063f,coat,.042f);
    box(m,p.at(.828f,1.602f),{.160f,.039f,.085f},gold);
    for (float s : sides) {
        const V hand = p.at(.417f,1.228f,s*.333f);
        grip(m,p.at(.019f,1.478f,s*.457f),p.at(.137f,1.079f,s*.496f),hand,c,true);
        bar(m,hand-V{0,.058f,0},p.at(.458f,1.401f,.297f*s),.117f,.130f,shadow);
        rail(m,p,c,s);
        if (p.low) {
            const V joint = p.at(.828f,1.355f,s*.283f);
            const V pad{1.119f,.039f,.461f*s};
            bar(m,joint,pad,.069f,.071f,silver);
            bar(m,joint-(pad-joint)*.019f,joint+(pad-joint)*.494f,.111f,.114f,c.dark);
            bevel(m,pad,{.190f,.078f,.128f},.035f,gold);
        }
    }
}

// The wing frames articulate around the back sockets. When dashing, both
// membranes sweep down and outward to leave a clear line over the visor.
void blades(Mesh& m,const Pose& p,Paint c) {
    bevel(m,p.at(-.281f,1.406f),{.272f,.548f,.486f},.078f,coat,.045f);
    rod(m,p.at(-.392f,1.445f),p.at(-.458f,1.445f),.198f,c.team,9);
    rod(m,p.at(-.449f,1.445f),p.at(-.479f,1.445f),.147f,enamel,9);
    cone(m,p.at(-.474f,1.445f),p.at(-.521f,1.445f),.129f,.068f,jade,9);
    for (float s : sides) {
        const V inward = p.at(-.271f,1.432f,.159f*s);
        const V joint = p.at(-.389f,1.384f,.318f*s);
        const V elbow = p.at(-.494f,p.low ? 1.502f : 1.686f,.466f*s);
        const V upper = p.low ? p.at(-1.231f,1.838f,.833f*s) : p.at(-.948f,2.180f,.753f*s);
        const V lower = p.low ? p.at(-1.023f,1.126f,.786f*s) : p.at(-.849f,.791f,.581f*s);
        const V normal = {.547f,.243f,.615f*s};
        bar(m,inward,joint,.158f,.151f,iron);
        bar(m,joint,elbow,.121f,.129f,c.dark);
        rod(m,joint-V{0,0,.044f*s},joint+V{0,0,.083f*s},.136f,c.team,8);
        rod(m,joint+V{0,0,.072f*s},joint+V{0,0,.104f*s},.091f,jade,8);
        rod(m,elbow-V{0,0,.062f*s},elbow+V{0,0,.061f*s},.093f,iron,8);
        rod(m,elbow+V{0,0,.055f*s},elbow+V{0,0,.078f*s},.059f,gold,8);
        saber(m,joint,upper,normal,.182f,.073f,c.team,p.low ? frost : jade,gold);
        saber(m,elbow,upper+V{-.206f,-.113f,-.063f*s},normal,.148f,.042f,
              enamel,c.team,jade);
        saber(m,joint,lower,normal,.152f,.056f,c.team,jade,enamel);
        saber(m,joint,lower+V{-.207f,.216f,-.041f*s},normal,.109f,.044f,enamel,c.dark,jade);
        const V nozzle = p.at(-.509f,1.315f,.193f*s);
        cone(m,inward,nozzle,.106f,.087f,iron,8);
        rod(m,nozzle+(inward-nozzle)*.131f,nozzle+(nozzle-inward)*.072f,.069f,jade,8);
        if (p.low) {
            const V after = nozzle+V{-.368f,-.094f,.077f*s};
            cone(m,nozzle,after,.069f,.006f,jade,7);
            cone(m,nozzle+(after-nozzle)*.026f,nozzle+(after-nozzle)*.659f,.077f,.012f,frost,7);
        }
    }
}

void wingArmor(Mesh& m,const Pose& p,Paint c) {
    bevel(m,p.at(-.022f,1.281f),{.403f,.500f,.468f},.088f,c.dark,.069f);
    bevel(m,p.at(.048f,1.397f),{.400f,.331f,.598f},.092f,c.team,.044f);
    bevel(m,p.at(.014f,1.562f),{.398f,.167f,.462f},.078f,coat,.036f);
    for (float s : sides) {
        const V collar = p.at(.171f,1.494f,.216f*s);
        const V sternum = p.at(.260f,1.300f);
        saber(m,collar,sternum,{1,.2f,0},.085f,.069f,enamel,c.team,jade);
        saber(m,p.at(.138f,1.310f,.179f*s),p.at(.201f,1.039f,.060f*s),
              {1,0,.493f*s},.081f,.059f,c.team,enamel,gold);
        // The inverted V under the belt keeps the two long coat tails separate.
        saber(m,p.at(-.016f,1.119f,.186f*s),p.at(-.616f,.449f,.397f*s),
              {-.206f,.074f,s},.175f,.063f,c.team,c.dark,gold);
        saber(m,p.at(.065f,1.080f,.235f*s),p.at(-.149f,.677f,.302f*s),
              {.214f,.104f,s},.122f,.046f,enamel,c.team,jade);
        const V shoulder=p.at(0,1.466f,.322f*s);
        bevel(m,shoulder,{.333f,.227f,.286f},.067f,c.team,.048f);
        saber(m,p.at(.167f,1.504f,.286f*s),p.at(-.281f,1.673f,.519f*s),
              {.090f,.925f,.741f*s},.142f,.091f,c.team,enamel,gold);
        bar(m,p.at(.072f,1.463f,.454f*s),p.at(-.086f,1.457f,.454f*s),
            .026f,.046f,jade);
    }
    rod(m,p.at(.196f,1.392f),p.at(.286f,1.392f),.085f,coat,6);
    cone(m,p.at(.274f,1.392f),p.at(.310f,1.392f),.062f,.027f,jade,6);
}

void wingHead(Mesh& m,const Pose& p,Paint c) {
    bevel(m,p.at(.032f,1.790f),{.486f,.403f,.428f},.096f,shadow,.076f);
    bevel(m,p.at(-.018f,1.950f),{.517f,.224f,.509f},.105f,c.team,.083f);
    bevel(m,p.at(.027f,1.900f),{.552f,.105f,.555f},.102f,enamel,.038f);
    for (float s : sides) {
        const V brow = p.at(.297f,1.796f,.009f*s);
        bar(m,brow,p.at(.204f,1.836f,.196f*s),.067f,.071f,jade);
        bar(m,brow+V{.025f,.013f,0},p.at(.237f,1.849f,.187f*s),.031f,.019f,frost);
        saber(m,p.at(.205f,1.769f,.156f*s),p.at(.275f,1.609f,.078f*s),
              {1,0,.936f*s},.081f,.062f,enamel,silver,c.team);
        saber(m,p.at(.113f,1.764f,.186f*s),p.at(-.404f,1.975f,.308f*s),
              {.015f,.035f,s},.142f,.077f,c.team,enamel,jade);
        rod(m,p.at(-.021f,1.814f,.226f*s),p.at(-.021f,1.814f,.310f*s),.077f,c.dark,8);
        rod(m,p.at(-.021f,1.814f,.297f*s),p.at(-.021f,1.814f,.323f*s),.049f,gold,8);
        saber(m,p.at(.222f,1.907f,.026f*s),p.at(-.292f,2.163f,.205f*s),
              {.418f,.976f,.022f*s},.082f,.060f,enamel,c.team,gold);
    }
    saber(m,p.at(.176f,2.009f),p.at(-.186f,2.115f),{.410f,.883f,0},
          .068f,.050f,gold,jade,gold);
    rod(m,p.at(.276f,1.921f),p.at(.322f,1.921f),.069f,gold,6);
    rod(m,p.at(.316f,1.921f),p.at(.331f,1.921f),.046f,jade,6);
    bevel(m,p.at(.179f,1.618f),{.200f,.136f,.339f},.063f,c.team,.022f);
    box(m,p.at(.276f,1.632f),{.023f,.038f,.125f},jade);
}

void ionRifle(Mesh& m,const Pose& p,Paint c) {
    const auto at = [&](float x,float y=0,float z=0) { return p.at(x,1.426f+y,.162f+z); };
    const V trigger = at(.346f,-.129f,.015f), steady = at(.711f,-.091f,-.084f);
    grip(m,p.at(.012f,1.431f,.319f),p.at(.086f,1.111f,.403f),trigger,c,false);
    grip(m,p.at(.012f,1.431f,-.319f),p.at(.335f,1.156f,-.206f),steady,c,false);
    bar(m,trigger-V{0,.071f,0},at(.401f),.089f,.111f,shadow);
    bar(m,at(.106f,.047f),at(.431f),.105f,.147f,c.dark);
    bevel(m,at(.532f),{.528f,.182f,.158f},.047f,coat,.029f);
    bevel(m,at(.613f),{.316f,.143f,.173f},.029f,c.team,.026f);
    box(m,at(.633f),{.063f,.149f,.188f},jade);
    bar(m,at(.415f,.058f),at(.581f,.143f),.087f,.066f,enamel);
    rod(m,at(.397f,.149f),at(.702f,.149f),.062f,iron,8);
    rod(m,at(.665f,.149f),at(.743f,.149f),.072f,gold,8);
    rod(m,at(.737f,.149f),at(.759f,.149f),.047f,frost,8);
    rod(m,at(.716f),at(1.265f),.052f,coat,8);
    rod(m,at(.777f),at(1.041f),.068f,jade,8);
    for (float s : sides) {
        saber(m,at(.739f,0,.028f*s),at(1.342f,.034f,.071f*s),
              {0,.314f,.839f*s},.096f,.059f,enamel,c.team,gold);
    }
    cone(m,at(1.213f),at(1.321f),.085f,.058f,c.dark,8);
    rod(m,at(1.310f),at(1.368f),.043f,p.low ? frost : jade,8);
}

} // namespace

Mesh hero(bool wing,int side,int stride,bool kneel) {
    Mesh m;
    m.vertices.reserve(14200);
    const Paint c = paint(side);
    const Pose p = position(stride,kneel);
    foundation(m,p,c,wing);
    if (wing) {
        wingArmor(m,p,c);
        blades(m,p,c);
        wingHead(m,p,c);
        ionRifle(m,p,c);
    } else {
        bastion(m,p,c);
    }
    return m;
}

} // namespace forge::art
