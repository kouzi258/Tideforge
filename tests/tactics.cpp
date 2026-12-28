#include "game.hpp"
#include <iostream>
#include <memory>
#include <stdexcept>
using namespace forge;
namespace {
int failures=0;
void expect(bool ok,const char* why){
    std::cout<<(ok?"ok   ":"FAIL ")<<why<<"\n";
    failures+=!ok;
}
auto startGame(int level=3,bool large=false){
    auto g=std::make_unique<Game>(level,true,false,false,large);
    g->entities.clear();g->begin();g->noExhibition=true;
    g->frame=20*400;g->clock=400;
    g->sides[0].cash=g->sides[1].cash=0;
    return g;
}
void run(Game& g,int seconds){
    g.refresh();g.visibility();
    for(int i=0;i<20*seconds&&g.winner<0;i++){g.tick();g.sounds.clear();}
}
void islandSearch(int level,int index){
    auto g=startGame(level,true);
    g->spawn(0,K::Refinery,g->arena.mines[index].pad);
    g->spawn(1,K::Base,g->arena.bases[1]);
    g->spawn(1,K::Airfield,{174,-38});
    for(int i=0;i<4;i++)g->spawn(1,K::Gunship,g->arena.bases[0]+P{float(i*2),1});
    run(*g,0);
    if(g->canSee(1,g->arena.mines[index].pad)||!g->canSee(1,g->arena.bases[0]))throw std::runtime_error("bad fog setup");
    run(*g,190);
    std::cout<<"L"<<level<<" mine "<<index<<" winner "<<g->winner<<" elapsed "<<g->clock-400<<" ";
    expect(g->winner==1,"air patrols locate the surviving isolated mine");
}
void huntFromOpening(int level,bool unpack){
    auto g=std::make_unique<Game>(level,true,false,false,true);
    g->noExhibition=true;
    auto rig=g->first(0,K::MCV)->id;
    P goal=unpack?P{-122,129}:P{-120,158};
    if(!g->give(Group{rig},{Act::Move,goal}))throw std::runtime_error("legal island move");
    bool deployed=false,patrol=false;
    for(int i=0;i<20*1050&&g->winner<0;i++){
        g->tick();g->sounds.clear();
        if(i%20)continue;
        auto* vehicle=g->find(rig);
        if(unpack&&!deployed&&vehicle&&vehicle->ready()&&vehicle->kind==K::MCV&&close(vehicle->p,goal,2))
            deployed=g->use(rig);
        patrol|=g->count(1,K::Gunship)>0||g->count(1,K::Cruiser)>0||g->count(1,K::Bomber)>0;
    }
    std::cout<<"Island from opening L"<<level<<" victory "<<g->winner<<" after "<<int(g->clock)
             <<" search="<<g->brain.visited<<" patrol="<<patrol<<"\n";
    if((unpack&&!deployed)||g->winner<0){
        std::cout<<"deployed "<<deployed<<" reports "<<g->brain.sites.size()<<" last goal "<<g->brain.core.x<<","<<g->brain.core.z<<" index="<<g->brain.searchIndex[1]<<" units ";
        for(auto& u:g->entities)if(u.alive&&(command(u.kind)||u.kind==K::Gunship||u.kind==K::Bomber))std::cout<<ix(u.kind)<<"@"<<int(u.p.x)<<","<<int(u.p.z)<<"->"<<int(u.order.dest.x)<<","<<int(u.order.dest.z)<<" ";std::cout<<"\n";
    }
    expect((!unpack||deployed)&&patrol&&g->winner==1,"paid patrol finds the relocated HQ in a normal skirmish");
}
void deception(){
    auto g=startGame();
    g->spawn(0,K::Base,g->arena.bases[0]);
    g->spawn(1,K::Base,g->arena.bases[1]);
    g->spawn(1,K::Plant,{48,-10});
    g->spawn(1,K::Factory,{36,-22});
    for(int i=0;i<5;i++)g->spawn(0,K::Rifle,{28.f-1.3f*(i%3),-11.f+1.2f*(i/3)});
    // A forward observer can see the anti-armour line behind the decoys.
    g->spawn(1,K::Scout,{22,-17});
    for(int i=0;i<6;i++)g->spawn(0,K::Rocket,{17.f-1.25f*(i%2),-11.f+1.5f*(i/2)});
    run(*g,0);
    int spotted=0;
    for(auto& u:g->entities)if(!u.side&&u.kind==K::Rocket&&g->hasIntel(1,u))++spotted;
    if(spotted<5)throw std::runtime_error("screen must be visible");
    run(*g,2);
    expect(g->built(1,K::Base)&&!g->count(1,K::MCV)&&!g->brain.roller,
        "a visible rocket ambush prevents a baited rollout");
}
void factoryTheft(){
    auto g=startGame();
    g->spawn(0,K::Base,g->arena.bases[0]);
    g->spawn(1,K::Base,g->arena.bases[1]);
    g->spawn(1,K::Plant,{48,-11});
    const Id factory=g->spawn(1,K::Factory,{35,11});
    // First contact is a decoy at the HQ. The second is the capture team.
    g->spawn(0,K::Tank,{23,-11});
    auto thief=g->spawn(0,K::Engineer,{24,10});
    for(int i=0;i<5;++i)g->spawn(1,K::Rifle,{29.f+1.35f*i,1.f});
    run(*g,0);
    if(!g->give(Group{thief},{Act::Engineer,{35,11},factory}))throw std::runtime_error("capture order");
    run(*g,13);
    expect(g->find(factory)&&g->find(factory)->side==1&&!g->find(thief),"a diversion cannot pull all nearby guards off a vulnerable factory");
}
void borderSearch(){
    auto g=startGame(-1,true);
    g->spawn(0,K::MCV,{-276,174});
    g->spawn(1,K::Base,g->arena.bases[1]);
    auto lead=g->spawn(1,K::Gunship,g->arena.bases[0]);
    auto wing=g->spawn(1,K::Gunship,g->arena.bases[0]+P{4,0});
    run(*g,0);g->brain.visited=true;
    int rim[2]={};bool sides[2][4]={};
    for(int j=0;j<12;++j)for(int role:{0,1}){
        auto p=g->searchSectorAI(*g->find(role?wing:lead));
        if(p!=World::invalid&&std::abs(p.x)>g->arena.halfX-16&&std::abs(p.z)>g->arena.halfZ-16){
            ++rim[role];
            sides[role][int(p.x>0)*2+int(p.z>0)]=true;
        }
    }
    for(int role:{0,1})expect(rim[role]>=4&&rim[role]<10&&
        std::all_of(sides[role],sides[role]+4,[](bool b){return b;}),
        "coastal search must cover four corners and still inspect the interior");
}
void lastCaptures(){
    for(bool swap:{false,true}){
        auto g=startGame(-1);
        const auto west=g->spawn(0,K::Plant,{-36,11});
        const auto east=g->spawn(1,K::Plant,{36,-11});
        const auto a=g->spawn(0,K::Engineer,{32,-11});
        const auto b=g->spawn(1,K::Engineer,{-32,11});
        run(*g,0);
        if(!g->give(Group{a},{Act::Engineer,{36,-11},east})||
           (swap&&!g->give(Group{b},{Act::Engineer,{-36,11},west})))
            throw std::runtime_error("last site capture setup");
        run(*g,5);
        if(swap)expect(g->winner<0&&g->find(west)->side==1&&g->find(east)->side==0&&
                        g->holdingCount(0)==1&&g->holdingCount(1)==1,
                        "a simultaneous exchange of last sites must not award an intermediate victory");
        else expect(g->winner==0&&g->find(east)->side==0&&g->holdingCount(1)==0,
                    "capturing the last eligible building ends the match");
    }
}
void blackout(){
    auto g=startGame(-1);
    g->spawn(0,K::Base,g->arena.bases[0]);
    auto b=g->spawn(1,K::Base,g->arena.bases[1]);
    auto plant=g->spawn(1,K::Plant,{48,-11});
    g->spawn(1,K::Refinery,g->arena.mines[1].pad);
    g->spawn(1,K::Factory,{36,-23});
    g->spawn(1,K::Turret,{25,-12});
    g->spawn(1,K::Sam,{25,-22});
    g->sides[1].cash=rule(K::Academy).cost;
    run(*g,0);
    if(!g->train(1,K::Academy,b))throw std::runtime_error("T2 setup");
    run(*g,42);g->hit(plant,0,0,Hit::Cannon,100000);
    g->difficulty=3;run(*g,0);
    if(g->sides[1].online())throw std::runtime_error("expected brownout");
    run(*g,22);
    expect(g->sides[1].online()&&g->built(1,K::Plant),"break the unpowered research lock and restore tower power");
}
}
int main(){
    try{
        for(int level:{0,1,2,3})for(int mine:{7,13})islandSearch(level,mine);
        for(int level:{0,1,2,3})for(bool unpack:{true,false})huntFromOpening(level,unpack);
        deception();factoryTheft();lastCaptures();blackout();borderSearch();
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 2;}
    return failures?1:0;
}
