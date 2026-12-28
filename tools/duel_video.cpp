// A separate, offline export tool. The native replay reader advances all ticks.
// stdout carries BGRA frames. A second file holds original 48 kHz stereo PCM.
#define SDL_MAIN_HANDLED
#include "../src/arena/watch.cpp"
#include "music.hpp"
#include <objbase.h>
#include <io.h>
#include <fcntl.h>
#include <iostream>

namespace forge {
constexpr int filmFps=30, filmW=1600, filmH=900;
struct FilmMaker {
    Renderer renderer;
    App app;
    Spectator match;
    Music mixer;
    std::ofstream pcm;
    bool preview;
    int counter=0,shot=-1;
    FilmMaker(HWND hwnd,const fs::path& source,const fs::path& output,bool quick)
        :renderer(hwnd,filmW,filmH),app(renderer,nullptr,true),match(app,true),
         pcm(output,std::ios::binary),preview(quick) {
        if(!pcm)throw std::runtime_error("Cannot open PCM");
        mixer.effectsLevel=.39f;
        mixer.musicLevel=.49f;
        match.open(fs::absolute(source));
        match.app.mouse={-100,-100};
        match.automatic=match.g().blitz;
        match.layout();
    }
    void camera(){
        auto& g=match.g();
        const float t=g.clock,remaining=(match.film->duration()-g.frame)*timeStep;
        P home=g.arena.bases[0],target=g.arena.bases[1],center{};
        float zoom=24.f;
        auto& caption=match.caption;
        int cut=0;
        if(remaining<(g.arena.large?14.f:8.f)){
            cut=6;
            center=target+(g.arena.large?(remaining<6?P{2,-5}:P{0,-9}):P{-7,3});
            zoom=remaining<4?30.f:g.arena.large?21.f:25.f;
            caption=L"指挥部争夺";
        }else if(t<17){
            center=home+P{9,0};zoom=29;caption=L"双兵营开局";
        }else if(t<27){
            cut=1;center=target+P{-4,5};zoom=g.arena.large?21.f:29.f;caption=L"红方布防";
        }else if(!g.arena.large){
            if(t<50){cut=2;center=home+P{22,0};zoom=25;caption=L"步兵集结";}
            else if(t<58){
                cut=3;center=home+P{31+(t-50)*3.1f,4-(t-50)*1.2f};zoom=23;caption=L"正面突击";
            }else{cut=4;center=target+P{-15,6};zoom=25;caption=L"突破防线";}
        }else{
            if(remaining>39){
                cut=2;
                int n=0;
                for(auto& e:g.entities)if(e.alive&&e.side==0&&e.kind==K::Rocket&&e.moving){center+=e.p;n++;}
                center=n?center/float(n):home;
                zoom=11;caption=L"侧翼行军";
            }else if(remaining>26){
                cut=3;center=target+P{-27,-10};zoom=9.8f;caption=L"绕过炮塔";
            }else{
                cut=4;center=target+P{-6,-10};zoom=15.f;caption=L"两面包夹";
            }
        }
        auto& a=match.app;
        float k=shot==cut?.135f:1.f;
        a.setView(a.view.center+(center-a.view.center)*k,a.view.zoom+(zoom-a.view.zoom)*k);
        shot=cut;
    }
    void subtitle(){
        if(match.film->finished())return;
        auto& g=match.g();
        const bool large=g.arena.large;
        const float t=g.clock;
        const bool gale=g.factions[0]==Faction::Gale;
        const wchar_t* phrase=L"蓝方「破阵」  ·  跳过采矿，把开局资金投入两座前置兵营";
        if(shot==1)phrase=L"红方发展矿线，塔和守军挡住正面通道";
        if(shot==2){
            if(t<41)phrase=large?L"侦察车带火箭兵走北侧，避开正面防线":L"先在基地前方集结，等新兵到齐再一起出发";
            else if(t<53)phrase=L"卖掉已完成生产的兵营，再补一名火箭兵";
            else phrase=large?L"坦克和步兵在正面待命，侧翼继续向敌后行军":L"坦克排在前面，火箭兵和步兵跟进";
        }
        if(shot==3)phrase=large?L"从海岸接近，避开正面炮塔的射程":L"全军出击，先消灭前排守军";
        if(shot==4)phrase=large?L"等火箭兵集结，正面部队先吸引守军":L"火箭兵集中火力，先打通通往基地的路";
        if(shot==6){
            if(large&&match.film->duration()-g.frame>100)phrase=L"坦克牵制守军，侧翼部队从后方接近指挥部";
            else if(large)phrase=gale?L"开启裂甲战斗部，向指挥部集中开火":L"接近指挥部后架设锚索火箭，集中齐射";
            else phrase=L"一旦指挥部进入视野，反甲火力就转向主目标";
        }
        renderer.beginUI();
        auto& pen=match.art;
        auto a=match.app.view.area;
        Rect plate{a.center().x-331,a.bottom()-55,662,49};
        pen.fill(plate,0x07151e,.96f,6);
        pen.fill({plate.x+1,plate.y+10,3,29},0x53d8c4);
        pen.text(phrase,plate,19,0xf0f6f6,true,Align::Center);
        renderer.endUI();
    }
    void frame(){
        auto& g=match.g();
        const float left=(match.film->duration()-g.frame)*timeStep;
        match.speed=(left<16||(!g.arena.large&&g.clock>=51))?2:(left<30?3:4);
        if(g.blitz)match.speed=left<12?2:(match.film->duration()*timeStep<=96?2:match.film->duration()*timeStep<=360?3:4);
        int before=g.frame;
        match.update(1.f/filmFps);
        if(!g.blitz)camera();
        mixer.target(match.film->finished()?Mood::Build:g.tension.mood);
        if(g.frame!=before){
            auto& v=match.app.view;
            for(auto s:g.sounds){
                if(s.id==Cue::Order||s.id==Cue::Select||s.id==Cue::Reject||s.id==Cue::Credit)continue;
                float pan=bound((s.p.x-v.center.x)*v.zoom/v.area.w*1.5f,-1.f,1.f);
                float vol=bound(1.3f-dist(v.center,s.p)*.026f,0.f,1.f);
                if(vol>.08f)mixer.sound(s.id,pan,vol*s.volume);
            }
        }
        std::array<short,Music::rate*2/filmFps> stereo{};
        mixer.render(stereo);
        pcm.write(reinterpret_cast<const char*>(stereo.data()),sizeof(stereo));
        if(!preview||counter%(2*filmFps)==0){
            match.render();
            if(!g.blitz)subtitle();
            if(preview)renderer.capture(std::to_string(counter/filmFps)+".png");
            else{
                auto pixels=renderer.readFrame();
                if(fwrite(pixels.data(),1,pixels.size(),stdout)!=pixels.size())throw std::runtime_error("pipe closed");
            }
            renderer.present(false);
        }
        counter++;
    }
    void run(){
        for(int n=0;n<filmFps*400&&!match.film->finished();n++)frame();
        if(match.invalid||!match.film->finished())throw std::runtime_error("replay not complete");
        for(int i=0;i<filmFps*3;++i)frame();
        std::cerr<<counter<<" frames. ";
        std::ofstream("video-result.json")<<match.film->report();
    }
};
}
int wmain(int argc,wchar_t** argv){
    if(argc<3||(argc==3&&_isatty(_fileno(stdout))))return 2;
    _setmode(_fileno(stdout),_O_BINARY);
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    HWND window=CreateWindowExW(0,L"STATIC",L"Export",WS_POPUP,0,0,forge::filmW,forge::filmH,
                                nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    int rc=0;
    try{auto film=std::make_unique<forge::FilmMaker>(window,argv[1],argv[2],argc>3);film->run();}
    catch(const std::exception& e){std::cerr<<e.what()<<"\n";rc=1;}
    DestroyWindow(window);CoUninitialize();return rc;
}
