#define SDL_MAIN_HANDLED
#include "app.hpp"
#include <SDL3/SDL_main.h>
#include <windows.h>
#include <objbase.h>
#include <iostream>
#include <stdexcept>

using namespace forge;
namespace {
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
void tap(App& app,SDL_Keycode key){
    for(bool down:{true,false}){
        SDL_Event event{};event.type=down?SDL_EVENT_KEY_DOWN:SDL_EVENT_KEY_UP;
        event.key.key=key;event.key.down=down;app.event(event);
    }
}
void click(App& app,XY at,int button=SDL_BUTTON_LEFT){
    int w=0,h=0;SDL_GetWindowSize(app.window,&w,&h);
    SDL_Event event{};event.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.button=Uint8(button);event.button.clicks=1;
    event.button.x=at.x*w/app.w();event.button.y=at.y*h/app.h();
    app.event(event);event.type=SDL_EVENT_MOUSE_BUTTON_UP;app.event(event);
}
void control(App& app,Op action,int index=0){
    app.render();
    for(auto& b:app.buttons)if(b.op==action&&b.a==index){click(app,b.rect.center());return;}
    throw std::runtime_error("campaign button missing "+std::to_string(int(action)));
}
void shot(App& app,const char* name){
    if(!SDL_getenv("TIDEFORGE_HUD_CAPTURE"))return;
    std::filesystem::create_directories("captures");
    app.capture(std::string("captures/")+name+".png");
}
void advance(App& app,int ticks){
    for(int i=0;i<ticks&&app.sim().winner<0;i++)app.update(timeStep);
}
void alt(App& app,SDL_Keycode code){
    app.key(SDLK_LALT,true,false);tap(app,code);app.key(SDLK_LALT,false,false);
}
void northBackup(App& app){
    using M=NorthMission;
    auto& g=app.sim();
    auto& m=*app.campaign->north;
    check(m.stage==NorthStage::Power&&g.first(0,K::Carrier),"restore captured port for backup route");
    g.hit(g.first(0,K::Carrier)->id,0,1,Hit::Orbital,500000);
    advance(app,1);alt(app,SDLK_J);
    check(app.current()&&app.current()->kind==K::Airfield&&app.current()->playerOwned()&&
          app.production==3&&g.sides[0].cash==10000,"lost flagship points at airport without charging");
    shot(app,"backup-airport");
    advance(app,400);
    int funds=g.sides[0].cash;
    tap(app,SDLK_K);tap(app,SDLK_W);
    check(g.count(0,K::Gunship,true)==1&&g.sides[0].cash==funds-rule(K::Gunship).cost,
          "press K then W to order a helicopter from the captured airfield");
    for(int i=0;i<360&&!g.first(0,K::Gunship);++i)advance(app,1);
    alt(app,SDLK_J);
    check(app.current()&&app.current()->kind==K::Gunship&&app.current()->order.type==Act::Move,
          "send the helicopter to the coast");
    for(int i=0;i<360&&app.current()&&!close(app.current()->p,M::beach,2);++i)advance(app,1);
    auto* barrel=g.find(m.oil);
    check(barrel&&g.shown(*barrel),"helicopter lights up the oil after the scan ends");
    auto at=app.view.project(barrel->p,.65f);
    app.move(at);app.render();shot(app,"backup-strike");
    check(app.battlefieldAt(at),"drum not covered by HUD");
    click(app,at,SDL_BUTTON_RIGHT);
    check(app.current()&&app.current()->order.type==Act::Attack&&app.current()->order.target==m.oil,
          "right-click the drum from the alternate route");
    for(int i=0;i<240&&!m.blackOut;++i)advance(app,1);
    check(m.blackOut&&m.stage==NorthStage::Pincer&&app.campaign->available==2,
          "keyboard and mouse blackout without carrier or spent airlifts");
}
void northPlay(App& app){
    using M=NorthMission;
    using S=NorthStage;
    auto& g=app.sim();
    auto& m=*app.campaign->north;
    auto until=[&](S stage,int ticks){
        while(ticks-->0&&g.winner<0&&m.stage!=stage)advance(app,1);
        if(m.stage!=stage){
            std::cerr<<"Frame "<<g.frame<<" waiting for "<<int(stage)<<" got "<<int(m.stage)<<'\n';
            shot(app,"north-failed");check(false,"mission progress through mouse and keyboard");
        }
    };
    auto point=[&](P p,int b=SDL_BUTTON_LEFT,float elevation=0){
        app.render();auto xy=app.view.project(p,elevation);
        check(app.battlefieldAt(xy),"tutorial marker covered by the interface");
        click(app,xy,b);
    };
    auto carrier=[&](P p){
        tap(app,SDLK_3);tap(app,SDLK_F);
        check(app.mode==Mode::Salvo,"3 + F for carrier drones");
        point(p);
        check(app.current()->order.type==Act::Salvo&&app.current()->cooldown>0,"carrier fired under manual control");
    };
    alt(app,SDLK_J);
    check(app.northTrack,"escort hotkey");
    until(S::Beach,2200);
    const int inlet=g.frame;
    check(app.campaign->checkpointFrame==inlet,"saved checkpoint on reaching the bay");
    control(app,Op::NorthOrder);
    check(app.selected.size()==2&&app.current()->order.type==Act::Unload,"send both landers to the beach");
    for(int i=0;i<260&&!close(g.first(0,K::Carrier)->p,M::assembly,39.f);++i)advance(app,1);
    app.move({-1,-1});shot(app,"landing");
    carrier(M::assembly);
    until(S::TakePort,240);
    advance(app,m.landingAt+150-g.frame);
    tap(app,SDLK_7);check(app.selected.size()==12,"assault squad on shore");
    tap(app,SDLK_A);point({7,-132});
    check(app.mode==Mode::Normal,"attack-move into the port");
    advance(app,inlet+210-g.frame);
    tap(app,SDLK_3);point({8,-104},SDL_BUTTON_RIGHT);
    advance(app,m.landingAt+299-g.frame);
    alt(app,SDLK_G);tap(app,SDLK_6);
    check(app.selected.size()==4&&g.shown(*g.find(m.portHQ)),"engineers see the objective");
    point(M::port,SDL_BUTTON_RIGHT,2.7f);
    check(std::any_of(app.selected.begin(),app.selected.end(),[&](Id id){return g.find(id)->order.type==Act::Engineer;}),
        "right click to capture a command post");
    advance(app,116);shot(app,"taking-port");
    until(S::Power,420);shot(app,"liberated");
    check(app.campaign->checkpointFrame==m.portTakenAt,"checkpoint at port recovery");
    auto portSave=std::make_unique<App::CampaignSnapshot>(*app.campaignSave);
    check(g.sides[0].cash==10000&&g.minerAt(16)&&g.minerAt(17),"two port mines resume under player control");
    tap(app,SDLK_F10);shot(app,"chapter-tech");
    check(app.overlay==Overlay::Tech,"chapter tech permissions");
    tap(app,SDLK_ESCAPE);
    tap(app,SDLK_J);shot(app,"restricted-shipyard");
    app.purchase(K::Carrier);app.purchase(K::Orbital);
    check(!g.count(0,K::Orbital,true)&&g.count(0,K::Carrier,true)==1&&g.sides[0].cash==10000,"cannot purchase locked equipment");
    alt(app,SDLK_J);
    advance(app,160);
    for(int i=0;i<620&&app.current()->cooldown>0;++i)advance(app,1);
    check(m.stage==S::Power&&app.campaign->burned(g)==0,"carrier awaits player's trigger before blackout");
    shot(app,"strike-oil");carrier(M::fuel);
    until(S::Pincer,360);shot(app,"blackout");
    int attackTick=g.frame;
    for(int n=1;n<=2;++n){
        alt(app,SDLK_J);alt(app,SDLK_V);
        check(app.mode==Mode::Airdrop,"air reinforcement hotkey");
        point(M::power);
        check(app.campaign->available==2-n&&app.mode==Mode::Normal,"airdrop approved");
        advance(app,120);if(n==1)shot(app,"relief");
        advance(app,100);
        tap(app,SDLK_8);
        check(!app.selected.empty()&&app.campaign->landed[0]==6*n,"select airborne units");
        alt(app,SDLK_G);tap(app,SDLK_A);point(g.arena.bases[1]);
        check(app.mode==Mode::Normal,"attack the command post from the north");
        if(n==1)advance(app,attackTick+300-g.frame);
    }
    advance(app,300);shot(app,"pincer");
    until(S::Victory,3900);
    check(g.winner==0&&app.overlay==Overlay::End,"complete the campaign by keyboard and mouse");
    shot(app,"north-win");
    app.campaignSave=std::move(portSave);
    app.retryCampaign();
    northBackup(app);
}
void northEntry(App& app){
    using M=NorthMission;
    tap(app,SDLK_1);
    control(app,Op::NorthLevel,2);
    tap(app,SDLK_RETURN);
    check(app.cinematic()&&app.campaign->north->occupation.level==2&&!app.duel&&app.sim().arena.north,
          "launch the new first mission outside the training environment");
    for(auto [frame,name]:std::initializer_list<std::pair<int,const char*>>{{15,"white-harbor"},{71,"raid"},{95,"parachutes"},
        {164,"engineer"},{220,"captured"},{304,"rig"},{436,"arsenal"},{465,"fuel"},{510,"front"},{620,"flotilla"}}){
        advance(app,frame-app.sim().frame);shot(app,name);
    }
    advance(app,M::handover-app.sim().frame);
    check(!app.cinematic()&&app.selected.size()==9&&app.campaign->checkpointFrame==M::handover,"hand over the nine-unit flotilla");
    shot(app,"handover");
    auto& g=app.sim();
    auto& m=*app.campaign->north;
    auto saved=app.selected;
    check(g.shown(*g.find(m.southHQ))&&!g.shown(*g.find(m.portHQ)),"ally sight and loss of northern observation");
    control(app,Op::NorthPoint,3);
    shot(app,"south");
    click(app,app.view.project(g.arena.bases[0],1));
    check(app.selected==saved,"allied HQ is inspection-only");
    tap(app,SDLK_F2);
    for(auto id:app.selected)check(g.find(id)->playerOwned(),"all-army hotkey must exclude the ally");
    tap(app,SDLK_L);shot(app,"radar");
    auto radar=app.miniMap();
    check(radar.h>radar.w&&close(app.miniWorld(app.miniPoint(M::port)),M::port,.1f),"portrait radar transform");
    tap(app,SDLK_L);
    tap(app,SDLK_1);check(app.selected.size()==9,"fleet squad");
    tap(app,SDLK_2);check(app.selected.size()==2&&app.current()->kind==K::Lander,"landing craft squad");
    tap(app,SDLK_3);check(app.selected.size()==1&&app.current()->kind==K::Carrier,"carrier squad");
    app.startCampaign(Chapter::North);advance(app,35);tap(app,SDLK_SPACE);
    check(app.sim().frame==M::handover&&app.selected.size()==9&&!app.cinematic(),"skip converges at fleet command");
    control(app,Op::NorthOrder);
    check(app.northTrack&&app.current()->order.type==Act::Advance,"attack-move escort shortcut");
    advance(app,315);shot(app,"channel");
    tap(app,SDLK_SPACE);tap(app,SDLK_F2);
    check(app.sim().frame==M::handover&&!app.northTrack&&app.current(),"restore fleet launch");
    northPlay(app);
    app.campaignHub();
}
void run(App& app){
    app.autoRecord=true;app.focused=true;app.move({2,2});
    shot(app,"main");
    tap(app,SDLK_C);
    check(app.page==Page::Menu&&app.front==FrontPanel::Campaign,"C should open a campaign briefing");
    shot(app,"briefing");
    tap(app,SDLK_F3);
    check(app.page==Page::Models&&app.missionModel==0,"campaign-only field guide");
    for(int i=0;i<5;i++){
        check(app.missionModel==i,"browse campaign models");
        shot(app,("model-"+std::to_string(i)).c_str());
        tap(app,SDLK_RIGHT);
    }
    tap(app,SDLK_ESCAPE);check(app.front==FrontPanel::Campaign&&app.missionModel==-1,"close field guide");
    northEntry(app);
    tap(app,SDLK_2);check(app.chapterIndex==1,"chapter key");
    shot(app,"briefing-2");
    control(app,Op::ChapterPick,int(Chapter::Hold));tap(app,SDLK_RETURN);
    check(app.page==Page::Match&&!app.duel&&!app.lesson&&!app.online&&app.campaign&&app.campaign->defend(),
          "mission must run outside the arena and the tutorial");
    check(app.campaignSave&&app.sim().started,"mission must start with a checkpoint");
    check(app.launchDuel()&&!app.duel,"mission cannot record to the bot journal");
    shot(app,"arrival");
    control(app,Op::MissionFold);check(app.campaign->folded,"close task panel");
    control(app,Op::MissionFold);check(!app.campaign->folded,"open task panel");
    auto house=[&](int i){return app.view.project(app.sim().houses[i].p,1);};
    auto moveIn=[&](int i){app.render();click(app,house(i),SDL_BUTTON_RIGHT);};
    moveIn(1);
    check(app.sim().find(app.campaign->guard[0])->order.type==Act::Garrison,"right click warehouse");
    advance(app,150);
    check(app.sim().houses[1].occupied==3&&app.campaign->occupied,"AA team must garrison");
    click(app,house(1));check(app.current()&&app.current()->feature==Special::Warehouse,"select garrison");
    shot(app,"warehouse");
    tap(app,SDLK_F3);
    check(app.missionModel==3&&app.pose,"preview an occupied warehouse");
    shot(app,"garrison-preview");advance(app,15);
    check(app.sim().frame==150,"field guide should pause the campaign");
    tap(app,SDLK_ESCAPE);
    tap(app,SDLK_F);check(app.sim().houses[1].occupied==0,"evacuate with F");
    tap(app,SDLK_SPACE);check(app.overlay==Overlay::Pause,"pause");
    shot(app,"pause");
    tap(app,SDLK_F2);
    check(app.sim().frame==0&&!app.popup()&&!app.campaign->occupied&&app.selected==app.campaign->guard,"retry mission checkpoint");
    advance(app,Campaign::holdTime+20);
    check(app.sim().winner==1&&app.overlay==Overlay::End,"an undefended base should fall");
    shot(app,"lost");
    tap(app,SDLK_RETURN);
    check(app.sim().frame>0&&app.sim().frame==app.campaign->checkpointFrame&&app.sim().winner<0,"retry latest checkpoint");
    tap(app,SDLK_SPACE);control(app,Op::Restart);tap(app,SDLK_RETURN);
    check(!app.sim().frame&&app.campaign->wave==0,"restart from beginning");
    moveIn(1);advance(app,144);tap(app,SDLK_F2);moveIn(2);
    advance(app,89);check(app.sim().houses[2].occupied==6,"second garrison via F2 and right click");
    advance(app,86);check(app.campaign->wave==1,"first assault");
    shot(app,"first-wave");
    advance(app,Campaign::holdTime);
    check(app.sim().winner==0&&app.overlay==Overlay::End,"survive the three waves by garrisoning both zones");
    shot(app,"hold-win");
    tap(app,SDLK_RETURN);
    check(app.campaign&&!app.campaign->defend()&&app.campaign->available==3&&!app.duel,"continue to second mission");
    control(app,Op::CallFlight);check(app.mode==Mode::Airdrop,"mission HUD flight button");
    click(app,app.miniPoint({-60,43}));check(app.campaign->available==3&&app.mode==Mode::Airdrop,"ocean cannot consume an aircraft");
    click(app,app.view.project({0,4}),SDL_BUTTON_RIGHT);check(app.mode==Mode::Normal,"abort flight targeting");
    alt(app,SDLK_V);check(app.mode==Mode::Airdrop,"flight shortcut");
    app.move(app.view.project({35,-5}));shot(app,"air-defense");
    click(app,app.miniPoint({35,-5}));check(app.campaign->available==2&&app.mode==Mode::Normal,"minimap designation");
    advance(app,157);check(app.campaign->lost[0]==6&&!app.campaign->landed[0],"landing deep in enemy AA fire must be costly");
    shot(app,"intercept");
    tap(app,SDLK_SPACE);tap(app,SDLK_F2);
    check(app.sim().frame==0&&app.campaign->available==3&&app.campaign->flights.empty(),"restore reserved flight");
    app.render();app.move(house(3));shot(app,"oil");
    moveIn(3);
    check(app.current()->order.type==Act::Attack,"right click fuel must attack it");
    advance(app,99);check(app.campaign->brokenLine&&app.campaign->burned(app.sim())>=3,"fuel chain should clear the first tower");
    shot(app,"blast");
    alt(app,SDLK_V);click(app,app.view.project({34,2}));
    check(app.campaign->available==2&&app.campaign->flights.size()==1,"world designation");
    tap(app,SDLK_A);click(app,app.view.project({34,-6}));
    check(app.current()&&app.current()->order.type==Act::Advance,"attack-move along the quay, without ignoring defenders");
    advance(app,127);
    check(!app.campaign->flights.empty(),"approaching transport");
    shot(app,"inbound");
    for(int i=0;i<75&&app.campaign->chutes.size()<5;i++)advance(app,1);
    check(app.campaign->chutes.size()==5,"passengers jumping");
    app.setView({32,1},26);
    shot(app,"jump");
    advance(app,19);shot(app,"chutes");
    advance(app,26);tap(app,SDLK_V);
    check(app.campaign->landed[0]==6&&app.current()&&!app.current()->side,"select landed soldiers");
    for(auto id:app.selected)check(std::find(app.campaign->reinforcements.begin(),app.campaign->reinforcements.end(),id)!=app.campaign->reinforcements.end(),"V selected other unit");
    click(app,app.view.project(start[1]),SDL_BUTTON_RIGHT);
    advance(app,2400);
    if(app.sim().winner!=0){
        shot(app,"failure");
        std::cerr<<"Finish failure, time="<<app.sim().frame<<" HQ="<<app.sim().entities[app.campaign->target-1].hp
                 <<" troops="<<app.sim().military(0).size()<<" remaining="<<app.sim().military(1).size()<<'\n';
    }
    check(app.sim().winner==0&&app.overlay==Overlay::End,"capture east bank with the assault team and paratroopers");
    shot(app,"complete");
    tap(app,SDLK_RETURN);check(app.front==FrontPanel::Campaign&&!app.campaign&&!app.campaignSave,"back to chapter selection");
    tap(app,SDLK_ESCAPE);check(app.front==FrontPanel::Root,"back to root");
    control(app,Op::MissionHub);control(app,Op::LaunchMission);
    tap(app,SDLK_ESCAPE);control(app,Op::Menu);tap(app,SDLK_RETURN);
    check(app.page==Page::Menu&&!app.campaign&&!app.campaignSave&&app.autoRecord,"campaign leaked into menu");
    tap(app,SDLK_F3);
    check(app.page==Page::Models&&app.missionModel==-1,"campaign gallery must stay off the normal menu");
    tap(app,SDLK_ESCAPE);
    tap(app,SDLK_T);check(app.lesson&&!app.campaign&&!app.duel,"tutorial remains separate");
    app.autoRecord=false;app.start();
    check(!app.lesson&&!app.campaign&&!app.campaignSave,"skirmish isolation");
    for(auto& h:app.sim().houses)check(h.feature==Special::None,"campaign site in skirmish");
}
}
int main(int argc,char** argv){
    SDL_SetMainReady();CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS))return 1;
    bool compact=argc>1&&std::string_view(argv[1])=="--compact";
    bool wide=argc>1&&std::string_view(argv[1])=="--wide";
    auto* window=SDL_CreateWindow("Campaign",compact?1024:wide?1920:1440,compact?640:wide?810:900,SDL_WINDOW_HIDDEN);
    if(!window)return 2;
    int result=0;
    try{
        int w=0,h=0;SDL_GetWindowSizeInPixels(window,&w,&h);
        Renderer display(SDL_GetPointerProperty(SDL_GetWindowProperties(window),SDL_PROP_WINDOW_WIN32_HWND_POINTER,nullptr),w,h);
        App app(display,window,true);
        app.edges=false;
        run(app);
        std::cout<<"Campaign checks passed.\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';result=1;}
    SDL_DestroyWindow(window);SDL_Quit();CoUninitialize();
    return result;
}
