#include "game.hpp"
#include <algorithm>

namespace forge {
void Game::rememberSites(){
    for(int side=0;side<2;++side){
        auto& known=memory[side];
        for(auto& item:known)item.hidden=true;
        for(const auto& e:entities){
            if(!e.alive||e.side==side||(!building(e.kind)&&e.kind!=K::MCV)||civic(e.kind)||!hasIntel(side,e))continue;
            auto old=std::find_if(known.begin(),known.end(),[&](auto& item){return item.id==e.id;});
            if(e.kind==K::MCV){
                if(old!=known.end())known.erase(old);
                continue;
            }
            Sighting now{e.id,e.kind,e.faction,e.p,frame,false};
            if(old==known.end())known.push_back(now);else *old=now;
        }
        // A sale, capture, transformation or kill outside sight cannot erase
        // the last observation. Only a new observation can contradict it.
        std::erase_if(known,[&](const Sighting& item){return item.hidden&&canSee(side,item.p);});
    }
}
const Sighting* Game::sighting(int side,Id id)const{
    if(side>=0&&side<=1&&id>0)for(auto& item:memory[side])if(item.id==id)return &item;
    return nullptr;
}
const Sighting* Game::silhouette(int side,P p)const{
    if(side<0||side>1)return nullptr;
    for(auto& item:memory[side])if(item.hidden&&!canSee(side,item.p)){
        auto& r=rule(item.kind,item.faction);
        auto delta=p-item.p;
        if(std::abs(delta.x)<=r.width*.5f+.23f&&std::abs(delta.z)<=r.depth*.5f+.23f)return &item;
    }
    return nullptr;
}
bool Game::blindFire(Entity& gun){
    if(legacy||!mist||!indirectFire(gun.kind)||gun.order.memory<0||gun.carrier||
       (gun.order.type!=Act::Idle&&gun.order.type!=Act::Hold)||!gun.orders.empty())return false;
    auto ammo=gun.floorWeapon();
    if(ammo==Hit::None||gun.silenced())return false;
    const Sighting* best=nullptr;
    float high=-1e6f;
    for(auto& seen:memory[gun.side]){
        if(!seen.hidden||canSee(gun.side,seen.p))continue;
        auto distance=dist(gun.p,seen.p);
        if(distance>gun.range()||distance<lowRange(gun.kind))continue;
        if(!baseHit(ammo,rule(seen.kind,seen.faction).armor,gun.spec().baseDamage))continue;
        if(friendlyFire(ammo)){
            float danger=munitionRadius(gun.kind,ammo)+.5f;
            if(std::any_of(entities.begin(),entities.end(),[&](const Entity& ally){
                return ally.alive&&ally.side==gun.side&&!flying(ally.kind)&&ally.gap(seen.p)<=danger;
            }))continue;
        }
        float score=(tower(seen.kind)?18.f:seen.kind==K::Wall?-40.f:0.f)-distance-.003f*(frame-seen.seen);
        if(score>high){high=score;best=&seen;}
    }
    if(!best)return false;
    gun.target=0;
    float bearing=angle(best->p-gun.p);
    gun.turret=turn(gun.turret,bearing,timeStep*(infantry(gun.kind)?14.f:6.1f));
    if(infantry(gun.kind))gun.yaw=gun.turret;
    if(gun.shot<=0&&std::cos(bearing-gun.turret)>.95f){
        if(audit)audit->push_back({frame,gun.side,"blind_fire",gun.id,gun.kind,best->p});
        fire(gun,nullptr,best->p);
    }
    return true;
}
void Game::salvageAI(){
    // Sell at most one doomed, redundant site per second. Never abandon
    // the last holding, an air wing, a key producer, a tech lab or a HQ.
    if(holdingCount(1)<=1||expert.showing())return;
    Id doomed=0;
    int value=0;
    for(const auto& b:entities){
        if(!b.ready()||b.side!=1||!building(b.kind)||civic(b.kind)||b.kind==K::Base||
           b.kind==K::Wall||superweapon(b.kind)||b.ratio()>.17f||clock-b.lastHit>1.7f||
           b.kind==K::Airfield||!b.queue.empty())continue;
        if(!tower(b.kind)&&count(1,b.kind)<2)continue;
        if(b.kind==K::Plant&&sides[1].power-b.spec().power<sides[1].used)continue;
        if(b.kind==K::Refinery||b.saleValue()<=value)continue;
        // A tested fire lane or visible attacker, never a hidden target.
        bool pressured=std::any_of(entities.begin(),entities.end(),[&](const Entity& e){
            return e.ready()&&!e.side&&hasIntel(1,e)&&e.canHit(b)&&!e.silenced()&&b.gap(e.p)<=e.range()+.5f;
        });
        if(pressured){doomed=b.id;value=b.saleValue();}
    }
    if(doomed)sell(doomed);
}
Group Game::prepareSquads(){
    Group lead;
    if(!blitz)return lead;
    for(auto& e:entities)if(e.side==0){
        if(building(e.kind)){
            if(e.kind==K::Factory)e.reinforce=1;
            if(e.kind==K::Barracks)e.reinforce=2;
            if(e.kind==K::Airfield)e.reinforce=3;
            if(e.kind==K::Shipyard)e.reinforce=4;
            continue;
        }
        int slot=ship(e.kind)?4:flying(e.kind)?3:infantry(e.kind)?2:1;
        e.groups=squadBit(slot);
        if(e.kind==K::Bombard||e.kind==K::Barrage||e.kind==K::Gun)e.groups|=squadBit(5);
        if(slot==1)lead.push_back(e.id);
    }
    return lead;
}
}
