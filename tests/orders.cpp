#define SDL_MAIN_HANDLED
#include "app.hpp"
#include "advantage_fixture.hpp"
#include <SDL3/SDL_main.h>
#include <windows.h>
#include <objbase.h>
#include <iostream>
#include <stdexcept>

using namespace forge;
namespace {
void expect(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
// Deliver normal window input, then inspect player-visible orders and results.
struct Player {
    App& app;
    void key(SDL_Keycode code,bool down,bool repeat=false){
        SDL_Event e{};e.type=down?SDL_EVENT_KEY_DOWN:SDL_EVENT_KEY_UP;
        e.key.key=code;e.key.repeat=repeat;app.event(e);
    }
    void tap(SDL_Keycode code){key(code,true);key(code,false);}
    void chord(std::initializer_list<SDL_Keycode> keys,SDL_Keycode code){
        for(auto mod:keys)key(mod,true);
        tap(code);
        for(auto i=keys.end();i!=keys.begin();)key(*--i,false);
    }
    void click(XY at,int button=SDL_BUTTON_LEFT,int count=1){
        int w=0,h=0;SDL_GetWindowSize(app.window,&w,&h);
        SDL_Event e{};e.type=SDL_EVENT_MOUSE_BUTTON_DOWN;
        e.button.button=Uint8(button);e.button.clicks=Uint8(count);
        e.button.x=at.x*w/app.w();e.button.y=at.y*h/app.h();
        app.event(e);e.type=SDL_EVENT_MOUSE_BUTTON_UP;app.event(e);
    }
    void advance(float seconds){
        for(int i=0;i<int(std::round(seconds*20));++i)app.update(.05f);
    }
    void start(){
        app.largeMap=false;app.mist=false;app.start(false,true,false,true,true);
        app.sim().difficulty=-1;app.move({-1,-1});
    }
    Rect control(Op op){
        app.render();
        for(auto& b:app.buttons)if(b.op==op)return b.rect;
        throw std::runtime_error("missing control "+std::to_string(int(op)));
    }
    void focusPanel(){
        auto player=app.player,enemy=app.enemy;
        for(Faction side:{Faction::Gale,Faction::Seawall}){
            app.player=side;app.enemy=rival(side);app.largeMap=false;app.mist=true;app.start();
            auto& g=app.sim();g.difficulty=-1;g.begin();
            auto* leader=g.first(0,K::Tank);
            const Id first=leader->id;P at=leader->p;
            Id other=g.spawn(0,K::Tank,at+P{3,1});
            Id rifle=g.spawn(0,K::Rifle,at+P{2,3});
            g.refresh();g.visibility();app.choose({first,rifle,other});app.setView(at,27);
            app.move({-1,-1});
            Rect action=control(Op::Activate);
            expect(action.x>app.view.area.right()&&action.y>app.h()-140,"selected skill not in lower-right corner");
            expect(app.current()->kind==K::Tank,"mixed group should focus tanks");
            auto label=side==Faction::Gale?"wing":"coast";
            if(SDL_getenv("TIDEFORGE_HUD_CAPTURE"))app.capture(std::string(label)+"-mixed.png");
            click(action.center());
            expect(g.find(first)->alternate&&g.find(other)->alternate&&g.find(rifle)->cooldown==0,
                "mixed focus skill affected another type");
            auto it=std::find_if(app.buttons.begin(),app.buttons.end(),[](auto& b){
                return b.op==Op::Narrow&&b.a==ix(K::Rifle);
            });
            expect(it!=app.buttons.end(),"missing group filter");
            click(it->rect.center());expect(app.selected==Group{rifle},"type filter lost selected infantry");
            app.choose({first});
            if(SDL_getenv("TIDEFORGE_HUD_CAPTURE"))app.capture(std::string(label)+"-cooling.png");
            click(control(Op::Activate).center());
            expect(g.find(first)->alternate,"skill accepted during cooldown");
            advance(1.85f);tap(SDLK_F);
            expect(!g.find(first)->alternate&&g.find(other)->alternate,"F should affect only current selection");
        }
        app.player=player;app.enemy=enemy;
    }
    void lastSale(){
        app.largeMap=false;app.start();auto& g=app.sim();g.difficulty=-1;
        g.begin();
        Id rig=g.first(0,K::MCV)->id;
        Id plant=g.spawn(0,K::Plant,{-47,11});
        Id enemy=g.spawn(1,K::Plant,{-38,11});
        app.setView({-43,11},24);
        auto at=app.view.project(g.find(plant)->p);
        app.choose({rig});
        auto selection=app.selected;
        const auto radar=app.miniMap();
        expect(radar.x>app.view.area.right()&&radar.y<100,"radar in upper right");
        auto repair=control(Op::Repair),sell=control(Op::Sell);
        expect(sell.y>radar.bottom()&&repair.y==sell.y&&app.protocolDock().bottom()>app.h()-20,"persistent tools and protocol placement");
        click(sell.center());expect(app.mode==Mode::Sell,"sell icon did not enter targeting");
        click(app.view.project(g.find(enemy)->p));
        expect(g.find(enemy)&&g.find(plant)&&app.selected==selection&&app.mode==Mode::Sell,"cannot sell enemy or previous selection");
        click(at,SDL_BUTTON_RIGHT);expect(app.mode==Mode::Normal&&g.find(plant),"cancel did not protect building");
        click(repair.center());click(at);
        expect(!g.find(plant)->repair&&app.mode==Mode::Repair,"full health invalid repair");
        g.hit(plant,0,1,Hit::Cannon,280);
        click(at);
        expect(app.mode==Mode::Normal&&g.find(plant)->repair&&app.selected==selection,"repair without deselecting army");
        tap(SDLK_R);key(SDLK_LSHIFT,true);click(at);key(SDLK_LSHIFT,false);
        expect(!g.find(plant)->repair&&app.mode==Mode::Repair,"shift repair stop");
        tap(SDLK_ESCAPE);expect(app.mode==Mode::Normal,"escape service mode");
        tap(SDLK_DELETE);click(app.miniPoint(g.find(plant)->p));
        expect(g.find(plant)&&app.mode==Mode::Sell,"radar must pan, never sell");
        click(app.view.project(g.find(plant)->p));
        expect(!g.find(plant)&&app.selected==selection&&app.mode==Mode::Normal,"single target sale must preserve selection");
        plant=g.spawn(0,K::Plant,{-47,11});
        app.choose({});click(control(Op::Sell).center());
        expect(g.holdingCount(0)==2&&g.find(plant),"permanent sell tool with empty selection");
        g.hit(rig,0,1,Hit::Cannon,100000);advance(.15f);
        expect(g.holdingCount(0)==1&&g.winner<0,"plant must keep the match live");
        app.move(app.view.project(g.find(plant)->p));app.render();
        click(app.view.project(g.find(plant)->p));advance(.15f);
        expect(!g.find(plant)&&g.winner==1,"one explicit click on last site concedes");
    }
    void captureAlert(){
        app.largeMap=true;app.mist=true;app.start();auto& g=app.sim();g.difficulty=-1;
        const P plantPos{-72,11};
        Id site=g.spawn(0,K::Plant,plantPos),id=g.spawn(1,K::Engineer,plantPos+P{2.6f,0});
        Id second=g.spawn(0,K::Plant,{98,8});
        Id ally=g.spawn(0,K::Engineer,{101,8});
        g.refresh();g.visibility();
        auto* hostile=g.find(id);
        expect(g.hasIntel(1,*g.find(site)),"engineer must be in visual range");
        hostile->order={Act::Engineer,plantPos,site};hostile->order.originalSide=0;
        expect(app.radarAlerts().empty(),"en route engineer leaked through fog");
        g.hit(second,0,1,Hit::Cannon,100);
        g.find(ally)->order={Act::Engineer,{98,8},second};
        g.find(ally)->order.originalSide=0;
        g.find(ally)->work=.2f;
        expect(!app.radarAlerts().front().takeover(),"friendly repair mistaken for capture");
        g.begin();advance(.05f);
        auto list=app.radarAlerts();
        expect(list.size()==2&&list[0].takeover()&&list[0].point==plantPos&&list[0].progress>0,
               "hostile capture must alert immediately and precede damage");
        app.choose({g.first(0,K::Tank)->id});
        auto army=app.selected;
        tap(SDLK_F5);
        expect(app.selected==army&&close(app.view.center,plantPos,1),"jump to capture must retain army");
        advance(1.45f);hostile=g.find(id);expect(hostile!=nullptr,"engineer test fixture under fire");
        expect(app.radarAlerts()[0].progress>.35f,"occupation progress");
        app.move({-1,-1});
        if(SDL_getenv("TIDEFORGE_HUD_CAPTURE")){
            app.capture("radar.png");
            tap(SDLK_L);app.capture("tactical.png");tap(SDLK_L);
            click(control(Op::Sell).center());app.move(app.view.project(plantPos));app.capture("sell.png");
            tap(SDLK_ESCAPE);
        }
        hostile->order={};
        expect(app.radarAlerts().size()==1&&!app.radarAlerts()[0].takeover(),"cancel must remove capture alert");
        hostile->order={Act::Engineer,plantPos,site};hostile->order.originalSide=0;
        expect(g.sell(site)&&app.radarAlerts().size()==1,"sold target must stop alert");
    }
    void production(){
        app.largeMap=false;app.start();auto& g=app.sim();g.difficulty=-1;
        tap(SDLK_F);advance(3.5f);
        tap(SDLK_B);tap(SDLK_W);
        expect(g.count(0,K::Refinery,true)==1,"B then W must prebuild a refinery");
        key(SDLK_W,true,true);
        expect(g.count(0,K::Refinery,true)==1,"OS key repeat must not purchase again");
        advance(9.5f);tap(SDLK_W);
        expect(app.mode==Mode::Site&&app.placement==K::Refinery,"repeat shortcut opens placement");
        click(app.view.project(g.arena.mines[0].pad));advance(1.6f);
        expect(g.count(0,K::Refinery)==1&&g.count(0,K::Hauler)==1,"keyboard prebuild must deploy normally");
        start();auto& battle=app.sim();Group selection=app.selected;
        tap(SDLK_U);tap(SDLK_W);
        expect(battle.count(0,K::Tank,true)==1&&app.selected==selection,"U W must train a tank without dropping selection");
        tap(SDLK_I);chord({SDLK_LSHIFT},SDLK_Q);
        expect(battle.first(0,K::Barracks)->queue.size()==5,"Shift Q must train a batch");
        chord({SDLK_LCTRL},SDLK_A);
        expect(battle.first(0,K::Barracks)->queue.back().kind==K::Engineer&&app.mode==Mode::Normal,"Ctrl+A = second row training, not attack move");
        tap(SDLK_A);expect(app.mode==Mode::Advance,"plain A still attacks");tap(SDLK_ESCAPE);
    }
    void parallelProduction(){
        start();auto& g=app.sim();
        auto* original=g.first(0,K::Base);
        auto id=original->id;
        auto second=g.spawn(0,K::Base,original->p+P{13,-6});
        g.refresh();g.visibility();
        app.choose({id});tap(SDLK_B);tap(SDLK_Q);tap(SDLK_E);
        expect(g.find(id)->lane(K::Plant)>=0&&g.find(second)->lane(K::Barracks)>=0,
            "busy selected yard must offer another idle yard for a different kit");
        tap(SDLK_E);
        expect(app.mode==Mode::Site&&app.constructor==second&&app.placement==K::Barracks,
            "repeat key must find the paid kit in the other yard");
        tap(SDLK_ESCAPE);chord({SDLK_LCTRL},SDLK_BACKSPACE);
        app.choose({});tap(SDLK_Q);
        expect(app.mode==Mode::Site&&app.constructor==id&&g.find(second)->queue.empty(),
            "second press with no selected yard must not accidentally charge for a second kit");
        tap(SDLK_ESCAPE);chord({SDLK_LSHIFT},SDLK_Q);
        expect(g.find(second)->queue.size()==1&&g.find(second)->queue[0].kind==K::Plant,
            "Shift orders the same kit at a spare yard");
        auto* barracks=g.first(0,K::Barracks);
        auto barracksId=barracks->id;
        auto extra=g.spawn(0,K::Barracks,barracks->p+P{8,-9});g.refresh();
        app.choose({barracksId});tap(SDLK_I);
        for(int n=0;n<2;++n)chord({SDLK_LSHIFT},SDLK_Q);
        expect(g.find(barracksId)->queue.size()==10&&g.find(extra)->queue.empty(),
            "an explicitly selected factory must keep its batches");
        tap(SDLK_Q);expect(g.find(extra)->queue.size()==1,"spill over to another factory when full");
        app.choose({});chord({SDLK_LSHIFT},SDLK_Q);
        expect(g.find(extra)->queue.size()==6,"auto-select the shortest available queue");
        chord({SDLK_LCTRL},SDLK_I);expect(app.current()&&app.current()->id==barracksId,"Ctrl+I must select a barracks");
        chord({SDLK_LCTRL},SDLK_I);expect(app.current()&&app.current()->id==extra,"Ctrl+I must cycle between barracks");
        chord({SDLK_LCTRL},SDLK_U);expect(app.current()->kind==K::Factory,"Ctrl+U must find the vehicle factory");
        auto army=g.military(0);app.choose(army);tap(SDLK_B);tap(SDLK_F4);
        expect(g.find(extra)->queue.size()==7&&app.production==0&&app.selected==army,
            "F4 repeats a unit order even from the building tab without changing selection");
        chord({SDLK_LALT},SDLK_F4);
        expect(g.find(extra)->queue.size()==7,"Alt+F4 must not issue a repeat purchase");
        start();tap(SDLK_F4);
        expect(app.sim().first(0,K::Barracks)->queue.empty(),"new match must forget the old repeat key");
        auto prefs=app.saveRoot;
        app.saveRoot=std::filesystem::current_path()/L"test-saves"/L"player-options"/L"Saves";
        click(control(Op::Settings).center());
        click(control(Op::DirectBuild).center());click(control(Op::ShowKeys).center());
        expect(app.directBuild&&app.showKeys,"production preferences");
        if(SDL_getenv("TIDEFORGE_HUD_CAPTURE"))app.capture("player-settings.png");
        app.directBuild=app.showKeys=false;app.readControls();
        expect(app.directBuild&&app.showKeys,"production preferences must be saved in the player folder");
        tap(SDLK_ESCAPE);
        tap(SDLK_I);if(SDL_getenv("TIDEFORGE_HUD_CAPTURE"))app.capture("player-hotkeys.png");
        tap(SDLK_B);tap(SDLK_Q);
        expect(app.placement==K::Plant&&app.mode==Mode::Site,"optional one-step siting");
        tap(SDLK_ESCAPE);
        expect(app.sim().first(0,K::Base)->lane(K::Plant)>=0,"Esc keeps an automatically opened kit");
        app.directBuild=app.showKeys=false;app.saveRoot=prefs;
        tap(SDLK_F1);if(SDL_getenv("TIDEFORGE_HUD_CAPTURE"))app.capture("player-help.png");tap(SDLK_ESCAPE);
    }
    void remoteBuild(){
        start();auto& g=app.sim();auto* hq=g.first(0,K::Base);
        auto* hero=g.first(0,K::Hero);
        tap(SDLK_B);tap(SDLK_Q);
        tap(SDLK_I);tap(SDLK_W);tap(SDLK_U);tap(SDLK_Q);
        const int before=g.sides[0].cash;
        chord({SDLK_LCTRL},SDLK_BACKSPACE);
        expect(g.sides[0].cash==before+rule(K::Scout).cost&&g.first(0,K::Factory)->queue.empty()
            &&!g.first(0,K::Barracks)->queue.empty(),"undo must refund the newest pending purchase across tabs");
        advance(7);
        app.setView({29,-12},28);auto battle=app.view;
        tap(SDLK_RETURN);
        expect(app.mode==Mode::Site&&app.view.area.contains(app.view.project(hq->p)),"Enter must locate a completed structure from the front");
        tap(SDLK_ESCAPE);
        expect(app.view.center==battle.center&&app.finished(K::Plant)&&app.current()==hero,"Escape must keep the kit and restore the front");
        tap(SDLK_RETURN);
        P build=World::invalid;
        for(int z=-25;z<=25&&build==World::invalid;++z)for(int x=-27;x<=27;++x){
            auto p=hq->p+P{float(x),float(z)};
            if(g.site(0,K::Plant,p).empty()&&app.battlefieldAt(app.view.project(p))){build=p;break;}
        }
        expect(build!=World::invalid,"site setup");
        click(app.view.project(build));
        expect(g.count(0,K::Plant)==3&&app.current()==hero&&app.view.center==battle.center&&app.view.zoom==battle.zoom,
               "placing by Enter must immediately return to the same squad and camera");
    }
    void groups(){
        start();auto& g=app.sim();
        auto hero=g.first(0,K::Hero)->id,rifle=g.first(0,K::Rifle)->id,medic=g.first(0,K::Medic)->id;
        auto has=[&](Id id){return std::find(app.selected.begin(),app.selected.end(),id)!=app.selected.end();};
        app.choose({hero});chord({SDLK_LCTRL},SDLK_1);
        app.choose({rifle});chord({SDLK_LCTRL,SDLK_LSHIFT},SDLK_1);
        chord({SDLK_LCTRL,SDLK_LSHIFT},SDLK_1);
        app.choose({medic});chord({SDLK_LCTRL},SDLK_0);
        tap(SDLK_1);expect(app.selected.size()==2&&has(hero)&&has(rifle),"Ctrl+Shift+1 appends without duplicates");
        chord({SDLK_LSHIFT},SDLK_0);
        expect(app.selected.size()==3&&has(medic),"Shift+0 combines the tenth group");
        tap(SDLK_0);expect(app.selected==Group{medic},"temporary selection must not change membership");
        app.setView({32,-4},25);chord({SDLK_LALT},SDLK_1);
        expect(app.selected==Group{medic}&&app.view.area.contains(app.view.project(g.find(hero)->p)),"Alt+1 looks without selecting");
        advance(.5f);
        app.setView({32,-4},25);tap(SDLK_1);
        expect(app.view.center.x>0,"single recall moved the camera");
        tap(SDLK_1);
        expect(app.view.area.contains(app.view.project(g.find(rifle)->p))&&app.view.area.contains(app.view.project(g.find(hero)->p)),"double recall frames both members");
        g.hit(rifle,0,1,Hit::Cannon,50000);advance(.1f);tap(SDLK_1);
        expect(app.selected==Group{hero},"dead squad member");
        chord({SDLK_LCTRL,SDLK_LALT},SDLK_1);tap(SDLK_0);tap(SDLK_1);
        expect(app.selected==Group{medic},"clear or empty group should preserve selection");
    }
    void reinforcements(){
        start();auto& g=app.sim();
        auto* hero=g.first(0,K::Hero);auto* factory=g.first(0,K::Factory);
        app.choose({hero->id});chord({SDLK_LCTRL},SDLK_2);
        app.choose({factory->id});chord({SDLK_LCTRL,SDLK_LSHIFT},SDLK_2);
        tap(SDLK_W);advance(10.6f);tap(SDLK_2);
        auto* tank=g.first(0,K::Tank);
        expect(tank&&app.selected.size()==2&&std::find(app.selected.begin(),app.selected.end(),tank->id)!=app.selected.end(),
               "linking a factory must add the completed tank to squad 2");
        expect(close(tank->order.dest,hero->p,3.4f),"reinforcements must head toward their squad");
        app.choose({factory->id});tap(SDLK_A);
        expect(app.mode==Mode::Advance,"factory attack rally mode");
        P flag{-11.f,-6.f};app.setView(flag,24);click(app.view.project(flag));
        tap(SDLK_Q);advance(7.2f);tap(SDLK_2);
        auto* scout=g.first(0,K::Scout);
        expect(scout&&app.selected.size()==3&&scout->order.type==Act::Advance&&close(scout->order.dest,flag,2.f),
               "explicit attack rally must override automatic rendezvous");
        app.choose({factory->id});tap(SDLK_X);
        expect(!factory->hasRally,"X on a factory clears the flag");
        chord({SDLK_LCTRL,SDLK_LSHIFT},SDLK_2);tap(SDLK_Q);advance(7.2f);tap(SDLK_2);
        expect(app.selected.size()==3,"unlinked factory must stop adding new units");
    }
    void tacticalMap(){
        start();auto& g=app.sim();
        auto point=[&](P p){
            Rect r=app.miniMap();return r.center()+XY{r.w*p.x/g.arena.spanX(),r.h*p.z/g.arena.spanZ()};
        };
        auto old=app.view;auto size=app.miniMap().w;
        tap(SDLK_L);
        expect(app.miniMap().w>size*1.6f&&old.center==app.view.center,"L must expand the minimap without moving the camera");
        auto* hero=g.first(0,K::Hero);auto* enemy=g.first(1,K::Base);
        click(point(enemy->p),SDL_BUTTON_RIGHT);
        expect(hero->order.type==Act::Attack&&hero->order.target==enemy->id,"minimap focus-fire on a visible enemy");
        tap(SDLK_X);g.mist=true;g.visibility();
        expect(!g.shown(*enemy),"foe is visible in hidden target case");
        click(point(enemy->p),SDL_BUTTON_RIGHT);
        expect(hero->order.type==Act::Move&&!hero->order.target,"fog of war must prevent locking hidden units");
        g.mist=false;g.visibility();
        key(SDLK_LALT,true);click(point(enemy->p),SDL_BUTTON_RIGHT);key(SDLK_LALT,false);
        expect(hero->order.type==Act::Move&&!hero->order.target,"Alt-right forces a position order");
        app.choose({g.first(0,K::Hauler)->id});
        click(point(g.arena.mines[6].p),SDL_BUTTON_RIGHT);
        expect(app.current()->order.type==Act::Mine&&app.current()->order.mine==0,"unpaired minimap mine stole the worker");
        app.choose({g.first(0,K::Refinery)->id});
        click(point(g.arena.mines[4].p),SDL_BUTTON_RIGHT);
        expect(app.current()->rallyMine==0,"minimap cannot unbind refinery");
        click(point(g.arena.mines[0].p),SDL_BUTTON_RIGHT);
        expect(app.current()->hasRally&&app.current()->rallyMine==0,"minimap paired refinery rally");
        auto heroId=hero->id;app.choose({heroId});
        click(point({34,-12}));expect(app.view.center.x>20&&app.current()==hero,"map click pans without selection loss");
        tap(SDLK_ESCAPE);expect(!app.popup()&&app.miniMap().w==size,"Escape dismisses tactical map first");
    }
    void alerts(){
        start();auto& g=app.sim();auto initial=app.selected;
        auto unchanged=app.view.center;tap(SDLK_F5);
        expect(initial==app.selected&&app.view.center==unchanged,"empty alert switched view or restarted");
        Id left=g.spawn(0,K::Rifle,{-29,-7}),right=g.spawn(0,K::Rifle,{35,3});
        g.hit(left,0,1,Hit::Rifle,12);advance(.15f);
        g.hit(right,0,1,Hit::Rifle,5000);advance(.1f);
        tap(SDLK_F5);expect(app.view.center.x>20&&app.selected==initial,"F5 must jump to latest attack even after a casualty");
        tap(SDLK_F5);expect(app.view.center.x<-20&&initial==app.selected,"F5 again should locate another recent skirmish");
        advance(46);app.setView({},24);tap(SDLK_F5);
        expect(app.view.center==P{},"outdated attack warning should expire");
    }
    void routes(){
        start();auto& g=app.sim();
        P home{-17,-6},first{-7,-6},second{-9,-11},third{-13,-12};
        Id id=g.spawn(0,K::Rifle,home);
        app.choose({id});app.setView({-12,-8},28);
        auto& u=*g.find(id);
        tap(SDLK_A);key(SDLK_LSHIFT,true);click(app.view.project(first));click(app.view.project(second));key(SDLK_LSHIFT,false);
        expect(u.order.type==Act::Advance&&u.orders.size()==1&&u.orders.back().type==Act::Advance&&app.mode==Mode::Normal,
               "Shift must keep attack move active for additional waypoints until released");
        tap(SDLK_BACKSPACE);
        expect(u.orders.empty()&&u.order.type==Act::Advance,"Backspace should undo only the queued order");
        tap(SDLK_X);tap(SDLK_P);click(app.view.project(first));
        bool reached=false,returned=false;
        for(int i=0;i<220&&!returned;++i){
            advance(.05f);
            reached|=close(u.p,first,1.8f);
            returned=reached&&close(u.p,home,1.8f);
        }
        expect(returned&&u.order.type==Act::Patrol,"P must return to the original position and repeat");
        tap(SDLK_X);u.p=home;
        tap(SDLK_L);tap(SDLK_P);key(SDLK_LSHIFT,true);
        click(app.miniPoint(first));click(app.miniPoint(second));click(app.miniPoint(third));
        key(SDLK_LSHIFT,false);tap(SDLK_BACKSPACE);
        expect(app.mode==Mode::Normal&&u.orders.size()==2,"minimap patrol undo preserves its origin");
        int leg=0;P sequence[]={first,second,home,first,second,home};
        for(int i=0;i<950&&leg<6;++i){
            advance(.05f);
            if(close(u.p,sequence[leg],1.8f))++leg;
        }
        expect(leg==6,"P + Shift should loop through the full route in order");
        key(SDLK_LSHIFT,true);click(app.miniPoint(third),SDL_BUTTON_RIGHT);key(SDLK_LSHIFT,false);
        advance(30);
        expect(close(u.p,third,2.f)&&u.order.type==Act::Idle,"orders appended after patrol must take effect");
        tap(SDLK_P);click(app.miniPoint(first));tap(SDLK_X);
        expect(u.order.type==Act::Idle&&u.orders.empty(),"X must cancel the whole patrol");
    }
    void armySelection(){
        start();auto& g=app.sim();
        Id local=g.spawn(0,K::Rifle,{-15,-7});
        Id distant=g.spawn(0,K::Rifle,{27,-9});
        Id foe=g.spawn(1,K::Rifle,{23,-9});
        app.setView({-15,-7},30);app.choose({local});
        auto included=[&](Id id){return std::find(app.selected.begin(),app.selected.end(),id)!=app.selected.end();};
        key(SDLK_LCTRL,true);click(app.view.project(g.find(local)->p,.6f));key(SDLK_LCTRL,false);
        expect(included(local)&&included(distant)&&!included(foe),"Ctrl + click should select same-kind units across the battlefield");
        app.choose({distant});tap(SDLK_D);tap(SDLK_PERIOD);
        expect(!included(distant)&&included(local)&&!included(foe)&&!included(g.first(0,K::Hauler)->id),
               "idle army must exclude guards, enemies and economic units");
        app.choose({local});app.render();
        auto empty=app.squadBox(10);
        expect(!app.battlefieldAt(empty.center())&&app.battlefieldAt({empty.center().x,empty.y-6}),
               "empty squad intercepted orders beyond its visible keycap");
        click(app.squadBox(10).center());app.choose({distant});click(app.squadBox(10).center());
        expect(app.selected==Group{local},"left click on empty squad should save it, then recall it");
        app.choose({distant});tap(SDLK_P);click(app.squadBox(10).center(),SDL_BUTTON_RIGHT);tap(SDLK_0);
        expect(app.selected==Group{local},"right click in targeting mode should not change squad membership");
    }
    void guide(){
        start();auto& g=app.sim();
        auto before=app.selected;auto step=g.frame;
        tap(SDLK_F1);app.render();
        auto hasFlip=[&]{
            return std::find_if(app.buttons.begin(),app.buttons.end(),[](auto& b){
                return b.op!=Op::Back;
            })!=app.buttons.end();
        };
        expect(app.popup()&&hasFlip(),"F1 should offer a second page for tactical shortcuts");
        tap(SDLK_TAB);advance(.25f);tap(SDLK_A);
        expect(app.popup()&&g.frame==step&&app.mode==Mode::Normal,"tactical guide must safely pause battle input");
        tap(SDLK_ESCAPE);expect(before==app.selected&&!app.popup(),"guide must preserve current selection");
        tap(SDLK_SPACE);tap(SDLK_F1);
        expect(app.overlay==Overlay::Help,"F1 in the pause menu should open the guide");
        tap(SDLK_ESCAPE);
        expect(app.overlay==Overlay::Pause,"closing the guide should return to the pause menu");
        tap(SDLK_SPACE);
        expect(!app.popup()&&app.selected==before,"resume after consulting hotkeys");
    }
    void queuePages(){
        start();auto& g=app.sim();auto* b=g.first(0,K::Barracks);
        tap(SDLK_I);chord({SDLK_LSHIFT},SDLK_Q);chord({SDLK_LSHIFT},SDLK_W);
        auto tiles=[&]{
            app.render();std::vector<Button> result;
            for(auto& button:app.buttons)if(button.op==Op::Cancel)result.push_back(button);
            return result;
        };
        expect(b->queue.size()==10&&tiles().size()==8,"first page of a long production queue");
        tap(SDLK_PAGEDOWN);auto last=tiles();
        expect(last.size()==2&&last.front().b==b->queue[8].receipt,"PageDown should show all remaining orders");
        auto ninth=b->queue[8].receipt,tenth=b->queue[9].receipt;
        advance(3.25f); // allow the front of the queue to change since the last paint
        click(last.front().rect.center(),SDL_BUTTON_RIGHT);
        expect(b->queue.size()==8&&b->queue.back().receipt==tenth&&
               std::none_of(b->queue.begin(),b->queue.end(),[=](auto& order){return order.receipt==ninth;}),
               "a stale tile must always cancel the same order");
        expect(tiles().size()==8,"queue page must clamp after cancellations");
        tap(SDLK_Q);tap(SDLK_PAGEDOWN);expect(tiles().size()==1,"second page after another purchase");
        tap(SDLK_PAGEUP);expect(tiles().size()==8,"PageUp must return to first page");
    }
    void miningFlag(){
        start();auto& g=app.sim();auto* ref=g.first(0,K::Refinery);auto* truck=g.first(0,K::Hauler);
        int closeMine=ref->rallyMine,alternate=(closeMine+1)%int(g.arena.mines.size());
        app.choose({ref->id});tap(SDLK_L);truck->cargo=Ore::value;
        click(app.miniPoint(g.arena.mines[alternate].p),SDL_BUTTON_RIGHT);
        expect(truck->order.type==Act::Mine&&truck->order.mine==closeMine&&truck->home==ref->id&&truck->cargo==Ore::value,
               "invalid flag must preserve payload and dedicated route");
        tap(SDLK_X);
        expect(!ref->hasRally&&truck->order.mine==closeMine&&truck->cargo==Ore::value,"cancel mining rally and keep load");
        app.choose({truck->id});tap(SDLK_G);click(app.miniPoint({-14,-4}));tap(SDLK_BACKSPACE);
        expect(truck->order.type==Act::Crush&&!truck->orders.empty()&&truck->orders.back().type==Act::Mine,
               "undo must never remove a hauler's automatic return");
        app.choose({ref->id});click(app.miniPoint(g.arena.mines[alternate].p),SDL_BUTTON_RIGHT);
        expect(truck->order.type==Act::Crush&&truck->orders.back().mine==closeMine,
               "wrong flag must not interrupt ram or divert the return");
        app.choose({truck->id});tap(SDLK_D);app.choose({ref->id});tap(SDLK_X);
        expect(truck->order.type==Act::Hold,"clearing a mining flag must not mobilize guards");
        click(app.miniPoint({1,17}),SDL_BUTTON_RIGHT);
        expect(!ref->hasRally,"an empty map point is not an ore field");
    }
    void impossibleMenu(){
        app.page=Page::Menu;app.overlay=Overlay::None;app.layout();app.render();
        auto difficulty=std::find_if(app.buttons.begin(),app.buttons.end(),[](const Button& b){return b.op==Op::ChooseDifficulty;});
        expect(difficulty!=app.buttons.end(),"main menu must lead to difficulty selection");
        click(difficulty->rect.center());app.render();
        auto found=std::find_if(app.buttons.begin(),app.buttons.end(),[](const Button& b){return b.op==Op::Level&&b.a==3;});
        expect(found!=app.buttons.end(),"menu must offer a fourth AI level");
        click(found->rect.center());tap(SDLK_F9);
        expect(app.page==Page::Match&&app.sim().difficulty==3&&app.sim().arsenal,"impossible difficulty should work in superweapon mode");
        app.start();expect(app.sim().difficulty==3,"base opening should remember impossible difficulty");
        app.start(true);expect(app.sim().difficulty<0,"crush training must never enable AI");
    }
    void opponentFeed(){
        app.difficulty=3;app.largeMap=false;app.mist=true;
        app.player=Faction::Seawall;app.enemy=Faction::Gale;
        app.start(false,true,true);
        auto& g=app.sim();
        decisiveBattle(g);
        for(int i=0;i<195&&(!g.expert.parades||g.expert.selfShots+g.expert.enemyShots==0);i++)advance(1);
        expect(g.expert.parades&&g.expert.showing()&&g.expert.selfShots+g.expert.enemyShots>0,
               "a decisive engagement must allow a display with active superweapons");
        app.render();
        auto count=app.buttons.size();tap(SDLK_O);app.render();
        expect(count>app.buttons.size(),"O should hide local radio and stage links");
        tap(SDLK_O);app.render();
        auto before=app.selected;
        auto spot=std::find_if(app.buttons.begin(),app.buttons.end(),[](const Button& b){return b.op==Op::RadioLook&&!b.a;});
        expect(spot!=app.buttons.end(),"the squad must publish a clickable location");
        click(spot->rect.center());
        expect(before==app.selected&&close(app.view.center,g.expert.square,2),"observer jump should preserve control of the army");
    }
    void protocols(){
        app.player=Faction::Seawall;
        start();auto& g=app.sim();
        auto find=[&](Op op,int a=0){
            app.render();
            for(auto& b:app.buttons)if(b.op==op&&b.a==a)return b.rect;
            throw std::runtime_error("protocol control missing "+std::to_string(int(op)));
        };
        auto chosen=app.selected;
        Rect tab=find(Op::Protocols);expect(tab.x<30&&tab.y>app.h()-75&&tab.right()<app.miniMap().x,"protocols stay at bottom left");
        click(tab.center());
        expect(app.overlay==Overlay::Protocols,"open protocols");
        int freeze=g.frame;advance(.25f);
        expect(g.frame==freeze,"reading tree must freeze match");
        click(find(Op::ProtocolPick,3).center());tap(SDLK_RETURN);
        expect(g.hasProtocol(0,ProtocolId::Aviation)&&g.protocols[0].points()==0,"keyboard learn");
        if(app.popup())tap(SDLK_F9);
        g.protocols[0].merit=protocolThresholds[1];
        tap(SDLK_F9);click(find(Op::ProtocolPick,4).center());
        click(find(Op::ProtocolLearn).center());
        if(app.popup())tap(SDLK_ESCAPE);
        expect(g.hasProtocol(0,ProtocolId::Survey),"click learn");
        auto icon=find(Op::ProtocolAim,int(ProtocolId::Survey));
        expect(!app.battlefieldAt(icon.center())&&icon.x<28,"left rail hit region");
        click(icon.center());expect(app.mode==Mode::Protocol,"protocol targeting");
        click(app.view.area.center(),SDL_BUTTON_RIGHT);
        expect(app.mode==Mode::Normal&&!g.protocols[0].casts,"right click cancel");
        click(find(Op::ProtocolAim,int(ProtocolId::Survey)).center());click(app.miniPoint(g.arena.bases[1]));
        expect(g.protocols[0].casts==1&&app.selected==chosen&&app.mode==Mode::Normal,"minimap cast without deselection");
        click(find(Op::ProtocolAim,int(ProtocolId::Survey)).center());
        expect(app.mode==Mode::Normal&&g.protocols[0].casts==1,"cooldown click");
        app.player=Faction::Gale;start();auto& enemy=app.sim();
        enemy.protocols[0].merit=protocolThresholds.back();
        for(int n:{0,1,2,3,4})expect(enemy.learnProtocol(0,protocolAt(app.player,n)),"wing branch");
        tap(SDLK_L);
        for(auto id:{ProtocolId::Frenzy,ProtocolId::Drop,ProtocolId::Flare}){
            auto rect=find(Op::ProtocolAim,int(id));
            expect(rect.right()<app.miniMap().x&&rect.bottom()<app.protocolDock().y,"expanded radar collision");
        }
        chord({SDLK_LALT},SDLK_Q);expect(app.mode==Mode::Protocol&&app.supportId==ProtocolId::Frenzy,"support hotkey");
        tap(SDLK_ESCAPE);app.player=Faction::Seawall;
    }
    void inputSafety(){
        int failures=0;
        auto check=[&](bool ok,const char* why){
            if(!ok){++failures;std::cerr<<"FAIL "<<why<<"\n";}
        };
        start();
        auto& g=app.sim();
        tap(SDLK_I);tap(SDLK_Q);
        auto* factory=g.first(0,K::Barracks);
        int balance=g.sides[0].cash;
        auto ticket=control(Op::Cancel);
        click(ticket.center());
        check(factory->queue.size()==1&&g.sides[0].cash==balance&&app.current()==factory,
            "inspecting a production ticket should locate the producer and keep its paid order");
        if(factory->queue.empty())tap(SDLK_Q);
        app.choose({g.spawn(0,K::Tank,{-20,5})});tap(SDLK_A);
        ticket=control(Op::Cancel);
        click(ticket.center(),SDL_BUTTON_RIGHT);
        check(app.mode==Mode::Normal&&factory->queue.size()==1&&g.sides[0].cash==balance,
            "right click must exit targeting before refunding a ticket");
        tap(SDLK_ESCAPE);
        if(app.popup())tap(SDLK_ESCAPE);
        auto* engineer=g.first(0,K::Engineer);
        if(!engineer)engineer=g.find(g.spawn(0,K::Engineer,{-21,8}));
        app.choose({engineer->id});app.setView({-13,-6},28);app.render();
        tap(SDLK_F);click(app.view.project({-10,-9}));
        check(app.mode==Mode::Engineering&&engineer->order.type!=Act::Engineer,
            "a missed engineer target should allow an immediate retry");
        app.cancelMode();
        auto edge=app.view.area.right();
        auto* a=g.find(g.spawn(0,K::Rifle,app.view.world({edge-31,360})));
        auto* b=g.find(g.spawn(0,K::Rifle,app.view.world({edge+34,360})));
        app.move({edge-58,310});app.click(SDL_BUTTON_LEFT,false);
        app.move({edge+75,406});app.release(SDL_BUTTON_LEFT);
        auto contains=[&](Id id){return std::find(app.selected.begin(),app.selected.end(),id)!=app.selected.end();};
        check(contains(a->id)&&!contains(b->id),"box dragged onto the sidebar selected hidden units");
        app.choose({a->id});app.setView({-13,-6},28);
        key(SDLK_LSHIFT,true);key(SDLK_RSHIFT,true);key(SDLK_LSHIFT,false);
        check(app.shift,"releasing one Shift while holding the other lost queue modifier");
        key(SDLK_RSHIFT,false);
        app.move({300,350});app.click(SDL_BUTTON_LEFT,false);app.move({440,391});
        app.click(SDL_BUTTON_RIGHT,false);app.release(SDL_BUTTON_RIGHT);app.release(SDL_BUTTON_LEFT);
        check(app.selected==Group{a->id}&&a->order.type==Act::Idle,"right-click during box drag should cancel without orders");
        if(failures)throw std::runtime_error("input safety checks: "+std::to_string(failures));
    }
    void buildingAndHotkeys(){
        app.largeMap=false;app.mist=true;app.start();auto& g=app.sim();g.difficulty=-1;
        tap(SDLK_F);advance(3.5f);
        auto* hq=g.first(0,K::Base);
        app.choose({g.first(0,K::Tank)->id});auto squad=app.selected;
        tap(SDLK_B);tap(SDLK_W);
        int balance=g.sides[0].cash;
        expect(hq&&hq->queue.size()==1,"early siting test needs a paid order");
        app.setView({29,-12},28);auto battle=app.view;
        tap(SDLK_KP_ENTER);
        expect(app.mode==Mode::Site&&app.placement==K::Refinery,"Enter should allow siting during prebuild");
        click(app.view.project(hq->p));
        expect(app.mode==Mode::Site&&g.sides[0].cash==balance,"invalid reservation should keep aim and funds");
        click(app.view.project(g.arena.mines[0].pad));
        expect(app.mode==Mode::Normal&&app.selected==squad&&app.view.center==battle.center,"reserve then return to the front");
        advance(12);
        expect(g.built(0,K::Refinery)&&g.sides[0].cash==balance&&app.selected==squad,"reservation must place once, keep selection and not double charge");
        tap(SDLK_B);tap(SDLK_Q);tap(SDLK_Q);
        expect(app.mode==Mode::Site,"second press on pending structure should open siting");
        app.home();P plant=World::invalid;
        for(int z=-11;z<12&&plant==World::invalid;++z)for(int x=-12;x<13;++x){
            auto at=hq->p+P{float(x),float(z)};
            if(g.site(0,K::Plant,at).empty()&&app.battlefieldAt(app.view.project(at))){plant=at;break;}
        }
        expect(plant!=World::invalid,"power footprint");
        click(app.view.project(plant));chord({SDLK_LCTRL},SDLK_BACKSPACE);
        tap(SDLK_Q);advance(18);
        expect(!g.first(0,K::Plant)&&app.finished(K::Plant),"replacement order must not inherit a cancelled reservation");
        tap(SDLK_RETURN);key(SDLK_LALT,true);
        P nearby=World::invalid;
        for(int z=-9;z<10&&nearby==World::invalid;++z)for(int x=-9;x<10;++x){
            P probe=plant+P{float(x),float(z)};
            if(close(plant,probe,4)&&!g.site(0,K::Plant,probe).empty()&&app.battlefieldAt(app.view.project(probe))){nearby=probe;break;}
        }
        expect(nearby!=World::invalid,"blocked near footprint");
        click(app.view.project(nearby));key(SDLK_LALT,false);
        expect(g.first(0,K::Plant)&&close(g.first(0,K::Plant)->p,nearby,6),"Alt must snap only to a nearby legal site");
        start();auto& battle2=app.sim();tap(SDLK_I);
        auto* barracks=battle2.first(0,K::Barracks);
        auto before=battle2.sides[0].cash;
        chord({SDLK_LSHIFT},SDLK_Q);tap(SDLK_W);
        app.render();
        auto card=std::find_if(app.buttons.begin(),app.buttons.end(),[](auto& b){return b.op==Op::Buy&&b.a==ix(K::Rifle);});
        expect(card!=app.buttons.end(),"missing card");
        key(SDLK_LSHIFT,true);click(card->rect.center(),SDL_BUTTON_RIGHT);key(SDLK_LSHIFT,false);
        expect(barracks->queue.size()==1&&barracks->queue.front().kind==K::Rocket&&battle2.sides[0].cash==before-rule(K::Rocket).cost,
               "batch refund must only remove the chosen kind");
        app.start(false,false,false,false,false,false,true);
        tap(SDLK_U);chord({SDLK_LCTRL},SDLK_T);
        expect(app.sim().count(0,K::Bombard,true)>app.sim().count(0,K::Bombard)&&app.sim().autoReinforce[0],
            "tenth production key must remain available alongside blitz resupply");
    }
    void simultaneousSites(){
        app.largeMap=false;app.mist=true;app.start();auto& g=app.sim();g.difficulty=-1;
        tap(SDLK_F);advance(3.5f);tap(SDLK_B);tap(SDLK_Q);
        chord({SDLK_LSHIFT},SDLK_B);tap(SDLK_W);
        auto* base=g.first(0,K::Base);
        expect(base&&base->queue.size()==2,"both construction lanes must run");
        auto pick=[&](P avoid){
            for(int z=-13;z<=13;z++)for(int x=-14;x<=14;x++){
                auto p=base->p+P{float(x),float(z)};
                if(!close(avoid,p,11)&&g.site(0,K::Plant,p).empty()&&g.site(0,K::Turret,p).empty()&&
                   app.battlefieldAt(app.view.project(p)))return p;
            }
            throw std::runtime_error("expected two construction sites");
        };
        chord({SDLK_LCTRL},SDLK_RETURN);app.render();auto one=pick(World::invalid);
        expect(app.placement==K::Plant,"main lane hotkey");click(app.view.project(one));
        chord({SDLK_LSHIFT},SDLK_RETURN);app.render();
        expect(app.placement==K::Turret,"defense lane hotkey");
        click(app.view.project(one));
        expect(app.mode==Mode::Site&&app.sites.size()==1,"defense planning must respect a reserved footprint");
        auto two=pick(one);click(app.view.project(two));
        expect(app.sites.size()==2,"independent reservations on both lanes");
        chord({SDLK_LCTRL},SDLK_RETURN);tap(SDLK_ESCAPE);
        expect(app.sites.size()==2,"cancelling an edit should keep the previous position");
        g.spawn(0,K::Tank,one);
        advance(13);
        expect(g.built(0,K::Turret)&&!g.first(0,K::Plant)&&app.finished(K::Plant)&&app.sites.empty(),
               "a blocked pin should keep its paid job and allow the other lane to deploy");
        int funds=g.sides[0].cash;tap(SDLK_RETURN);app.render();click(app.view.project(pick(two)));
        expect(g.first(0,K::Plant)&&g.sides[0].cash==funds,"manual recovery after a blocked pin");
    }
    void tutorial(){
        const bool capture=SDL_getenv("TIDEFORGE_HUD_CAPTURE");
        auto show=[&](const char* name){
            app.move({-10,-10});
            if(capture)app.capture(std::string(name)+".png");else app.render();
        };
        auto waitFor=[&](Lesson next,int limit=500){
            for(int i=0;i<limit&&int(app.lesson->step)<int(next)&&app.sim().winner<0;i++)advance(.05f);
            if(app.lesson->step!=next){
                std::cerr<<"tutorial step "<<int(app.lesson->step)<<" expected "<<int(next)<<" at tick "<<app.sim().frame<<"\n";
                show("lesson-blocked");throw std::runtime_error("lesson did not progress");
            }
        };
        app.rivalMode=arena::Rival::Helm;app.liveTesting=true;app.largeMap=true;app.mist=false;
        app.startFunds=16345;app.player=Faction::Gale;app.enemy=Faction::Seawall;app.autoRecord=true;
        show("lesson-menu");click(control(Op::Tutorial).center());
        expect(app.lesson&&app.page==Page::Match&&!app.duel&&app.sim().difficulty==-1&&app.sim().mist&&
            !app.sim().arena.large&&app.sim().sides[0].cash==4000,"lesson must isolate opponent, funds, recorder and map");
        show("lesson-start");
        click(control(Op::LessonFold).center());expect(app.lesson->folded,"fold lesson panel");
        click(control(Op::LessonFold).center());click(control(Op::LessonTips).center());show("lesson-hint");
        click(control(Op::LessonTips).center());
        auto deploy=[&]{
            click(app.view.project(app.sim().first(0,K::MCV)->p,1));tap(SDLK_F);waitFor(Lesson::Mine,90);
        };
        deploy();
        tap(SDLK_B);tap(SDLK_Q);tap(SDLK_SPACE);tap(SDLK_F2);
        expect(!app.popup()&&app.lesson&&app.sim().sides[0].cash==4000&&app.sim().first(0,K::Base)->queue.empty(),
            "tutorial checkpoint must undo a wrong purchase without touching save slots");
        auto structure=[&](SDL_Keycode shortcut,Lesson next){
            tap(SDLK_B);tap(shortcut);advance(.1f);tap(SDLK_RETURN);app.render();
            expect(app.mode==Mode::Site,"tutorial plan mode");
            auto spot=app.lesson->objective(app.sim());
            expect(app.battlefieldAt(app.view.project(spot)),"lesson suggests a hidden location");
            if(app.lesson->step==Lesson::Mine&&capture){
                app.move(app.view.project(spot));app.capture("lesson-mine.png");
            }
            click(app.view.project(spot));expect(!app.sites.empty(),"lesson early placement blocked");
            waitFor(next);
        };
        structure(SDLK_W,Lesson::Power);structure(SDLK_Q,Lesson::Barracks);
        expect(app.sim().sides[0].earned>=250,"teaching must require a real ore delivery");
        structure(SDLK_E,Lesson::Infantry);tap(SDLK_I);tap(SDLK_Q);tap(SDLK_Q);
        show("lesson-training");waitFor(Lesson::Engineer);chord({SDLK_LCTRL},SDLK_A);
        waitFor(Lesson::Capture);
        show("lesson-station");
        click(control(Op::LessonFocus).center());app.render();
        auto station=app.lesson->objective(app.sim());
        auto* engineer=app.current();
        expect(engineer&&engineer->kind==K::Engineer&&app.battlefieldAt(app.view.project(station)),"focus should show engineer and target");
        click(app.view.project(station,1),SDL_BUTTON_RIGHT);
        expect(engineer->order.type==Act::Engineer,"engineer should be able to click station");
        waitFor(Lesson::Protocol,1000);
        tap(SDLK_F9);tap(SDLK_RETURN);if(app.popup())tap(SDLK_ESCAPE);
        waitFor(Lesson::Group);tap(SDLK_F2);chord({SDLK_LCTRL},SDLK_1);waitFor(Lesson::Advance);
        tap(SDLK_1);tap(SDLK_A);show("lesson-orders");
        click(app.miniPoint(app.lesson->assembly));waitFor(Lesson::Assault,1050);
        show("lesson-attack");tap(SDLK_F2);tap(SDLK_A);click(app.miniPoint(app.sim().arena.bases[1]));
        bool contact=false;
        for(int i=0;i<1600&&app.sim().winner<0;++i){
            advance(.05f);
            if(!contact&&app.lesson->spotted){
                contact=true;
                expect(app.view.area.contains(app.view.project(app.sim().arena.bases[1])),"first enemy contact off screen");
                show("lesson-contact");
            }
        }
        expect(contact,"tutorial must reveal its final objective");
        show("lesson-end");expect(app.popup()&&app.sim().winner==0,"starter squad must be able to win");
        std::cout<<"Tutorial completed at tick "<<app.sim().frame<<", cash earned "<<app.sim().sides[0].earned<<".\n";
        tap(SDLK_RETURN);
        expect(!app.lesson&&app.front==FrontPanel::Setup&&app.page==Page::Menu&&app.startFunds==16345&&
            app.player==Faction::Gale&&app.rivalMode==arena::Rival::Helm&&app.autoRecord&&app.largeMap&&!app.mist,
            "lesson should preserve user skirmish settings");
        tap(SDLK_ESCAPE);tap(SDLK_T);tap(SDLK_SPACE);click(control(Op::Menu).center());tap(SDLK_RETURN);
        expect(app.page==Page::Menu&&!app.lesson&&!app.duel,"tutorial exit leaked mode");
        app.rivalMode=arena::Rival::Native;app.liveTesting=false;app.start();
        expect(app.sim().difficulty>=0&&app.sim().sides[0].cash==16345,"ordinary skirmish after tutorial");
    }
    void run(){inputSafety();buildingAndHotkeys();simultaneousSites();production();parallelProduction();remoteBuild();groups();reinforcements();tacticalMap();alerts();routes();armySelection();guide();queuePages();miningFlag();impossibleMenu();opponentFeed();protocols();focusPanel();captureAlert();lastSale();}
};
}
int main(int argc,char** argv){
    SDL_SetMainReady();CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    if(!SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS))return 1;
    bool compact=argc>=3&&std::string_view(argv[2])=="--compact";
    bool wide=argc>=3&&std::string_view(argv[2])=="--wide";
    auto* w=SDL_CreateWindow("Command tests",compact?1024:wide?1920:1440,compact?768:wide?1080:900,SDL_WINDOW_HIDDEN|SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if(!w)return 2;
    int rc=0;
    try{
        int x=0,y=0;SDL_GetWindowSizeInPixels(w,&x,&y);
        Renderer output(SDL_GetPointerProperty(SDL_GetWindowProperties(w),SDL_PROP_WINDOW_WIN32_HWND_POINTER,nullptr),x,y);
        App app(output,w,true);app.edges=false;
        if(argc>=2&&std::string_view(argv[1])=="--tutorial")Player{app}.tutorial();
        else Player{app}.run();
        std::cout<<"Command checks passed.\n";
    }catch(const std::exception& e){std::cerr<<"Command checks failed: "<<e.what()<<"\n";rc=1;}
    SDL_DestroyWindow(w);SDL_Quit();CoUninitialize();return rc;
}
