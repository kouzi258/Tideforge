#include "game.hpp"
#include "art/mesh.hpp"
#include <stdexcept>
#include <iostream>
#include <memory>
using namespace forge;
namespace {
#define EXPECT(condition) do{if(!(condition))throw std::runtime_error("Check failed at line "+std::to_string(__LINE__)+": " #condition);}while(false)
void step(Game& g,float t){for(int i=0;i<int(t*20)&&g.winner==-1;i++){g.tick();g.sounds.clear();}}
void economy(){
    auto q=std::make_unique<Game>(-1,false);Game& g=*q;auto& s=g.sides[0];
    EXPECT(g.use(1));step(g,3.1f);EXPECT(g.find(1)->kind==K::Base);
    EXPECT(s.power==18);EXPECT(g.train(0,K::Refinery));
    step(g,9.2f);EXPECT(!g.place(1,ore[0].p));
    Id ref=g.place(1,g.arena.mines[0].pad);EXPECT(ref);EXPECT(s.reserved==1);
    step(g,15);EXPECT(s.earned>=250);EXPECT(g.count(0,K::Hauler)==1);
    int beforeGrid=g.grid.revision,beforePop=s.pop;
    g.hit(4,10,1,Hit::Rifle,200);step(g,.05f);
    EXPECT(s.pop==beforePop-1&&beforeGrid==g.grid.revision);
    EXPECT(s.cash==minOpeningCash+s.earned-rule(K::Refinery).cost);
    if(s.cash<rule(K::Factory).cost)EXPECT(!g.train(0,K::Factory));
    for(int i=0;i<20&&s.cash<rule(K::Factory).cost;++i)step(g,1);
    EXPECT(g.train(0,K::Factory));step(g,10);
    auto fac=g.place(1,{-34,20});EXPECT(fac);
    step(g,2); EXPECT(!s.online());
    // A single mine cannot fund an immediate 2,000-credit factory, a
    // tank and a power plant. Earn the shortfall at the normal rate.
    EXPECT(s.cash<rule(K::Tank).cost&&!g.train(0,K::Tank));
    for(int i=0;i<120&&s.cash<rule(K::Tank).cost+rule(K::Plant).cost;++i)step(g,1);
    EXPECT(s.cash>=rule(K::Tank).cost+rule(K::Plant).cost);
    EXPECT(g.train(0,K::Tank));step(g,5);
    EXPECT(std::abs(g.find(fac)->queue.front().fraction-.19f)<.01f);
    EXPECT(g.train(0,K::Plant));step(g,14);EXPECT(g.place(1,{-46,11}));
    step(g,5);EXPECT(s.online());EXPECT(g.count(0,K::Tank)==2);
    EXPECT(g.train(0,K::Barracks));const int before=s.cash;
    g.hit(1,10,1,Hit::Cannon,90);float hp=g.find(1)->hp;
    EXPECT(g.use(1));EXPECT(s.cash==before+rule(K::Barracks).cost);
    step(g,3.1f);EXPECT(g.find(1)->kind==K::MCV);
    EXPECT(g.find(1)->hp==hp);EXPECT(s.power==40);
    EXPECT(g.use(1));step(g,3.1f);EXPECT(g.find(1)->kind==K::Base);
    EXPECT(g.find(1)->hp==hp);EXPECT(s.power==58);
}
void crushing(){
    for(int i=0;i<kinds;++i)for(float active:{0.f,2.f}){
        Entity a,b;a.kind=b.kind=K(i);a.skill=active;b.side=1;
        EXPECT(a.crushLevel()<crushThreshold(a.kind));
        EXPECT(!a.canCrush(b));
    }
    for(int attack=0;attack<=3;++attack)for(int defender=1;defender<=4;++defender)
        EXPECT(crushAllowed(attack,defender)==(attack>=defender));
    EXPECT(crushLevelFor(K::Tank,false)==1 && crushLevelFor(K::Tank,true)==2);
    EXPECT(crushThreshold(K::Rifle)==1 && crushThreshold(K::Scout)==2);
    EXPECT(crushThreshold(K::Tank)==3 && crushThreshold(K::MCV)==4);
    auto run=[](K mover,K target,int side,float skill,bool dies){
        auto q=std::make_unique<Game>(-1,false);auto& g=*q;
        Id a=g.spawn(0,mover,{-18,-6}),b=g.spawn(side,target,{-9,-6});
        auto* u=g.find(a);u->skill=skill;u->shot=100;
        g.find(b)->shot=100;
        Id ids[]{a};EXPECT(g.give(ids,{Act::Move,{-1,-6}})==1);
        float closest=100,lateral=0;
        for(int i=0;i<180;i++){
            g.tick();lateral=std::max(lateral,std::abs(u->p.z+6));
            if(auto* t=g.find(b))closest=std::min(closest,dist(t->p,u->p));
        }
        std::cout<<"Crush "<<ix(mover)<<" -> "<<ix(target)<<" side="<<side<<" ability="<<skill
                 <<" killed="<<!g.find(b)<<" lateral="<<lateral<<" closest="<<closest<<'\n';
        EXPECT(bool(g.find(b))!=dies);EXPECT(g.sides[0].crushed==int(dies));
        EXPECT(close(u->p,{-1,-6},1.f));
        if(dies)EXPECT(lateral<.1f);
        else if(side)EXPECT(lateral>1.3f);
    };
    for(K soldier:platoon)run(K::Hauler,soldier,1,0,true);
    run(K::Hauler,K::Rifle,0,0,false);
    run(K::Hauler,K::Scout,1,0,false);
    run(K::Hauler,K::Hauler,1,8,false);
    run(K::Hauler,K::Rocket,1,8,true);
    run(K::Tank,K::Rifle,1,0,true);
    run(K::Tank,K::Rifle,0,0,false);
    run(K::Tank,K::Scout,1,0,false);
    run(K::Tank,K::Scout,1,6,true);
    run(K::Tank,K::Hauler,1,.6f,false);
    run(K::Tank,K::Tank,1,6,false);
    run(K::MCV,K::Tank,1,0,true);
    run(K::MCV,K::MCV,1,0,false);
}
std::unique_ptr<Game> field(bool fog=false){
    auto game=std::make_unique<Game>(-1,fog);
    game->entities.clear();game->spawn(0,K::MCV,{-45,-20});game->spawn(1,K::MCV,{44,20});
    game->refresh();game->visibility();game->begin();return game;
}
void skills(){
    {
        auto game=field();auto& g=*game;
        Id rifle=g.spawn(0,K::Rifle,{-20,0}),target=g.spawn(1,K::Hauler,{-15,0});
        auto* soldier=g.find(rifle);Id group[]{rifle};
        EXPECT(g.give(group,{Act::Advance,{-5,0}}));
        EXPECT(g.give(group,{Act::Move,{-7,0}},true));
        EXPECT(g.use(rifle));EXPECT(!g.use(rifle));
        g.hit(rifle,target,1,Hit::Rifle,50);EXPECT(soldier->hp==rule(K::Rifle).hp-34);
        step(g,.35f);EXPECT(g.find(target)->slowed>0&&soldier->orders.size()==2);
        step(g,7);EXPECT(soldier->skill==0&&soldier->order.type==Act::Advance);
        EXPECT(soldier->orders.size()==1&&soldier->cooldown>0);
    }
    {
        auto game=field(true);auto& g=*game;
        Id scout=g.spawn(0,K::Scout,{-20,0}),car=g.spawn(1,K::Hauler,{-9,0});
        g.visibility();EXPECT(!g.visible({0,0}));
        EXPECT(g.use(scout));EXPECT(g.visible({0,0}));EXPECT(g.find(car)->marked>0);
        EXPECT(g.use(car));g.hit(car,scout,0,Hit::Auto,100);
        EXPECT(g.find(car)->hp==rule(K::Hauler).hp-36);
        step(g,8.4f);EXPECT(g.find(car)->marked==0&&g.find(car)->skill==0);
        EXPECT(!g.visible({0,0})&&g.seen({0,0}));
        g.hit(car,scout,0,Hit::Auto,100);EXPECT(g.find(car)->hp==rule(K::Hauler).hp-136);
    }
    {
        auto game=field();auto& g=*game;
        Id rocket=g.spawn(0,K::Rocket,{-20,0}),car=g.spawn(1,K::Hauler,{-9,0});
        EXPECT(g.use(rocket));EXPECT(g.find(rocket)->range()>12);
        step(g,1);EXPECT(g.find(car)->hp==rule(K::Hauler).hp-baseHit(Hit::Rocket,Armor::Light,128));
        Id one[]{rocket};EXPECT(g.give(one,{Act::Move,{-18,0}}));
        EXPECT(g.find(rocket)->skill==0);
    }
    {
        auto game=field();auto& g=*game;
        Id gun=g.spawn(0,K::Gun,{-25,0});
        auto a=g.spawn(1,K::Refinery,{-9,0}), b=g.spawn(1,K::Hauler,{-9,3.4f});
        g.refresh();
        EXPECT(!g.use(gun,{-21,0}));EXPECT(!g.use(gun,{-1,0}));EXPECT(g.use(gun,{-9,0}));
        step(g,1.18f);EXPECT(g.shots.size()==3&&g.find(gun)->burst==0);
        step(g,2);EXPECT(g.shots.empty()&&g.find(a)->hp==rule(K::Refinery).hp-3*baseHit(Hit::HE,Armor::Concrete,140));
        EXPECT(g.find(b)->hp<rule(K::Hauler).hp);
    }
    std::cout<<"Abilities, damage, statuses and command resumption: OK\n";
}
void moods(){
    Tension t;auto stepMood=[&](int frames,bool contact=false,int end=-1){
        for(int i=0;i<frames;i++)t.tick(timeStep,contact,end);
    };
    EXPECT(t.mood==Mood::Build);stepMood(1,true);EXPECT(t.mood==Mood::Contact);
    t.impact(50,0,false,false);stepMood(1);EXPECT(t.mood==Mood::Battle);
    t.impact(100,1,true,false);stepMood(1);EXPECT(t.mood==Mood::Pressure);
    stepMood(200);EXPECT(t.mood==Mood::Build);
    t.impact(1300,0,false,true);stepMood(1);EXPECT(t.mood==Mood::Push);
    stepMood(1,false,0);EXPECT(t.mood==Mood::Win);
    auto game=field();auto& g=*game;
    g.hit(1,2,1,Hit::Cannon,100);step(g,.1f);EXPECT(g.tension.mood==Mood::Pressure);
    g.hit(1,2,1,Hit::Cannon,8000);step(g,.1f);EXPECT(g.tension.mood==Mood::Loss);
    std::cout<<"Seven music states and HQ alert: OK\n";
}
void idle(){
    auto q=std::make_unique<Game>(1,true); Game& g=*q;
    EXPECT(!g.visible(start[1]));EXPECT(g.use(1));step(g,550);
    std::cout<<"idle result "<<g.winner<<" after "<<g.clock<<"s, AI credits mined "<<g.sides[1].earned<<", waves "<<g.brain.attacks<<'\n';
    EXPECT(g.sides[1].earned>0);EXPECT(g.winner==1);
}
}
int main(){
    try{economy();std::cout<<"Economy: OK\n";crushing();skills();moods();idle();return 0;}
    catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
