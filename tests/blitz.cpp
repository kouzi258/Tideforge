#include "game.hpp"
#include "save.hpp"
#include <iostream>
#include <stdexcept>
using namespace forge;
void expect(bool pass,const char* detail){if(!pass)throw std::runtime_error(detail);}
int main()try{
    for(bool large:{false,true})for(Faction team:{Faction::Seawall,Faction::Gale}){
        auto battle=std::make_unique<Game>(-1,true,false,false,large,false,false,team,rival(team),false,false,true);
        auto& g=*battle;
        for(int s:{0,1}){
            expect(g.technology(s)==3&&g.sides[s].online(),"T3 and permanent power");
            expect(g.sides[s].pop==43&&g.holdingCount(s)==16,"full deployment");
            for(K k:{K::Base,K::Barracks,K::Factory,K::Depot,K::Airfield,K::Shipyard,K::Lab,K::Academy,K::Orbital,K::Pulse,K::Citadel,K::Sam,K::Bastion,K::Turret})
                expect(g.built(s,k),"missing facility");
            for(K k:{K::Hero,K::Carrier,K::Tender,K::Bombard,K::Siege,K::Interceptor,K::Bomber,K::Mechanic,K::Medic})
                expect(g.count(s,k)>0,"missing combat role");
            expect(!g.first(s,K::Hauler)&&!g.first(s,K::Refinery),"no miners");
            for(auto& e:g.entities)if(e.side==s){
                if(fixedWing(e.kind))expect(e.hangar>0,"missing runway");
                if(superweapon(e.kind))expect(e.cooldown>0,"free opening nuke");
                if(!building(e.kind)&&!flying(e.kind))expect(g.map(e.kind).pass(e.p),"unit stuck");
                auto* mirror=g.find(e.side?e.id-1:e.id+1);
                if(e.id>10)expect(mirror&&e.p==mirror->p*(-1)&&mirror->kind==e.kind,"asymmetric spawns");
            }
            expect(g.sides[s].cash==0&&g.train(s,K::Siege),"zero balance blocks armour");
            expect(g.cancel(g.first(s,K::Factory)->id,0)&&g.sides[s].cash==0,"free order made money");
            expect(g.train(s,K::Bombard)&&g.train(s,K::Barrage),"free production");
            expect(!g.train(s,K::Hero)&&!g.train(s,K::Refinery),"unique hero and no mining");
        }
        for(int i=0;i<200;++i)g.tick();
        for(auto& e:g.entities)expect(e.alive&&e.hp==float(e.maxHealth()),"opening fire before orders");
        g.autoReinforce[0]=false;
        for(int s:{0,1})g.first(s,K::Interceptor)->alive=false;
        g.refresh();
        for(int i=0;i<40;i++)g.tick();
        expect(g.count(0,K::Interceptor,true)==1&&g.count(1,K::Interceptor,true)==2,"automatic replacement");
        auto saved=unpackSave(packSave(g,{}));
        expect(saved.game&&saved.game->blitz&&!saved.game->autoReinforce[0]&&saved.game->autoReinforce[1],"rules lost on restore");
        for(int i=0;i<200;i++){g.tick();saved.game->tick();}
        expect(replaySignature(g)==replaySignature(*saved.game),"save drift");
        expect(g.count(0,K::Bombard)>=2,"production stalled");
        std::cout<<(large?"strait":"bay")<<" ready, "<<g.entities.size()<<" objects\n";
    }
    {
        auto arena=std::make_unique<Game>(-1,true,false,false,false,false,false,Faction::Seawall,Faction::Gale,false,false,true);
        auto& g=*arena;
        expect(g.learnProtocol(0,ProtocolId::Recovery)&&g.learnProtocol(1,ProtocolId::Bounty),"compensation protocols");
        for(int s:{0,1})expect(g.train(s,K::Siege)&&g.train(s,K::Tank),"factory setup");
        g.hit(g.first(0,K::Tank)->id,g.first(1,K::Tank)->id,1,Hit::Cannon,50000);
        expect(g.first(0,K::Factory)->queue[0].fraction==blitzAdvance(ProtocolId::Recovery),"salvage");
        expect(g.first(1,K::Factory)->queue[0].fraction==blitzAdvance(ProtocolId::Bounty),"bounty");
        for(int s:{0,1})expect(g.sides[s].cash==0&&g.first(s,K::Factory)->queue[1].fraction==0,"credit or reserve leak");
        expect(g.buildRate(K::Tank,0)<g.buildRate(K::Tank,1)&&g.buildRate(K::Factory,0)==1.f,"production speeds");
    }
    auto normal=std::make_unique<Game>();
    expect(!normal->blitz&&normal->sides[0].cash==4000&&normal->technology(0)==1&&normal->first(0,K::MCV),"classic changed");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
