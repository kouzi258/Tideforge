#include "wing.hpp"
#include <algorithm>
#include <array>
#include <initializer_list>
#include <utility>

namespace forge::art {
namespace {
constexpr Color pearl=0xe9e5d6,carbon=0x253040,deep=0x111c29,seal=0x49586b,alloy=0x8e9fa9,
                pane=0x104456,light=0x4ef1ce,brass=0xffb535,red=0xff634e;
constexpr float flanks[]={-1,1};

// Horizontal slices of a narrow, reverse-stem wave piercer. Raised deck
// shoulders converge on a recessed engine throat, leaving a visible wake gap.
struct Foil{
    float aft,fore,z,beam,top;
    std::array<V,12> frame(float y,float w,float stern,float bow)const{
        constexpr float x[]={0,.14f,.52f,.74f,.93f,1.f},width[]={.52f,.94f,1.f,.84f,.36f,.09f};
        std::array<V,12> ring{};
        for(int i=0;i<6;i++){
            float a=aft+stern+(fore-bow-aft-stern)*x[i];
            ring[i]={a,y,z+beam*w*width[i]};
            ring[11-i]={a,y,z-beam*w*width[i]};
        }
        return ring;
    }
    void build(Mesh& m,Paint p,bool white=false,float draft=0)const{
        const float span=fore-aft;
        auto skin=frame(draft,.37f,span*.087f,span*.104f);
        for(int i=0;i<12;i++)tri(m,{(fore+aft)*.5f,draft,z},skin[(i+1)%12],skin[i],deep);
        auto belt=[&](float y,float w,float backTrim,float frontTrim,Color c){
            auto above=frame(draft+y*(1.f-draft/top),w,backTrim*span,frontTrim*span);
            for(int i=0;i<12;i++){
                int j=(i+1)%12;quad(m,skin[i],skin[j],above[j],above[i],c);
            }
            skin=above;
        };
        belt(.295f,.93f,.037f,.011f,carbon);
        belt(top*.65f,1,.012f,0,p.dark);
        belt(top*.83f,.97f,0,.021f,white?pearl:p.team);
        belt(top*.895f,.93f,.016f,.033f,light);
        belt(top,.79f,.033f,.091f,white?p.team:pearl);
        for(int i=0;i<12;i++)tri(m,{(fore+aft)*.5f,top,z},skin[i],skin[(i+1)%12],white?pearl:p.team);
    }
};

struct Yard {
    Mesh m;
    Paint p;
    // A chine follows the centerline of each cutting edge. Each cross section
    // has independent half-width and half-height, defining the exposed bevel.
    struct Chine{
        float x,y,z,w,h;
        std::array<V,6> rim()const{
            return {{{x,y+h,z-w*.48f},{x,y+h,z+w*.48f},{x,y,z+w},
                     {x,y-h,z+w*.71f},{x,y-h,z-w*.71f},{x,y,z-w}}};
        }
    };
    void prow(Color shell,Color rail,Color below,std::initializer_list<Chine> ribs){
        auto rib=ribs.begin();
        auto a=rib->rim();
        for(int i=0;i<6;i++)tri(m,{rib->x,rib->y,rib->z},a[(i+1)%6],a[i],below);
        while(++rib!=ribs.end()){
            auto b=rib->rim();
            for(int i=0;i<6;i++){
                int j=(i+1)%6;
                quad(m,a[i],a[j],b[j],b[i],i==0?shell:i==1||i==5?rail:below);
            }
            a=b;
        }
        auto end=*(rib-1);
        for(int i=0;i<6;i++)tri(m,{end.x,end.y,end.z},a[i],a[(i+1)%6],rail);
    }
    void hinge(V center,float s,float r,Color face){
        V axis={0,0,s*r};
        rod(m,center-axis*.71f,center+axis*.13f,r,carbon,10);
        cone(m,center+axis*.05f,center+axis*.29f,r*.94f,r*.75f,face,10);
        rod(m,center+axis*.24f,center+axis*.34f,r*.422f,deep,8);
        rod(m,center+axis*.31f,center+axis*.37f,r*.242f,light,8);
    }
    void plate(V c,V s,Color k,float yaw=0){
        bevel(m,c,s,std::min(s.x,s.z)*.24f,k,std::min(.067f,s.y*.3f),yaw);
    }
    void jet(V a,float radius){
        auto step=[&](float x){return a+V{radius*x,0,0};};
        cone(m,step(1.22f),step(-.18f),radius*.79f,radius,carbon,8);
        rod(m,step(-.08f),step(-.42f),radius*.91f,alloy,8);
        cone(m,step(-.39f),step(-.56f),radius*.77f,radius*.8f,deep,8);
        rod(m,step(-.525f),step(-.6f),radius*.55f,light,8);
    }
    void fin(V a,float w,float rise,float s){
        V tip=a+V{-w,rise,s*.13f};
        bar(m,a,tip,.079f,.143f,p.team);
        bar(m,tip,tip+V{.18f,.008f,-s*.01f},.085f,.074f,pearl);
        box(m,tip+V{0,.04f,0},{.085f,.05f,.078f},s>0?light:red);
    }
    void bridge(float x,float y,float z,float length,float beam,float ht){
        plate({x,y+ht*.16f,z},{length,ht*.52f,beam},p.dark);
        plate({x-.06f,y+ht*.46f,z},{length*.85f,ht*.39f,beam*1.04f},pearl);
        plate({x-.074f,y+ht*.734f,z},{length*.84f,ht*.28f,beam*.96f},pane);
        plate({x-.086f,y+ht*.825f,z},{length*.82f,ht*.084f,beam*.97f},light);
        plate({x-.115f,y+ht*.929f,z},{length*.82f,ht*.19f,beam*1.06f},p.team);
        for(float s:flanks){
            bar(m,{x+length*.41f,y+ht*.57f,z+s*beam*.22f},{x+length*.20f,y+ht*.935f,z+s*beam*.27f},.044f,.067f,carbon);
            bar(m,{x+length*.175f,y+ht*1.02f,z},{x-length*.17f,y+ht*1.038f,z+s*beam*.178f},.064f,.043f,brass);
        }
    }
    void intake(float x,float y,float z,float len,float w){
        plate({x,y,z},{len,.064f,w},deep);
        for(int j=-2;j<=2;j++)box(m,{x+j*len*.16f,y+.036f,z},{len*.064f,.032f,w*.75f},alloy);
    }
    void frame(float length,float beam,float h,float width,float offset=0.f){
        for(float s:flanks){
            float z=s*(beam*.5f-width);
            Foil{-length*.5f,length*.5f,z,width,h}.build(m,p);
            jet({-length*.5f+.37f*width,h*.65f,z},width*.62f);
            prow(p.team,pearl,p.dark,{
                {-.107f*length,h+.038f,z,.56f*width,.053f},
                {.037f*length,h+.063f,z+s*.082f*width,.74f*width,.096f},
                {.242f*length,h+.026f,z,.57f*width,.079f},
                {.347f*length,h-.058f,z,.192f*width,.046f}});
            bar(m,{.076f*length,h+.148f,z},{.217f*length,h+.108f,z},.227f*width,.047f,light);
            intake(-.212f*length,h+.024f,z,length*.174f,width*1.036f);
            box(m,{length*.278f,h+.041f,z},{.078f,.062f,width*.96f},brass,s*.233f);
            bar(m,{length*.23f,h-.106f,z},{length*.132f,h-.134f,0},.22f,.21f,pearl);
            bar(m,{-length*.33f,h-.071f,z},{-length*.14f,h-.157f,0},.39f,.22f,carbon);
        }
        plate({offset,h-.097f,0},{length*.537f,.304f,beam*.66f},p.dark);
        plate({offset+.03f,h+.031f,0},{length*.487f,.126f,beam*.612f},p.team);
    }
    void pintle(float y,float ht,float r){
        rod(m,{0,y,0},{0,ht,0},r,carbon,12);
        cone(m,{0,ht-.127f,0},{0,ht+.015f,0},r*1.052f,r*.9f,pearl,12);
        rod(m,{0,ht-.031f,0},{0,ht+.036f,0},r*.91f,light,12);
    }
    void battery(float y,float x,float z,float radius){
        for(float s:flanks){
            float r=radius;
            auto point=[&](float xx){return V{xx,y,z*s};};
            rod(m,point(0),point(x*.677f),r*1.49f,carbon,8);
            rod(m,point(x*.39f),point(x*.71f),r*1.57f,pearl,8);
            rod(m,point(x*.68f),point(x-.023f),r,seal,8);
            rod(m,point(x*.731f),point(x*.772f),r*1.28f,brass,8);
            rod(m,point(x-r*2.3f),point(x-.018f),r*1.37f,carbon,8);
            rod(m,point(x-r*.737f),point(x-.012f),r*1.157f,seal,8);
            rod(m,point(x-.026f),point(x),r*.77f,deep,8);
        }
    }
    void cutter(bool head){
        if(head){
            prow(p.team,pearl,p.dark,{{-.389f,1.318f,0,.192f,.083f},
                {-.198f,1.287f,0,.323f,.156f},{.218f,1.256f,0,.293f,.149f},{.387f,1.302f,0,.137f,.061f}});
            rod(m,{0,1.116f,0},{0,1.242f,0},.258f,carbon,12);
            for(float s:flanks)hinge({-.054f,1.301f,.278f*s},s,.117f,p.team);
            plate({-.08f,1.427f,0},{.52f,.138f,.378f},pearl);
            box(m,{.178f,1.463f,0},{.071f,.077f,.143f},light);
            battery(1.4f,1.f,.16f,.057f);
            return;
        }
        frame(3.6f,1.6f,.736f,.254f);
        Foil{-1.668f,1.242f,0,.33f,.858f}.build(m,p,true,.476f);
        pintle(.78f,1.112f,.324f);
        bridge(-1.351f,.812f,0,.512f,.58f,.65f);
        for(float s:flanks){
            fin({-.967f,.741f,s*.542f},.476f,.411f,s);
            prow(p.team,pearl,p.dark,{{-1.704f,1.143f,.659f*s,.047f,.036f},
                {-1.261f,.937f,.515f*s,.157f,.123f},{-.879f,.754f,.467f*s,.117f,.061f}});
            bar(m,{-.915f,.807f,s*.427f},{-.266f,.729f,s*.18f},.106f,.103f,carbon);
            bar(m,{.923f,.791f,.199f*s},{.697f,.872f,.045f*s},.07f,.089f,brass);
        }
        intake(-.68f,.862f,0,.397f,.424f);
    }
    void frigate(bool head){
        if(head){
            plate({-.14f,1.372f,0},{.83f,.34f,.718f},carbon);
            for(float s:flanks){
                plate({-.056f,1.42f,s*.35f},{1.39f,.382f,.313f},p.team);
                plate({-.031f,1.584f,s*.35f},{.93f,.124f,.308f},pearl);
                hinge({-.121f,1.396f,.497f*s},s,.148f,alloy);
                bar(m,{.141f,1.518f,.492f*s},{.504f,1.509f,.471f*s},.048f,.057f,light);
                for(int j=0;j<3;j++)box(m,{-.221f+.162f*j,1.651f,s*.35f},{.06f,.032f,.15f},p.dark);
                rod(m,{.591f,1.4f,s*.35f},{.692f,1.4f,s*.35f},.131f,carbon,8);
                rod(m,{.686f,1.4f,s*.35f},{.72f,1.4f,s*.35f},.097f,brass,8);
            }
            return;
        }
        frame(4.6f,1.85f,.876f,.287f);
        Foil{-1.938f,1.354f,0,.378f,.898f}.build(m,p,true,.422f);
        pintle(.94f,1.225f,.399f);
        bridge(-1.447f,.919f,0,.869f,.711f,.721f);
        rod(m,{-1.557f,1.61f,0},{-1.659f,1.967f,0},.067f,deep,8);
        cone(m,{-1.638f,1.841f,0},{-1.676f,2.076f,0},.207f,.135f,pearl,8);
        for(float s:flanks){
            fin({-1.312f,.891f,s*.595f},.47f,.544f,s);
            // Recessed stern chutes and two depth charges under the aft fins.
            bar(m,{-2.097f,.88f,.643f*s},{-1.452f,.973f,.628f*s},.268f,.129f,p.dark);
            for(float x:{-1.976f,-1.729f}){
                rod(m,{x,.935f,.532f*s},{x,.935f,.803f*s},.103f,seal,8);
                rod(m,{x,.935f,.784f*s},{x,.935f,.835f*s},.089f,brass,8);
            }
            bar(m,{-.436f,.911f,.532f*s},{-.917f,1.054f,.27f*s},.168f,.098f,pearl);
            box(m,{1.102f,.968f,s*.189f},{.155f,.102f,.317f},brass,.37f*s);
            for(float x:{.73f,.88f})box(m,{x,.983f,s*.18f},{.07f,.042f,.206f},light);
        }
    }
    void cruiser(bool head){
        if(head){
            plate({-.13f,1.73f,0},{1.684f,.494f,.949f},p.dark);
            plate({-.139f,1.897f,0},{1.495f,.368f,.889f},p.team);
            plate({-.073f,2.092f,0},{1.064f,.085f,.637f},pearl);
            plate({-.46f,2.143f,0},{.389f,.097f,.414f},pane);
            box(m,{-.282f,2.158f,0},{.078f,.049f,.277f},light);
            for(float s:flanks){
                prow(p.team,pearl,p.dark,{{-.996f,2.014f,.574f*s,.074f,.083f},
                    {-.476f,1.857f,.483f*s,.206f,.236f},{.237f,1.798f,.433f*s,.177f,.201f},
                    {.759f,1.787f,.301f*s,.121f,.119f}});
                hinge({-.059f,1.77f,.629f*s},s,.235f,pearl);
                bar(m,{-.793f,2.049f,.535f*s},{-.413f,2.087f,.472f*s},.082f,.051f,brass);
                bar(m,{.631f,1.947f,s*.269f},{1.397f,1.934f,s*.269f},.114f,.112f,p.team);
                bar(m,{-.18f,2.122f,s*.12f},{.393f,2.12f,s*.12f},.051f,.046f,light);
            }
            battery(1.81f,2.18f,.27f,.121f);
            return;
        }
        frame(6.4f,2.25f,1.045f,.359f);
        Foil{-3.102f,2.726f,0,.604f,1.212f}.build(m,p,true,.535f);
        pintle(1.123f,1.498f,.568f);
        // Only the command pod behind the muzzle sweep rises above the barbette.
        // The forward part of the gallery stays below both tubes at every yaw.
        prow(p.team,pearl,p.dark,{{-2.912f,1.335f,0,.393f,.157f},
            {-2.416f,1.372f,0,.548f,.19f},{-1.831f,1.337f,0,.631f,.16f},
            {-1.202f,1.233f,0,.319f,.092f}});
        bridge(-2.662f,1.418f,0,.736f,.984f,.79f);
        intake(-1.932f,1.496f,0,.483f,.603f);
        plate({-2.79f,2.24f,0},{.458f,.209f,.403f},carbon);
        plate({-2.819f,2.469f,0},{.429f,.317f,.687f},pearl);
        box(m,{-2.606f,2.506f,0},{.067f,.088f,.459f},light);
        for(float s:flanks){
            fin({-2.18f,1.072f,s*.747f},.68f,.792f,s);
            bar(m,{-2.813f,1.796f,s*.838f},{-2.493f,1.447f,s*.472f},.152f,.139f,pearl);
            prow(p.team,pearl,p.dark,{{-2.022f,1.448f,s*.868f,.052f,.051f},
                {-1.317f,1.206f,s*.761f,.255f,.166f},{-.581f,1.127f,s*.715f,.173f,.091f}});
            for(float x:{-.447f,.375f})hinge({x,1.036f,s*1.022f},s,.128f,alloy);
            for(int i=0;i<3;i++){
                float x=1.13f+i*.256f;
                plate({x,1.106f,s*.689f},{.2f,.165f,.314f},carbon);
                box(m,{x,1.19f,s*.689f},{.112f,.024f,.185f},i==0?brass:pearl);
            }
        }
    }
    void submarine(){
        Foil{-2.346f,2.45f,0,.533f,.762f}.build(m,p);
        plate({-.282f,.698f,0},{2.694f,.251f,.779f},p.dark);
        plate({-.421f,.796f,0},{1.392f,.175f,.52f},p.team);
        plate({-.631f,.948f,0},{.809f,.281f,.246f},pearl);
        bar(m,{-.669f,1.029f,0},{-.846f,1.19f,0},.106f,.109f,carbon);
        box(m,{-.811f,1.205f,0},{.161f,.07f,.105f},light);
        for(float s:flanks){
            jet({-2.339f,.421f,s*.202f},.184f);
            prow(p.team,pearl,p.dark,{
                {-2.414f,.794f,s*.65f,.034f,.022f},{-1.931f,.672f,s*.498f,.139f,.078f},
                {-1.063f,.538f,s*.34f,.173f,.103f},{-.469f,.483f,s*.296f,.075f,.063f}});
            bar(m,{-2.271f,.791f,.595f*s},{-1.801f,.719f,.467f*s},.058f,.047f,light);
            prow(p.team,pearl,p.dark,{
                {.234f,.472f,s*.678f,.04f,.029f},{.768f,.472f,s*.502f,.173f,.065f},
                {1.165f,.432f,s*.318f,.084f,.042f}});
            bar(m,{-.644f,.972f,.113f*s},{-.295f,.976f,.117f*s},.044f,.079f,pane);
            box(m,{-.297f,.986f,.109f*s},{.063f,.039f,.065f},light);
            bar(m,{-.89f,.468f,s*.142f},{-2.3f,.765f,s*.643f},.113f,.176f,p.team);
            bar(m,{.96f,.421f,s*.236f},{.53f,.456f,s*.657f},.127f,.12f,pearl);
            rod(m,{1.302f,.413f,s*.21f},{2.302f,.43f,s*.21f},.128f,carbon,8);
            rod(m,{2.29f,.43f,s*.21f},{2.32f,.43f,s*.21f},.087f,light,8);
            for(int i=0;i<4;i++)bar(m,{.244f+i*.154f,.823f,s*.147f},{.189f+i*.154f,.832f,s*.268f},.066f,.033f,i==3?light:alloy);
        }
    }
    void landingLoad(){
        // An unarmed six-wheel personnel capsule sits between the ramp rails.
        // All of its parts follow the hull vertices so Cargo can be detached.
        prow(p.team,pearl,p.dark,{
            {-.965f,1.469f,0,.311f,.101f},{-.658f,1.498f,0,.482f,.216f},
            {.461f,1.493f,0,.496f,.182f},{1.137f,1.414f,0,.398f,.147f},
            {1.461f,1.349f,0,.172f,.079f}});
        prow(pearl,p.team,carbon,{{-.921f,1.687f,0,.259f,.039f},
            {-.523f,1.656f,0,.379f,.164f},{.309f,1.634f,0,.394f,.152f},
            {.924f,1.518f,0,.307f,.102f}});
        prow(pane,0x27687a,carbon,{{.279f,1.718f,0,.235f,.079f},
            {.486f,1.702f,0,.339f,.123f},{.915f,1.608f,0,.308f,.086f},
            {1.166f,1.539f,0,.183f,.033f}});
        for(float s:flanks){
            for(float x:{-.674f,.021f,.821f}){
                rod(m,{x,1.302f,.267f*s},{x,1.302f,.555f*s},.221f,deep,12);
                rod(m,{x,1.302f,.531f*s},{x,1.302f,.586f*s},.147f,alloy,8);
                rod(m,{x,1.302f,.577f*s},{x,1.302f,.599f*s},.089f,p.dark,8);
            }
            bar(m,{-.721f,1.552f,.426f*s},{.706f,1.501f,.463f*s},.125f,.107f,p.team);
            bar(m,{-.694f,1.816f,.147f*s},{.235f,1.794f,.163f*s},.098f,.042f,brass);
            bar(m,{1.065f,1.488f,.353f*s},{1.29f,1.407f,.234f*s},.059f,.078f,light);
        }
        intake(-.261f,1.812f,0,.439f,.239f);
        plate({-.93f,1.538f,0},{.119f,.201f,.391f},carbon);
        box(m,{-.98f,1.518f,0},{.049f,.061f,.233f},red);
    }
    void lander(bool loaded){
        frame(5.4f,2.6f,.852f,.386f);
        plate({.23f,.915f,0},{4.424f,.241f,1.621f},seal);
        plate({.27f,1.035f,0},{4.107f,.071f,1.296f},carbon);
        for(int i=0;i<15;i++)box(m,{-1.432f+i*.245f,1.078f,0},{.139f,.034f,1.148f},seal);
        bar(m,{2.21f,1.023f,0},{2.614f,1.358f,0},1.502f,.161f,p.team);
        bar(m,{2.551f,1.373f,0},{2.639f,1.447f,0},1.471f,.084f,pearl);
        bridge(-1.669f,1.028f,0,.86f,1.33f,.999f);
        for(float s:flanks){
            plate({-.261f,1.044f,s*.942f},{3.909f,.428f,.481f},p.team);
            bar(m,{1.538f,1.048f,s*.927f},{2.479f,1.428f,s*.829f},.212f,.177f,pearl);
            hinge({1.632f,1.067f,1.022f*s},s,.159f,p.dark);
            hinge({2.447f,1.363f,.839f*s},s,.143f,p.team);
            rod(m,{1.645f,1.041f,.854f*s},{2.126f,1.04f,.817f*s},.076f,carbon,8);
            rod(m,{2.093f,1.045f,.826f*s},{2.463f,1.342f,.857f*s},.047f,alloy,8);
            box(m,{.39f,1.081f,.621f*s},{3.364f,.026f,.048f},brass);
            for(int j=0;j<3;j++){
                float x=1.664f+.205f*j;
                bar(m,{x,1.097f,s*.316f},{x+.127f,1.098f,0},.053f,.023f,j==2?brass:pearl);
            }
            bar(m,{1.635f,1.211f,s*.933f},{-.652f,1.381f,s*1.05f},.189f,.129f,pearl);
            fin({-1.388f,1.25f,s*.951f},.715f,.477f,s);
            for(int i=0;i<6;i++)box(m,{-.764f+i*.393f,1.231f,s*1.156f},{.165f,.078f,.089f},i%2?brass:carbon);
        }
        // Keep the unladen prefix identical for the glTF cargo node.
        if(loaded)landingLoad();
    }
    void tender(){
        frame(4.7f,1.95f,.824f,.334f);
        bridge(-.159f,.889f,0,1.416f,.873f,.948f);
        for(float s:flanks){
            // Paired service manipulators and vented pods.
            auto crane=[&](float x,float y){return V{x,y,s*.592f};};
            bar(m,crane(-1.212f,.788f),crane(-.738f,1.503f),.172f,.174f,brass);
            bar(m,crane(-.738f,1.503f),crane(.847f,1.334f),.187f,.184f,pearl);
            rod(m,{-.738f,1.503f,s*.485f},{-.738f,1.503f,s*.733f},.158f,p.team,8);
            rod(m,{-.738f,1.503f,s*.7f},{-.738f,1.503f,s*.767f},.078f,brass,8);
            plate({1.051f,1.062f,s*.537f},{.721f,.568f,.574f},pearl);
            box(m,{1.034f,1.353f,s*.537f},{.344f,.039f,.114f},0x12b99f);
            box(m,{1.034f,1.358f,s*.537f},{.114f,.043f,.343f},0x12b99f);
            fin({-1.417f,.833f,s*.574f},.46f,.44f,s);
            bar(m,crane(-1.131f,.881f),crane(-.391f,1.438f),.076f,.085f,alloy);
            rod(m,crane(.382f,1.254f),crane(.862f,1.173f),.049f,brass,8);
            hinge({.887f,1.227f,.812f*s},s,.128f,p.team);
            box(m,{1.113f,1.002f,.816f*s},{.297f,.106f,.066f},0x12b99f);
            box(m,{1.113f,1.002f,.821f*s},{.109f,.327f,.068f},0x12b99f);
            // Twin repair cells flank the aft docking notch.
            rod(m,{-1.614f,.826f,.161f*s},{-1.282f,.96f,.16f*s},.121f,p.dark,8);
            rod(m,{-1.486f,.877f,.16f*s},{-1.573f,.842f,.159f*s},.132f,brass,8);
            bar(m,{-1.707f,.79f,.287f*s},{-1.237f,.752f,.515f*s},.185f,.145f,p.team);
        }
        rod(m,{-.379f,1.781f,0},{-.379f,2.051f,0},.122f,carbon,8);
        rod(m,{-.379f,2.034f,0},{-.379f,2.144f,0},.114f,light,8);
    }
    void runway(float s,const Mesh& drone){
        const float z=.945f*s;
        plate({-.406f,1.209f,z},{6.433f,.426f,1.14f},p.team);
        // Continuous flat and rising sections have a common cross section at the
        // knuckle. The track, armor and guides follow exactly the same fold.
        auto lane=[&](float shift,float width,float level,float depth,Color k,float trim=0.f){
            auto slice=[&](float x,float h){
                const float bot=h+level-depth,top=h+level,a=z+shift-width/2,b=z+shift+width/2;
                return std::array<V,4>{{{x,top,a},{x,top,b},{x,bot,b},{x,bot,a}}};
            };
            constexpr float flat=1.529f;
            auto stern=slice(-3.554f+trim,flat),bend=slice(2.164f,flat);
            auto bow=slice(3.924f-trim,flat+(1.76f-trim)*.174f);
            quad(m,stern[0],stern[3],stern[2],stern[1],k);
            quad(m,bow[0],bow[1],bow[2],bow[3],k);
            for(int i=0;i<4;++i){
                int j=(i+1)%4;
                quad(m,stern[i],stern[j],bend[j],bend[i],k);
                quad(m,bend[i],bend[j],bow[j],bow[i],k);
            }
        };
        lane(0,1.034f,-.096f,.203f,p.team);
        lane(0,.924f,-.044f,.128f,pearl,.036f);
        lane(0,.768f,0,.062f,carbon,.065f);
        for(float d:flanks){
            lane(.318f*d,.039f,.014f,.029f,light,.087f);
            for(int i=0;i<4;i++){
                float x=.703f+.293f*i;
                bar(m,{x,1.537f,z+d*.166f},{x+.097f,1.542f,z},.056f,.03f,i==3?brass:pearl);
            }
            for(int i=0;i<3;i++)
                box(m,{-.782f+.371f*i,1.534f,z+d*.144f},{.138f,.027f,.044f},alloy);
        }
        // The inboard catapult sensor doubles as the drone release reference.
        rod(m,{1.75f,1.523f,.70f*s},{1.75f,1.55f,.70f*s},.044f,brass,8);
        for(float x:{-2.866f,-1.798f}){
            append(m,drone,{x,1.507f,z},0,{.394f,.394f,.394f});
            box(m,{x-.389f,1.531f,z},{.044f,.053f,.411f},brass);
        }
        for(float x:{2.332f,2.941f,3.537f}){
            V brace={x,1.312f+(x-2.164f)*.174f,z};
            bar(m,brace,{x-.531f,1.013f,z},.372f,.204f,seal);
        }
        for(float x:{-.849f,.939f})
            hinge({x,1.187f,s*1.5f},s,.135f,alloy);
        jet({-3.631f,.975f,z},.37f);
    }
    void carrier(bool head,int side){
        if(head){
            rod(m,{0,2.554f,0},{0,2.948f,0},.141f,carbon,10);
            plate({0,2.858f,0},{.421f,.284f,1.442f},pearl);
            box(m,{.207f,2.863f,0},{.065f,.144f,1.21f},pane);
            box(m,{.238f,2.879f,0},{.044f,.056f,1.046f},light);
            plate({0,3.018f,0},{.297f,.136f,.443f},p.team);
            for(float s:flanks){
                bar(m,{-.185f,2.803f,s*.167f},{-.283f,2.909f,s*.646f},.114f,.111f,p.dark);
                box(m,{-.215f,2.928f,s*.607f},{.171f,.09f,.102f},brass);
            }
            return;
        }
        frame(8.2f,3.2f,1.062f,.542f);
        Foil{-3.478f,2.053f,0,.811f,1.269f}.build(m,p,true,.583f);
        plate({-.76f,1.264f,0},{4.44f,.331f,1.18f},p.dark);
        bridge(-.43f,1.412f,0,1.837f,.938f,.922f);
        plate({-.072f,2.394f,0},{.802f,.302f,.577f},p.dark);
        rod(m,{0,2.51f,0},{0,2.568f,0},.192f,alloy,10);
        const Mesh drone=wingDrone(side);
        for(float s:flanks){
            runway(s,drone);
            fin({-1.501f,1.338f,s*.379f},1.009f,.842f,s);
            bar(m,{-2.438f,2.13f,.464f*s},{-1.957f,1.397f,.319f*s},.121f,.118f,pearl);
            bar(m,{.295f,1.92f,s*.397f},{1.224f,1.282f,s*.339f},.137f,.097f,pearl);
        }
        intake(1.26f,1.421f,0,.497f,.472f);
    }
};
}
Mesh wingShip(K k,int side,int pose){
    Yard yard{{},paint(side)};
    if(pose!=0&&pose!=5&&!(pose==4&&k==K::Lander))return {};
    yard.m.vertices.reserve(pose==5?3500:k==K::Carrier?16500:10400);
    switch(k){
        case K::Cutter:yard.cutter(pose==5);break;
        case K::Frigate:yard.frigate(pose==5);break;
        case K::Cruiser:yard.cruiser(pose==5);break;
        case K::Carrier:yard.carrier(pose==5,side);break;
        case K::Tender:if(!pose)yard.tender();break;
        case K::Sub:if(!pose)yard.submarine();break;
        case K::Lander:if(pose!=5)yard.lander(pose==4);break;
        default:break;
    }
    return std::move(yard.m);
}
}
