#include "driver.hpp"
#include "siege_driver.hpp"
#include <iostream>
#include <memory>
#include <stdexcept>
using namespace forge;
namespace {
void require(bool condition,const char* problem){
    if(!condition)throw std::runtime_error(problem);
}
struct Match {
    int outcome,blueImpacts=0,tech=1,air=0,navy=0,land=0,kills=0,credits=0;
    float elapsed=0,two=0,three=0,tower=0,gun=0,shock=0,beam=0;
};
// All combatants pay full price, rely on the same ore, use the usual
// command surface and operate under fog of war. No simulation shortcuts.
Match play(int level,int opening,int delay,bool defend){
    auto memory=std::make_unique<Game>(level,true,false,opening>0,true,opening==2);
    Game& g=*memory;
    TestPilot pilot(delay);Entrenched fortress;fortress.rush=delay==4;
    if(defend)pilot.next=2000;
    if(!opening)require(g.use(1),"deployment");
    Match m{};
    float firstAttack=g.brain.attackAfter;
    for(int i=0;g.winner<0&&i<30000;++i){
        g.tick();g.sounds.clear();
        if(!opening&&delay>=3){
            fortress.run(g,i);
            if(i%1600==0)std::cout<<"  t"<<int(g.clock)<<" T"<<g.technology(0)<<" cash="<<g.sides[0].cash
                <<" power="<<g.sides[0].used<<"/"<<g.sides[0].power<<" pulse="<<g.count(0,K::Pulse)
                <<" cannon="<<g.count(0,K::Orbital)<<" playerShots="<<g.launches[0]<<"\n";
        }
        else if(!opening)pilot.decide(g,i);
        if(i%5==0){
            for(auto& e:g.sides)require(e.cash>=0&&e.spent>=0&&e.reserved+e.pop<=100,"economy");
            m.tech=std::max(m.tech,g.technology(1));
            if(!m.two&&m.tech>1)m.two=g.clock;
            if(!m.three&&m.tech>2)m.three=g.clock;
            if(!m.tower&&g.built(1,K::Pulse))m.tower=g.clock;
            if(!m.gun&&g.built(1,K::Orbital))m.gun=g.clock;
            for(auto& fx:g.effects)if(fx.side==1){
                if(fx.kind==Fx::Shock&&!m.shock)m.shock=fx.begin;
                if(fx.kind==Fx::Beam&&!m.beam)m.beam=fx.begin;
            }else if(fx.kind==Fx::Beam||fx.kind==Fx::Shock){
                m.blueImpacts|=fx.kind==Fx::Beam?2:1;
            }
        }
        if(g.clock<firstAttack)require(!g.launches[1],"attack before opening grace period");
    }
    m.elapsed=g.clock;m.outcome=g.winner;
    m.air=g.brain.airOrders;m.navy=g.brain.seaOrders;m.land=g.brain.attacks;
    m.kills=g.sides[1].kills;m.credits=g.sides[1].earned;
    std::cout<<"strait diff="<<level<<" opening="<<opening<<" defend="<<defend<<" pilot="<<delay
        <<" strikes="<<m.blueImpacts<<" winner="<<m.outcome<<" time="<<m.elapsed<<" economy="<<m.credits<<" kills="<<m.kills
        <<" AI waves="<<m.land<<"/"<<m.navy<<"/"<<m.air
        <<" T2="<<m.two<<" T3="<<m.three<<" EMP="<<m.tower<<" orbital="<<m.gun
        <<" impacts="<<m.shock<<"/"<<m.beam<<" playerShots="<<g.launches[0]<<std::endl;
    require(m.credits>0&&g.sides[0].earned>0,"no income");
    require(g.launches[1]==g.brain.strategicFired,"AI strike count");
    return m;
}
}
int main(){
    try{
        auto strike=play(0,0,4,true);
        require(strike.outcome==0&&strike.blueImpacts==3,"human economy did not build, power, aim and win with both weapons");
        for(int level=0;level<3;++level){
            auto attack=play(level,0,1,false);
            require(attack.outcome!=-1&&(attack.two>0||attack.elapsed<450),"incomplete large match");
            if(level==1)require(attack.outcome==0,"no winning standard attack");
            auto siege=play(level,0,0,true);
            require(siege.air&&siege.navy&&siege.land&&siege.outcome==1,"AI combined assault");
            require(siege.tech==3||siege.elapsed<550,"no third tier in a long match");
            auto duel=play(level,2,0,true);
            require(duel.shock>0&&duel.beam>duel.shock&&duel.outcome==1,"advanced opening sequence");
        }
        require(play(1,1,0,true).outcome==1,"large F5 assault");
        auto longWar=play(1,0,3,true);
        require(longWar.two>0&&longWar.three>longWar.two&&longWar.tower>longWar.three&&longWar.gun>longWar.three,
            "AI production failed in a long game");
        require(longWar.shock>=longWar.tower+99&&longWar.beam>=longWar.gun+149,"weapon not built and charged by economy");
    }catch(const std::exception& e){
        std::cerr<<e.what()<<std::endl;return 1;
    }
}
