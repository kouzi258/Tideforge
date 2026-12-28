#include "mesh.hpp"

#include <array>
#include <cmath>
#include <numbers>

namespace forge::art {
namespace {

constexpr Color voidBlack=0x0d1a27, rubber=0x182633, iron=0x36495b, steel=0x627c8a;
constexpr Color zinc=0x9eb4be, cement=0xb2bab5, stone=0x7e908f, bone=0xebe9db;
constexpr Color brass=0xb66629, amber=0xffb138, lamp=0xffecad, brake=0xfc5534;
constexpr Color jacket=0xffc43b, furnace=0xe78021, ion=0x39dfff, field=0x1383b5, arc=0xb8faff;
constexpr Color mint=0x50f5ce, ice=0xd3fff2, turquoise=0x147d83, glass=0x13546a;
constexpr float pi=std::numbers::pi_v<float>;
constexpr std::array<float,2> signs{-1.f,1.f};

struct Station {
    float yaw, c, s;
    explicit Station(float a):yaw(a),c(std::cos(a)),s(std::sin(a)) {}
    V operator()(float x,float y,float z=0) const { return {x*c+z*s,y,z*c-x*s}; }
};

// Horizontal castings can taper, lean and sweep independently. The clipped
// edges have their own paint so a large flat plate still reads from above.
struct Cast {
    V center;
    float width,depth;
};
void slope(Mesh& m,Cast base,Cast top,Color face,Color edge,float yaw=0) {
    const Station rot(yaw);
    auto rim=[&](Cast k) {
        const float x=k.width*.5f,z=k.depth*.5f,d=.39f*(x<z?x:z);
        std::array<V,8> r{{rot(-x+d,0,-z),rot(x-d,0,-z),rot(x,0,-z+d),rot(x,0,z-d),
                           rot(x-d,0,z),rot(-x+d,0,z),rot(-x,0,z-d),rot(-x,0,-z+d)}};
        for(auto& v:r) v=v+k.center;
        return r;
    };
    const auto lo=rim(base),hi=rim(top);
    for(int i=0;i<8;++i) {
        const int j=(i+1)%8;
        quad(m,lo[i],hi[i],hi[j],lo[j],i%2?edge:face);
        tri(m,base.center,lo[i],lo[j],face);
        tri(m,top.center,hi[j],hi[i],face);
    }
}

void shaft(Mesh& m,float lo,float hi,float r0,float r1,Color color,int count=16) {
    cone(m,{0,lo,0},{0,hi,0},r0,r1,color,count);
}

void vents(Mesh& m,V o,float length,float width,int count) {
    box(m,o,{length,.061f,width},voidBlack);
    const float pitch=length/count;
    for(int i=0;i<count;++i)
        box(m,o+V{pitch*(i+.5f)-length*.5f,.037f,0},{.48f*pitch,.044f,.86f*width},steel);
}

// The combat hardpoint is the centre of the lip. Local h is perpendicular
// to the bore, keeping the recoil gear and the muzzle square to the gun.
struct Bore {
    V tip;
    float rise;
    V at(float x,float h=0,float z=0) const {
        return {x-rise*h,tip.y+(x-tip.x)*rise+h,tip.z+z};
    }
    void tube(Mesh& m,float rear,float nose,float a,float b,Color color) const {
        cone(m,at(rear),at(nose),a,b,color,12);
    }
    // An open sleeve, with actual inner walls and annular end faces.
    void sleeve(Mesh& m,float x0,float x1,float outer,float inner,Color color,Color lip,
                Color lining,int count=12) const {
        auto ring=[&](float angle) {
            const float c=std::cos(angle)/std::sqrt(1+rise*rise),s=std::sin(angle);
            return std::array<V,4>{{at(x0,c*outer,s*outer),at(x1,c*outer,s*outer),
                                    at(x1,c*inner,s*inner),at(x0,c*inner,s*inner)}};
        };
        auto a=ring(0);
        const std::array<Color,4> tones{color,lip,lining,color};
        for(int i=1;i<=count;++i) {
            auto b=ring(2*pi*i/count);
            for(int j=0;j<4;++j) {
                const int k=(j+1)%4;
                quad(m,a[j],b[j],b[k],a[k],tones[j]);
            }
            a=b;
        }
    }
};

// Local X runs along the link. Integer axes put the shared end plane exactly
// at the edge of the tile, including for the negative and Z directions.
void wallLink(Mesh& m,V axis,bool wing,Paint p) {
    auto at=[&](float x,float y,float z) {
        return V{x*axis.x-z*axis.z,y,x*axis.z+z*axis.x};
    };
    struct Step { float y,r; Color skin; };
    const std::array<Step,9> profile{{
        {0,.397f,iron},{.145f,.397f,stone},{.29f,.353f,wing?bone:cement},
        {1.163f,.275f,iron},{1.257f,.275f,p.team},{1.352f,.303f,wing?bone:cement},
        {1.471f,.303f,wing?bone:cement},{1.557f,.217f,p.dark},{1.557f,0,0}
    }};
    for(unsigned i=1;i+1<profile.size();++i) {
        const auto a=profile[i-1],b=profile[i];
        quad(m,at(1,a.y,-a.r),at(1,b.y,-b.r),at(1,b.y,b.r),at(1,a.y,a.r),a.skin);
    }
    quad(m,at(.408f,0,-.397f),at(1,0,-.397f),at(1,0,.397f),at(.408f,0,.397f),iron);
    for(float s:signs) {
        const float start=s<0?1.f:.408f,end=s<0?.408f:1.f;
        for(unsigned i=1;i<profile.size();++i) {
            const auto a=profile[i-1],b=profile[i];
            quad(m,at(start,a.y,a.r*s),at(end,a.y,a.r*s),
                   at(end,b.y,b.r*s),at(start,b.y,b.r*s),a.skin);
        }
        // An expansion joint and a reflector near the post.
        bar(m,at(.712f,.244f,.353f*s),at(.712f,1.19f,.274f*s),.053f,.058f,stone);
        bar(m,at(.712f,.853f,.306f*s),at(.712f,1.12f,.282f*s),.072f,.074f,wing?mint:p.trim);
    }
    bar(m,at(.482f,1.562f,0),at(.961f,1.562f,0),.138f,.034f,wing?mint:p.team);
}

void platform(Mesh& m,bool wing,Paint p,float span) {
    const float half=span*.5f;
    bevel(m,{0,.103f,0},{span,.206f,span},wing?.71f:.411f,rubber,.047f);
    bevel(m,{0,.218f,0},{span-.076f,.136f,span-.076f},wing?.72f:.416f,wing?bone:cement,.03f);
    bevel(m,{0,.31f,0},{span-.222f,.115f,span-.222f},wing?.703f:.424f,iron,.035f);
    for(int i=0;i<4;++i) {
        const Station f(i*pi*.5f);
        box(m,f(half-.112f,.248f),{.173f,.152f,1.336f},p.team,f.yaw);
        box(m,f(half-.099f,.327f),{.128f,.038f,.656f},wing?mint:p.light,f.yaw);
        for(float s:signs)
            box(m,f(half-.237f,.375f,.836f*s),{.217f,.066f,.146f},p.trim,f.yaw+.27f*s);
    }
}

void bastionPier(Mesh& m,bool wing,Paint p) {
    platform(m,wing,p,4);
    shaft(m,.336f,.702f,1.774f,1.679f,wing?bone:stone,12);
    shaft(m,.644f,1.923f,1.65f,wing?.912f:1.28f,p.dark,12);
    shaft(m,1.823f,2.198f,1.191f,1.499f,p.team);
    shaft(m,2.117f,2.298f,1.528f,1.49f,wing?bone:zinc);
    shaft(m,2.276f,2.493f,1.383f,1.383f,rubber);
    shaft(m,2.437f,2.58f,1.319f,1.222f,steel);
    for(int i=0;i<4;++i) {
        const Station d(pi*(.25f+.5f*i)),f(.5f*pi*i);
        const float sweep=wing?.364f:0.f;
        // The four shoulders support the race. On the Federation casting
        // each shoulder curves around the next, leaving open space inside.
        slope(m,{d(1.667f,.331f),.969f,1.106f},
                {d(1.192f,2.123f,sweep),.61f,wing?.541f:.884f},wing?bone:cement,stone,d.yaw);
        slope(m,{d(1.912f,.405f),.565f,.735f},
                {d(1.441f,2.164f,sweep),.358f,wing?.357f:.581f},p.team,wing?bone:p.dark,d.yaw);
        bar(m,d(2.195f,.474f),d(1.622f,2.108f,sweep),.196f,.088f,wing?mint:zinc);
        box(m,d(2.091f,.837f,.075f*sweep),{.113f,.181f,.351f},p.trim,d.yaw);
        const float x=wing?1.153f:1.409f;
        bar(m,f(1.606f,.652f),f(x,1.724f),.917f,.164f,iron);
        for(int j=0;j<4;++j) {
            const float t=.16f+.198f*j;
            box(m,f(1.692f+(x-1.606f)*t,.651f+1.072f*t),
                {.107f,.089f,.729f},j==3 ? jacket : steel,f.yaw);
        }
        for(int j=-1;j<=1;++j) {
            const Station k(f.yaw+j*.442f);
            box(m,k(1.369f,2.38f),{.109f,.108f,.303f},j==0 ? jacket : steel,k.yaw);
        }
    }
}

// Share the rings at the transitions from jacket to barrel. The industrial
// barrel ends in a box brake, while the ceramic one flares into a bell.
void barrel(Mesh& m,const Bore& gun,bool wing,Paint p) {
    struct Step { float x,radius; Color surface; };
    const Step bands[]={
        {1.124f,.352f,iron},{1.404f,.341f,wing?p.team:iron},
        {1.729f,.307f,jacket},{1.883f,.259f,wing?bone:zinc},
        {1.914f,.218f,rubber},{2.353f,.194f,brass},
        {2.373f,.204f,rubber},{2.478f,.202f,jacket},
        {2.509f,.177f,rubber},{2.668f,.189f,rubber},
        {2.828f,.271f,p.dark},{2.980f,.294f,jacket},{3.007f,.277f,p.dark}
    };
    const int count=wing ? int(std::size(bands)) : 10;
    const float k=1/std::sqrt(1+gun.rise*gun.rise);
    const auto rim=[&](int i,Step s) {
        const float a=(i%8)*pi*.25f;
        return gun.at(s.x,s.radius*k*std::cos(a),s.radius*std::sin(a));
    };
    for(int i=0;i<8;++i) {
        V a=rim(i,bands[0]),b=rim(i+1,bands[0]);
        tri(m,gun.at(bands[0].x),b,a,iron);
        for(int j=1;j<count;++j) {
            const V c=rim(i,bands[j]),d=rim(i+1,bands[j]);
            quad(m,a,b,d,c,bands[j].surface);
            a=c; b=d;
        }
        tri(m,gun.at(bands[count-1].x),a,b,voidBlack);
    }
}

void heavyCannons(Mesh& m,bool wing,Paint p) {
    shaft(m,2.544f,2.808f,1.143f,1.337f,p.dark);
    slope(m,{{-.106f,2.724f,0},2.39f,2.432f},{{-.151f,3.048f,0},2.924f,2.911f},iron,steel);
    slope(m,{{-.181f,3.02f,0},2.866f,2.859f},
            {{-.287f,3.81f,0},wing?1.85f:2.271f,wing?1.531f:2.191f},p.team,wing?bone:p.dark);
    for(float s:signs) {
        const Bore gun{{3.18f,3.62f,s*.62f},.089f};
        slope(m,{{.793f,2.963f,s*.62f},1.095f,1.027f},
                {{.801f,3.798f,s*.62f},.814f,.836f},wing?bone:p.dark,wing?p.light:steel);
        // Two separate recoil housings continue the bore spacing across
        // the roof, so their separation survives a front-on view.
        bar(m,gun.at(-.149f,.549f),gun.at(1.137f,.436f),.549f,.142f,wing?p.team:rubber);
        bar(m,gun.at(-.063f,.627f),gun.at(.883f,.543f),.333f,.057f,jacket);
        bar(m,gun.at(.769f,.555f),gun.at(.917f,.542f),.361f,.071f,bone);
        barrel(m,gun,wing,p);
        if(wing) {
            // Swept ceramic winglets cradle the gun, leaving a dark cutout.
            slope(m,{{-.378f,2.956f,1.23f*s},2.084f,.69f},
                    {{-.945f,3.923f,1.532f*s},.926f,.334f},p.team,bone);
            bar(m,{.318f,3.037f,1.544f*s},{-.594f,3.867f,1.671f*s},.104f,.103f,mint);
            bar(m,{-.766f,3.927f,1.534f*s},{-1.178f,3.927f,1.534f*s},.208f,.055f,bone);
            bar(m,gun.at(1.871f,.203f),gun.at(2.957f,.241f),.096f,.073f,bone);
        } else {
            bevel(m,{-.298f,3.279f,1.315f*s},{1.958f,.817f,.714f},.146f,p.dark,.086f);
            bevel(m,{-.277f,3.668f,1.321f*s},{1.983f,.291f,.776f},.13f,p.team,.057f);
            vents(m,{-.737f,3.815f,1.324f*s},.693f,.45f,4);
            for(float x:{.064f,.359f}) {
                box(m,{x,3.816f,1.325f*s},{.156f,.039f,.541f},bone);
                box(m,{x,3.324f,1.679f*s},{.131f,.524f,.081f},zinc);
            }
            bar(m,gun.at(2.634f),gun.at(3.012f),.562f,.514f,iron);
            bar(m,gun.at(2.674f,.251f),gun.at(2.934f,.251f),.412f,.049f,jacket);
            for(float x:{2.734f,2.904f})
                bar(m,gun.at(x-.049f,0,.278f*s),gun.at(x+.049f,0,.278f*s),.032f,.241f,voidBlack);
        }
        gun.tube(m,2.887f,3.057f,.195f,.195f,voidBlack);
        gun.sleeve(m,2.996f,3.18f,.274f,.171f,wing?bone:steel,wing?bone:zinc,voidBlack);
        const float back=wing?-1.471f:-1.542f;
        box(m,{back,3.316f,.688f*s},{.136f,.235f,.488f},iron);
        box(m,{back-.071f,3.348f,.688f*s},{.055f,.081f,.346f},wing?mint:p.trim);
        box(m,{-.561f,3.818f,(wing?.669f:.812f)*s},{.754f,.058f,.137f},wing?bone:furnace);
    }
    // Low binocular sight between the two receivers.
    bevel(m,{-.679f,3.927f,0},{1.051f,.276f,1.06f},.192f,p.dark,.062f);
    bevel(m,{-.536f,4.102f,0},{.874f,.276f,.967f},.159f,wing?bone:steel,.057f);
    box(m,{-.091f,4.099f,0},{.098f,.18f,.674f},voidBlack);
    for(float s:signs) box(m,{-.032f,4.111f,s*.176f},{.045f,.109f,.241f},wing?mint:lamp);
    vents(m,{-.611f,4.241f,0},.412f,.535f,3);
}

void powerTower(Mesh& m,bool wing,Paint p) {
    platform(m,wing,p,5);
    const Color glow=wing?mint:ion;
    shaft(m,.335f,.824f,2.168f,1.897f,wing?bone:stone,12);
    shaft(m,.765f,1.064f,1.904f,1.823f,p.dark,12);
    shaft(m,1.013f,2.693f,1.757f,1.192f,iron,12);
    shaft(m,2.484f,2.807f,1.378f,1.34f,glow);
    shaft(m,2.747f,3.155f,1.39f,1.758f,p.team);
    shaft(m,3.081f,3.325f,1.824f,1.751f,wing?bone:zinc);
    shaft(m,3.269f,3.551f,1.639f,1.649f,rubber);
    shaft(m,3.518f,3.633f,1.576f,1.481f,steel);
    for(int i=0;i<4;++i) {
        const Station f(.5f*pi*i),d(.5f*pi*i+pi*.25f);
        const float sweep=wing?.371f:0.f;
        // Banks of three shielded conductors, visible between the pylons.
        slope(m,{f(1.791f,.748f),.482f,1.28f},{f(1.231f,2.502f),.357f,.906f},p.dark,steel,f.yaw);
        for(int j=-1;j<=1;++j) {
            const V a=f(2.008f,.872f,.287f*j),b=f(1.425f,2.475f,.211f*j);
            bar(m,a,b,.168f,.162f,wing?turquoise:field);
            bar(m,a+f(.085f,0),b+f(.076f,0),.091f,.056f,j?glow:(wing?ice:arc));
            box(m,f(1.61f,3.427f,.248f*j),{.121f,.135f,.129f},glow,f.yaw);
        }
        for(float t:{.16f,.703f})
            box(m,f(2.101f-.577f*t,.873f+1.604f*t),{.157f,.123f,.904f-.166f*t},zinc,f.yaw);
        // Deep foundations and raked ribs leave a channel for the capacitors.
        slope(m,{d(2.188f,.344f),1.164f,1.539f},
                {d(2.041f,.849f),1.047f,1.32f},p.dark,steel,d.yaw);
        slope(m,{d(1.869f,.802f),.962f,1.283f},
                {d(1.357f,3.12f,sweep),.663f,.886f},wing?bone:cement,stone,d.yaw);
        for(float s:signs) {
            const float t=s*.574f;
            slope(m,{d(2.04f,.646f,t),.984f,.341f},
                    {d(1.521f,3.192f,sweep+.796f*t),.659f,.243f},p.team,wing?bone:p.dark,d.yaw);
            bar(m,d(2.524f,.739f,t),d(1.825f,3.187f,sweep+.796f*t),.098f,.066f,wing?mint:zinc);
        }
        const V a=d(2.421f,.76f),b=d(1.916f,2.818f,.876f*sweep);
        auto cell=[&](float t) {return a+(b-a)*t;};
        rod(m,a,b,.314f,rubber,10);
        rod(m,cell(.113f),cell(.844f),.321f,wing?turquoise:field,10);
        for(int j=0;j<3;++j) {
            const float t=.208f+.205f*j;
            rod(m,cell(t),cell(t+.109f),.341f,glow,10);
        }
        cone(m,cell(.811f),cell(1.015f),.379f,.282f,wing?bone:zinc,10);
        rod(m,cell(1.004f),cell(1.066f),.211f,p.dark,10);
        rod(m,cell(1.051f),cell(1.083f),.128f,glow,8);
    }
}

// A single hollow accelerator muzzle encloses both rails. Keep the lit
// throat recessed behind the combat hardpoint at the centre of the lip.
void railMuzzle(Mesh& m,const Bore& gun,bool wing,Paint p) {
    struct Section { float x,h,w; Color surface; };
    const Color glow=wing?mint:ion,shield=wing?bone:zinc;
    const Section profile[]={
        {3.136f,.272f,.628f,iron},{3.346f,.379f,.672f,shield},
        {3.573f,.379f,.672f,p.dark},{3.713f,.384f,.677f,glow},
        {4.086f,.382f,.675f,p.team},{4.238f,.377f,.662f,shield},
        {4.360f,.304f,.596f,iron},{4.360f,.201f,.424f,glow},
        {4.173f,.179f,.383f,voidBlack},{3.894f,.152f,.323f,wing?turquoise:field}
    };
    auto rim=[&](Section s) {
        const float h=s.h,w=s.w;
        return std::array<V,8>{gun.at(s.x,h,-w*.68f),gun.at(s.x,h,w*.68f),
            gun.at(s.x,h*.54f,w),gun.at(s.x,-h*.54f,w),
            gun.at(s.x,-h,w*.68f),gun.at(s.x,-h,-w*.68f),
            gun.at(s.x,-h*.54f,-w),gun.at(s.x,h*.54f,-w)};
    };
    auto a=rim(profile[0]);
    for(int i=0;i<8;++i)
        tri(m,gun.at(profile[0].x),a[(i+1)%8],a[i],rubber);
    for(unsigned i=1;i<std::size(profile);++i) {
        const auto b=rim(profile[i]);
        for(int j=0;j<8;++j) {
            const int k=(j+1)%8;
            quad(m,a[j],a[k],b[k],b[j],profile[i].surface);
        }
        a=b;
    }
    for(int i=0;i<8;++i)
        tri(m,gun.at(profile[std::size(profile)-1].x),a[i],a[(i+1)%8],wing?ice:arc);
}

void railHead(Mesh& m,bool wing,Paint p) {
    const Bore gun{{4.36f,5.27f,0},.122f};
    const Color glow=wing?mint:ion,hot=wing?ice:arc,coil=wing?turquoise:field;
    shaft(m,3.591f,3.845f,1.427f,1.581f,p.dark);
    slope(m,{{-.253f,3.76f,0},2.87f,2.551f},{{-.289f,4.201f,0},3.501f,3.014f},iron,steel);
    slope(m,{{-.375f,4.15f,0},3.263f,2.913f},
            {{-.683f,4.849f,0},2.41f,wing?1.69f:2.324f},p.team,wing?bone:p.dark);
    // Rear counterweight is a bank of insulated field coils. The large
    // annular magnet surrounds the breech and is part of the moving head.
    gun.tube(m,-2.167f,.853f,.614f,.529f,rubber);
    gun.tube(m,-2.229f,-2.141f,.442f,.442f,steel);
    gun.tube(m,-2.266f,-2.21f,.269f,.269f,glow);
    for(int j=0;j<3;++j) {
        const float x=-1.944f+.427f*j;
        gun.tube(m,x,x+.254f,.772f,.772f,coil);
        gun.tube(m,x+.074f,x+.169f,.803f,.803f,glow);
    }
    gun.sleeve(m,-.788f,-.189f,.982f,.694f,wing?bone:steel,p.dark,coil,16);
    gun.sleeve(m,-.626f,-.371f,1.014f,.914f,p.team,p.team,p.team,16);
    gun.sleeve(m,-.226f,-.146f,.916f,.747f,glow,glow,glow,16);
    gun.tube(m,-.379f,1.163f,.473f,.292f,coil);
    gun.tube(m,.318f,.519f,.573f,.561f,glow);
    gun.tube(m,.894f,1.389f,.281f,.174f,glow);
    // The lower saddle ties the rails together. The luminous channel is
    // visible between them all the way forward to the oversize muzzle.
    bar(m,gun.at(.624f,-.108f),gun.at(3.233f,-.108f),.796f,.193f,rubber);
    bar(m,gun.at(1.209f,.026f),gun.at(3.222f,.026f),.342f,.128f,hot);
    railMuzzle(m,gun,wing,p);
    for(float s:signs) {
        auto r=[&](float x,float h,float offset) {return gun.at(x,h,s*offset);};
        bar(m,r(.263f,0,.537f),r(3.254f,0,.386f),.376f,.446f,iron);
        bar(m,r(.539f,.134f,.308f),r(3.222f,.127f,.159f),.182f,.193f,glow);
        bar(m,r(.663f,.218f,.502f),r(3.206f,.224f,.379f),.193f,.062f,wing?bone:zinc);
        for(int j=0;j<2;++j) {
            const float x=1.428f+j*.844f,z=.55f-.048f*x;
            bar(m,r(x,0,z),r(x+.35f,0,z-.017f),.496f,.531f,wing?bone:p.dark);
            bar(m,r(x+.058f,.267f,z),r(x+.246f,.267f,z),.374f,.058f,glow);
        }
        // Hinged fairings are part of the rotating cradle, never the pier.
        slope(m,{{.513f,4.008f,s*.819f},1.399f,.84f},{{.536f,5.071f,s*.769f},.822f,.639f},
                wing?bone:p.team,wing?p.light:steel);
        box(m,{.478f,5.08f,s*.773f},{.383f,.067f,.289f},p.dark);
        const V pin{.316f,4.591f,0};
        auto axle=[&](float z) {return pin+V{0,0,s*z};};
        rod(m,axle(.857f),axle(1.31f),.49f,iron,12);
        cone(m,axle(1.289f),axle(1.497f),.453f,.338f,wing?bone:zinc,12);
        rod(m,axle(1.489f),axle(1.536f),.276f,coil,12);
        rod(m,axle(1.524f),axle(1.569f),.171f,glow,10);
        if(wing) {
            // Swept trailing fins and ceramic leading edges.
            slope(m,{{-.758f,3.977f,1.255f*s},2.159f,.745f},
                    {{-1.682f,5.443f,1.786f*s},1.015f,.292f},p.team,bone);
            slope(m,{{-.492f,4.081f,1.515f*s},1.44f,.369f},
                    {{-1.51f,5.334f,1.886f*s},.57f,.208f},bone,mint);
            bar(m,{-.019f,4.167f,1.661f*s},{-1.304f,5.301f,1.967f*s},.092f,.115f,mint);
        } else {
            bevel(m,{-1.119f,4.563f,1.317f*s},{1.643f,1.017f,.815f},.18f,p.dark,.133f);
            for(int i=0;i<3;++i) {
                const float x=-1.652f+.493f*i;
                bevel(m,{x,4.958f,1.382f*s},{.411f,.619f,.743f},.085f,p.team,.073f);
                box(m,{x,5.272f,1.381f*s},{.149f,.041f,.438f},glow);
                box(m,{x,4.614f,1.73f*s},{.191f,.52f,.09f},zinc);
            }
        }
    }
}

// An open six-wheel carrier and a split magnetic sled share the same low
// turntable. Everything on either running gear stays below its sweep.
void wheel(Mesh& m,float x,float s,Paint p) {
    auto at=[&](float z) {return V{x,.46f,s*z};};
    rod(m,at(.719f),at(1.176f),.46f,voidBlack,12);
    cone(m,at(1.152f),at(1.236f),.457f,.373f,rubber,12);
    rod(m,at(1.229f),at(1.271f),.295f,iron,10);
    cone(m,at(1.266f),at(1.306f),.236f,.176f,p.team,10);
    rod(m,at(1.293f),at(1.325f),.087f,zinc,8);
    for(int i=0;i<10;++i) {
        // Keep every tread tangent off the vertical singularity of bar().
        const float t=pi*.2f*i;
        V n{std::sin(t),std::cos(t),0},u{n.y,-n.x,0};
        const V center=at(.983f)+n*.437f;
        bar(m,center-u*.066f,center+u*.066f,.426f,.039f,iron);
    }
}

void carriage(Mesh& m,Paint p) {
    bevel(m,{-.051f,.554f,0},{4.583f,.366f,1.642f},.205f,iron,.061f);
    bevel(m,{-.061f,.839f,0},{4.478f,.303f,1.673f},.188f,p.dark,.059f);
    for(float s:signs) {
        for(float x:{-1.831f,-.738f,1.604f}) {
            wheel(m,x,s,p);
            bevel(m,{x,.954f,s*1.004f},{1.023f,.155f,.571f},.081f,p.team,.041f);
        }
        // A folded stabiliser with a wide foot sits in the exposed frame.
        bar(m,{-.23f,.697f,.848f*s},{1.128f,.693f,.848f*s},.251f,.163f,steel);
        bar(m,{-.234f,.682f,.947f*s},{.461f,.419f,1.167f*s},.166f,.174f,iron);
        box(m,{.441f,.622f,1.097f*s},{.198f,.468f,.223f},zinc);
        bevel(m,{.448f,.361f,1.104f*s},{.526f,.152f,.39f},.078f,p.trim,.026f);
        box(m,{.45f,.717f,1.192f*s},{.262f,.167f,.087f},p.dark);
        // Rear cooling box, tail lights and an armoured exhaust pipe.
        bevel(m,{-1.623f,1.04f,s*.52f},{1.254f,.208f,.824f},.108f,p.team,.048f);
        vents(m,{-1.58f,1.147f,s*.484f},.769f,.477f,5);
        rod(m,{-2.197f,.754f,.528f*s},{-2.403f,.754f,.528f*s},.171f,steel,8);
        rod(m,{-2.382f,.754f,.528f*s},{-2.45f,.754f,.528f*s},.123f,voidBlack,8);
        box(m,{-2.327f,.957f,.936f*s},{.055f,.083f,.302f},brake);
    }
    slope(m,{{1.764f,.697f,0},1.344f,1.882f},{{1.668f,.983f,0},1.483f,1.909f},p.team,p.dark);
    slope(m,{{1.667f,.967f,0},1.404f,1.83f},{{1.491f,1.179f,0},.93f,1.509f},glass,iron);
    bevel(m,{1.495f,1.186f,0},{1.037f,.092f,1.659f},.112f,p.team,.026f);
    bar(m,{1.946f,1.178f,0},{2.392f,.956f,0},.143f,.063f,zinc);
    box(m,{2.373f,.629f,0},{.154f,.182f,1.793f},iron);
    box(m,{2.424f,.866f,0},{.041f,.165f,.657f},voidBlack);
    for(float s:signs) {
        box(m,{2.41f,.866f,s*.574f},{.074f,.13f,.317f},lamp);
        box(m,{1.548f,1.234f,s*.528f},{.755f,.03f,.152f},bone);
    }
}

void skimmer(Mesh& m,Paint p) {
    slope(m,{{-.197f,.234f,0},3.576f,1.366f},{{-.084f,.743f,0},4.264f,1.795f},iron,p.dark);
    slope(m,{{-.08f,.709f,0},4.233f,1.843f},{{-.177f,.977f,0},3.412f,1.187f},p.team,bone);
    for(float s:signs) {
        for(float dir:signs) {
            // The raised toes slide away from an exposed suspension hub.
            const float x=1.181f*dir;
            slope(m,{{x,.0f,.983f*s},1.538f,.495f},{{x+.102f*dir,.415f,1.012f*s},2.286f,.626f},
                    rubber,iron);
            slope(m,{{x+.095f*dir,.406f,1.012f*s},2.348f,.62f},
                    {{x-.036f*dir,.826f,.986f*s},1.965f,.572f},p.team,bone);
            slope(m,{{x-.032f*dir,.793f,.992f*s},1.937f,.56f},
                    {{x-.172f,.988f,.957f*s},1.142f,.425f},bone,p.light);
            bar(m,{x-.769f*dir,.481f,1.312f*s},{x+.836f*dir,.485f,1.312f*s},.026f,.081f,mint);
            bar(m,{x-.708f,.989f,.947f*s},{x+.155f,.989f,.947f*s},.166f,.043f,p.team);
            box(m,{dir*2.423f,.447f,s*1.012f},{.054f,.131f,.309f},dir>0?ice:mint);
        }
        auto axle=[&](float z){return V{0,.481f,s*z};};
        rod(m,axle(.717f),axle(1.209f),.376f,p.dark,10);
        cone(m,axle(1.193f),axle(1.283f),.289f,.251f,bone,10);
        rod(m,axle(1.274f),axle(1.318f),.161f,turquoise,10);
        rod(m,axle(1.305f),axle(1.325f),.112f,mint,8);
        vents(m,{-1.392f,.979f,s*.309f},.747f,.337f,4);
        bar(m,{-1.982f,.644f,s*.57f},{-2.271f,.794f,s*.837f},.176f,.171f,iron);
        bar(m,{1.31f,.991f,.552f*s},{2.089f,.766f,.287f*s},.11f,.096f,amber);
    }
    slope(m,{{1.5f,.786f,0},1.329f,1.356f},{{1.368f,1.047f,0},.908f,.928f},bone,p.dark);
    slope(m,{{1.413f,1.017f,0},1.033f,.884f},{{1.26f,1.219f,0},.469f,.536f},glass,turquoise);
    bar(m,{1.498f,1.218f,0},{1.902f,1.038f,0},.093f,.046f,mint);
}

void siegeGun(Mesh& m,bool wing,Paint p) {
    const Bore gun{{4.02f,2.9f,0},.235f};
    shaft(m,1.257f,1.448f,.697f,.856f,p.dark,12);
    bevel(m,{-.018f,1.459f,0},{1.934f,.239f,1.479f},.226f,iron,.076f);
    // The long counterweight is carried between two open trunnion brackets.
    bar(m,gun.at(-1.245f),gun.at(.532f),.729f,.602f,p.dark);
    gun.tube(m,-1.458f,-1.111f,.314f,.394f,steel);
    gun.tube(m,-1.522f,-1.415f,.266f,.266f,wing?mint:p.trim);
    gun.tube(m,-1.537f,-1.519f,.144f,.144f,rubber);
    for(float s:signs) {
        slope(m,{{-.013f,1.444f,s*.612f},1.754f,.434f},
                {{wing?-.362f:-.124f,2.249f,s*.651f},wing?.716f:.947f,.282f},
                p.team,wing?bone:p.dark);
        auto axle=[&](float z){return gun.at(-.053f,0,s*z);};
        rod(m,axle(.311f),axle(.845f),.339f,rubber,12);
        cone(m,axle(.829f),axle(.933f),.287f,.216f,wing?bone:zinc,12);
        rod(m,axle(.917f),axle(.96f),.147f,wing?mint:p.trim,8);
        box(m,{-.194f,2.253f,.651f*s},{.388f,.046f,.189f},bone);
        const V a{.371f,1.522f,s*.593f},b=gun.at(1.954f,-.071f,s*.186f);
        rod(m,a,a+(b-a)*.667f,.098f,wing?bone:steel,8);
        rod(m,a+(b-a)*.641f,b,.062f,zinc,8);
        bar(m,gun.at(-1.124f,.132f,.354f*s),gun.at(-.364f,.132f,.354f*s),.126f,.134f,p.team);
        if(wing) {
            slope(m,{{-.594f,1.506f,.691f*s},.887f,.276f},
                    {{-1.285f,2.269f,.891f*s},.436f,.138f},bone,p.light);
            bar(m,{-.73f,1.571f,.84f*s},{-1.423f,2.259f,.962f*s},.068f,.063f,mint);
        } else {
            bevel(m,{-.903f,1.637f,.666f*s},{.757f,.446f,.408f},.07f,p.team,.05f);
            for(float x:{-1.069f,-.827f})
                box(m,{x,1.856f,.669f*s},{.104f,.038f,.295f},p.trim);
        }
    }
    gun.tube(m,.239f,1.236f,.388f,.331f,wing?bone:steel);
    gun.tube(m,.478f,.967f,.396f,.369f,p.team);
    gun.tube(m,1.183f,1.558f,.342f,.28f,p.dark);
    gun.tube(m,1.287f,1.397f,.346f,.339f,wing?mint:p.trim);
    gun.tube(m,1.483f,3.841f,.222f,.186f,rubber);
    gun.tube(m,1.517f,2.136f,.265f,.244f,wing?p.team:zinc);
    gun.tube(m,2.911f,3.053f,.223f,.223f,wing?mint:p.trim);
    bar(m,gun.at(.096f,.319f),gun.at(1.621f,.234f),.237f,.186f,p.dark);
    bar(m,gun.at(.249f,.411f),gun.at(1.454f,.346f),.143f,.045f,wing?mint:bone);
    if(wing) {
        gun.tube(m,3.171f,3.888f,.208f,.292f,p.team);
        for(float s:signs)
            bar(m,gun.at(2.178f,.095f,.19f*s),gun.at(3.903f,.151f,.29f*s),.119f,.107f,bone);
    } else {
        bar(m,gun.at(3.293f),gun.at(3.879f),.668f,.562f,steel);
        for(float s:signs) for(int j=0;j<3;++j) {
            const float x=3.39f+j*.182f;
            bar(m,gun.at(x-.048f,0,s*.333f),gun.at(x+.048f,0,s*.333f),.031f,.326f,voidBlack);
        }
    }
    gun.tube(m,3.768f,3.919f,.226f,.226f,voidBlack);
    gun.sleeve(m,3.814f,4.02f,.308f,.187f,wing?bone:p.dark,wing?bone:zinc,voidBlack);
}

} // namespace

Mesh wallSection(bool wing,int side,int mask) {
    Mesh m;
    m.vertices.reserve(2000);
    const Paint p=paint(side);
    bevel(m,{0,.118f,0},{1.315f,.236f,1.315f},.21f,iron,.057f);
    slope(m,{{0,.18f,0},1.233f,1.233f},{{0,1.366f,0},.912f,.912f},
            wing?0xd0d3c7:cement,wing?bone:stone);
    bevel(m,{0,1.386f,0},{.994f,.188f,.994f},.163f,p.dark);
    bevel(m,{0,1.558f,0},{1.123f,.222f,1.123f},wing?.305f:.156f,wing?bone:cement,.047f);
    bevel(m,{0,1.697f,0},{1.019f,.157f,1.019f},wing?.287f:.155f,p.team,.051f);
    for(float s:signs) {
        if(wing) bar(m,{-.203f,1.78f,s*.236f},{.161f,1.78f,0},.112f,.04f,bone);
        else box(m,{0,1.78f,.166f*s},{.554f,.04f,.092f},bone);
    }
    constexpr std::array<V,4> directions{{{1,0,0},{-1,0,0},{0,0,1},{0,0,-1}}};
    for(int i=0;i<4;++i) {
        const auto a=directions[i];
        if(mask&(1<<i)) wallLink(m,a,wing,p);
        else {
            auto front=[&](float y) { return a*(.644f-.135f*y)+V{0,y,0}; };
            bar(m,front(.235f),front(1.34f),.331f,.067f,wing?bone:stone);
            bar(m,front(.664f),front(1.31f),.192f,.089f,p.dark);
            bar(m,front(.912f),front(1.197f),.108f,.115f,wing?mint:p.trim);
        }
    }
    return m;
}

Mesh bastion(bool wing,int side,bool head) {
    Mesh m;
    m.vertices.reserve(head?5200:4300);
    if(head) heavyCannons(m,wing,paint(side));
    else bastionPier(m,wing,paint(side));
    return m;
}

Mesh citadel(bool wing,int side,bool head) {
    Mesh m;
    m.vertices.reserve(head?7400:10000);
    if(head) railHead(m,wing,paint(side));
    else powerTower(m,wing,paint(side));
    return m;
}

Mesh bombard(bool wing,int side,bool head) {
    Mesh m;
    m.vertices.reserve(head?4500:wing?3900:9900);
    const Paint p=paint(side);
    if(head) siegeGun(m,wing,p);
    else {
        if(wing) skimmer(m,p);
        else carriage(m,p);
        shaft(m,.943f,1.114f,.924f,.838f,iron,12);
        shaft(m,1.091f,1.187f,.852f,.836f,wing?mint:zinc,12);
        shaft(m,1.164f,1.282f,.801f,.729f,rubber,12);
    }
    return m;
}

} // namespace forge::art
