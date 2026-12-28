#define SDL_MAIN_HANDLED
#include "app.hpp"
#include "../tests/advantage_fixture.hpp"
#include <SDL3/SDL_main.h>
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <fstream>
#include <stdexcept>
#include <chrono>
#include <format>
#include <cstring>
namespace forge {
using namespace std::chrono;
void App::demo(const std::filesystem::path& base,bool coastOnly,bool doctrineOnly,bool protocolOnly){
    std::filesystem::create_directories(base);
    auto save=[&](const char* s){capture(base/(std::string(s)+".png"));};
    auto advance=[&](float seconds){
        for(int n=0;n<int(seconds*20);n++)update(.05f);
    };
    auto run=[&](Op op,int a=0){apply({{},op,a},false);};
    auto expect=[](bool cond,const char* what){if(!cond)throw std::runtime_error(what);};
    auto touch=[&](XY p,int b=SDL_BUTTON_LEFT){move(p);click(b,false);release(b);};
    auto press=[&](SDL_Keycode k){key(k,true,false);key(k,false,false);};
    auto buy=[&](K k){
        if(tower(k)||superweapon(k)||k==K::Wall){
            if(production!=4){key(SDLK_LSHIFT,true,false);press(SDLK_B);key(SDLK_LSHIFT,false,false);}
        }else if(building(k)&&production!=0)press(SDLK_B);
        render();
        auto it=std::find_if(buttons.begin(),buttons.end(),[&](auto& b){return b.op==Op::Buy&&b.a==ix(k);});
        if(it==buttons.end())throw std::runtime_error("shop button missing "+std::to_string(ix(k)));
        touch(it->rect.center());move({-1,-1});
    };
    auto tap=[&](Op op,int arg){
        render();
        auto it=std::find_if(buttons.begin(),buttons.end(),[&](const auto& b){return b.op==op&&b.a==arg;});
        if(it==buttons.end())throw std::runtime_error("missing action "+std::to_string(int(op))+" item "+std::to_string(arg));
        touch(it->rect.center());move({-1,-1});
    };
    if(protocolOnly){
#include "../tests/protocol_ui.inl"
        return;
    }
    if(doctrineOnly){
#include "../tests/doctrine_ui.inl"
        return;
    }
    if(coastOnly){
#include "../tests/coast_ui.inl"
        return;
    }
    save("01-menu");
    run(Op::Archive);save("02-tank");
    run(Op::ShowModel,ix(K::Rocket));run(Op::Pose);save("03-soldier");
    run(Op::Back);run(Op::Guide);save("04-help");run(Op::Back);
    run(Op::Begin);
    auto& g=sim();save("05-begin");
    press(SDLK_F);advance(3.5f);expect(g.find(1)->kind==K::Base,"MCV failed to unfold");
    buy(K::Refinery);advance(9.3f);buy(K::Refinery);
    expect(mode==Mode::Site,"prebuild placement not active");
    move(view.project(g.arena.mines[0].pad));save("06-site");touch(mouse);advance(1.35f);
    expect(g.count(0,K::Hauler)==1,"refinery did not supply collector");
    auto siteNear=[&](K k,P aimPoint){
        for(int r=0;r<24;r++)for(int z=-r;z<=r;z++)for(int x=-r;x<=r;x++){
            auto p=aimPoint+P{float(x),float(z)};
            if(sim().site(0,k,p).empty())return p;
        }
        throw std::runtime_error("no building site in opening");
    };
    auto construct=[&](K k,P p){
        for(int i=0;i<120&&g.sides[0].cash<rule(k).cost;++i)advance(1);
        expect(g.sides[0].cash>=rule(k).cost,"insufficient income for opening");
        production=false;buy(k);advance(rule(k).seconds+.3f);buy(k);
        expect(mode==Mode::Site,"no building after prebuild");
        // Leave a corridor between facilities, even if a returning collector
        // happens to be inside the original test footprint at this tick.
        P site=siteNear(k,p);
        if(!battlefieldAt(view.project(site)))setView(site,view.zoom);
        touch(view.project(site));advance(1.45f);
        if(!g.count(0,k))throw std::runtime_error("Site rejected for structure "+std::to_string(ix(k)));
    };
    construct(K::Plant,{-48,11});construct(K::Barracks,{-30,20});construct(K::Factory,{-42,21});
    for(int i=0;i<80&&g.sides[0].cash<rule(K::Rocket).cost+rule(K::Rifle).cost+rule(K::Tank).cost;++i)advance(1);
    press(SDLK_I);buy(K::Rocket);buy(K::Rifle);press(SDLK_U);buy(K::Tank);
    advance(3.25f);move({-1,-1});save("07-base");
    press(SDLK_T);render();move(view.project({-32,6}));click(SDL_BUTTON_LEFT,false);
    move(view.project({-23,16}));save("08-box");release(SDL_BUTTON_LEFT);
    expect(selected.size()>=8,"group box failed");
    key(SDLK_LCTRL,true,false);press(SDLK_1);key(SDLK_LCTRL,false,false);
    touch(view.project({-14,-2}),SDL_BUTTON_RIGHT);key(SDLK_LSHIFT,true,false);
    touch(view.project({-5,9}),SDL_BUTTON_RIGHT);touch(view.project({12,5}),SDL_BUTTON_RIGHT);
    key(SDLK_LSHIFT,false,false);advance(.31f);save("09-orders");
    expect(current()&&current()->orders.size()==2,"queued movement failed");
    press(SDLK_X);press(SDLK_H);press(SDLK_1);advance(9);
    press(SDLK_F2);press(SDLK_A);touch(view.project({-9,4}));
    advance(4.f);press(SDLK_T);save("10-map");
    press(SDLK_SPACE);save("11-pause");run(Op::Settings);save("12-settings");run(Op::Back);run(Op::Resume);
    // A separate combat fixture uses the same simulation, player abilities and render path.
    mist=false;start();press(SDLK_F);advance(4);
    auto& b=sim();b.difficulty=-1;
    for(auto& e:b.entities)if(e.side&&e.kind==K::Base)e.p={33,-9};
    auto add=[&](int side,K k,float x,float z){return b.spawn(side,k,{x,z});};
    for(int j=0;j<4;j++){
        add(1,K::Rifle,-16.f+float(j)*1.39f,2.f+j%2*1.6f);
        add(0,K::Rifle,-22.f,2.f+j*1.4f);
    }
    Id gun=add(0,K::Gun,-34,2);add(0,K::Tank,-25,1);
    add(1,K::Scout,-13,4);add(1,K::Tank,-13,.5f);add(1,K::Tank,-9,7);
    add(0,K::Turret,-32,-4);add(0,K::Factory,-39,0);add(0,K::Plant,-45,12);
    add(1,K::Turret,-10,-4);add(1,K::Barracks,-3,-9);
    b.refresh();choose({gun});ability();setView({-20,4},25.f);
    render();touch(view.project({-15,2}));
    auto troops=b.military(0);std::erase(troops,gun);
    b.give(troops,{Act::Advance,{-10,4}});
    choose(troops);advance(1.95f);move({-1,-1});save("13-battle");
    advance(2.65f);save("14-contact");press(SDLK_T);save("15-coast");
    b.hit(b.first(1,K::Base)->id,1,0,Hit::Cannon,99999);advance(.1f);
    expect(b.winner<0&&b.holdingCount(1)>0,"remaining buildings must survive HQ destruction");
    for(auto& e:b.entities)if(e.alive&&e.side==1&&keepsInPlay(e.kind))b.hit(e.id,1,0,Hit::Cannon,99999);
    advance(.1f);expect(b.winner==0,"victory conditions failed");save("16-end");
    run(Op::Confirm,1);press(SDLK_F4);
    expect(sim().drill&&current()->kind==K::Tank,"drill failed to open");
    move({-1,-1});save("17-drill");
    touch(view.project({-44,-3}));expect(current()&&current()->kind==K::Hauler,"cannot pick drill hauler");
    save("66-truck");touch(view.project({-25,-3}),SDL_BUTTON_RIGHT);
    advance(2.5f);save("67-truck-route");advance(4);
    expect(sim().sides[0].crushed==1&&sim().first(1,K::Hauler)&&!sim().first(1,K::Medic),"truck did not detour around armour");
    press(SDLK_F4);move({-1,-1});render();
    touch(view.project({-25,5}),SDL_BUTTON_RIGHT);advance(2.35f);save("18-route");
    advance(4);expect(sim().sides[0].crushed==1&&sim().first(1,K::Scout),"passive crush or detour failed");
    press(SDLK_F4);press(SDLK_F);render();touch(view.project({-25,5}),SDL_BUTTON_RIGHT);
    advance(2.1f);save("19-dash");advance(1.3f);
    expect(sim().sides[0].crushed==2&&!sim().first(1,K::Scout),"dash crush failed");
    touch(view.project({-44,14}));expect(current()&&current()->kind==K::MCV,"drill select MCV");
    press(SDLK_G);touch(view.project({-37,14}));advance(3);
    expect(sim().sides[0].crushed==3&&!sim().first(1,K::Tank),"targeted crush failed");
    press(SDLK_G);touch(view.project({-30,14}));advance(4);
    expect(sim().first(1,K::MCV)&&sim().winner<0,"MCV crushed own class");
    run(Op::Menu);run(Op::Confirm);mist=true;
    press(SDLK_F5);advance(.5f);move({-1,-1});
    expect(sim().joint&&production==2&&selected.size()==5,"joint quick start failed");
    save("21-front");
    auto selectKind=[&](K k){
        auto* e=sim().first(0,k);expect(e!=nullptr,"missing combined unit");
        render();touch(view.project(e->p,e->altitude+e->spec().height*.41f));
        expect(current()&&current()->kind==k,"projected unit selection failed");
        move({-1,-1});
    };
    press(SDLK_F7);expect(selected.size()==5&&production==2,"naval group selection failed");
    selectKind(K::Frigate);press(SDLK_F);advance(.35f);
    expect(current()->skill>0,"sonar activation failed");save("22-fleet");
    press(SDLK_F8);expect(selected.size()==5&&production==3,"air group selection failed");
    selectKind(K::Gunship);press(SDLK_F);advance(.35f);
    expect(current()->skill>0,"flare activation failed");save("23-aviation");
    selectKind(K::Bomber);press(SDLK_F);
    expect(mode==Mode::Salvo,"bomber target cursor failed");
    touch(view.project({-36,32}));advance(.35f);
    expect(current()->cooldown>0,"bomber ground target failed");
    auto* testPlane=sim().first(0,K::Interceptor);
    testPlane->p=testPlane->previous=sim().first(0,K::Airfield)->p;
    selectKind(K::Interceptor);
    press(SDLK_F6);expect(selected.size()==5&&production==1,"land group selection failed");
    press(SDLK_F2);expect(selected.size()==15,"joint group selection failed");
    press(SDLK_J);buy(K::Cutter);press(SDLK_K);buy(K::Interceptor);
    press(SDLK_U);buy(K::Flak);press(SDLK_B);buy(K::Sam);
    advance(5);save("24-arms");
    expect(sim().count(0,K::Cutter,true)==2&&sim().count(0,K::Interceptor,true)==2&&
           sim().count(0,K::Flak,true)==2&&sim().count(0,K::Sam,true)==2,"branch orders failed");
    advance(5);
    expect(sim().count(0,K::Cutter)==2&&sim().count(0,K::Interceptor)==2&&sim().count(0,K::Flak)==2,
        "army/naval/air production exits failed");
    press(SDLK_F3);run(Op::ShowArm,2);run(Op::ShowModel,ix(K::Cruiser));save("25-cruiser");
    run(Op::ShowArm,3);run(Op::ShowModel,ix(K::Gunship));save("26-gunship");
    run(Op::ShowArm,0);run(Op::ShowModel,ix(K::Shipyard));save("27-port");
    run(Op::ShowModel,ix(K::Airfield));save("28-airfield");
    run(Op::Back);
    run(Op::Restart);run(Op::Confirm);
    expect(sim().joint&&sim().count(0,K::Bomber)==1&&sim().frame==0,"restart lost joint mode");
    // Build a port from a normal MCV opening using production tabs and the placement pointer.
    start();sim().difficulty=-1;
    press(SDLK_F);advance(3.4f);press(SDLK_B);
    buy(K::Refinery);advance(9.4f);buy(K::Refinery);touch(view.project(sim().arena.mines[0].pad));advance(1.35f);
    press(SDLK_B);buy(K::Shipyard);advance(10.4f);buy(K::Shipyard);
    expect(mode==Mode::Site&&suggestedDock!=World::invalid,"no valid berth suggestion");
    move(view.project(suggestedDock));save("29-berth");touch(mouse);advance(1.3f);
    expect(sim().count(0,K::Shipyard)==1&&production==2,"port placement failed");
    press(SDLK_H);press(SDLK_B);buy(K::Plant);advance(5.3f);buy(K::Plant);
    touch(view.project({-46,11}));advance(1.3f);
    for(int i=0;i<65&&sim().sides[0].cash<rule(K::Airfield).cost;++i)advance(1);
    press(SDLK_B);buy(K::Airfield);advance(11.4f);buy(K::Airfield);
    auto runway=siteNear(K::Airfield,{-36,22});setView(runway,20);render();touch(view.project(runway));advance(1.3f);
    expect(sim().count(0,K::Airfield)==1&&production==3,"airfield placement failed");
    // A short naval encounter uses the same units, abilities, terrain and projectiles as matches.
    mist=false;start(false,true);sim().difficulty=-1;
    auto stage=[&](int s,K k,P p){
        auto* e=sim().first(s,k);e->p=e->previous=p;return e->id;
    };
    Id frigate=stage(0,K::Frigate,{-9,-48});stage(0,K::Cutter,{-8,-43});
    Id cruiser=stage(0,K::Cruiser,{-15,-44});stage(0,K::Sub,{-6,-51});
    stage(0,K::Interceptor,{-4,-39});stage(0,K::Gunship,{-13,-51});
    stage(1,K::Cruiser,{9,-49});stage(1,K::Cutter,{6,-41});
    stage(1,K::Sub,{3,-51});stage(1,K::Frigate,{8,-45});
    stage(1,K::Gunship,{5,-42});stage(1,K::Seeker,{11,-39});
    sim().refresh();sim().visibility();setView({-2,-45},std::min(34.f,view.area.w/39.f));
    choose({cruiser});press(SDLK_F);render();touch(view.project({9,-49}));
    choose({frigate});press(SDLK_F);advance(.55f);move({-1,-1});save("30-crossfire");
    expect(sim().find(cruiser)->cooldown>0,"cruiser ground target failed");
    auto* sonarTarget=sim().first(1,K::Sub);
    expect(sonarTarget&&sim().eligible(*sim().find(frigate),*sonarTarget),"sonar contact unavailable");
    move(view.project(sonarTarget->p,sonarTarget->altitude+sonarTarget->spec().height*.41f));
    expect(hitAt(mouse)==sonarTarget->id,"detected submarine hover failed");
    save("40-weapon-preview");move({-1,-1});
    advance(1);save("31-impact");
    press(SDLK_T);save("32-theater");
    for(auto type:{K::Lander,K::Lift}){
        // Exercise embarkation through actual screen-space clicks, including an airborne target.
        start(false,true);sim().difficulty=-1;
        press(SDLK_F6);press(SDLK_T);render();
        auto* vehicle=sim().first(0,type);
        touch(view.project(vehicle->p,vehicle->altitude+vehicle->spec().height*.41f),SDL_BUTTON_RIGHT);
        expect(current()==vehicle&&sim().reservedSeats(*vehicle)>0,"right-click transport failed");
        press(type==K::Lander?SDLK_J:SDLK_K);
        move({-1,-1});advance(9.5f);
        expect(vehicle->occupied==(type==K::Lander?8:3)&&!sim().reservedSeats(*vehicle),"wrong embarked group");
        setView(vehicle->p,33);
        save(type==K::Lander?"33-boarding":"34-lift");
        press(SDLK_F);expect(mode==Mode::Landing,"landing cursor not active");
        P drop=type==K::Lander?P{-23,-29}:P{-6,-13};
        setView(drop,28.f);move(view.project(drop));
        if(type==K::Lander)save("35-beach");
        touch(mouse);move({-1,-1});
        expect(vehicle->order.type==Act::Unload,"landing order failed");
        for(int i=0;i<500&&vehicle->occupied;i++)advance(.05f);
        expect(vehicle->occupied==0&&vehicle->passengers.empty(),"transport stalled");
        advance(.3f);
        save(type==K::Lander?"36-landing":"37-deployment");
        press(SDLK_V);
        expect(selected.size()==(type==K::Lander?4:3)&&current()&&plane(current()->kind)==Layer::Ground,
               "cannot recall last deployed squad");
    }
    press(SDLK_F3);run(Op::ShowModel,ix(K::Lift));run(Op::Pose);save("38-lift-model");
    run(Op::ShowModel,ix(K::Lander));run(Op::Pose);save("39-lander-model");run(Op::Back);
    // Full-size map: go through the same menu and tech tree as a player.
    run(Op::Menu);run(Op::Confirm);mist=true;
    tap(Op::Setup,0);tap(Op::SwitchMap,1);expect(largeMap,"map choice ignored");save("41-menu");
    press(SDLK_F10);expect(overlay==Overlay::Tech,"no technology overlay");save("42-tech");
    tap(Op::Inspect,ix(K::Siege));expect(model==K::Siege&&page==Page::Models,"technology entry click failed");
    save("43-siege");press(SDLK_ESCAPE);expect(overlay==Overlay::Tech,"lost tech page");
    press(SDLK_F10);press(SDLK_RETURN);
    expect(sim().arena.large&&sim().arena.mines.size()==15&&sim().relays.size()==7,"incorrect large map");
    sim().difficulty=-1;
    press(SDLK_F);advance(3.6f);press(SDLK_B);
    auto& big=sim();
    auto buildNear=[&](K k,P aimPoint){
        for(int n=0;n<165&&!big.count(0,k,true)&&big.sides[0].cash<rule(k).cost;++n)advance(1);
        if(!big.count(0,k,true)){press(SDLK_B);buy(k);}
        expect(big.count(0,k,true)>0,"legitimate production blocked");
        advance(rule(k).seconds+.5f);press(SDLK_B);buy(k);
        expect(mode==Mode::Site,"new structure cannot be placed");
        auto pos=k==K::Refinery?big.arena.mines[0].pad:siteNear(k,big.arena.home(0,aimPoint));setView(pos,22);render();touch(view.project(pos));advance(1.25f);
        expect(big.built(0,k),"missing completed tech building");move({-1,-1});
    };
    int initialCash=big.sides[0].cash;
    buy(K::Orbital);buy(K::Lab);
    expect(big.sides[0].cash==initialCash&&!big.count(0,K::Orbital,true)&&!big.count(0,K::Lab,true),"locked building spent cash");
    press(SDLK_F10);tap(Op::Research,ix(K::Refinery));
    buildNear(K::Refinery,{-40,-12});buildNear(K::Plant,{-46,11});buildNear(K::Factory,{-38,19});
    press(SDLK_U);buy(K::Siege);
    expect(!big.count(0,K::Siege,true),"tier 1 heavy tank");
    save("44-locked");
    press(SDLK_F10);tap(Op::Research,ix(K::Academy));buildNear(K::Academy,{-28,3});
    press(SDLK_U);buy(K::Siege);expect(big.technology(0)==2&&!big.count(0,K::Siege,true),"tier 2 heavy tank");save("45-research");
    press(SDLK_F10);save("46-next-tech");tap(Op::Research,ix(K::Lab));buildNear(K::Lab,{-25,19});
    for(int i=0;i<230&&big.sides[0].cash<rule(K::Siege).cost;i++)advance(1);
    press(SDLK_U);buy(K::Siege);advance(2.45f);save("47-production");
    expect(big.technology(0)==3&&big.count(0,K::Siege,true)==1,"tier 3 order denied");
    advance(20);expect(big.count(0,K::Siege)==1,"no heavy tank at factory exit");
    press(SDLK_T);save("48-strait");press(SDLK_H);
    for(int i=0;i<170&&big.sides[0].cash<rule(K::Barrage).cost;i++)advance(1);
    press(SDLK_U);int budget=big.sides[0].cash;buy(K::Barrage);
    expect(big.count(0,K::Barrage,true)==1,"missing rocket order");
    press(SDLK_F10);tap(Op::Research,ix(K::Lab));
    const P labPosition=big.first(0,K::Lab)->p;
    setView(labPosition,23);tap(Op::Sell,0);touch(view.project(labPosition));
    expect(big.technology(0)==2&&big.count(0,K::Siege)==1&&!big.count(0,K::Barrage,true)&&
        big.sides[0].cash==budget+rule(K::Lab).cost/2,"sale did not preserve army and refund queued T3 unit");
    press(SDLK_U);save("64-refund");
    run(Op::Menu);run(Op::Confirm);press(SDLK_F9);
    expect(sim().arsenal&&sim().arena.large&&current()&&current()->kind==K::Orbital,"F9 opening failed");
    sim().difficulty=-1;advance(1);move({-1,-1});save("49-arsenal");
    auto& battle=sim();
    auto position=battle.arena.bases[1];
    auto mapToMini=[&](P p){auto r=miniMap();return r.center()+XY{r.w*p.x/battle.arena.spanX(),r.h*p.z/battle.arena.spanZ()};};
    press(SDLK_F8);press(SDLK_K);save("50-airgroup");
    selectKind(K::Sentinel);press(SDLK_F);render();touch(mapToMini(position));
    expect(battle.scanned(0,position)&&battle.shown(*battle.first(1,K::Base)),"minimap scanning failed");
    advance(.55f);move({-1,-1});save("51-scan");
    press(SDLK_C);expect(current()->kind==K::Pulse&&mode==Mode::Salvo,"pulse quick slot");
    render();touch(view.project(position),SDL_BUTTON_RIGHT);
    expect(battle.missions.empty()&&mode==Mode::Normal,"target cancellation launched a weapon");
    tap(Op::Aim,ix(K::Pulse));render();touch(mapToMini(position));
    expect(battle.missions.size()==1,"EMP minimap targeting failed");
    advance(2);move({-1,-1});save("52-countdown");
    advance(2.43f);expect(battle.first(1,K::Base)->silenced(),"pulse did not disable HQ");
    save("53-pulse");
    press(SDLK_Z);expect(current()->kind==K::Orbital&&mode==Mode::Salvo,"orbital shortcut");
    setView(position,16);move(view.project(position));save("54-aim");touch(mouse);
    expect(battle.missions.size()==1,"beam not started");
    advance(2.8f);move({-1,-1});save("55-lock");
    tap(Op::ShowStrike,battle.first(0,K::Orbital)->id);
    expect(close(view.center,position,1),"strike camera positioning");
    advance(3.7f);save("56-beam");advance(.55f);save("57-fallout");
    expect(battle.first(1,K::Base)&&battle.first(1,K::Base)->ratio()<.72f,"beam did not damage HQ");
    press(SDLK_F7);press(SDLK_J);save("58-navy");selectKind(K::Carrier);save("59-carrier");
    press(SDLK_F3);
    for(auto k:{K::Academy,K::Lab,K::Orbital,K::Pulse,K::Marksman,K::Mechanic,K::Barrage,K::Carrier,K::Tender,K::Mariner,K::Sentinel}){
        run(Op::ShowModel,ix(k));capture(base/("60-archive-"+std::to_string(ix(k))+".png"));
    }
    press(SDLK_ESCAPE);run(Op::Restart);run(Op::Confirm);
    expect(sim().arsenal&&sim().arena.large&&sim().frame==0,"lost superweapon opening on restart");
    sim().difficulty=-1;
    auto* hostile=sim().first(1,K::Orbital);
    auto threatened=sim().arena.bases[0];setView(sim().arena.bases[1],21);
    expect(hostile&&sim().use(hostile->id,threatened),"enemy launch failed");advance(1.25f);
    render();
    auto beacon=std::find_if(buttons.begin(),buttons.end(),[&](const auto& b){
        return b.op==Op::ShowStrike&&b.b==1&&b.a==hostile->id;
    });
    expect(beacon!=buttons.end(),"incoming launch banner missing");
    touch(beacon->rect.center());move({-1,-1});
    expect(close(view.center,threatened,.5f),"alarm click did not locate the strike");
    save("65-warning");
    mist=false;start(false,true,true);sim().difficulty=-1;fit();save("61-open-map");mist=true;
    run(Op::Menu);run(Op::Confirm);press(SDLK_F6);
    expect(sim().field&&sim().arena.large&&infantryTab&&selected.size()==12,"infantry opening");
    sim().difficulty=-1;move({-1,-1});advance(.65f);save("68-infantry");
    for(K kind:platoon){
        expect(sim().first(0,kind)&&sim().first(1,kind),"incomplete infantry starting force");
        auto index=ix(kind);
        expect(std::any_of(buttons.begin(),buttons.end(),[&](const Button& b){return b.op==Op::Narrow&&b.a==index;}),"missing subgroup");
        expect(std::any_of(buttons.begin(),buttons.end(),[&](const Button& b){return b.op==Op::Buy&&b.a==index;}),"missing infantry card");
    }
    tap(Op::Narrow,ix(K::Sapper));press(SDLK_F);advance(2.2f);
    expect(sim().traps.size()==1,"laying a mine through the UI failed");
    auto trap=sim().traps.front().p;
    touch(view.project(trap+P{1,2.7f}),SDL_BUTTON_RIGHT);advance(1.7f);move({-1,-1});save("69-mine");
    selectKind(K::Mortar);press(SDLK_F);
    expect(mode==Mode::Salvo,"mortar targeting cursor");
    auto smokeAt=sim().first(0,K::Warden)->p;
    render();touch(view.project(smokeAt));move({-1,-1});advance(.75f);
    expect(sim().smoke.size()==1&&sim().first(0,K::Warden)->smoked,"mortar smoke missed");
    save("70-smoke");
    selectKind(K::Skyguard);press(SDLK_F);
    expect(current()->doubleShot(),"shoulder brace failed");save("71-skyguard");
    selectKind(K::Medic);auto* patient=sim().first(0,K::Rocket);
    patient->hp=29;patient->slowed=2;press(SDLK_F);advance(.2f);
    expect(patient->hp>=64&&patient->hp<=69&&patient->slowed<=0,"field aid failed");save("72-medical");
    render();touch(view.project(patient->p,.65f),SDL_BUTTON_RIGHT);
    expect(current()&&current()->order.type==Act::Follow&&current()->order.target==patient->id,"medic right click escort");
    press(SDLK_X);
    selectKind(K::Engineer);press(SDLK_F);
    expect(mode==Mode::Engineering,"engineer targeting");render();
    auto* site=sim().first(0,K::Barracks);
    site->hp=320;touch(view.project(site->p,1.5f));move({-1,-1});
    expect(current()&&current()->order.type==Act::Engineer,"engineer building click");
    for(int tick=0;tick<170&&current()&&current()->work<=.75f;tick++)advance(.05f);
    expect(current()&&current()->work>.7f,"engineer cannot approach");save("73-engineer");
    advance(2);expect(!sim().first(0,K::Engineer)&&site->hp>=320+site->maxHealth()*.35f,"engineer not consumed on repair");
    tap(Op::TrainTab,4);
    for(K k:{K::Medic,K::Engineer,K::Skyguard,K::Sapper,K::Mortar,K::Warden})buy(k);
    expect(site->queue.size()==6,"new infantry UI queue");save("74-platoon");
    press(SDLK_U);expect(!infantryTab&&production==1,"vehicle key");
    buy(K::Tank);press(SDLK_I);expect(infantryTab,"infantry key");
    press(SDLK_F3);tap(Op::ShowArm,1);
    for(auto k:platoon){
        tap(Op::ShowModel,ix(k));capture(base/("75-field-"+std::to_string(ix(k))+".png"));
    }
    tap(Op::Pose,0);save("76-warden");press(SDLK_ESCAPE);
    for(int n=0;n<45&&sim().sides[0].cash<rule(K::Plant).cost;++n)advance(1);
    press(SDLK_B);buy(K::Plant);advance(6);buy(K::Plant);
    expect(mode==Mode::Site,"extended build pointer");
    advance(1.5f);
    P extension=World::invalid;
    for(int dx=int(extensionRadius);dx>=0&&extension==World::invalid;--dx)for(int dz=-int(extensionRadius);dz<=int(extensionRadius);++dz){
        if(dx*dx+dz*dz>int(extensionRadius*extensionRadius))continue;
        P test=sim().first(0,K::Academy)->p+P{float(dx),float(dz)};
        if(!close(test,sim().arena.bases[0],buildRadius)&&sim().site(0,K::Plant,test).empty()){
            extension=test;break;
        }
    }
    expect(extension!=World::invalid,"extension site impossible");
    setView(extension,12);render();
    move(view.project(extension));save("77-perimeter");touch(mouse);advance(1.35f);
    expect(sim().count(0,K::Plant)==3&&sim().visible(extension),"placing extended building failed");
    press(SDLK_ESCAPE);run(Op::Restart);run(Op::Confirm);
    expect(sim().field&&sim().frame==0&&selected.size()==12,"lost platoon after restart");
    run(Op::Menu);run(Op::Confirm);tap(Op::Setup,0);tap(Op::SwitchMap,0);tap(Op::Infantry,0);
    expect(sim().field&&!sim().arena.large&&sim().technology(0)==3&&sim().sides[0].online(),"bay infantry opening");
    sim().difficulty=-1;advance(1);save("78-platoon-bay");
    auto* truck=sim().first(0,K::Hauler);auto* refinery=sim().first(0,K::Refinery);
    expect(truck&&refinery&&truck->order.type==Act::Mine,"missing mine route");
    auto victim=sim().spawn(1,K::Medic,{-35,-7});sim().visibility();
    setView(refinery->p,29);selectKind(K::Hauler);
    render();move(view.project(sim().find(victim)->p,.6f));save("79-crush-target");
    touch(mouse,SDL_BUTTON_RIGHT);move({-1,-1});
    expect(truck->order.type==Act::Crush&&truck->order.target==victim,"hauler right-click failed");
    advance(3);
    expect(!sim().find(victim)&&truck->order.type==Act::Mine&&sim().sides[0].crushed==1,"hauler failed to resume");
    move({w()-1,h()*.5f});auto beforeScroll=view.center;advance(.25f);
    expect(view.center.x>beforeScroll.x,"scrolling over right sidebar");save("80-scroll");
    move({-1,-1});
    run(Op::Menu);run(Op::Confirm);largeMap=true;
    expect(player==Faction::Seawall&&enemy==Faction::Gale,"default factions");
    tap(Op::Setup,0);tap(Op::SetFaction,0);press(SDLK_E);
    expect(player==Faction::Gale&&enemy==Faction::Seawall,"faction selectors");
    save("81-gale-menu");
    press(SDLK_F10);save("82-gale-tech");tap(Op::Inspect,ix(K::Hero));
    expect(page==Page::Models&&model==K::Hero&&profile(model).hit==Hit::Ion,"inspect faction hero");
    save("83-gale-hero");press(SDLK_TAB);
    expect(archiveFaction==Faction::Seawall&&model==K::Hero&&profile(model).hit==Hit::Rail,"compare heroes");
    save("84-wall-hero");tap(Op::ViewFaction,1);press(SDLK_SPACE);
    expect(paint==1&&archiveFaction==Faction::Gale,"faction and paint independent");
    for(K k:{K::Base,K::Airfield,K::Hauler,K::Tank,K::Siege,K::MCV,K::Carrier,K::Cruiser,K::Bomber,K::Lift,K::Orbital}){
        tap(Op::ShowArm,album(k));tap(Op::ShowModel,ix(k));
        if(k==K::Hauler||k==K::Lift)run(Op::Pose);
        save(("85-gale-"+std::to_string(ix(k))).c_str());
    }
    press(SDLK_ESCAPE);press(SDLK_F10);press(SDLK_F7);
    expect(sim().heroes&&current()&&current()->kind==K::Hero&&current()->wing()&&
        !sim().first(1,K::Hero)->wing(),"quick hero faction opening");
    sim().difficulty=-1;move({-1,-1});advance(.5f);save("86-heroes");
    auto* scoutHero=current();
    P from=scoutHero->p,goal=World::invalid;
    for(int i=0;i<15;i++){
        P candidate=from+aim(.36f-i*.052f)*8.42f;
        if(sim().dashIssue(*scoutHero,candidate).empty()){goal=candidate;break;}
    }
    expect(goal!=World::invalid,"no clear dash point");
    setView((from+goal)*.5f,36);press(SDLK_F);render();
    expect(mode==Mode::Salvo,"dash targeting");
    move(view.project(goal));save("87-dash-target");touch(mouse);move({-1,-1});advance(.1f);
    expect(close(scoutHero->p,goal,.12f)&&scoutHero->cooldown>17,"dash command");save("88-dash");
    press(SDLK_F8);press(SDLK_Y);expect(current()==scoutHero,"missing Y focus");
    run(Op::Restart);run(Op::Confirm);
    expect(sim().heroes&&current()->wing()&&current()->cooldown==0,"hero restart failed");
    sim().difficulty=-1;
    press(SDLK_F8);selectKind(K::Bomber);press(SDLK_F);
    auto* sortie=current();
    P target=sortie->p+P{6,0};
    setView(sortie->p,36);render();touch(view.project(target));move({-1,-1});
    advance(1.63f);
    expect(sortie->flight==Flight::Return||sortie->flight==Flight::Landing,"automatic return missing");
    auto* airstrip=sim().first(0,K::Airfield);
    setView((sortie->p+airstrip->p)*.5f,35);save("89-return");
    press(SDLK_F);expect(mode==Mode::Normal,"empty bomber target");
    for(int j=0;j<120&&sortie->flight!=Flight::Loading;j++)advance(.05f);
    expect(sortie->flight==Flight::Loading&&sortie->home==airstrip->id,"no landing");
    setView(airstrip->p,49);advance(2.8f);save("90-reload");
    render();touch(view.project(airstrip->p+P{8.f,-4.f}),SDL_BUTTON_RIGHT);move({-1,-1});
    for(int i=0;i<140&&sortie->flight!=Flight::Ready;++i)advance(.05f);
    expect(sortie->flight==Flight::Ready&&sortie->order.type==Act::Move,"order during reload");
    save("91-launch");
    run(Op::Menu);run(Op::Confirm);press(SDLK_Q);tap(Op::SetFaction,1);
    tap(Op::Heroes,0);sim().difficulty=-1;
    expect(sim().heroes&&!current()->wing()&&sim().first(1,K::Hero)->wing(),"wall faction opening");
    press(SDLK_F);advance(.25f);
    expect(current()->shield>5.5f&&sim().first(0,K::Warden)->shield>5,"wall activation");save("92-bulwark");
    press(SDLK_F3);tap(Op::Pose,0);save("93-wall-pose");press(SDLK_TAB);save("94-gale-pose");press(SDLK_ESCAPE);
    run(Op::Menu);run(Op::Confirm);largeMap=false;
    press(SDLK_Q);press(SDLK_F6);sim().difficulty=-1;
    expect(sim().factions[1]==player&&player==Faction::Gale,"mirror match failed");
    press(SDLK_I);buy(K::Hero);expect(sim().count(0,K::Hero,true)==1,"hero buy UI");save("95-training");
    advance(20.4f);tap(Op::FindHero,0);
    expect(current()&&current()->kind==K::Hero&&current()->wing(),"hero training or locate");
    press(SDLK_T);save("96-mirror");
    run(Op::Menu);run(Op::Confirm);press(SDLK_Q);
    largeMap=false;
    {
        bool oldMist=mist;mist=true;
        start(false,true,false,true,true);
        auto& ops=sim();ops.difficulty=-1;
        auto chord=[&](SDL_Keycode modifier,SDL_Keycode code){
            key(modifier,true,false);press(code);key(modifier,false,false);
        };
        auto& factory=*ops.first(0,K::Factory);
        auto& hero=*ops.first(0,K::Hero);
        press(SDLK_F6);chord(SDLK_LCTRL,SDLK_1);
        press(SDLK_F8);chord(SDLK_LCTRL,SDLK_2);
        press(SDLK_Y);chord(SDLK_LCTRL,SDLK_3);
        choose({factory.id});render();touch(squadBox(1).center(),SDL_BUTTON_RIGHT);
        expect(factory.reinforce==1,"link factory from squad bar");
        press(SDLK_W);press(SDLK_W);press(SDLK_A);render();
        touch(miniPoint({-11,5}));expect(factory.attackRally,"attack rally from minimap");
        advance(.5f);move({-10,-10});save("97-reinforce");
        press(SDLK_1);press(SDLK_1);press(SDLK_I);
        chord(SDLK_LSHIFT,SDLK_Q);
        expect(ops.first(0,K::Barracks)->queue.size()==5,"batch training while commanding the ground force");
        save("98-batch");
        chord(SDLK_LCTRL,SDLK_BACKSPACE);
        expect(ops.first(0,K::Barracks)->queue.size()==4,"revoke the most recent paid order");
        press(SDLK_L);render();press(SDLK_P);key(SDLK_LSHIFT,true,false);
        touch(miniPoint({-12,-7}));touch(miniPoint({4,-10}));touch(miniPoint({-4,13}));
        key(SDLK_LSHIFT,false,false);
        expect(hero.order.type==Act::Patrol&&hero.orders.size()==3&&largeRadar,"plan multi-point patrol");
        setView({-12,7},21);move({-1,-1});advance(1.6f);
        save("99-tactical-map");
        press(SDLK_L);press(SDLK_B);advance(1.15f);save("100-patrol");
        auto sentry=ops.spawn(0,K::Rifle,{19,-16});
        ops.hit(sentry,0,1,Hit::Rifle,17);advance(.2f);
        press(SDLK_F5);
        expect(view.center.x>9&&selected.size()>1,"combat alert preserved squad");
        press(SDLK_L);move({-1,-1});save("101-contact");
        press(SDLK_F1);expect(commandHelp,"match guide opens tactical shortcuts");
        save("102-command-help");
        press(SDLK_TAB);expect(!commandHelp,"guide page switch");
        press(SDLK_ESCAPE);mist=oldMist;
    }
    // Exercise the radio controls in the aftermath of a decisive battle.
    {
        auto oldLevel=difficulty;
        bool oldMist=mist;
        auto oldPlayer=player,oldEnemy=enemy;
        page=Page::Menu;layout();player=Faction::Seawall;enemy=Faction::Gale;
        mist=true;largeMap=false;radioVisible=true;
        tap(Op::ChooseDifficulty,0);tap(Op::Level,3);save("103-impossible");
        press(SDLK_F9);
        auto& rivalGame=sim();auto& ai=rivalGame.expert;
        decisiveBattle(rivalGame);
        bool painted=false,replica=false,formation=false,friendly=false,pulse=false,impact=false,sample=false;
        for(int j=0;j<460&&rivalGame.winner<0;++j){
            advance(.5f);
            if(!painted&&ai.captures){
                painted=true;
                setView(ai.radio.back().point==World::invalid?rivalGame.arena.bases[0]:ai.radio.back().point,28);
                save("104-capture");
            }
            if(!replica&&ai.replicas){
                auto* copyBuilding=rivalGame.find(ai.copyId);
                if(copyBuilding&&copyBuilding->ready()&&rivalGame.shown(*copyBuilding)){
                    replica=true;setView(copyBuilding->p,36);choose({copyBuilding->id});
                    expect(copyBuilding->faction==player&&copyBuilding->capturedDesign,"copied structure was not built from player plans");
                    save("105-stolen-design");press(SDLK_F8);
                }
            }
            if(!formation&&ai.parades){
                auto previous=selected;
                tap(Op::RadioLook,0);save("106-formation");
                expect(close(view.center,ai.square,2)&&previous==selected,"formation camera stole selection");
                press(SDLK_O);expect(!radioVisible,"radio hide");save("107-formation-clean");
                press(SDLK_O);formation=true;
            }
            if(!sample&&ai.trialUnit){
                auto* unit=rivalGame.find(ai.trialUnit);
                auto* producer=rivalGame.find(ai.trialPlant);
                if(unit&&producer&&rivalGame.shown(*unit)){
                    K prototype=producer->kind==K::Factory?K::Tank:producer->kind==K::Barracks?K::Rifle:
                        producer->kind==K::Airfield?K::Gunship:K::None;
                    expect(unit->side==1&&unit->kind==prototype&&unit->faction==player&&unit->capturedDesign,
                           "stolen production line produced the wrong unit");
                    sample=true;setView((producer->p+unit->p)*.5f,40);choose({unit->id});
                    save("112-foreign-unit");press(SDLK_F8);
                }
            }
            for(const auto& active:rivalGame.missions)if(active.exhibition){
                if(active.kind==K::Pulse&&!pulse){
                    pulse=true;setView(active.p,20);save("108-exhibit-pulse");
                }else if(active.kind==K::Orbital&&!friendly){
                    friendly=true;setView(active.p,20);save("109-own-target");
                }
            }
            if(friendly&&!impact&&rivalGame.missions.empty()){
                impact=true;save("110-own-impact");
            }
            if(ai.mode==Intent::Finish&&ai.showStart>0){
                save("111-final-attack");break;
            }
        }
        expect(painted&&replica&&sample&&formation&&friendly&&impact&&pulse,"incomplete live AI demonstration");
        expect(ai.mode==Intent::Finish,"AI must finish a one-sided game");
        // Play both openers through keyboard shortcuts and normal mouse clicks.
        // With an EMP cover the strike connects. Alone the beam can be jammed.
        for(bool cover:{false,true}){
            start(false,true,true);
            auto& contest=sim();
            auto* hq=contest.first(1,K::Base);
            float initial=hq->hp;
            auto* playerBeam=contest.first(0,K::Orbital);
            if(cover){
                press(SDLK_C);render();touch(miniPoint(contest.first(1,K::Orbital)->p));
            }
            press(SDLK_Z);setView(hq->p,18);render();touch(view.project(hq->p));move({-2,-2});
            expect(contest.launches[0]==1+int(cover),"arsenal command launch");
            advance(3);
            if(cover){
                save("115-evacuation");
            }else{
                expect(contest.launches[1]==1,"enemy failed to react to a standalone strike");
                setView(playerBeam->p,18);save("113-counter-pulse");
            }
            advance(3.65f);
            if(cover){
                expect(hq->hp<initial,"EMP cover should let the human strike connect");
                save("116-strike-landed");
            }else{
                expect(hq->hp==initial&&playerBeam->silenced(),"counter-pulse failed");
                save("114-interrupted");
            }
        }
        difficulty=oldLevel;player=oldPlayer;enemy=oldEnemy;mist=oldMist;
    }
    // Exercise the real SDL queue and window-to-canvas conversion as well as
    // the deterministic command fixtures above. Events stay local to this process.
    start();render();move({-4,-4});
    int actualW=0,actualH=0;SDL_GetWindowSize(window,&actualW,&actualH);
    XY pos=view.project(sim().find(2)->p);
    SDL_FlushEvents(SDL_EVENT_FIRST,SDL_EVENT_LAST);
    auto inject=[&](SDL_Event ev){
        expect(SDL_PushEvent(&ev),"SDL refused event");
    };
    for(auto type:{SDL_EVENT_MOUSE_BUTTON_DOWN,SDL_EVENT_MOUSE_BUTTON_UP}){
        SDL_Event e{};e.type=type;e.button.windowID=SDL_GetWindowID(window);
        e.button.button=SDL_BUTTON_LEFT;e.button.x=pos.x*actualW/w();e.button.y=pos.y*actualH/h();
        inject(e);
    }
    for(auto type:{SDL_EVENT_KEY_DOWN,SDL_EVENT_KEY_UP}){
        SDL_Event e{};e.type=type;e.key.windowID=SDL_GetWindowID(window);e.key.key=SDLK_F;inject(e);
    }
    SDL_Event eventIn{};
    while(SDL_PollEvent(&eventIn))event(eventIn);
    expect(current()&&current()->kind==K::Tank&&current()->alternate,"SDL weapon switch failed");
    SDL_Event change{};change.type=SDL_EVENT_WINDOW_FOCUS_LOST;event(change);advance(.5f);
    expect(sim().frame==0,"background game did not pause");
    change.type=SDL_EVENT_WINDOW_FOCUS_GAINED;event(change);advance(.5f);
    expect(sim().frame>0,"game did not resume");
    start();fit();render();buttons.clear();
    std::ofstream log(base/"native-smoke.txt");
    log<<"C++ skirmish, D3D11, Direct2D / "<<std::lround(w()*art.scale)<<"x"<<std::lround(h()*art.scale)<<" OK\n";
    log<<"MCV, economy, production, box selection, waypoint queue, pause, combat and win screen OK\n";
    log<<"Crush drill: movement, dash, targeted MCV run and own-class rejection OK\n";
    log<<"Combined arms: F5 mode, F6-F8, air picking, both factories, sonar contact, weapon preview, flares, targeted bombing and naval salvo OK\n";
    log<<"Embark ground troops, coastal unload and air transport through mouse and keyboard controls OK\n";
    log<<"Large map, interactive research, rejected locked orders, T3 production and refund, F9, minimap scan, warning, EMP & orbital beam OK\n";
    log<<"Infantry: F6 openings, 9 live subgroups, clinic, smoke, mines, engineers, catalog and all 6 new recruits OK\n";
    log<<"Hauler: direct and passive crush, route resumption, armour detour, right sidebar scrolling OK\n";
    log<<"Factions: menu, Q/E, F7, mirror, archive comparison, Y, training, shield, dash, bomber return / re-arm OK\n";
    log<<"Command HUD: squads, factory links, batch orders, undo, rally flags, tactical map, patrols, contact history and F1 guide OK\n";
    log<<"Impossible AI: F9 live captures, stolen design, foreign tank, formation, radio positioning, EMP, actual self-strike and final attack OK\n";
    log<<"Duel: AI pulse interrupts Z alone, C + Z evades counter and damages enemy headquarters OK\n";
    log<<"SDL event queue, window coordinates, ability key and focus pause OK\n";
    auto begun=steady_clock::now();
    for(int j=0;j<60;j++){update(.016f);render();display.present(false);}
    auto elapsed=duration<double>(steady_clock::now()-begun).count();
    log<<"60 hidden overview frames without vsync "<<elapsed<<" seconds\n";
}
#include "../tests/human_ui.inl"
int run(HINSTANCE instance,bool check,bool demoMusic,bool immediate,bool combined,bool large,bool advanced,bool field,bool heroes,bool gale,bool mirror,bool impossible,bool coast,bool doctrine,bool protocols,bool blitz,int testW,int testH,const std::filesystem::path& watch,arena::Rival opponent,bool record,bool humanCheck,int funds,const HelmStudy* study){

    if(demoMusic){std::filesystem::create_directories("docs");writeDemo(L"docs/岸线脉冲-动态配乐演示.wav");return 0;}
    SDL_SetMainReady();
    if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS))throw std::runtime_error(SDL_GetError());
    struct Runtime {~Runtime(){SDL_Quit();}} runtime;
    SDL_Rect desk{0,0,1600,1000};
    SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(),&desk);
    int w=check?testW:std::max(1024,std::min(1920,int(desk.w*.89f)));
    int h=check?testH:std::max(660,std::min(int(desk.h*.85f),int(w*.64f)));
    SDL_Window* win=SDL_CreateWindow("铸潮 · 前线指挥    /    TIDEFORGE",w,h,
        SDL_WINDOW_HIGH_PIXEL_DENSITY|SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIDDEN);
    if(!win)throw std::runtime_error(SDL_GetError());
    struct Window {SDL_Window* handle;~Window(){SDL_DestroyWindow(handle);}} lifetime{win};
    SDL_SetWindowMinimumSize(win,1024,640);
    SDL_SetWindowPosition(win,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED);
    auto* handle=SDL_GetPointerProperty(SDL_GetWindowProperties(win),SDL_PROP_WINDOW_WIN32_HWND_POINTER,nullptr);
    for(int icon:{ICON_SMALL,ICON_BIG}){
        int dim=GetSystemMetrics(icon==ICON_SMALL?SM_CXSMICON:SM_CXICON);
        auto logo=LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,dim,dim,LR_SHARED);
        if(logo)SendMessageW(static_cast<HWND>(handle),WM_SETICON,icon,reinterpret_cast<LPARAM>(logo));
    }
    SDL_GetWindowSizeInPixels(win,&w,&h);
    Renderer display(handle,w,h);
    App app(display,win,check);
    app.rivalMode=opponent;app.autoRecord=record;app.startFunds=funds;
    if(study){
        app.study=study;
        if(!app.saveRoot.empty())app.saveRoot=app.saveRoot/L"Studies"/study->key;
        const auto title=std::wstring(L"铸潮  /  ")+study->title;
        int bytes=WideCharToMultiByte(CP_UTF8,0,title.c_str(),-1,nullptr,0,nullptr,nullptr);
        if(bytes>0){
            std::string shown(size_t(bytes),'\0');
            WideCharToMultiByte(CP_UTF8,0,title.c_str(),-1,shown.data(),bytes,nullptr,nullptr);
            SDL_SetWindowTitle(win,shown.c_str());
        }
    }
    if(check&&humanCheck){checkHuman(app);return 0;}
    const bool story=watch==L":campaign"||watch==L":north"||watch==L":hold"||watch==L":strike";
    const bool playerEntry=watch==L":tutorial"||watch==L":pvp"||story;
    if(watch==L":latest"){
        auto file=arena::latestPlayer(app.playerFolder());
        if(!file.empty()){
            if(!check)SDL_ShowWindow(win);
            spectate(app,file,check);return 0;
        }
        if(study)immediate=false;
        app.matchError=L"还没有实战录像。首次对局结束或返回菜单后即可观看。";
    }else if(!watch.empty()&&!playerEntry){
        if(!check)SDL_ShowWindow(win);
        const bool lobby=watch==L":arena";
        spectate(app,lobby?std::filesystem::path{}:watch,check,blitz);
        if(lobby)blitz=false;
        if(!lobby||app.quit||check)return 0;
    }
    if(check&&!blitz&&!playerEntry){app.demo("captures",coast,doctrine,protocols);return 0;}
    app.largeMap=large;
    if(impossible||opponent!=arena::Rival::Native)app.difficulty=3;
    app.player=gale?Faction::Gale:Faction::Seawall;
    app.enemy=mirror?app.player:rival(app.player);
    if(watch==L":tutorial")app.startTutorial();
    else if(watch==L":pvp")app.enterOnline();
    else if(watch==L":campaign")app.campaignHub();
    else if(story)app.startCampaign(watch==L":north"?Chapter::North:watch==L":hold"?Chapter::Hold:Chapter::Strike);
    else if(blitz)app.start(false,false,false,false,false,false,true);
    else if(protocols)app.startProtocolSkirmish();
    else if(immediate||combined||advanced||field||heroes||coast)app.start(false,combined,advanced,field,heroes,coast);
    if(check&&playerEntry){
        const bool tutorial=watch==L":tutorial";
        if(story){
            if(watch==L":campaign"?(app.page!=Page::Menu||app.front!=FrontPanel::Campaign):
                (app.page!=Page::Match||!app.campaign||app.campaign->defend()!=(watch==L":hold")||app.campaign->mainStory()!=(watch==L":north")))
                throw std::runtime_error("campaign entry");
        }else if(tutorial){
            if(app.page!=Page::Match||!app.lesson||app.lesson->step!=Lesson::Deploy||app.online)
                throw std::runtime_error("tutorial entry");
        }else if(app.page!=Page::Menu||app.front!=FrontPanel::Online||!app.online||app.lesson||
                 app.online->phase!=pvp::Phase::Setup||app.online->host||app.online->socket)
            throw std::runtime_error("online setup entry");
        std::filesystem::create_directories("captures");
        app.capture(story?(app.campaign?(app.campaign->mainStory()?"captures/north.png":app.campaign->defend()?"captures/hold.png":"captures/strike.png"):"captures/campaign-entry.png"):tutorial?"captures/tutorial-entry.png":"captures/pvp-entry.png");
        return 0;
    }
    if(check&&blitz){
        std::filesystem::create_directories("captures");
        app.capture("captures/blitz.png");
        if(!app.sim().blitz)throw std::runtime_error("blitz mode");
        constexpr int expected[]={0,15,12,9,7,5};
        for(int i=1;i<=5;++i)if(int(app.squadInfo(i).members.size())!=expected[i])throw std::runtime_error("blitz groups");
        app.key(SDLK_LCTRL,true,false);app.key(SDLK_R,true,false);app.key(SDLK_LCTRL,false,false);
        if(app.sim().autoReinforce[0])throw std::runtime_error("blitz toggle");
        app.apply({{},Op::Restart},false);app.apply({{},Op::Confirm},false);
        if(!app.sim().blitz||!app.sim().autoReinforce[0])throw std::runtime_error("blitz restart");
        app.page=Page::Menu;app.front=FrontPanel::Setup;app.layout();
        app.capture("captures/blitz-setup.png");
        app.key(SDLK_V,true,false);
        if(app.page!=Page::Match||!app.sim().blitz)throw std::runtime_error("blitz launch");
        return 0;
    }
    app.render();display.present(false);SDL_ShowWindow(win);
    auto previousFrame=steady_clock::now();
    while(!app.quit){
        SDL_Event event{};while(SDL_PollEvent(&event))app.event(event);
        if(app.quit)break;
        if(app.watchRequested){
            app.watchRequested=false;
            auto file=std::move(app.watchLog);app.watchLog.clear();
            spectate(app,file);
            previousFrame=steady_clock::now();
            continue;
        }
        if(SDL_GetWindowFlags(win)&SDL_WINDOW_MINIMIZED){
            if(app.online)app.update(.07f);
            if(app.audio)app.audio->control(Mood::Build,0,0);
            SDL_Delay(70);previousFrame=steady_clock::now();continue;
        }
        auto current=steady_clock::now();float dt=duration<float>(current-previousFrame).count();previousFrame=current;
        app.update(bound(dt,0.f,.2f));app.render();display.present(true);
        if(!app.focused)SDL_Delay(62);
    }
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int){
    int count=0;auto args=CommandLineToArgvW(GetCommandLineW(),&count);
    forge::arena::Rival opponent=forge::arena::Rival::Native;
    const forge::HelmStudy* study=nullptr;
    bool record=true,humanCheck=false,otherPolicy=false;int funds=forge::minOpeningCash;
    bool check=false,music=false,blitz=false,start=false,front=false,large=true,advanced=false,field=false,heroes=false,gale=false,mirror=false,impossible=false,coast=false,doctrine=false,protocols=false;int tw=1440,th=900;
    std::filesystem::path watch;
    for(int i=1;i<count;i++){
        std::wstring_view a(args[i]);if(a==L"--check")check=true;
        if(a==L"--arena")watch=L":arena";
        if(a==L"--tutorial")watch=L":tutorial";
        if(a==L"--campaign")watch=L":campaign";
        if(a==L"--campaign-1"||a==L"--north")watch=L":north";
        if(a==L"--campaign-2"||a==L"--hold")watch=L":hold";
        if(a==L"--campaign-3"||a==L"--strike")watch=L":strike";
        if(a==L"--pvp")watch=L":pvp";
        if(a==L"--watch"){
            watch=L":demo";
            if(i+1<count&&!std::wstring_view(args[i+1]).starts_with(L"--"))watch=args[++i];
        }
        if(a==L"--compact"){tw=1120;th=700;}
        if(a==L"--hd"){tw=1920;th=1080;}
        if(a==L"--score")music=true;
        if(a==L"--coast")coast=true;
        if(a==L"--protocols")protocols=true;
        if(a==L"--doctrine")doctrine=true;
        if(a==L"--blitz")blitz=true;
        if(a==L"--battle")start=true;
        if(a==L"--front")front=true;
        if(a==L"--arsenal")advanced=true;
        if(a==L"--infantry")field=true;
        if(a==L"--heroes")heroes=true;
        if(a==L"--impossible"||a==L"--phoenix"||a==L"--breaker"||a==L"--rush"||a==L"--harbor"||a==L"--full-ai")otherPolicy=true;
        if(a==L"--impossible")impossible=true;
        if(a==L"--cash"){
            if(i+1>=count){LocalFree(args);return 2;}
            wchar_t* end=nullptr;auto n=std::wcstol(args[++i],&end,10);
            if(!end||*end||n<forge::minOpeningCash||n>forge::maxOpeningCash){LocalFree(args);return 2;}
            funds=int(n);
        }
        if(a==L"--helm-study"){
            if(study||i+1>=count){LocalFree(args);return 2;}
            std::wstring_view key(args[++i]);
            for(const auto& known:forge::helmStudies)if(known.key==key)study=&known;
            if(!study){LocalFree(args);return 2;}
            opponent=forge::arena::Rival::Helm;start=true;
        }
        if(a==L"--helm"){opponent=forge::arena::Rival::Helm;start=true;}
        if(a==L"--phoenix"){opponent=forge::arena::Rival::Phoenix;start=true;}
        if(a==L"--breaker"){opponent=forge::arena::Rival::Breaker;start=true;}
        if(a==L"--rush"){opponent=forge::arena::Rival::Rush;start=true;}
        if(a==L"--harbor"){opponent=forge::arena::Rival::Harbor;start=true;}
        if(a==L"--full-ai"){opponent=forge::arena::Rival::Full;start=true;}
        if(a==L"--human")humanCheck=true;
        if(a==L"--no-record")record=false;
        if(a==L"--latest-player")watch=L":latest";
        if(a==L"--gale")gale=true;
        if(a==L"--mirror")mirror=true;
        if(a==L"--bay")large=false;
        if(a==L"--wide"){tw=2560;th=1080;}
        if(a==L"--minimum"){tw=1024;th=640;}
    }
    LocalFree(args);int status=0;
    if(study&&(otherPolicy||opponent!=forge::arena::Rival::Helm))return 2;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    try{status=forge::run(instance,check,music,start,front,large,advanced,field,heroes,gale,mirror,impossible,coast,doctrine,protocols,blitz,tw,th,watch,opponent,record,humanCheck,funds,study);}
    catch(std::exception& e){
        if(check||music){std::ofstream out("native-error.log");out<<e.what()<<'\n';}
        else MessageBoxA(nullptr,e.what(),"Tideforge  /  Startup",MB_OK|MB_ICONERROR);
        status=1;
    }
    CoUninitialize();return status;
}
