#include "music.hpp"
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <numeric>
namespace forge {
namespace {
float hz(int m){return 440.f*std::exp2(float(m-69)/12.f);}
float tri(float phase){return 4*std::abs(phase-.5f)-1;}
float sine(float phase){float x=phase*2-1;float s=-4*x*(1-std::abs(x));return s+.225f*(s*std::abs(s)-s);}
float saturate(float v){return v/(1+std::abs(v));}
}
void Music::tone(Voice k,float frequency,float len,float gain,float pan,float bend,bool fx){
    // Reserve a separate bank for effects, so machine guns never evict sustained chords.
    auto begin=voices.begin()+(fx?60:0),end=voices.begin()+(fx?96:60);
    auto it=std::find_if(begin,end,[](auto& v){return v.age>=v.duration;});
    if(it==end)it=std::min_element(begin,end,[](auto& a,auto& b){return a.duration-a.age<b.duration-b.age;});
    auto& v=*it;v={};
    v.type=k;v.sfx=fx;v.duration=std::max(16,int(rate*len));v.increment=frequency/rate;
    v.bend=bend==0?1.f:std::exp(std::log(std::max(.015f,bend))/v.duration);
    v.amp=1;
    float att=.003f,dec=4;
    switch(k){
    case Voice::Pad:att=.38f;dec=1.85f;break;
    case Voice::Reed:att=.036f;dec=2.4f;break;
    case Voice::Drive:att=.004f;dec=2.7f;break;
    case Voice::Brass:att=.026f;dec=3.f;break;
    case Voice::Bass:att=.011f;dec=2.8f;break;
    case Voice::Hat:case Voice::Kick:case Voice::Snare:case Voice::Noise:att=.0013f;dec=6;break;
    default:break;
    }
    v.attack=1.f/std::max(1.f,att*rate);v.decay=std::exp(-dec/v.duration);
    pan=bound(pan,-1.f,1.f);
    v.left=gain*std::sqrt(1-pan);v.right=gain*std::sqrt(1+pan);
}
void Music::score(){
    using V=Voice;
    // Escalation can enter on the next beat. New harmony resolves on a downbeat.
    bool ending=requested==Mood::Win||requested==Mood::Loss;
    bool bar=(note%16)==0;
    if(state!=requested&&(bar||ending||((note%4)==0&&int(state)<2&&int(requested)>=2))){
        state=requested;section=0;
        if(ending)note=0;
        tone(V::Hat,1200,1.32f,.09f,-.19f);
        tone(V::Sub,91,1.14f,.26f,0,.38f);
    }
    float ideal=float(tempos[int(state)]);
    bpm+=bound(ideal-bpm,-3.5f,3.5f);
    int j=note%16,b=(section/16)%16,part=b%8;
    float q=60/bpm;
    nextBeat+=rate*q/4;
    ++note;++section;
    if((state==Mood::Win||state==Mood::Loss)&&section>64)return;
    static constexpr int roots[7][8]={
        {38,38,34,36,38,41,31,33}, // the coast
        {38,38,37,37,34,36,33,33}, // contact
        {38,38,41,36,38,34,36,33}, // open battle
        {38,39,38,33,34,31,32,33}, // under siege
        {41,36,38,34,41,43,36,36}, // momentum
        {41,43,36,41,41,41,41,41},
        {38,34,33,26,26,26,26,26}
    };
    int root=roots[int(state)][part];
    bool up=state==Mood::Push||state==Mood::Win;
    bool urgent=state==Mood::Pressure;
    bool dark=state==Mood::Loss;
    bool combat=state==Mood::Battle||up||urgent;
    bool warning=state==Mood::Contact;
    int third=root==38||root==31||root==37||root==43?3:4;
    auto add=[&](V v,int midi,float beats,float amp,float pan=0.f){tone(v,hz(midi),beats*q,amp,pan);};
    if(j==0){
        add(V::Pad,root+12,5.f,combat?.069f:.094f,-.39f);
        add(V::Pad,root+19,4.75f,.071f,.41f);
        add(V::Pad,root+24+third,4.31f,.059f,.16f);
        if(b%4==0)tone(V::Hat,3400,1.92f,.069f,.49f);
    }
    if(!combat){
        if(j==0||j==8)add(V::Bass,root-12,2.34f,.255f);
        if(warning&&j%4==2)add(V::Drive,root,.56f,.123f,.09f);
        constexpr int keys[]={0,7,12,15,19,14,7,2};
        if((j%4==0||j==6||j==14)&&!dark){
            int i=(j/2+b+(b>=8?3:0))%8;int n=keys[i];
            if(n==15)n=12+third;
            add(V::Pluck,root+12+n,.94f,.125f,j%4?.43f:-.28f);
        }
        if((b%2==0&&j==2)||(b%2==1&&j==0)||j==10){
            int jump=j==10?7:(b%2?third:0);
            add(V::Reed,root+24+jump,1.73f,.083f,-.08f);
        }
        if(state==Mood::Build&&!dark){
            if(j%8==0)tone(V::Kick,126,.37f,.19f,0,.28f);
            if(j==6||j==14)tone(V::Hat,4700,.15f,.035f,.32f);
            if(j==12&&b%2==1)tone(V::Snare,223,.164f,.087f,-.17f);
            return;
        }
        if(dark){if(j==0)add(V::Chime,root+12,4.36f,.22f);return;}
    }
    // Palm-muted guitar octaves over a syncopated bass ostinato.
    if(combat){
        bool riff=j==0||j==3||j==6||j==8||j==10||j==14||(urgent&&(j==2||j==5||j==9||j==13));
        if(riff){
            int bass=root+((j==14&&b%2==1)?(urgent?-1:7):j==6?12:0);
            add(V::Bass,bass-12,.82f,.27f);
            add(V::Drive,bass,.61f,.164f,-.46f);
            add(V::Drive,bass+7,.56f,.105f,.54f);
        }
        if(j==0||j==6||j==11||(up&&j==14)){
            int jump=(j==0?0:j==6?7:j==11?(urgent?1:third):12);
            add(V::Brass,root+12+jump,up?1.45f:.82f,.134f,-.14f);
            add(V::Brass,root+19+jump,.85f,.071f,.22f);
            if(up)add(V::Reed,root+24+jump,1.24f,.108f,.135f);
        }
        if((b>=8||up)&&(j==2||j==5||j==9||j==13)){
            add(V::Pluck,root+24+(j==2?7:j==5?third:j==9?12:7),1.22f,.105f,.24f);
        }
    }
    if(j==0||j==8||j==10||(combat&&(j==3||j==6||j==14))||(urgent&&j==15))
        tone(V::Kick,165,.284f,combat?.47f:.33f,0,.211f);
    if(j%8==4||(b%4==3&&j>=13)){
        tone(V::Snare,211,.275f,j%8==4?.285f:.174f,-.07f,.62f);
        tone(V::Sub,189,.166f,.15f,.03f,.76f);
    }
    if(j%2==0||urgent)tone(V::Hat,4100,j==14?.185f:.086f,j%2?.038f:.076f,.29f);
}
float Music::wave(Tone& v,float noise){
    using V=Voice;
    v.increment*=v.bend;
    v.phase+=v.increment;v.phase-=std::floor(v.phase);
    v.drift+=v.increment*1.006f;v.drift-=std::floor(v.drift);
    float p=v.phase,d=v.drift,second=p*2;second-=std::floor(second);
    float raw=0;
    switch(v.type){
    case V::Bass:raw=sine(p)*.8f+.26f*tri(second);break;
    case V::Pad:raw=tri(p)*.48f+tri(d)*.41f+.16f*sine(second);break;
    case V::Reed:raw=.74f*sine(p)+.33f*tri(d)+.16f*sine(second);break;
    case V::Pluck:raw=.66f*tri(p)+.35f*sine(second);break;
    case V::Drive:raw=saturate(5.f*(tri(p)+.37f*tri(d)+.24f*sine(second)));break;
    case V::Brass:raw=saturate((1.42f*tri(p)+tri(d)+.62f*sine(second))*1.51f);break;
    case V::Kick:raw=sine(p)+noise*.13f*bound(1-v.age/320.f,0.f,1.f);break;
    case V::Snare:raw=.71f*noise+.29f*tri(p);break;
    case V::Hat:v.lo+=.79f*(noise-v.lo);raw=(noise-v.lo)*2.13f;break;
    case V::Noise:v.lo+=bound(v.increment*4,.004f,.9f)*(noise-v.lo);raw=v.lo;break;
    case V::Sub:raw=sine(p);break;
    case V::Laser:raw=tri(p)*.84f+.24f*noise;break;
    case V::Blip:raw=sine(p);break;
    case V::Chime:raw=sine(p)*.72f+.23f*sine(second);break;
    }
    v.amp*=v.decay;
    float shape=std::min({1.f,v.age*v.attack,(v.duration-v.age)*.004f});
    ++v.age;
    return raw*v.amp*shape;
}
void Music::sound(Cue c,float pan,float volume){
    using V=Voice;
    auto fx=[&](V type,float hz0,float length,float a,float bend=0.f){
        tone(type,hz0,length,a*volume,pan,bend,true);
    };
    switch(c){
    case Cue::Select:fx(V::Blip,687,.076f,.092f,1.22f);break;
    case Cue::Order:fx(V::Blip,476,.095f,.11f,.83f);fx(V::Noise,3200,.066f,.12f);break;
    case Cue::Place:fx(V::Noise,4600,.54f,.41f,.06f);fx(V::Kick,192,.34f,.33f,.22f);break;
    case Cue::Ready:fx(V::Chime,524,.42f,.127f);fx(V::Chime,787,.51f,.084f);break;
    case Cue::Credit:fx(V::Blip,1050,.22f,.061f);fx(V::Blip,1575,.26f,.085f);break;
    case Cue::Reject:fx(V::Laser,168,.184f,.094f,.65f);break;
    case Cue::Skill:fx(V::Blip,275,.44f,.139f,3.4f);fx(V::Noise,2300,.4f,.19f);break;
    case Cue::Siren:fx(V::Reed,419,1.18f,.136f,1.42f);fx(V::Blip,852,1.18f,.056f,1.4f);break;
    case Cue::Gun:fx(V::Noise,8600,.118f,.318f,.16f);fx(V::Sub,187,.09f,.122f,.27f);break;
    case Cue::Burst:fx(V::Noise,6200,.145f,.35f,.18f);fx(V::Sub,155,.105f,.198f,.22f);break;
    case Cue::Rocket:fx(V::Noise,2800,.56f,.55f,.45f);fx(V::Sub,307,.32f,.109f,.36f);break;
    case Cue::Shell:fx(V::Noise,7100,.62f,.58f,.08f);fx(V::Kick,119,.46f,.41f,.19f);break;
    case Cue::Blast:fx(V::Noise,4500,1.41f,.725f,.019f);fx(V::Sub,82,.69f,.43f,.31f);break;
    case Cue::Crush:fx(V::Noise,6000,.39f,.55f,.07f);fx(V::Laser,124,.41f,.196f,.38f);break;
    case Cue::Motor:fx(V::Drive,52,2.47f,.092f,2.16f);fx(V::Noise,820,2.82f,.26f);break;
    case Cue::Rank:fx(V::Chime,660,.44f,.165f);fx(V::Chime,990,.7f,.116f);break;
    case Cue::Sonar:fx(V::Chime,1245,1.79f,.21f,.95f);fx(V::Chime,622,2.05f,.22f);break;
    case Cue::Launch:fx(V::Noise,5400,.52f,.28f,.11f);fx(V::Laser,244,.46f,.13f,3.f);break;
    case Cue::Torpedo:fx(V::Sub,118,.81f,.23f,.36f);fx(V::Noise,690,.63f,.26f,2.6f);break;
    case Cue::Depth:fx(V::Sub,92,1.51f,.33f,.16f);fx(V::Noise,790,1.87f,.39f,.32f);break;
    case Cue::Emp:fx(V::Laser,850,.55f,.21f,.08f);fx(V::Noise,3600,.7f,.24f,.09f);break;
    case Cue::Charge:fx(V::Drive,69,2.36f,.135f,3.64f);fx(V::Chime,445,1.8f,.215f,2.27f);break;
    case Cue::Beam:fx(V::Laser,1570,.98f,.185f,.046f);fx(V::Noise,7500,2.5f,.81f,.03f);fx(V::Sub,93,2.32f,.55f,.31f);break;
    case Cue::Shock:fx(V::Laser,1164,1.83f,.231f,.062f);fx(V::Sub,133,1.15f,.31f,.42f);fx(V::Chime,661,2.9f,.109f,.32f);break;
    case Cue::Rainfall:fx(V::Noise,6300,1.3f,.57f,.03f);fx(V::Kick,88,1.03f,.61f,.28f);fx(V::Drive,49,.56f,.16f,.32f);break;
    case Cue::Surge:fx(V::Laser,318,.93f,.21f,5.7f);fx(V::Drive,83,1.63f,.21f,2.17f);fx(V::Noise,3500,.71f,.34f,.37f);break;
    case Cue::Fly:fx(V::Noise,1040,1.77f,.24f,4.2f);fx(V::Laser,112,1.38f,.09f,3.45f);break;
    }
}
void Music::render(std::span<std::int16_t> stereo){
    for(std::size_t i=0;i+1<stereo.size();i+=2,++samples){
        if(double(samples)>=nextBeat)score();
        seed=seed*1664525u+1013904223u;
        float noise=float(int(seed>>8))*(2.f/16777216.f)-1;
        float l=0,r=0,fxL=0,fxR=0;
        for(auto& v:voices)if(v.age<v.duration){
            float a=wave(v,noise);
            if(v.sfx){fxL+=a*v.left;fxR+=a*v.right;}
            else {l+=a*v.left;r+=a*v.right;}
        }
        auto& echoL=leftEcho[samples%leftEcho.size()];
        auto& echoR=rightEcho[samples%rightEcho.size()];
        float dl=echoL,dr=echoR;
        echoL=l*.145f+dr*.28f;echoR=r*.145f+dl*.28f;
        vol+=.001f*(musicLevel-vol);fxVol+=.002f*(effectsLevel-fxVol);
        l=vol*(l+dl)+fxVol*fxL;r=vol*(r+dr)+fxVol*fxR;
        // DC blocker, soft limiting, headroom for several simultaneous shells.
        lowL=l-oldL+.9977f*lowL;lowR=r-oldR+.9977f*lowR;oldL=l;oldR=r;
        stereo[i]=std::int16_t(31600*saturate(1.72f*lowL));
        stereo[i+1]=std::int16_t(31600*saturate(1.72f*lowR));
    }
}
void writeDemo(const std::filesystem::path& path){
    std::ofstream out(path,std::ios::binary);
    if(!out)throw std::runtime_error("Unable to write music demo");
    auto put=[&](unsigned x,int n){for(int i=0;i<n;i++)out.put(char(x>>(i*8)));};
    constexpr unsigned length=44,rate=Music::rate;
    out.write("RIFF",4);put(36+length*rate*4,4);out.write("WAVEfmt ",8);
    put(16,4);put(1,2);put(2,2);put(rate,4);put(rate*4,4);put(4,2);put(16,2);
    out.write("data",4);put(length*rate*4,4);
    Music scene;std::array<short,960> buf;
    for(int frame=0;frame<int(length)*100;frame++){
        float s=frame*.01f;
        scene.target(s<8?Mood::Build:s<14?Mood::Contact:s<22?Mood::Battle:s<30?Mood::Pressure:s<38?Mood::Push:Mood::Win);
        scene.musicLevel=.69f*bound((length-s)*.56f,0.f,1.f);
        scene.render(buf);
        out.write(reinterpret_cast<const char*>(buf.data()),sizeof(buf));
    }
    if(!out)throw std::runtime_error("Incomplete music demo");
}
}
