#include "game.hpp"

namespace forge {
Relay* Game::objectiveAt(P p){
    for(auto* group:{&houses,&relays})for(auto& s:*group)
        if(s.alive&&s.gap(p)<.28f)return &s;
    return nullptr;
}

int Game::houseSeats(const Entity& house,int side)const{
    if(!house.garrisonable()||!house.alive)return 0;
    int seats=house.capacityInside()-int(house.passengers.size());
    // A command in the fog must not reserve a seat for the other team,
    // or let them infer that an invisible squad was given an order.
    for(const auto& u:entities)if(u.alive&&infantry(u.kind)&&(!garrisonRace||u.side==side)){
        auto entering=[&](const Order& o){return o.type==Act::Garrison&&o.target==house.id;};
        if(entering(u.order)||std::any_of(u.orders.begin(),u.orders.end(),entering))--seats;
    }
    return std::max(0,seats);
}

void Game::enterHouse(Entity& u){
    auto* h=find(u.order.target);
    if(!h||!h->garrisonable()||(h->side>=0&&h->side!=u.side)||int(h->passengers.size())>=h->capacityInside()){
        dispatch(u);return;
    }
    if(h->gap(u.p)>1.95f){
        if(travel(u,h->p,true)&&h->gap(u.p)>1.95f)dispatch(u);
        return;
    }
    h->side=u.side;h->faction=u.faction;
    if(audit)audit->push_back({frame,u.side,"garrison",u.id,u.kind,h->p,h->id});
    stop(u);u.orders.clear();u.skill=0;u.alive=false;u.moving=false;
    u.carrier=h->id;u.p=u.previous=h->p;u.seaborne=false;
    h->passengers.push_back(u.id);h->occupied=int(h->passengers.size());
    rosterChanged=true;
    if(!u.side&&h->occupied==1){cue(Cue::Ready,h->p);notify(L"驻军就位  ·  射程提升   选中建筑按 F 撤出",1,3);}
}

void Game::garrisonStep(){
    for(auto& h:houses)if(h.alive&&h.side>=0&&!h.silenced()){
        for(int i=0;i<int(h.passengers.size());++i){
            auto& u=entities[h.passengers[i]-1];
            if(u.silenced()||u.shot>0||u.spec().hit==Hit::None)continue;
            if(u.rethink>0){u.rethink-=timeStep;continue;}
            u.rethink=.20f;
            auto* victim=find(acquire(u,u.range()+3));
            if(!victim)continue;
            u.turret=u.yaw=angle(victim->p-h.p);
            // Each window fires the occupant's own ammunition. Preserve its
            // health, reload timer, experience, command groups and identity.
            P offset=aim(u.yaw)*2.f+aim(u.yaw-pi*.5f)*(.72f*(i%3-1));
            u.p=h.p+offset;u.altitude=1.32f+.32f*(i/3);
            fire(u,victim,victim->p);
            u.p=h.p;u.altitude=0;h.lastFire=clock;
        }
    }
}

bool Game::evacuate(Entity& h,bool collapse){
    if(h.kind!=K::House||h.passengers.empty())return false;
    int team=h.side;
    int released=0;
    Group remaining;
    for(Id id:h.passengers){
        auto& u=entities[id-1];
        auto& nav=map(u.kind);
        auto blocked=[&](P p){
            if(h.gap(p)<.65f)return true;
            for(auto& a:entities)if(a.alive&&!flying(a.kind)&&!building(a.kind)&&
                    close(p,a.p,collider(u.kind)+collider(a.kind)+.15f))return true;
            return false;
        };
        P out=nav.nearest(h.p+aim(id*2.4f)*4.85f,8,blocked);
        if(out==World::invalid){
            if(!collapse){remaining.push_back(id);continue;}
            out=nav.nearest(h.p,20);
            if(out==World::invalid)out=h.p; // The destroyed footprint clears on refresh.
        }
        u.carrier=0;u.p=u.previous=out;u.alive=true;u.altitude=0;
        u.seaborne=amphibious(u.kind)&&offshore(out);u.yaw=u.turret=angle(out-h.p);
        stop(u);
        if(collapse&&(!h.fieldFort||clock<h.expires)){u.hp=std::max(1.f,u.hp*.65f);u.slowed=2;}
        ++released;
    }
    h.passengers=std::move(remaining);h.occupied=int(h.passengers.size());
    if(!h.occupied)h.side=-1;
    if(!team&&!collapse){
        if(released)cue(Cue::Order,h.p);
        notify(h.occupied?L"出口被堵，仍有驻军":L"驻军已撤出",h.occupied?2:1);
    }
    rosterChanged=true;
    return released>0;
}

void Game::destroyObjective(Entity& t){
    int team=t.side;
    if(t.garrisonable())evacuate(t,true);
    t.alive=false;t.hp=0;t.side=-1;dirty=true;
    if(t.drum())return;
    effects.push_back({t.seaborne?Fx::Splash:Fx::Boom,t.p,t.p,clock,1.5f,team<0?0:team,4.2f,.8f});
    if(visible(t.p)||team==0){
        cue(Cue::Blast,t.p);
        notify(t.kind==K::Station?std::wstring(t.spec().shortName)+L"已摧毁":
            portBuilding(t.feature)?std::wstring(t.spec().shortName)+L"倒塌":L"驻军楼倒塌",team==0?2:0,3.5f);
    }
}
}
