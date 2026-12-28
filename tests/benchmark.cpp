#define SDL_MAIN_HANDLED
#include "app.hpp"
#include "driver.hpp"
#include <windows.h>
#include <objbase.h>
#include <iostream>
#include <chrono>
#include <stdexcept>
using namespace forge;
using Seconds=std::chrono::duration<double>;
using Clock=std::chrono::steady_clock;
namespace {
void closeCombat(App& app,bool protocols,int zoom){
    using D=ProtocolId;
    app.difficulty=-1;app.edges=app.mist=false;app.largeMap=true;
    app.player=Faction::Seawall;app.enemy=Faction::Gale;
    app.start();auto& g=app.sim();g.begin();g.entities.clear();
    P zone{-85,5};
    for(int side:{0,1}){
        g.spawn(side,K::Base,g.arena.bases[side]);
        float dir=side?1.f:-1.f; Group army;
        constexpr K mix[]={K::Rocket,K::Rifle,K::Rifle,K::Rocket,K::Tank,K::Siege,K::Scout,K::Gun,K::Barrage,K::Mortar};
        for(int i=0;i<10;i++)for(int j=0;j<10;j++){
            P origin=zone+P{dir*(3.0f+i*2.75f),(j-4.5f)*2.99f};
            auto k=mix[i];
            auto at=g.grid.nearest(origin,12,[&](P p){
                for(auto& e:g.entities)if(close(e.p,p,collider(e.kind)+collider(k)+.21f))return true;
                return false;
            });
            if(at==World::invalid)throw std::runtime_error("unit");
            Id id=g.spawn(side,k,at);auto& unit=*g.find(id);
            unit.yaw=unit.turret=side?pi:0;
            unit.shot=((i*17+j*23)%100)*.021f;army.push_back(id);
        }
        if(g.give(army,{Act::Advance,zone-P{dir*10,0}})!=100)throw std::runtime_error("incomplete assault");
    }
    g.refresh();g.visibility();
    app.view.elevation=.857f;
    app.choose({});app.production=1;app.setView(zone,float(zoom));
    if(protocols){
        for(auto& tree:g.protocols)tree.merit=protocolThresholds.back();
        for(D id:{D::Hull,D::Dome,D::EMP,D::Recovery,D::Swarm,D::Racks,D::Flare,D::Run,D::Pursuit,D::Frenzy})
            if(!g.learnProtocol(int(protocolFaction(id)),id))throw std::runtime_error("learn");
        for(auto [id,p]:std::initializer_list<std::pair<D,P>>{
            {D::Dome,{-8,1}},{D::EMP,{6,1}},{D::Swarm,{-9,-4}},
            {D::Frenzy,{4,7}},{D::Flare,{-5,6}},{D::Run,{-6,1}}})
            if(!g.castProtocol(int(protocolFaction(id)),id,zone+p))throw std::runtime_error("cast");
        g.messages.clear();
    }
    for(int j=0;j<12;j++){app.render();app.display.present(false);}
    app.display.waitForGPU();
    std::vector<double> submit;int effects=0,shots=0;double sim=0,total=0;
    constexpr int frames=360;
    for(int j=0;j<frames;j++){
        auto t=Clock::now();app.update(1.f/60);
        sim+=Seconds(Clock::now()-t).count();
        shots=std::max(shots,int(g.shots.size()));effects=std::max(effects,int(g.effects.size()));
        app.render();app.display.present(false);
        submit.push_back(Seconds(Clock::now()-t).count()*1000);
        if(j==frames-1)app.display.waitForGPU();
        total+=Seconds(Clock::now()-t).count();
        // Save identical moments in both runs. Readback and PNG encoding
        // happen outside the timed interval.
        if(j==116||j==181)
            app.capture("captures/zoom-"+std::to_string(zoom)+(protocols?"-support-":"-normal-")+std::to_string(j)+".png");
    }
    std::sort(submit.begin(),submit.end());
    int deaths=g.sides[0].losses+g.sides[1].losses;
    std::cout<<"Zoom "<<zoom<<(protocols?", six active protocols":", no support")
             <<", 200 troops at 1080p. "<<frames<<" frames including GPU completion: "<<total*1000/frames
             <<" ms/frame, CPU submission median "<<submit[frames/2-1]<<" p95 "<<submit[frames*95/100-1]<<" ms. "
             <<"Sim "<<1000*sim/std::max(g.frame,1)<<" ms/tick, peak effects "<<effects
             <<", missiles "<<shots<<", losses "<<deaths<<"\n";
    if(g.frame!=120||!deaths||shots<10)throw std::runtime_error("combat fixture");
}
void fullArmies(App& app){
    app.mist=false;app.start();app.edges=false;app.fit();
    auto& g=app.sim();
    g.entities.clear();g.difficulty=-1;
    g.spawn(0,K::Base,{-45,0});g.spawn(1,K::Base,{45,0});
    g.refresh();
    constexpr K kindsInSquad[]={K::Rifle,K::Tank,K::Rocket,K::Scout,K::Tank,K::Gun};
    for(int s=0;s<2;s++){
        for(int i=0;i<100;i++){
            K kind=kindsInSquad[i%6];float sign=s?1.f:-1.f;
            P p=g.grid.nearest(P{6.f+float(i%10)*2.7f,-12.f+float(i/10)*2.7f}*sign,14,[&](P pos){
                for(auto& e:g.entities)if(close(e.p,pos,collider(kind)+collider(e.kind)+.17f))return true;
                return false;
            });
            if(p==World::invalid)throw std::runtime_error("stress spawn invalid");
            g.spawn(s,kind,p);
        }
    }
    g.refresh();g.visibility();
    app.choose(g.military(0));
    for(int s=0;s<2;s++)
        if(g.give(g.military(s),{Act::Advance,{s?-18.f:18.f,0}})!=100)throw std::runtime_error("army missing");
    app.capture("captures/20-stress.png");
    app.display.waitForGPU();
    constexpr int frames=300;
    double update=0;
    std::vector<double> ticks;
    auto startedAt=Clock::now();
    for(int i=0;i<frames;i++){
        auto t=Clock::now();
        int frame=g.frame;g.grid.metrics={};app.update(1.f/60);
        double dt=Seconds(Clock::now()-t).count();
        update+=dt;
        if(g.frame!=frame){
            ticks.push_back(dt*1e3);
            auto p=g.grid.metrics;
            if(dt>.006)std::cout<<"tick "<<g.frame<<" CPU "<<dt*1000<<"ms, plans "<<p.plans<<" expanded "<<p.expansions<<" fallback "<<p.fallback<<"\n";
        }
        app.render();app.display.present(false);
    }
    app.display.waitForGPU();
    double total=Seconds(Clock::now()-startedAt).count();
    if(ticks.empty())throw std::runtime_error("simulation did not advance");
    auto first=ticks.front();std::sort(ticks.begin(),ticks.end());
    int losses=g.sides[0].losses+g.sides[1].losses;
    std::cout<<"1920x1080 hidden full map, no vsync. 2 x 100 mobile units plus two HQs.\n"
        <<frames<<" frames including UI and GPU completion: "<<total<<" s, "<<1000*total/frames<<" ms/frame\n"
        <<"Simulated "<<g.frame<<" ticks; updates "<<update*1e3<<" ms total; losses "<<losses<<"\n"
        <<"CPU simulation ticks in ms: first "<<first<<", median "<<ticks[ticks.size()/2]
        <<", p95 "<<ticks[(ticks.size()*95-1)/100]<<", worst "<<ticks.back()<<"\n";
    if(losses==0)throw std::runtime_error("no combat in stress test");
    app.capture("captures/21-stress-combat.png");
}
void combinedArmies(App& app,bool large=false){
    app.largeMap=large;
    app.mist=true;app.start(false,true);app.edges=false;app.fit();
    auto& g=app.sim();g.entities.clear();g.difficulty=-1;
    for(int s:{0,1}){
        float sign=s?-1.f:1.f;
        g.spawn(s,K::Base,g.arena.bases[s]);
        g.spawn(s,K::Plant,g.arena.home(s,P{-46,11}*sign));
        g.spawn(s,K::Plant,g.arena.home(s,P{-46,0}*sign));
        g.spawn(s,K::Plant,g.arena.home(s,P{-48,-5}*sign));
        for(P at:{P{-36,19},P{-26,14},P{-24,3},P{-40,-1},P{-28,-7}})
            g.spawn(s,K::Airfield,g.arena.home(s,at*sign));
    }
    g.refresh();
    const float coast=large?116.f:46.f;
    for(int s=0;s<2;s++){
        float sign=s?1.f:-1.f;
        Group army,ships,air;
        for(int i=0;i<40;i++){
            constexpr K mix[]={K::Tank,K::Rifle,K::Rocket,K::Gun,K::Flak,K::Scout};
            constexpr K advanced[]={K::Tank,K::Siege,K::Marksman,K::Flak,K::Rocket,K::Barrage,K::Mechanic,K::Rifle,K::Gun,K::Bombard};
            auto k=i==0?K::Hero:large?advanced[i%std::size(advanced)]:mix[i%6];
            P p=g.grid.nearest({sign*(8.f+i%8*2.57f),float(i/8)*3-6},12,[&](P q){
                for(auto& e:g.entities)if(!building(e.kind)&&plane(e.kind)==Layer::Ground&&close(q,e.p,collider(k)+collider(e.kind)+.25f))return true;
                return false;
            });
            if(p==World::invalid)throw std::runtime_error("formation spawn error");
            army.push_back(g.spawn(s,k,p));
        }
        for(int i=0;i<30;i++){
            constexpr K hulls[]={K::Cutter,K::Frigate,K::Sub,K::Cruiser,K::Carrier,K::Tender};
            constexpr K flyingMix[]={K::Interceptor,K::Sentinel,K::Mariner,K::Seeker,K::Gunship,K::Bomber};
            K shipType=large?hulls[i%6]:fleet[i%4],planeKind=large?flyingMix[i%6]:squadron[i%4];
            P p=g.water.nearest({sign*(6.f+(i%10)*4.65f),i<15?-coast:coast},24,[&](P q){
                for(auto& e:g.entities)if(ship(e.kind)&&close(q,e.p,collider(shipType)+collider(e.kind)+.29f))return true;
                return false;
            });
            if(p==World::invalid)throw std::runtime_error("ship stress spawn error");
            ships.push_back(g.spawn(s,shipType,p));
            air.push_back(g.spawn(s,planeKind,P{sign*(7.f+(i%6)*4.8f),float(i/6)*10-20}));
        }
        if(g.give(army,{Act::Advance,{-sign*12,0}})!=40||
           g.give(ships,{Act::Advance,{-sign*9,-coast}})!=30||
           g.give(air,{Act::Advance,{-sign*20,0}})!=30)throw std::runtime_error("branch stress group missing");
    }
    g.refresh();g.visibility();
    for(const auto& u:g.entities)if((fixedWing(u.kind)&&!u.hangar)||!g.sides[u.side].online())throw std::runtime_error("benchmark aircraft capacity");
    if(g.sides[0].pop!=100||g.sides[1].pop!=100)throw std::runtime_error("stress pop mismatch");
    app.choose(g.military(0));app.production=3;
    app.capture(large?"captures/62-strait-forces.png":"captures/40-full-map.png");
    app.display.waitForGPU();
    constexpr int frames=600;
    std::vector<double> cpu,frameTimes;
    int effects=0,shots=0;
    g.grid.metrics={};g.water.metrics={};
    auto startAt=Clock::now();
    for(int i=0;i<frames;i++){
        auto t=Clock::now();int tick=g.frame;
        app.update(1.f/60);
        if(tick!=g.frame)cpu.push_back(Seconds(Clock::now()-t).count()*1e3);
        effects=std::max(effects,int(g.effects.size()));
        shots=std::max(shots,int(g.shots.size()));
        app.render();app.display.present(false);
        frameTimes.push_back(Seconds(Clock::now()-t).count()*1e3);
    }
    app.display.waitForGPU();
    double total=Seconds(Clock::now()-startAt).count();
    std::sort(cpu.begin(),cpu.end());std::sort(frameTimes.begin(),frameTimes.end());
    int losses=g.sides[0].losses+g.sides[1].losses;
    if(cpu.empty()||!shots||!losses)throw std::runtime_error("no combat in mixed benchmark");
    std::cout<<(large?"Strait ":"Bay ")<<"Combined 2 x (40 land, 30 ships, 30 aircraft), including heroes and ten powered airfields, with fog, 1920x1080, vsync off.\n"
        <<frames<<" frames and GPU completion: "<<total<<" s, "<<1000*total/frames<<" ms/frame, p95 CPU submission "<<frameTimes[frames*95/100-1]<<"ms\n"
        <<cpu.size()<<" sim ticks ms, median "<<cpu[cpu.size()/2]<<" p95 "<<cpu[(cpu.size()*95-1)/100]<<" worst "<<cpu.back()
        <<". Peak effects "<<effects<<" shots "<<shots<<" losses "<<losses<<"\n";
    std::cout<<"Navigation after "<<g.frame<<" ticks: land "<<g.grid.metrics.plans<<" plans, "<<g.grid.metrics.expansions
        <<" nodes, "<<g.grid.metrics.fallback<<" fallback; water "<<g.water.metrics.plans<<" plans, "
        <<g.water.metrics.expansions<<" nodes, "<<g.water.metrics.fallback<<" fallback\n";
    app.capture(large?"captures/63-strait-fire.png":"captures/41-mixed-fire.png");
    app.largeMap=false;
}
void skirmish(App& app){
    app.mist=true;app.difficulty=1;app.start();
    auto& g=app.sim();TestPilot pilot(1);g.use(1);
    Mood previous=Mood::Build;
    for(int f=0;f<10000&&g.winner<0;f++){
        app.update(.05f);pilot.decide(g,f);
        if(g.tension.mood!=previous||f%200==0){
            previous=g.tension.mood;P avg{};int n=0;
            for(auto& e:g.entities)if(e.alive&&e.side==0&&g.clock-e.lastFire<3){
                ++n;avg+=e.p;
            }
            if(n>0)avg=avg/float(n);
            std::cout<<g.clock<<"s mood "<<int(previous)<<" fighters "<<n<<" position "<<avg.x<<" "<<avg.z<<"\n";
        }
        if(f==1540||f==2130||f==2390||f==2630||f==2870||f==3090||f==4000||f==4200){
            auto group=g.military(0);
            std::erase_if(group,[&](Id id){return f>2000&&g.find(id)->p.x<-4;});
            app.choose(group);
            app.production=true;
            if(f==1540)app.setView({-31,10},23.5f);
            else app.setView({f==2130?16.f:30.f,-8},26.5f);
            app.capture("captures/match-"+std::to_string(f/20)+"s.png");
        }
    }
    std::cout<<"Standard AI match with fog, winner "<<g.winner<<" after "<<g.clock
             <<" s. Mined "<<g.sides[0].earned<<" / "<<g.sides[1].earned<<", losses "<<g.sides[0].losses<<" / "<<g.sides[1].losses<<"\n";
    if(g.winner==-1)throw std::runtime_error("standard match not finished");
    app.capture("captures/match-end.png");
}
}
int main(int argc,char** argv){
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    HWND window=CreateWindowExW(0,L"STATIC",L"Tideforge offscreen",WS_POPUP,0,0,1920,1080,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    int rc=0;
    try{
        std::filesystem::create_directories("captures");
        Renderer display(window,1920,1080);
        auto gpu=display.gpu();
        char description[1024]{};
        WideCharToMultiByte(CP_UTF8,0,gpu.c_str(),-1,description,sizeof(description),nullptr,nullptr);
        std::cout<<description<<'\n';
        App app(display,nullptr,true);
        if(argc==2&&std::string_view(argv[1])=="--protocols"){
            for(int zoom:{20,31})for(bool active:{false,true})closeCombat(app,active,zoom);
        }else if(argc==1){
            fullArmies(app);combinedArmies(app);combinedArmies(app,true);skirmish(app);
        }else throw std::runtime_error("usage: perf_probe [--protocols]");
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";rc=1;}
    DestroyWindow(window);CoUninitialize();return rc;
}
