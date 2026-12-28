#include "game.hpp"
#include "player_seats.hpp"

namespace forge {
namespace {
float boardDistance(K k){return k==K::Lander?10.f:4.75f;}
}
Landing Game::landing(K k,P p)const{
    if(!transport(k)||!arena.inside(p))return {};
    P ground=grid.nearest(p,4);
    if(ground==World::invalid||!close(ground,p,4.25f))return {};
    if(k==K::Lift)return {ground,ground};
    // Only a real coastal beach can serve as an unloading point. The boat
    // stays in its own navigation layer for the whole manoeuvre.
    P point=water.nearest(ground,10);
    if(point==World::invalid||!close(point,ground,9.35f))return {};
    return {ground,point};
}
int Game::reservedSeats(const Entity& ferry)const{
    int seats=0;
    for(auto& u:entities)if(u.alive&&u.order.type==Act::Board&&u.order.target==ferry.id)
        seats+=seatCost(ferry.kind,u.kind);
    return seats;
}
int Game::board(std::span<const Id> ids,Id target){
    auto* ferry=find(target);
    if(drill||winner!=-1||!ferry||!ferry->mainForce()||!ferry->ready()||!transport(ferry->kind)||ferry->courier()||ferry->order.type==Act::Unload)return 0;
    int reserved=reservedSeats(*ferry);
    int free=capacity(ferry->kind)-ferry->occupied-reserved;
    if(free<=0)return 0;
    Group possible;
    P shore=World::invalid;
    // A ferry can pick up from just one landmass per stop. Keep an
    // existing meeting point even if the next group is on another island.
    if(reserved)for(auto& u:entities)if(u.alive&&u.order.type==Act::Board&&u.order.target==target){
        shore=u.order.dest;break;
    }
    for(auto id:ids){
        auto* u=find(id);
        if(!u||!u->ready()||!u->sameCommand(*ferry)||u->order.type==Act::Board)continue;
        int needed=seatCost(ferry->kind,u->kind);
        if(needed&&needed<=free&&std::find(possible.begin(),possible.end(),id)==possible.end()){
            if(!amphibious(u->kind)){
                if(shore==World::invalid)shore=u->p;
                else if(grid.separateIslands(shore,u->p))continue;
            }
            possible.push_back(id);free-=needed;
        }
    }
    if(possible.empty())return 0;
    P dock=ferry->p,meeting=World::invalid;
    auto acrossSea=[&](P p){return shore!=World::invalid&&grid.separateIslands(shore,p);};
    if(reserved){
        if(ferry->order.type==Act::Move)dock=ferry->order.dest;
        meeting=shore;
    }else if(ferry->kind==K::Lift){
        P centre{};
        for(auto id:possible)centre+=find(id)->p;
        dock=grid.nearest(centre/float(possible.size()),16,acrossSea);
        if(dock==World::invalid&&shore!=World::invalid)dock=grid.nearest(shore,16,acrossSea);
        meeting=dock;
    }else{
        // Search from the vessel first. If the only nearby beach is on
        // another island, call the boat to the passengers' own shoreline.
        P beach=grid.nearest(dock,54,acrossSea);
        if(beach==World::invalid){
            P origin=shore==World::invalid?find(possible.front())->p:shore;
            P approach=water.nearest(origin,arena.halfX);
            if(approach==World::invalid)return 0;
            beach=grid.nearest(approach,12,acrossSea);
            if(beach==World::invalid)return 0;
        }
        if(!close(dock,beach,8.4f))dock=water.nearest(beach,12);
        if(dock!=World::invalid)meeting=grid.nearest(dock,10,acrossSea);
    }
    if(dock==World::invalid||meeting==World::invalid||!close(meeting,dock,boardDistance(ferry->kind)-.4f))return 0;
    ferry->orders.clear();
    if(!close(dock,ferry->p,.5f))assign(*ferry,{Act::Move,dock});
    else stop(*ferry,Act::Hold);
    for(auto id:possible){
        auto& u=*find(id);
        u.orders.clear();assign(u,{Act::Board,meeting,target});
    }
    started=true;return int(possible.size());
}
void Game::embarkStep(Entity& u){
    auto* ferry=find(u.order.target);
    int cost=ferry?seatCost(ferry->kind,u.kind):0;
    if(!ferry||u.side!=ferry->side||cost<=0||cost+ferry->occupied>capacity(ferry->kind)||
        ferry->order.type==Act::Unload){dispatch(u);return;}
    P dock=ferry->order.type==Act::Move?ferry->order.dest:ferry->p;
    float range=boardDistance(ferry->kind);
    if(!close(dock,u.order.dest,range+.1f)){
        // Giving a transport another travel order releases the embark reservation.
        dispatch(u);return;
    }
    if(close(ferry->p,u.p,range)&&close(dock,ferry->p,1.3f)){
        effects.push_back({Fx::Deploy,u.p,u.p,clock,.7f,u.side,.95f});
        u.orders.clear();stop(u);
        u.skill=0;u.moving=false;
        u.carrier=ferry->id;u.alive=false;
        ferry->passengers.push_back(u.id);ferry->occupied+=cost;
        rosterChanged=true;
        if(!u.side){
            cue(Cue::Motor,ferry->p,.46f);
            if(!reservedSeats(*ferry))notify(std::wstring(ferry->spec().name)+L"   登乘完成，选中后按 F 卸载",1,3);
        }
        return;
    }
    if(!close(u.p,u.order.dest,.65f)&&travel(u,u.order.dest)&&!close(u.p,dock,range)){
        // A new wall can divide a previously reachable shore.
        if(!u.side)notify(L"登乘路线受阻，已释放预留舱位",2);
        dispatch(u);
    }
}
void Game::unloadStep(Entity& ferry){
    const auto o=ferry.order;
    if(ferry.passengers.empty()||!transport(ferry.kind)){dispatch(ferry);return;}
    if(!close(ferry.p,o.approach,1.1f)&&!(arena.north&&ferry.kind==K::Lander&&close(ferry.p,o.dest,8.9f))){
        if(!travel(ferry,o.approach)||close(ferry.p,o.approach,1.1f))return;
        if(!close(ferry.p,o.dest,boardDistance(ferry.kind)+.25f)){
            if(!ferry.side)notify(L"卸载点受阻，请改选位置",2);
            dispatch(ferry);return;
        }
    }
    if(ferry.silenced())return;
    ferry.lowering+=timeStep;
    if(ferry.kind==K::Lander)ferry.yaw=turn(ferry.yaw,angle(o.dest-ferry.p),timeStep*3.5f);
    if(ferry.kind==K::Lift)ferry.altitude=std::max(.56f,cruiseHeight(ferry.kind)-ferry.lowering*4.2f);
    if(ferry.lowering<.95f)return;
    Group unloaded;
    auto before=ferry.passengers.size();
    int index=0;
    std::erase_if(ferry.passengers,[&](Id id){
        auto& v=entities[std::size_t(id-1)];
        float facing=ferry.yaw+float(index)*2*pi/float(before);
        P slot=o.dest+aim(facing)*(ferry.kind==K::Lift?3.92f:before>1?2.43f:0.f);
        index++;
        auto occupied=[&](P q){
            if(!close(q,o.dest,6.2f))return true;
            for(auto& other:entities)if(other.alive&&plane(other.kind)==Layer::Ground&&!building(other.kind)){
                if(close(other.p,q,collider(v.kind)+collider(other.kind)+.15f))return true;
            }
            return false;
        };
        P p=grid.nearest(slot,5,[&](P q){return occupied(q)||(ferry.kind==K::Lift&&close(q,ferry.p,3.4f));});
        if(p==World::invalid)p=grid.nearest(o.dest,6,occupied);
        if(p==World::invalid)return false;
        v.p=v.previous=p;v.carrier=0;v.alive=true;v.moving=false;v.seaborne=false;
        v.yaw=v.turret=ferry.yaw;v.assault=!humanControls(ferry.side);
        ferry.occupied-=seatCost(ferry.kind,v.kind);
        if(ferry.wing()){
            v.stimulant=std::max(v.stimulant,5.f);
            effects.push_back({Fx::Overload,p,p,clock,.86f,v.side,1.95f});
        }
        if(!humanControls(ferry.side)){
            assign(v,{Act::Advance,brain.core});
        }
        unloaded.push_back(id);
        return true;
    });
    rosterChanged=true;
    if(before>ferry.passengers.size()){
        if(!ferry.wing())smoke.push_back({ferry.side,o.dest,clock,clock+5});
        effects.push_back({Fx::Deploy,o.dest,o.dest,clock,1.1f,ferry.side,2.6f});
        if(!ferry.side){
            cue(Cue::Ready,o.dest);
            if(arena.north&&ferry.kind==K::Lander){
                std::erase_if(lastLanding,[&](Id id){
                    auto* u=find(id);return !u||!u->playerOwned()||!close(u->p,o.dest,14.f);
                });
                lastLanding.insert(lastLanding.end(),unloaded.begin(),unloaded.end());
            }else lastLanding=unloaded;
            notify(L"部队已抵达    按 V 选中本批部队",1,4);
        }
    }
    if(!ferry.passengers.empty()&&!ferry.side)notify(L"地面空间不足，其余部队留在舱内",2);
    ferry.cooldown=cooldowns[ix(ferry.kind)];dispatch(ferry);
    if(!humanControls(ferry.side)&&ferry.passengers.empty()){
        auto* yard=first(1,ferry.kind==K::Lift?K::Airfield:K::Shipyard);
        if(yard)assign(ferry,{Act::Move,destination(ferry.kind,yard->p,14)});
    }
}
}
