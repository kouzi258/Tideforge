#include "game.hpp"

namespace forge {
// A hangar is retained for the entire life of a fixed-wing aircraft.
// Reservations are separate from the single shared refuelling runway.
void Game::assignHangars(){
    std::vector<Entity*> fields;
    for(auto& a:entities)if(a.ready()&&a.kind==K::Airfield){
        fields.push_back(&a);
        a.slots=int(std::count_if(a.queue.begin(),a.queue.end(),[](auto& w){return fixedWing(w.kind);}));
    }
    for(auto& e:entities)if(e.alive&&fixedWing(e.kind)){
        auto* a=find(e.hangar);
        if(a&&a->ready()&&a->sameCommand(e)&&a->kind==K::Airfield&&a->slots<hangarSlots)++a->slots;
        else e.hangar=0;
    }
    for(auto& e:entities)if(e.alive&&fixedWing(e.kind)&&!e.hangar){
        Entity* best=nullptr;
        for(auto* a:fields)if(a->sameCommand(e)&&a->slots<hangarSlots&&
                (!best||norm2(e.p-a->p)<norm2(e.p-best->p)))best=a;
        if(best){++best->slots;e.hangar=best->id;}
    }
}

P Game::runway(const Entity& a)const{
    // The Seawall apron is south of the control tower. The Gale pad is central.
    return a.p+P{0,a.wing()?0.f:1.88f};
}

std::wstring Game::flightStatus(const Entity& u)const{
    if(!magazine(u.kind))return {};
    switch(u.flight){
        case Flight::Ready:return u.rounds==u.roundLimit()?L"弹药充足":u.rounds<=1?L"余弹不足":L"携弹作战";
        case Flight::Dropping:return L"集束投放中";
        case Flight::Return:return L"空舱  ·  自动返航";
        case Flight::Holding:return L"空舱  ·  等待机位";
        case Flight::Landing:return L"空舱  ·  正在降落";
        case Flight::Loading:{
            const Entity* a=find(u.home);
            if(!a||!a->ready()||!a->sameCommand(u))return L"机场失效  ·  改降";
            if(!account(u).online())return L"缺电  ·  暂停装填";
            if(a->silenced()||u.silenced())return L"封锁  ·  暂停装填";
            return u.resupply>serviceTime(u.kind)*.75f?L"装填即将完成":L"正在装填";
        }
        case Flight::Takeoff:return L"满载  ·  起飞";
        case Flight::Stranded:return L"空舱  ·  等待可用机位";
    }
    return {};
}

void Game::returnToBase(Entity& u){
    u.flight=Flight::Return;
    u.home=0;u.target=0;u.returnTicket=0;u.resupply=0;u.path.clear();
    // Attack and advance orders survive a sortie. They use last known intel,
    // not the enemy's current coordinates under the fog of war.
    if(u.playerOwned())notify(std::wstring(u.spec().shortName)+L"  ·  弹舱已空，自动返航",0,2.6f);
}

void Game::flightStep(Entity& u){
    if(u.flight==Flight::Takeoff){
        // Once loaded the aircraft owns its bombs even if the airfield is lost.
        u.altitude=std::min(cruiseHeight(u.kind),u.altitude+timeStep*4.1f);
        if(u.altitude>=cruiseHeight(u.kind)){
            u.flight=Flight::Ready;u.rethink=0;u.returnTicket=0;u.shot=0;
        }
        return;
    }
    auto airfield=[&](const Entity* b){
        return u.hangar&&b&&b->sameCommand(u)&&b->kind==K::Airfield&&b->ready();
    };
    auto* a=find(u.home);
    if(!airfield(a)||(!powered(*a)&&a->silenced()&&account(u).online()&&frame%10==0)){
        // Prefer an active runway. A second airport reduces queuing even when
        // slightly further away. Keep a closed one as fallback during a blackout.
        float minimum=1.e9f;
        Entity* closest=nullptr;
        for(auto& airport:entities)if(airfield(&airport)){
            int waiting=0;
            for(const auto& other:entities)
                if(&other!=&u&&other.alive&&other.servicing()&&other.home==airport.id)waiting++;
            float score=dist(u.p,runway(airport))/speedOf(u)+waiting*(serviceTime(u.kind)+2.55f);
            if(!powered(airport))score+=1000.f;
            if(&airport==a)score-=100.f;
            if(score<minimum){minimum=score;closest=&airport;}
        }
        if(!closest){
            if(u.flight!=Flight::Stranded&&u.playerOwned())notify(L"暂无可用机位  ·  可移动，增建机场后自动返航",2,5);
            u.flight=Flight::Stranded;u.home=0;u.resupply=0;u.returnTicket=0;
            if(u.order.type==Act::Move&&travel(u,u.order.dest))dispatch(u);
            return;
        }
        if(closest!=a){
            if(u.playerOwned()&&(u.home||u.flight==Flight::Stranded))notify(L"已找到己方机场  ·  自动改降",1,3);
            a=closest;u.home=a->id;u.returnTicket=0;u.resupply=0;u.flight=Flight::Return;
        }
    }
    P pad=runway(*a);
    if(u.flight==Flight::Loading){
        if(!powered(*a)||u.silenced())return;
        bool fast=hasProtocol(u.side,ProtocolId::Turnaround);
        u.resupply+=timeStep*(fast?1.5f:1.f);
        if(u.resupply+.0001f>=serviceTime(u.kind)){
            u.resupply=serviceTime(u.kind);u.rounds=u.roundLimit();u.flight=Flight::Takeoff;
            if(fast)u.hp=std::min(float(u.maxHealth()),u.hp+.18f*u.maxHealth());
            effects.push_back({Fx::Pulse,pad,pad,clock,.88f,u.side,3.2f,u.altitude});
            if(u.playerOwned()){cue(Cue::Fly,u.p,.54f);notify(std::wstring(u.spec().shortName)+L"  ·  装填完成",1,2.4f);}
        }
        return;
    }
    if(u.flight==Flight::Landing){
        u.yaw=turn(u.yaw,u.side?pi:0,.19f);u.turret=u.yaw;
        u.altitude=std::max(padHeight(a->faction),u.altitude-timeStep*3.4f);
        if(u.altitude<=padHeight(a->faction))u.flight=Flight::Loading;
        return;
    }
    // Approaching aircraft reserve a single pad on arrival, not at launch.
    if(!u.returnTicket&&close(u.p,pad,9.f))u.returnTicket=frame;
    int ahead=0;
    for(auto& other:entities)if(other.alive&&other.servicing()&&other.id!=u.id&&other.home==a->id){
        if(other.onPad()||(other.returnTicket&&(!u.returnTicket||other.returnTicket<u.returnTicket||
            (other.returnTicket==u.returnTicket&&other.id<u.id))))++ahead;
    }
    if(ahead&&u.returnTicket){
        u.flight=Flight::Holding;
        // A slow racetrack outside the final approach keeps the deck readable.
        float arc=clock*.58f+ahead*2.4f;
        travel(u,arena.confine(pad+aim(arc)*(6.4f+.85f*(ahead/4)),3.f),true);
        return;
    }
    u.flight=Flight::Return;
    if(!travel(u,pad,true))return;
    u.p=pad;u.bank=u.pitch=0;u.flight=Flight::Landing;u.moving=false;
}
}
