#include "game.hpp"
#include <iostream>
#include <memory>
#include <stdexcept>

using namespace forge;
namespace {
constexpr Faction wall=Faction::Seawall,wing=Faction::Gale;
void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
void tick(Game& g,int n){while(n-->0)g.tick();}
template<class F> void waitFor(Game& g,int n,F done,const char* msg){
    while(n-->0&&!done())g.tick();
    check(done(),msg);
}
auto lab(Faction a=wall,Faction b=wing){
    auto g=std::make_unique<Game>(-1,false,false,false,false,false,false,a,b);
    g->entities.clear();
    g->spawn(0,K::Base,{-36,11});g->spawn(1,K::Base,{36,-11});
    g->refresh();g->visibility();g->begin();
    return g;
}
void profiles(){
    for(auto blue:{wall,wing})for(auto red:{wall,wing})for(bool big:{false,true}){
        auto game=std::make_unique<Game>(-1,true,false,true,big,false,false,blue,red,true);
        auto& g=*game;
        check(g.heroes&&g.field&&g.joint&&g.arena.large==big,"hero start flags");
        for(int s:{0,1}){
            auto f=s?red:blue;
            auto* hero=g.first(s,K::Hero);
            check(hero&&hero->faction==f&&g.technology(s)==3&&g.count(s,K::Bomber)==1,"quick start roster");
            check(g.sides[s].online()&&g.grid.pass(hero->p)&&g.count(s,K::Hero,true)==1,"starter resources");
            check(g.first(s,K::Bomber)->flight==Flight::Ready&&g.first(s,K::Airfield),"starter flight");
            for(auto& u:g.entities)if(u.alive&&u.side==s)check(u.hp==rule(u.kind,f).hp&&u.faction==f,"side paint determines stats");
            for(int k=0;k<kinds;k++){
                K id=K(k);
                const auto& r=rule(id,f);check(&r==&g.roster(s,id),"catalogue mismatch");
                check(std::wstring_view(rule(id,wing).name)!=rule(id,wall).name,"missing faction name");
                if(militaryUnit(id)||id==K::Hauler||id==K::MCV){
                    check(rule(id,wing).hp<rule(id).hp&&rule(id,wing).speed>rule(id).speed,"Gale tradeoff lost");
                    if(r.hit!=Hit::None&&id!=K::Hero)check(rule(id,wing).baseDamage>rule(id).baseDamage,"weak wing attack");
                }
                for(int target=0;target<kinds;target++){
                    auto a=rule(K(target),rival(f)).armor;
                    auto h=weaponFor(id,a,f);
                    check(targets(id,K(target),f)==(baseHit(h,a,rawDamage(id,h,f))>0),"weapon table disagreement");
                }
                Entity attacker;attacker.faction=f;attacker.kind=id;attacker.side=1-s;
                for(float active:{0.f,2.f}){
                    attacker.skill=active;
                    check(!attacker.canCrush(*hero)&&!hero->canCrush(attacker),"hero crush bypass");
                }
            }
        }
        tick(g,20);check(g.winner==-1,"opening already lost");
    }
    auto game=lab(wing,wall);auto& g=*game;
    auto& a=*g.find(g.spawn(0,K::Tank,{-15,-6}));
    auto& b=*g.find(g.spawn(1,K::Tank,{-9,-6}));
    check(a.directHit(b)>b.directHit(a)&&a.spec().speed>b.spec().speed&&a.hp<b.hp,"live force stats");
    g.give(Group{a.id},{Act::Attack,b.p,b.id});
    g.give(Group{b.id},{Act::Attack,a.p,a.id});
    tick(g,12);
    check(b.hp==b.spec().hp-a.directHit(b)&&a.hp==a.spec().hp-b.directHit(a),"live faction payload");
    auto& captured=*g.find(g.spawn(1,K::Factory,{-22,6}));
    captured.hp*=.75f;g.refresh();
    Id engineer=g.spawn(0,K::Engineer,{-18,6});
    check(g.use(engineer,captured.p),"engineer task");
    tick(g,90);check(captured.side==0&&captured.faction==wing&&std::abs(captured.ratio()-.75f)<.0001f,"factory handover");
    std::cout<<"Opening: both maps, all four faction pairings, 94 profiles, impact and conversion OK\n";
}
void heroes(){
    for(auto f:{wall,wing}){
        auto game=lab(f,rival(f));auto& g=*game;
        g.sides[0].cash=22000;
        auto b=g.spawn(0,K::Barracks,{-30,-6}),b2=g.spawn(0,K::Barracks,{-29,3});
        g.spawn(0,K::Plant,{-41,6});g.refresh();
        check(!g.train(0,K::Hero,b),"hero unlocked at T1");
        g.spawn(0,K::Academy,{-43,12});g.refresh();
        check(!g.train(0,K::Hero,b),"hero unlocked at T2");
        Id tech=g.spawn(0,K::Lab,{-43,20});g.refresh();
        int funds=g.sides[0].cash;
        check(g.train(0,K::Hero,b)&&!g.train(0,K::Hero,b2),"parallel hero order");
        g.hit(tech,0,1,Hit::Bomb,5000);g.refresh();
        check(!g.count(0,K::Hero,true)&&g.sides[0].cash==funds,"lost hero order on tech loss");
        g.spawn(0,K::Lab,{-43,20});g.refresh();check(g.train(0,K::Hero,b2),"recruit after tech restoration");
        tick(g,402);
        auto* h=g.first(0,K::Hero);
        check(h&&h->faction==f&&h->crushLevel()==0&&crushThreshold(h->kind)==4,"live hero profile");
        check(!g.train(0,K::Hero,b),"duplicate on field");
        Id transport=g.spawn(0,K::Lift,h->p);
        check(g.board(Group{h->id},transport)==1,"hero refused boarding");
        tick(g,10);
        check(h->carrier==transport&&!g.train(0,K::Hero,b),"duplicate in transport");
        g.hit(transport,0,1,Hit::Missile,5000);g.refresh();
        check(g.train(0,K::Hero,b),"cannot replace dead hero");
    }
    for(auto f:{wall,wing})for(auto mover:{K::MCV,K::Siege,K::Hauler,K::Tank}){
        auto ptr=lab(f,rival(f));auto& g=*ptr;
        Id h=g.spawn(0,K::Hero,{-13,-6}),v=g.spawn(1,mover,{-19,-6});
        Entity& hero=*g.find(h);hero.shot=120;g.find(v)->shot=120;
        g.give(Group{h},{Act::Hold});
        check(g.give(Group{v},{Act::Crush,hero.p,h})==0,"accepted directed hero crush");
        g.hit(h,v,1,Hit::Crush,99999);
        g.give(Group{v},{Act::Move,{-6,-6}});tick(g,180);
        check(g.find(h)&&hero.ratio()==1&&g.sides[1].crushed==0&&g.find(v)->p.x>-10,"crush routing");
    }
    {
        auto ptr=lab();auto& g=*ptr;
        auto& h=*g.find(g.spawn(0,K::Hero,{-15,-6}));
        auto& ally=*g.find(g.spawn(0,K::Rifle,{-16,-4}));
        auto& enemy=*g.find(g.spawn(1,K::Tank,{-10,-6}));
        auto& distant=*g.find(g.spawn(0,K::Rifle,{-26,-5}));
        auto& flyer=*g.find(g.spawn(1,K::Lift,{-14,-5}));
        int before=ally.incoming(Hit::Auto,100);float hp0=enemy.hp;
        check(g.use(h.id)&&!g.use(h.id),"wall cooldown");
        check(h.shield==6&&ally.shield==6&&distant.shield==0&&ally.incoming(Hit::Auto,100)<before*.57f,"shield range");
        check(enemy.slowed>0&&enemy.hp==hp0-enemy.incoming(Hit::Rail,heroShock)&&flyer.ratio()==1,"shock effect");
        check(h.doubleShot()&&h.spec().hit==Hit::Rail,"hero dual rails");
        tick(g,7);
        check(enemy.hp<hp0-heroShock-200,"dual shot payload not applied");
        tick(g,115);check(h.shield==0&&h.cooldown>0,"shield expiry");
    }
    {
        auto ptr=lab(wing,wall);auto& g=*ptr;
        auto& h=*g.find(g.spawn(0,K::Hero,{-17,-6}));
        auto& enemy=*g.find(g.spawn(1,K::Tank,{-12,-6}));
        auto& other=*g.find(g.spawn(1,K::Rifle,{-10,-4.6f}));
        auto& friendly=*g.find(g.spawn(0,K::Medic,{-14,-5}));
        auto& flyer=*g.find(g.spawn(1,K::Gunship,{-10,-6}));
        auto& far=*g.find(g.spawn(1,K::Rifle,{-15,-2}));
        check(!g.use(h.id,enemy.p)&&!g.use(h.id,{35,10})&&!g.use(h.id,h.p)&&h.cooldown==0,"illegal dash spent energy");
        P arrival{-7,-6};
        g.mist=true;g.fog.fill(0);check(!g.use(h.id,arrival),"dash into fog");g.visibility();
        check(g.use(h.id,arrival)&&h.p==arrival&&!g.use(h.id,{-17,-6}),"dash or cooldown");
        check(enemy.hp==enemy.spec().hp-baseHit(Hit::Ion,enemy.spec().armor,heroSlash)&&enemy.marked==5&&!other.alive,"dash segment");
        check(friendly.ratio()==1&&flyer.ratio()==1&&far.ratio()==1,"friendly fire or height");
        check(h.spec().hit==Hit::Ion&&!h.doubleShot()&&h.cooldown==18,"Gale skill");
    }
    std::cout<<"Heroes: T3, one live/queued/embarked, replacement, armour, all rams, shield and dash OK\n";
}
void flights(){
    for(auto f:{wall,wing}){
        auto ptr=lab(f,rival(f));auto& g=*ptr;
        auto& pad=*g.find(g.spawn(0,K::Airfield,{-28,5}));
        auto& target=*g.find(g.spawn(1,K::Factory,{-6,-6}));
        auto& bomber=*g.find(g.spawn(0,K::Bomber,{-12,-6}));
        g.refresh();
        check(g.give(Group{bomber.id},{Act::Attack,target.p,target.id})==1,"bomber focus");
        waitFor(g,25,[&]{return bomber.emptyBomber();},"no ordnance fired");
        float strike=bomber.lastFire;
        check(g.shots.size()==1&&!g.use(bomber.id,target.p),"extra salvo on dry run");
        waitFor(g,200,[&]{return bomber.flight==Flight::Loading;},"never landed");
        check(bomber.home==pad.id&&bomber.p==g.runway(pad)&&bomber.altitude==padHeight(f)&&target.ratio()<1,"wrong runway or impact");
        tick(g,30);float progress=bomber.resupply;
        Id drain=g.spawn(0,K::Factory,{-29,19});g.refresh();tick(g,100);
        check(!g.sides[0].online()&&bomber.resupply==progress&&bomber.lastFire==strike,"blackout reload");
        g.sell(drain);pad.disarmed=4;tick(g,70);
        check(bomber.resupply==progress,"EMP reload");
        pad.disarmed=0;tick(g,89);check(bomber.emptyBomber(),"premature resupply");
        tick(g,1);check(bomber.flight==Flight::Takeoff&&!bomber.emptyBomber(),"reload duration");
        waitFor(g,220,[&]{return bomber.lastFire>strike;},"failed to repeat explicit attack after reload");
        check(bomber.flight==Flight::Return,"second round skipped runway");
        g.give(Group{bomber.id},{Act::Idle});
        tick(g,420);
        check(bomber.flight==Flight::Ready&&bomber.order.type==Act::Idle,"X interrupted service or ignored");
    }
    {
        auto ptr=lab();auto& g=*ptr;
        Entity& a=*g.find(g.spawn(0,K::Bomber,{-11,-6}));P aimAt{-4,-6};
        check(g.use(a.id,aimAt),"dry map initial sortie");
        tick(g,2);check(a.flight==Flight::Dropping,"cluster not started");
        g.give(Group{a.id},{Act::Idle});tick(g,800);
        check(a.flight==Flight::Stranded&&!g.use(a.id,aimAt)&&a.cooldown==0,"dry aircraft re-armed in sky");
        g.give(Group{a.id},{Act::Move,{-22,-8}});tick(g,67);
        check(close(a.p,{-22,-8},.7f),"dry aircraft cannot retreat");
        auto& airport=*g.find(g.spawn(0,K::Airfield,{-26,5}));airport.deploy=1;g.refresh();
        tick(g,5);check(!a.home,"chose unbuilt airport");
        waitFor(g,150,[&]{return a.flight==Flight::Loading;},"failed to divert to new airfield");
        tick(g,41);
        auto& alt=*g.find(g.spawn(0,K::Airfield,{-40,22}));g.refresh();
        g.hit(airport.id,0,1,Hit::Orbital,9999);g.refresh();tick(g,2);
        check(a.home==alt.id&&a.resupply==0&&a.emptyBomber(),"destroyed base granted ammo or no diversion");
        waitFor(g,200,[&]{return a.flight==Flight::Loading;},"failed diverted landing");
        auto& eng=*g.find(g.spawn(1,K::Engineer,{-35,22}));
        check(g.give(Group{eng.id},{Act::Engineer,alt.p,alt.id})==1,"no capture order");
        tick(g,88);
        check(alt.side==1&&a.flight==Flight::Stranded&&a.resupply==0&&!a.home,"enemy airfield refilled player bomber");
    }
    for(int pads:{1,2}){
        auto ptr=lab(wing,wing);auto& g=*ptr;
        g.spawn(0,K::Plant,{-41,6});
        auto& pad=*g.find(g.spawn(0,K::Airfield,{-34,2}));
        auto* alt=pads==2?g.find(g.spawn(0,K::Airfield,{-34,20})):nullptr;
        g.refresh();Group planes;
        for(int i=0;i<4;i++){
            Id id=g.spawn(0,K::Bomber,{-15,-6+4.f*i});planes.push_back(id);
            check(g.use(id,{-9,-6+4.f*i}),"cannot order group strikes");
        }
        int drops=0,ready=0;bool held=false,divided=false;
        for(int frame=0;frame<1100&&ready<4;frame++){
            g.tick();ready=0;int first=0,second=0;
            for(const auto& fx:g.effects)if(fx.kind==Fx::Fire&&fx.ammo==Hit::Bomb&&fx.begin==g.clock)++drops;
            for(Id id:planes){
                auto& u=*g.find(id);
                if(u.flight==Flight::Holding)held=true;
                if(u.flight==Flight::Ready&&u.lastFire>0)++ready;
                if(u.onPad()){if(u.home==pad.id)++first;else if(alt&&u.home==alt->id)++second;else check(false,"bad runway");}
            }
            if(first&&second)divided=true;
            check(first<=1&&second<=1,"runway overlap");
        }
        check(held&&ready==4&&drops==12&&(pads==1||divided),"queue did not drain, lost cluster, or ignored parallel airport");
    }
    std::cout<<"Bombers: full/cluster, abort, 6 s deck time, power, EMP, new/captured/destroyed field, two runways OK\n";
}
}
int main(){
    try{profiles();heroes();flights();}
    catch(const std::exception& e){std::cerr<<"Faction tests FAILED: "<<e.what()<<"\n";return 1;}
    return 0;
}
