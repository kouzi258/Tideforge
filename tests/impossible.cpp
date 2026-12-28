#include "driver.hpp"
#include "advantage_fixture.hpp"
#include <iostream>
#include <memory>
#include <stdexcept>
using namespace forge;
namespace {
void expect(bool ok,const char* text){
    if(!ok)throw std::runtime_error(text);
}
void waitGame(Game& g,float seconds){
    for(int i=0;i<int(seconds*20)&&g.winner<0;++i)g.tick();
}
void opening(){
    for(bool big:{false,true}){
        auto storage=std::make_unique<Game>(3,true,false,false,big);auto& g=*storage;
        expect(g.sides[0].cash==g.sides[1].cash,"unequal opening income");
        auto scout=g.first(1,K::Scout);
        P from=scout->p;
        g.use(g.first(0,K::MCV)->id);g.begin();
        const Id scoutId=scout->id;
        float farthest=0;
        for(int t=0;t<360;++t){
            g.tick();
            if(auto* patrol=g.find(scoutId))farthest=std::max(farthest,dist(from,patrol->p));
        }
        expect(farthest>12,"an impossible opponent needs an actual early recon patrol");
        expect(g.built(1,K::Base)&&g.count(1,K::Refinery,true)>0,"the AI neglected its economy");
    }
}
std::unique_ptr<Game> advantage(bool fog=false,int level=3){
    auto storage=std::make_unique<Game>(level,fog,false,true,false,false,true,Faction::Seawall,Faction::Gale,true);
    auto& g=*storage;
    g.entities.clear();g.scans.clear();
    g.spawn(0,K::Base,{-36,11});g.spawn(0,K::Plant,{-46,11});g.spawn(0,K::Turret,{-27,12});
    g.spawn(1,K::Base,{36,-11});g.spawn(1,K::Plant,{46,-11});g.spawn(1,K::Plant,{48,1});
    g.spawn(1,K::Plant,{49,9});g.spawn(1,K::Plant,{30,11});
    g.spawn(1,K::Refinery,g.arena.mines[1].pad);
    auto worker=g.spawn(1,K::Hauler,g.arena.mines[1].unloadPoint());
    g.give(Group{worker},{Act::Mine,g.arena.mines[1].p,0,1});
    g.spawn(1,K::Barracks,{30,-4});
    g.spawn(1,K::Academy,{23,-4});g.spawn(1,K::Lab,{35,14});
    for(int i=0;i<12;i++)g.spawn(1,K::Tank,{18.f+3*(i%3),-11.f+3*(i/3)});
    g.frame=3600;g.clock=g.frame*timeStep;
    g.sides[1].kills=12;g.sides[0].losses=12;g.sides[0].cash=300;
    g.brain.next=g.brain.combinedThink=g.brain.nextStrategic=g.clock+25;
    g.sides[1].cash=18500;g.refresh();g.visibility();g.begin();
    return storage;
}
void readBattle(){
    auto quiet=advantage(true);auto& fog=*quiet;
    waitGame(fog,5);
    expect(!fog.expert.showing()&&fog.expert.observed.empty(),"no scouting means no lead");
    auto even=advantage();even->sides[1].kills=0;
    waitGame(*even,24);
    expect(!even->expert.showing()&&even->expert.radio.empty(),"tech and army without a rout cannot authorize taunts");
    auto uncertain=advantage(true);
    uncertain->scans.push_back({0,1,K::Scout,uncertain->first(0,K::Base)->p,uncertain->clock,32});
    for(int i=0;i<9;++i)uncertain->spawn(0,K::Siege,{-48.f+3*(i%3),-22.f+3*(i/3)});
    waitGame(*uncertain,24);
    expect(!uncertain->expert.showing()&&uncertain->expert.radio.empty(),"reinforcements in fog invalidate a supposed rout");
    auto storage=advantage();auto& g=*storage;
    waitGame(g,21);
    expect(g.expert.radio.empty(),"confirm the advantage for the full interval");
    waitGame(g,4);
    expect(g.expert.showing()&&!g.expert.radio.empty(),"clear superiority should trigger playful restraint and public chat");
    auto* tower=g.first(0,K::Turret);auto* base=g.first(0,K::Base);auto* tank=g.first(1,K::Tank);
    expect(tower&&base&&tank&&!g.eligible(*tank,*base)&&!g.eligible(*tank,*tower),"spare towers and command structures");
    Id foe=g.spawn(0,K::Tank,tank->p+P{-4,0});g.visibility();
    expect(g.eligible(*tank,*g.find(foe)),"the AI should still defend itself");
    g.hit(g.first(1,K::Base)->id,foe,0,Hit::Cannon,150);waitGame(g,1.5f);
    expect(!g.expert.showing()&&g.eligible(*tank,*base),"a direct counterattack should end the performance");
    for(int level:{0,1,2}){
        auto other=advantage(false,level);waitGame(*other,32);
        expect(other->expert.radio.empty()&&!other->expert.showing(),"standard difficulties must never taunt");
    }
}
void paintAndCopy(){
    auto simulation=advantage();auto& g=*simulation;
    auto& defense=*g.first(0,K::Turret);
    g.hit(defense.id,0,1,Hit::Orbital,50000);
    Id lab=g.spawn(0,K::Academy,{-23,4}),camp=g.spawn(0,K::Barracks,{-30,4});
    g.refresh();g.visibility();
    int acquisition=-1;
    for(int s=0;s<128&&g.expert.replicas<1;++s){
        waitGame(g,1);
        expect(g.winner<0,"AI should let the human economy live during painting");
        int jobs=0;
        for(const auto& e:g.entities)if(e.alive&&e.side&&e.order.type==Act::Engineer)++jobs;
        expect(jobs<=1,"one engineer should paint at a time");
        if(acquisition<0&&g.expert.captures)acquisition=s;
    }
    expect(acquisition>24&&g.find(lab)&&g.find(lab)->side==1,"an engineer must reach the lab and complete real capture");
    auto* copy=g.find(g.expert.copyId);
    expect(copy&&copy->side&&copy->capturedDesign&&copy->kind==K::Academy&&copy->faction==Faction::Seawall,
           "stolen plans must result in a distinct player-faction building, painted for the AI");
    expect(copy->id!=lab&&dist(copy->p,g.first(1,K::Base)->p)<34,"the captured source isn't a newly constructed replica");
    waitGame(g,25);
    expect(g.expert.captures>=2&&g.find(camp)&&g.find(camp)->side,"additional facilities must be captured in sequence");
}
void formation(){
    auto storage=advantage();auto& g=*storage;
    for(int i=0;i<148&&g.expert.parades==0;i++)waitGame(g,1);
    expect(g.expert.parades==1,"AI failed to train and physically form its infantry display");
    const auto& ai=g.expert;
    Group seen;
    constexpr const char* picture[]={"####..###.","#.....#..#","####..###.","...#..#..#","####..###."};
    for(int y=0;y<5;y++)for(int x=0;x<10;x++)if(picture[y][x]=='#'){
        auto* u=g.find(ai.ranksById[seen.size()]);
        P mark=ai.square+P{(x-4.5f)*2.f,(y-2.f)*2.5f};
        expect(u&&u->side&&infantry(u->kind)&&u->parading&&close(u->p,mark,.88f)&&g.shown(*u),
            "a letter is missing a live, visible soldier on his assigned spot");
        expect(std::find(seen.begin(),seen.end(),u->id)==seen.end(),"one soldier cannot occupy two positions");
        seen.push_back(u->id);
    }
    expect(seen.size()==Expert::ranks&&g.sides[1].spent>=rule(K::Rifle).cost*int(seen.size()),
           "the formation must be paid for, using actual infantry");
    g.hit(g.first(1,K::Base)->id,0,0,Hit::Cannon,300);waitGame(g,1);
    for(auto id:seen)expect(!g.find(id)||!g.find(id)->parading,"soldiers must return to combat on a counterattack");
}
void fireworks(){
    auto storage=advantage();auto& g=*storage;
    waitGame(g,24);expect(g.expert.showing(),"fireworks scenario should enter exhibition");
    Id pulse=g.spawn(1,K::Pulse,{24,12}),orb=g.spawn(1,K::Orbital,{49,-20});
    P spareAt=World::invalid;float clearance=0;
    for(int z=-40;z<20;++z)for(int x=10;x<62;++x){
        P p{float(x),float(z)};
        if(!g.grid.onLand(p)||!close(p,g.first(1,K::Base)->p,32)||close(p,g.expert.square,30)||
           !g.site(1,K::Plant,p).empty())continue;
        float space=50;
        for(auto& e:g.entities)if(e.alive&&e.side&&building(e.kind))space=std::min(space,e.gap(p));
        if(space>clearance){clearance=space;spareAt=p;}
    }
    expect(spareAt!=World::invalid,"space for an isolated power plant");
    Id spare=g.spawn(1,K::Plant,spareAt);
    g.find(orb)->cooldown=0;g.find(pulse)->cooldown=0;g.refresh();
    expect(g.powered(*g.find(orb))&&g.powered(*g.find(pulse)),"exercise needs two charged weapons");
    float before=g.find(spare)->hp;
    g.hit(spare,orb,1,Hit::Orbital,10000);
    expect(g.find(spare)->hp==before,"ordinary impacts should not hit friendlies");
    int ownKills=g.sides[1].kills,losses=g.sides[1].losses;
    auto command=g.first(1,K::Base);float hp=command->hp;
    bool sawPulse=false,sawOwnStrike=false,affectedEnemy=false;
    for(int i=0;i<122;i++){
        waitGame(g,1);
        for(auto& strike:g.missions)if(strike.exhibition){
            expect(strike.side==1,"exhibition shots are restricted to the impossible AI");
            if(strike.kind==K::Pulse&&strike.p.x<0)sawPulse=true;
            if(strike.kind==K::Orbital&&strike.p.x>0)sawOwnStrike=true;
        }
        if(auto* tower=g.first(0,K::Turret);tower&&tower->silenced())affectedEnemy=true;
    }
    expect(sawPulse&&affectedEnemy&&sawOwnStrike,"both military salvos need a real telegraph and impact");
    expect(g.expert.selfShots==1&&g.expert.enemyShots==1&&g.launches[1]==2,"one attack and one deliberate self-strike");
    expect(g.sides[1].losses>losses&&g.sides[1].kills==ownKills&&command->hp==hp,
           "own fire must really cost assets without awarding kills or demolishing the AI's HQ");
    waitGame(g,45);expect(g.expert.mode==Intent::Finish,"no infinite stalling");
    for(auto word:{L"菜",L"LOL",L"GG",L"EZ"})
        expect(std::any_of(g.expert.radio.begin(),g.expert.radio.end(),[&](auto& line){return line.text==word;}),
               "the public opponent transcript should include each requested taunt");
}
void coordination(){
    auto keep=std::make_unique<Game>(3,false,false,false,false);auto& g=*keep;
    g.entities.clear();g.spawn(0,K::Base,{-36,11});g.spawn(1,K::Base,{36,-11});
    Id broken=g.spawn(1,K::Tank,{-9,-7});g.find(broken)->hp*=.21f;
    g.spawn(1,K::Mechanic,{-1,-7});
    Id front=g.spawn(1,K::Tank,{-10,-11});Id back=g.spawn(1,K::Tank,{-9,-14});
    Id scout=g.spawn(0,K::Scout,{-15,-10}),artillery=g.spawn(0,K::Gun,{-16,-14});
    g.find(scout)->hp=2;
    for(auto& e:g.entities)e.shot=5;
    g.refresh();g.visibility();g.begin();waitGame(g,.75f);
    expect(g.expert.retreats>0&&g.find(broken)->order.type==Act::Move&&g.find(broken)->order.dest.x>-6,
           "damaged tanks should fall back toward mechanics");
    Id a=g.find(front)->target,b=g.find(back)->target;
    expect(g.expert.focusOrders>=2&&((a==scout&&b==artillery)||(a==artillery&&b==scout)),
           "a finishing shot should free other guns to engage enemy artillery");
    auto mirror=std::make_unique<Game>(3,true,false,true,true);
    waitGame(*mirror,25);expect(!mirror->expert.showing(),"partial scouting cannot certify a lopsided mirror opening");
}
void openingPressure(){
    auto storage=std::make_unique<Game>(3,true,false,false,true,false,false,Faction::Gale,Faction::Seawall);
    auto& g=*storage;g.use(g.first(0,K::MCV)->id);
    TestPilot pilot(1);bool airCover=false,expansion=false;
    for(int t=0;t<310*20&&g.winner<0;++t){
        pilot.decide(g,t);g.tick();g.sounds.clear();
        if(t<=130*20&&g.count(1,K::Sam,true)+g.count(1,K::Skyguard,true)+g.count(1,K::Flak,true))airCover=true;
        if(g.count(1,K::Refinery)>1)expansion=true;
        if(t<=150*20)expect(g.expert.radio.empty(),"taunted on the opening push");
    }
    expect(airCover,"no air protection in the opening");
    expect(expansion&&g.brain.claims,"no economic pressure at neutral sites");
    expect(g.winner!=0&&g.first(1,K::Base),"impossible AI fell to a frontal medium wave");
}
void publicDisplay(){
    for(bool large:{false,true}){
        auto storage=std::make_unique<Game>(3,true,false,true,large,true,false,Faction::Seawall,Faction::Gale);
        auto& g=*storage;
        decisiveBattle(g);
        bool copy=false,letter=false,beam=false,damage=false,trial=false;
        float rollout=-1;
        int previous=0;
        for(int i=0;i<(large?450:240)*10&&g.winner<0;++i){
            waitGame(g,.1f);
            auto& show=g.expert;
            if(!copy&&show.copyId&&show.showing()){
                auto* asset=g.find(show.copyId);
                if(asset&&asset->ready()){
                    expect(g.visible(asset->p),"the stolen model is too dark under unrevealed terrain");copy=true;
                }
            }
            if(!large&&!trial&&show.trialUnit){
                if(rollout<0)rollout=g.clock;
                if(g.clock>=rollout+2.8f){
                    auto* sample=g.find(show.trialUnit);
                    auto* plant=g.find(show.trialPlant);
                    // A cluster strike can change which of the player's production
                    // buildings survived. Validate the actual copied technology.
                    expect(plant&&plant->capturedDesign&&plant->side==1,"lost copied production building");
                    K output=plant->kind==K::Factory?K::Tank:plant->kind==K::Barracks?K::Rifle:
                        plant->kind==K::Airfield?K::Gunship:K::None;
                    expect(sample&&sample->side==1&&sample->capturedDesign&&sample->kind==output&&
                        sample->faction==g.factions[0]&&g.shown(*sample),"visible prototype from copied production line");
                    if(output==K::Tank)for(const auto& other:g.entities)if(other.side&&other.alive&&other.id!=sample->id&&!building(other.kind))
                        expect(!close(sample->p,other.p,4.f),"the prototype drove directly into a crowd");
                    trial=true;
                }
            }
            if(!letter&&show.parades&&show.showing()){
                expect(g.visible(show.square),"broadcast formation terrain should be visible in fog");
                for(auto& u:g.entities)if(u.side&&u.alive&&flying(u.kind))
                    expect(!close(show.square,u.p,12),"friendly aircraft obscure the letter formation");
                letter=true;
            }
            for(const auto& b:g.missions)if(b.exhibition&&b.kind==K::Orbital){
                if(!beam)previous=g.sides[1].losses;
                beam=true;expect(g.grid.onLand(b.p),"the AI should aim at a home facility, not empty sea");
                expect(g.visible(b.p),"the announced home showcase should be observable");
            }
            if(beam&&g.missions.empty()&&!damage){
                expect(g.sides[1].losses>previous,"the public shot needs to destroy one AI asset");damage=true;
            }
        }
        if(!copy||!letter||!damage||(!large&&!trial))std::cerr<<"map "<<large<<" at "<<g.clock<<" winner "<<g.winner<<" copy "<<copy<<" letter "<<letter<<" damage "<<damage<<" trial "<<trial<<" mode "<<int(g.expert.mode)<<" start "<<g.expert.showStart<<"\n";
        expect(copy&&letter&&damage&&(large||trial),"incomplete public exhibition after a decisive engagement");
        expect(g.winner==1,"the AI must eventually finish an unattended game");
    }
}
void guardedFlank(){
    auto storage=advantage();auto& g=*storage;
    // The guarded academy is worth more, but an engineer cannot survive four seconds there.
    Id school=g.spawn(0,K::Academy,{-27,6}),factory=g.spawn(0,K::Factory,{-42,-11});
    g.refresh();g.visibility();
    waitGame(g,75);
    expect(g.find(school)&&g.find(school)->side==0,"a working sentry should protect its technology");
    expect(g.find(factory)&&g.find(factory)->side==1,"engineers kept walking into the same tower instead of taking the exposed factory");
    waitGame(g,35);
    expect(std::any_of(g.entities.begin(),g.entities.end(),[](const Entity& e){
        return e.side&&e.kind==K::Tank&&e.alive&&e.capturedDesign&&e.faction==Faction::Seawall;
    }),"a replica factory should produce an actual tank of the captured design");
}
void breakRanks(){
    auto storage=advantage();auto& g=*storage;
    for(int i=0;i<150&&!g.expert.parades;++i)waitGame(g,1);
    expect(g.expert.showing()&&g.expert.parades,"no parade to disrupt");
    Id opponent=g.first(0,K::Base)->id;
    for(int row=0;row<7;row++)g.hit(g.expert.ranksById[row],opponent,0,Hit::Orbital,5000);
    waitGame(g,2);
    expect(g.expert.mode==Intent::Finish,"a bombed formation should fight back instead of feeding replacements");
}
void earlyStrike(){
    for(bool paired:{false,true}){
        auto storage=std::make_unique<Game>(3,true,false,true,false,true);auto& g=*storage;
        auto* hq=g.first(1,K::Base);float hp=hq->hp;
        auto* cannon=g.first(0,K::Orbital);auto* pulse=g.first(1,K::Pulse);
        auto* tank=g.first(1,K::Tank);
        if(paired)expect(g.use(g.first(0,K::Pulse)->id,g.first(1,K::Orbital)->p),"blue EMP");
        expect(g.use(cannon->id,hq->p),"blue orbital");
        waitGame(g,.5f);
        expect(!g.launches[1],"no instant retaliation on the same frame");
        waitGame(g,1.2f);
        if(!paired)expect(g.pending(pulse->id)&&close(g.pending(pulse->id)->p,cannon->p,2),"return EMP should interrupt an unprotected beam");
        else expect(tank->order.type==Act::Move&&dist(tank->order.dest,hq->p)>blastRadius(K::Orbital),
                    "the exposed tank should evacuate instead of waiting for the orbital hit");
        waitGame(g,5);
        if(paired){
            expect(hq->hp<hp&&pulse->silenced(),"a simultaneous EMP should still defeat the counter");
            expect(g.brain.purchased>0,"reserve orders should start during the alert, before the normal opening schedule");
            expect(tank->alive&&tank->gap(hq->p)>blastRadius(K::Orbital),"the vehicle must physically reach safety");
        }else expect(hq->hp==hp&&cannon->silenced()&&g.launches[1]==1,"one legal EMP should prevent the blast");
    }
}
// Same rout as readBattle(). Only the decision at the exhibition boundary changes.
void fullPressure(){
    auto storage=advantage();auto& g=*storage;
    g.noExhibition=true;
    waitGame(g,21);
    expect(g.expert.mode==Intent::Contest,"do not change the opening or decision threshold");
    waitGame(g,4);
    expect(g.expert.mode==Intent::Finish&&g.expert.radio.empty(),"must pursue a rout without a show");
    auto* tower=g.first(0,K::Turret);auto* base=g.first(0,K::Base);auto* tank=g.first(1,K::Tank);
    expect(tower&&base&&tank&&g.eligible(*tank,*base)&&g.eligible(*tank,*tower),"must still target both the HQ and towers");
    waitGame(g,60);
    expect(g.expert.mode==Intent::Finish&&g.expert.radio.empty(),"must stay on offense");
}
void run(){fullPressure();opening();readBattle();paintAndCopy();formation();fireworks();coordination();openingPressure();publicDisplay();guardedFlank();breakRanks();earlyStrike();}
}
int main(){
    try{run();std::cout<<"Impossible difficulty checks passed.\n";return 0;}
    catch(const std::exception& e){std::cerr<<"Opponent: "<<e.what()<<"\n";return 1;}
}
