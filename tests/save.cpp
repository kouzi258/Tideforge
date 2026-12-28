#include "save.hpp"
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace forge;
namespace fs=std::filesystem;
namespace {
void check(bool condition,const char* what){if(!condition)throw std::runtime_error(what);}
void step(Game& g,int count){while(count--){g.tick();g.sounds.clear();}}
BookMark camera(){BookMark v;v.centre={12,-15};v.zoom=16;v.speed=2;v.production=2;v.largeRadar=true;return v;}
void continuity(){
    for(int mode=0;mode<=6;++mode){
        bool big=mode%2==0;
        Game g(3,true,false,mode>0,big,mode==2,mode==3,Faction::Gale,Faction::Seawall,mode==4,mode==5);
        if(!mode)check(g.use(1),"deploy");
        g.begin();step(g,mode==2?2378:374);
        auto m=camera();
        if(auto* b=g.first(0,K::Base)){
            b->groups=0x202;
            m.selected={b->id};
            if(mode==0)check(g.train(0,K::Plant),"new construction");
        }
        g.brain.coastLeg={14,6};
        auto bytes=packSave(g,m);
        auto loaded=unpackSave(bytes);
        check(loaded.game&&loaded.book.largeRadar&&loaded.book.selected==m.selected&&loaded.book.centre==m.centre,"command state");
        auto& copy=*loaded.game;
        check(copy.brain.coastLeg==g.brain.coastLeg,"shoreline search progress");
        check(copy.arena.large==big&&copy.factions[0]==g.factions[0],"map or faction");
        check(g.fog==copy.fog&&g.opponentFog==copy.opponentFog&&g.littoral.walk==copy.littoral.walk,"fog or navigation");
        check(bytes==packSave(copy,loaded.book),"snapshot changed on load");
        for(int i=0;i<4;i++){
            step(g,155);step(copy,155);
            check(packSave(g,m)==packSave(copy,loaded.book),"battle diverged after resume");
        }
    }
}
void logistics(){
    Game g(-1,true,false,false,true,false,false,Faction::Seawall,Faction::Gale);
    g.begin();
    Id truck=g.spawn(0,K::Hauler,{128,34});
    g.find(truck)->cargo=220;
    check(g.use(truck),"relay");
    Id soldier=g.spawn(0,K::Rifle,{143,26});g.visibility();
    check(g.use(soldier,{145,26}),"fort");step(g,50);
    auto carrier=g.find(soldier);
    check(!carrier&&g.houses.back().side==0,"fort occupancy");
    auto id=g.spawn(0,K::Tank,{138,19});
    g.give(Group{id},{Act::Move,{112,20}});
    g.give(Group{id},{Act::Patrol,{120,25}},true);
    check(g.use(id),"tank weapon");
    g.shots.push_back({id,0,0,{138,19},{132,23},g.clock,1.1f,Hit::HE,75,2});
    g.rains.push_back({0,1,{137,19},g.clock,false,1});
    g.zones.push_back({0,1,{117,30},g.clock,g.clock+6,g.clock+.5f});
    auto data=packSave(g,camera());auto l=unpackSave(data);
    check(l.game&&l.game->find(truck)->anchored&&l.game->find(truck)->cargo==220,"relay load");
    check(l.game->find(id)->alternate&&l.game->houses.back().passengers.front()==soldier,"alternate or passengers");
    step(*l.game,240);step(g,240);
    check(packSave(g,camera())==packSave(*l.game,l.book),"pending operations diverged");
    for(size_t cut:{size_t(0),size_t(2),size_t(14),data.size()-1})
        check(!unpackSave(std::span(data).first(cut)).game,"accepted truncated save");
    data[data.size()/2]^=0x42;check(!unpackSave(data).game,"accepted corrupted save");
    data.front()^=1;check(!unpackSave(data).game,"accepted foreign save");
}
void slot(){
    const auto path=fs::path(L"test-saves")/L"回档验证.tfs";
    Game g(1,true,false,false,true);g.begin();step(g,2);
    check(writeSave(path,g,camera(),true),"write slot");
    auto info=readSummary(path);
    check(info.state==SlotState::Ready&&info.large&&info.frame==2,"summary");
    step(g,120);check(!writeSave(path,g,camera(),false)&&readSummary(path).frame==2,"overwrite without consent");
    check(writeSave(path,g,camera(),true)&&readSave(path).game,"replace slot");
    auto bytes=packSave(g,camera());bytes.back()^=1;
    {std::ofstream out(path,std::ios::binary);out.write((const char*)bytes.data(),bytes.size());}
    check(readSummary(path).state==SlotState::Invalid&&!readSave(path).game,"broken file");
    fs::remove(path);
    check(readSummary(path).state==SlotState::Empty,"missing file");
}
}
int main()try{
    continuity();logistics();slot();std::cout<<"save tests passed\n";
}catch(std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
