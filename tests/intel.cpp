#include "game.hpp"
#include "save.hpp"
#include <memory>
#include <iostream>
#include <stdexcept>
#include <string_view>

using namespace forge;
static void expect(bool v,const char* reason){if(!v)throw std::runtime_error(reason);}
static auto field(){
    auto g=std::make_unique<Game>(-1,true);
    for(auto& e:g->entities)e.alive=false;
    g->spawn(0,K::Base,{-62,-24});g->spawn(1,K::Base,{62,24});
    g->refresh();g->visibility();g->begin();
    return g;
}
static void observe(int side){
    auto g=field();
    std::vector<SimEvent> events;g->audit=&events;
    P origin{-31,-4},site{-5,-4};
    Id shell=g->spawn(side,K::Bombard,origin);
    Id tank=g->spawn(side,K::Tank,origin+P{0,3});
    Id target=g->spawn(1-side,K::Factory,site);
    g->refresh();g->visibility();
    auto gun=[&]()->Entity&{return *g->find(shell);};
    expect(!g->hasIntel(side,*g->find(target))&&!g->sighting(side,target),"unexplored building revealed");
    expect(!g->blindFire(gun()),"blind fire at unknown site");
    Id scout=g->spawn(side,K::Scout,site+P{3,0});
    g->refresh();g->visibility();
    expect(g->sighting(side,target)&&!g->sighting(side,target)->hidden&&!g->silhouette(side,site),"visible observation");
    expect(g->give(Group{shell},{Act::Attack,site,target})==1,"attack visible structure");
    g->find(scout)->alive=false;g->refresh();g->visibility();
    expect(g->silhouette(side,site)&&g->silhouette(side,site)->kind==K::Factory,"no fog memory");
    gun().shot=5;g->tick();
    expect(gun().order.type==Act::Ground&&!gun().order.target&&gun().order.memory==target&&gun().order.dest==site,"ground fallback");
    expect(g->sell(target),"hidden sale");
    g->visibility();
    expect(!g->find(target)&&g->silhouette(side,site),"invisible sale leaked");
    Order marked{Act::Ground,site};marked.memory=target;
    expect(g->give(Group{shell,tank},marked)==1,"direct unit attacked ghost");
    expect(g->give(Group{shell},{Act::Idle})==1,"stop");
    gun().shot=0;gun().turret=angle(site-origin);
    expect(!g->blindFire(gun()),"stop did not suppress automatic shells");
    expect(g->give(Group{shell},{Act::Hold})==1,"hold");
    Id friendly=g->spawn(side,K::Rifle,site+P{.5f,0});
    expect(!g->blindFire(gun()),"friendly splash");
    g->find(friendly)->alive=false;
    expect(g->blindFire(gun())&&gun().shot>0,"automatic shell did not fire");
    expect(std::any_of(events.begin(),events.end(),[&](auto& e){return std::string_view(e.event)=="blind_fire"&&e.actor==shell&&e.at==site;}),"no audit event");
    expect(g->give(Group{shell},marked)==1,"explicit remembered shot");
    g->spawn(side,K::Scout,site+P{4,1});g->refresh();g->visibility();
    expect(!g->sighting(side,target)&&!g->silhouette(side,site),"rescout empty lot");
    g->tick();
    expect(gun().order.type!=Act::Ground&&!g->blindFire(gun()),"automatic fire did not stop");
    expect(g->give(Group{shell},{Act::Ground,site})==1,"manual force fire regressed");
}
static void simultaneousLoss(){
    auto g=field();P spot{-4,-4};
    Id gun=g->spawn(0,K::Bombard,spot+P{-24,0});
    Id target=g->spawn(1,K::Factory,spot);
    Id scout=g->spawn(0,K::Scout,spot+P{4,0});
    g->refresh();g->visibility();
    expect(g->give(Group{gun},{Act::Attack,spot,target})==1,"focus target");
    g->find(scout)->alive=false;g->refresh();g->visibility();
    expect(g->sell(target),"sell after sight loss");
    g->tick();
    const auto& o=g->find(gun)->order;
    expect(o.type==Act::Ground&&!o.target&&o.memory==target&&o.dest==spot,"hidden sale cancelled focused artillery");
}
static void relocation(){
    auto g=field();
    P spot{0,0};
    Id base=g->spawn(1,K::Base,spot);
    auto scout=g->spawn(0,K::Scout,spot+P{-6,0});
    g->refresh();g->visibility();g->find(scout)->alive=false;
    auto* e=g->find(base);e->kind=K::MCV;e->p={22,0};
    g->refresh();g->visibility();
    expect(g->silhouette(0,spot)&&!g->silhouette(0,e->p),"fog followed a moving MCV");
    g->spawn(0,K::Scout,{26,0});g->refresh();g->visibility();
    expect(!g->sighting(0,base),"confirmed mobile MCV did not retire stale building");
}
static void sales(){
    auto g=field();
    Id yard=g->first(0,K::Base)->id;
    expect(g->train(0,K::Plant,yard),"power kit");
    auto cash=g->sides[0].cash;
    auto expected=rule(K::MCV,g->factions[0]).cost/2+rule(K::Plant).cost;
    expect(g->sell(yard)&&g->sides[0].cash==cash+expected,"hq refund");
    expect(!g->sell(yard)&&g->holdingCount(0)==0,"double sale");
    g->tick();expect(g->winner==1,"sale of last holding");
    g=field();
    Id tower=g->spawn(1,K::Turret,{-1,0});
    g->spawn(0,K::Tank,{-7,0});
    auto* b=g->find(tower);b->hp=.14f*b->maxHealth();b->lastHit=g->clock;
    g->refresh();g->visibility();
    int initial=g->sides[1].cash,refund=b->saleValue();
    g->salvageAI();expect(!g->find(tower)&&g->sides[1].cash==initial+refund,"native emergency sale");
    expect(g->sell(g->first(1,K::Base)->id),"sell base");
    auto finalTower=g->spawn(1,K::Turret,{-1,0});
    b=g->find(finalTower);b->hp=.09f*b->maxHealth();b->lastHit=g->clock;
    g->refresh();g->visibility();g->salvageAI();
    expect(g->find(finalTower),"AI sold its last building");
    for(auto& r:g->relays)expect(!g->sell(r.id),"neutral sale");
    g->blitz=true;
    int total=g->sides[1].cash;
    expect(g->sell(finalTower)&&g->sides[1].cash==total,"free unit refund");
}
int main()try{
    observe(0);observe(1);simultaneousLoss();relocation();sales();
    std::cout<<"OK visibility, blind fire, rescout, packing, sales\n";
}catch(const std::exception& e){std::cerr<<"intel: "<<e.what()<<'\n';return 1;}
