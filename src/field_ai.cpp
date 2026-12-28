#include "game.hpp"

namespace forge {
namespace {
float along(P a,P b,P q){
    P d=b-a,v=q-a;
    return bound((v.x*d.x+v.z*d.z)/std::max(.001f,norm2(d)),0.f,1.f);
}
float lane(P a,P b,P q){return dist(q,a+(b-a)*along(a,b,q));}
bool rammerAI(const Entity& e){
    return (e.kind==K::Tank||e.kind==K::Siege||e.kind==K::Hauler)&&
        e.crushLevel()&&!e.seaborne&&!e.anchored&&!e.bracedHull()&&e.ratio()>.4f&&e.rooted<=0;
}
}
// Estimate a visible screen over a shot, without consulting unseen units,
// hidden mines, enemy ammo counters or exact interception cooldowns.
bool Game::interceptionRisk(const Entity& u,const Entity& target,Hit shot)const{
    if(shot!=Hit::ATGM&&shot!=Hit::AntiShip&&shot!=Hit::Salvo&&shot!=Hit::Missile&&
       shot!=Hit::Torpedo&&shot!=Hit::Drone)return false;
    for(const auto& a:entities){
        if(!a.ready()||a.side==u.side||a.silenced()||!hasIntel(u.side,a))continue;
        float reach=a.interceptRange(shot);
        if(reach>0&&lane(u.p,target.p,a.p)<=reach)return true;
    }
    return false;
}
// A wall is a paid construction order. Candidate screens lie across a
// currently observed approach and leave paths for exits and ore deliveries.
void Game::protectApproach(Entity& base){
    auto& ai=brain;
    int wallSlot=base.lane(K::Wall);
    if(wallSlot>=0&&base.queue[wallSlot].kind==K::Wall){
        if(base.queue[wallSlot].fraction<1)return;
        if(ai.wallA==World::invalid||placeWall(base.id,ai.wallA,ai.wallB).empty()){
            cancel(base.id,wallSlot);ai.wallAfter=clock+4;
        }else{
            ++ai.wallRuns;ai.wallAfter=clock+26;
        }
        ai.wallA=ai.wallB=World::invalid;return;
    }
    if(wallSlot>=0||!sides[1].online()||clock<ai.wallAfter||sides[1].cash<350||
        !built(1,K::Refinery)||count(1,K::Wall)>=(difficulty==1?9:18)||base.seaborne)return;
    const Entity* raider=nullptr;
    float best=0;int approaching=0;
    for(auto& e:entities)if(e.ready()&&!e.side&&infantry(e.kind)&&!e.seaborne&&
              close(e.p,base.p,32)&&hasIntel(1,e)){
        ++approaching;float s=(e.kind==K::Engineer?45.f:e.kind==K::Rocket?36.f:32.f)-dist(e.p,base.p);
        if(s>best){best=s;raider=&e;}
    }
    if(!raider||(approaching<2&&raider->kind!=K::Engineer))return;
    // A threatened, operating ore route is worth defending sooner than
    // buying the next refinery. An isolated patrol does not get priority.
    bool emergency=(approaching>=4||raider->kind==K::Engineer)&&built(1,K::Hauler);
    int keep=emergency?std::clamp(ai.savings/4,200,380):ai.savings+450;
    const int budget=sides[1].cash-keep;
    if(budget<3*rule(K::Wall).cost)return;
    P direction=unit(raider->p-base.p);
    bool acrossZ=std::abs(direction.x)>=std::abs(direction.z);
    P cross=acrossZ?P{0,2}:P{2,0};
    float highest=0;
    for(int n:{5,4,3})for(int depth:{11,14,9,16,19,21,23,7})for(float offset:{0.f,-1.f,1.f,-2.f,2.f}){
        if(depth+2>dist(raider->p,base.p)||n*rule(K::Wall).cost>budget)continue;
        P begin=snapped(base.p+direction*float(depth)+cross*(offset-(n-1)*.5f));
        P end=begin+cross*float(n-1),centre=(begin+end)*.5f;
        // The inner belt may already contain the army. Look beyond its
        // rally point or move the segment sideways so a flank is screened.
        if(lane(base.p,raider->p,centre)>n-.25f)continue;
        bool obstructed=false,covered=false;
        for(int j=0;j<n;++j){
            P p=begin+cross*float(j);
            if(offshore(p)||!site(1,K::Wall,p).empty()){obstructed=true;break;}
        }
        if(obstructed)continue;
        for(auto& own:entities)if(own.alive&&own.side){
            if(own.kind==K::Wall&&lane(begin,end,own.p)<5){obstructed=true;break;}
            if(tower(own.kind)&&own.kind!=K::Sam&&powered(own)&&close(own.p,centre,own.range()-1))covered=true;
            if(own.kind==K::Refinery||own.kind==K::Hauler||own.kind==K::Barracks||own.kind==K::Factory){
                P out=own.rally;
                if(own.kind==K::Hauler&&own.order.type==Act::Mine)out=own.order.dest;
                else if(own.kind==K::Refinery)out=arena.mines[own.rallyMine<0?nearestOre(own.p):own.rallyMine].p;
                else if(!own.hasRally)out=own.p;
                for(int j=0;j<n;++j)if(lane(own.p,out,begin+cross*float(j))<3.05f){obstructed=true;break;}
            }
            if(obstructed)break;
        }
        if(obstructed)continue;
        int stops=0;
        for(auto& attacker:entities)if(attacker.ready()&&!attacker.side&&infantry(attacker.kind)&&!attacker.seaborne&&
            close(attacker.p,base.p,32)&&hasIntel(1,attacker)&&dist(attacker.p,base.p)>depth+2){
            float miss=lane(base.p,attacker.p,centre);
            if(miss<=n)++stops;
        }
        float score=(covered?15.f:2.f)+n*1.5f+std::min(stops,5)*2.25f-lane(base.p,raider->p,centre)*2.f-std::abs(depth-11)*.36f;
        if(score>highest){ai.wallA=begin;ai.wallB=end;highest=score;}
    }
    if(highest<=0||!train(1,K::Wall,base.id))ai.wallAfter=clock+5;
}

void Game::tacticsAI(){
    if(difficulty<1||expert.restrain()||winner!=-1)return;
    auto* base=first(1,K::Base);
    if(!base||!base->ready())return;
    protectApproach(*base);
    std::vector<const Entity*> visibleFoes;
    for(auto& t:entities)if(t.ready()&&!t.side&&hasIntel(1,t))visibleFoes.push_back(&t);
    if(visibleFoes.empty())return;
    // Keep a covered firing position in front of a refinery. An existing
    // house is preferable. A new emplacement must not obstruct a mine lane
    // or compete with the current research / survival budget.
    if(difficulty>=2&&clock>=brain.fortAfter&&built(1,K::Refinery)){
        brain.fortAfter=clock+3.f;
        for(auto& guard:entities){
            if(!guard.side||!guard.ready()||guard.kind!=K::Rifle||guard.assault||guard.parading||
                guard.silenced()||guard.order.type==Act::BuildFort||guard.order.type==Act::Garrison||
                guard.order.type==Act::Board||guard.id==expert.scout||guard.ratio()<.5f||
                !close(guard.p,base->p,24))continue;
            const Entity* threat=nullptr;
            int infantrySeen=0;
            for(auto* t:visibleFoes)if(infantry(t->kind)&&!t->seaborne&&close(guard.p,t->p,16)){
                ++infantrySeen;
                if(!threat||close(guard.p,t->p,dist(guard.p,threat->p)))threat=t;
            }
            if(!threat||infantrySeen<2)continue;
            for(auto& h:houses)if(h.alive&&(h.side<0||h.side==1)&&close(h.p,guard.p,7)&&
                    close(h.p,threat->p,11)&&houseSeats(h,1)>0&&
                    give(Group{guard.id},{Act::Garrison,h.p,h.id})){
                brain.fortAfter=clock+1.6f;break;
            }
            if(guard.order.type==Act::Garrison)break;
            if(guard.wing()||guard.cooldown>0||guard.skill>0||
               sides[1].cash<fortPrice+690+brain.savings||!sides[1].online()||
               close(threat->p,guard.p,6)||(!base->queue.empty()&&base->queue.front().kind==K::Wall))continue;
            P toward=unit(threat->p-guard.p);
            for(float offset:{0.f,2.8f,-2.8f}){
                P site=snapped(guard.p+toward*2.6f+P{toward.z,-toward.x}*offset);
                if(!close(site,threat->p,11.3f)||!skillIssue(guard,site).empty())continue;
                bool blocked=false;
                for(auto& src:entities)if(src.alive&&src.side&&
                    (src.kind==K::Refinery||src.kind==K::Barracks||src.kind==K::Factory||src.kind==K::Hauler)){
                    P to=src.hasRally?src.rally:src.p;
                    if(src.kind==K::Hauler&&src.order.type==Act::Mine)to=src.order.dest;
                    if(src.kind==K::Refinery)to=arena.mines[src.rallyMine<0?nearestOre(src.p):src.rallyMine].p;
                    if(lane(src.p,to,site)<4.8f){blocked=true;break;}
                }
                if(!blocked&&use(guard.id,site)){brain.fortAfter=clock+13;break;}
            }
            if(guard.order.type==Act::BuildFort)break;
        }
    }
    Group claimed;
    for(auto& u:entities)if(u.side&&u.ready()&&u.order.type==Act::Crush)claimed.push_back(u.order.target);
    int attempts=0;
    for(auto& u:entities){
        if(!u.side||!u.ready()||u.silenced()||u.servicing()||building(u.kind)||u.committing()||
           u.parading||u.anchored||u.order.type==Act::Crush||u.order.type==Act::Board||
           u.order.type==Act::Engineer||u.order.type==Act::Garrison||u.order.type==Act::BuildFort||u.order.type==Act::Salvo||
           u.id==expert.scout||u.order.type==Act::Unload||u.kind==K::MCV)continue;
        // A redlined aircraft is only expendable against a much more
        // valuable target or one it can finish before it would be shot down.
        if(u.wing()&&u.kind==K::Interceptor&&u.ratio()<.36f&&u.rounds&&difficulty>=2){
            const Entity* prize=nullptr;
            for(auto* e:visibleFoes)if(!flying(e->kind)&&e->kind!=K::Sub&&e->gap(u.p)<14&&
                (e->spec().cost>=1000||command(e->kind))&&e->hp<900&&
                !risksAllies(1,e->p,K::Interceptor,Hit::Bomb)&&(!prize||e->spec().cost>prize->spec().cost))
                prize=e;
            if(prize&&use(u.id,prize->p,prize->id))continue;
        }
        if(layer(u)!=Layer::Ground)continue;
        if(u.kind==K::Scout&&!u.wing()&&u.cooldown<=0&&close(u.p,brain.core,flareReach)&&!close(u.p,brain.core,17))
            use(u.id,brain.core);
        auto breachWeapon=u.weapon(Armor::Wall);
        if(engagesOnRoute(u.order.type)&&breachWeapon!=Hit::None&&damageTable[int(breachWeapon)][int(Armor::Wall)]&&u.orders.size()<18){
            const Entity* obstacle=nullptr;
            for(auto* e:visibleFoes)if(e->kind==K::Wall&&e->gap(u.p)<u.range()+2&&
                e->gap(u.p)>=lowRange(u.kind)&&lane(u.p,u.order.dest,e->p)<1.75f&&
                (!obstacle||dist(e->p,u.p)<dist(obstacle->p,u.p)))obstacle=e;
            if(obstacle){
                u.orders.push_front(u.order);assign(u,{Act::Attack,obstacle->p,obstacle->id});
                ++brain.breaches;continue;
            }
        }
        if(!rammerAI(u)||attempts>=3||u.orders.size()>=18)continue;
        if(u.kind==K::Hauler&&(u.cargo||u.order.type!=Act::Mine||u.harvest>0))continue;
        const Entity* best=nullptr;
        float threshold=difficulty==1?72.f:41.f;
        for(auto* candidate:visibleFoes){
            auto& v=*candidate;
            if(!u.canCrush(v)||v.volatileTroop()||std::find(claimed.begin(),claimed.end(),v.id)!=claimed.end())continue;
            float d=dist(u.p,v.p);
            if(d>(u.kind==K::Hauler?3.8f:difficulty==1?6.7f:9.8f)||!grid.line(u.p,v.p))continue;
            P travelDir=unit(v.p-u.p);
            float turnCost=1-(travelDir.x*aim(u.yaw).x+travelDir.z*aim(u.yaw).z);
            float travelTime=std::max(0.f,d-collider(u.kind)-collider(v.kind))/speedOf(u)+turnCost*.34f;
            float danger=0,prize=v.spec().cost*(.6f+.4f*v.ratio());bool unsafe=false;
            if(v.kind==K::Engineer)prize+=250;
            for(auto* hostile:visibleFoes){
                auto& e=*hostile;
                float gap=lane(u.p,v.p,e.p);
                if(e.volatileTroop()&&gap<5.3f){unsafe=true;break;}
                if(e.id!=v.id&&gap<collider(u.kind)+.26f&&u.canCrush(e))prize+=e.spec().cost*.7f;
                if(e.silenced()||!e.canHit(u)||gap>e.range()+collider(u.kind))continue;
                if(building(e.kind)&&!powered(e))continue;
                if(tower(e.kind)&&e.directHit(u)>u.hp*.26f){unsafe=true;break;}
                danger+=e.directHit(u)*bound(1+(travelTime-std::max(e.shot,0.f))/std::max(.18f,e.interval()),0.f,7.f);
            }
            if(unsafe||danger>u.hp*.6f)continue;
            float gain=prize-danger*u.spec().cost/u.maxHealth()-17*travelTime-turnCost*24;
            if(gain>threshold){threshold=gain;best=&v;}
        }
        if(best){
            auto prev=u.order;
            if(give(Group{u.id},{Act::Crush,best->p,best->id})){
                if(engagesOnRoute(prev.type))u.orders.push_front(prev);
                claimed.push_back(best->id);++brain.ramOrders;++attempts;
            }
        }
    }
}
}
