#include "driver.hpp"
#include <iostream>
#include <memory>
using namespace forge;
int main(){
 // Three opening timings per AI level. Use only the orders and costs available to a human.
 int wins=0,losses=0;
 for(int diff=0;diff<3;diff++)for(int strategy=0;strategy<3;strategy++){
    auto game=std::make_unique<Game>(diff,true);Game& g=*game;g.use(1);
    TestPilot player(strategy);
    for(int i=0;i<24000&&g.winner<0;i++){
        g.tick();g.sounds.clear();player.decide(g,i);
    }
    const int train=player.train,stage=player.stage,orders=player.orders;
    if(stage<4||g.sides[0].earned<=0||g.sides[1].earned<=0||g.sides[0].cash<0||g.sides[1].cash<0)return 1;
    if(diff==1&&g.winner==0)wins++;
    if(diff==2&&g.winner==1)losses++;
    std::cout<<"diff "<<diff<<" strategy "<<strategy<<" build "<<stage<<" train "<<train<<" orders "<<orders<<" winner "<<g.winner<<" time "<<g.clock<<" army "<<g.sides[0].pop<<" enemy "<<g.sides[1].pop<<" earned "<<g.sides[0].earned<<"/"<<g.sides[1].earned<<"\n";
 }
 return wins>0&&losses>0?0:2;
}
