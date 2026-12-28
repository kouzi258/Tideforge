#include "campaign.hpp"
#include "baselines.hpp"
#include <string_view>

namespace forge {
namespace {
using D=Detachment;
bool contains(const Group& list,Id id){
    return std::find(list.begin(),list.end(),id)!=list.end();
}
const Arena& perspective(D command){
    static const Arena southern=[](){
        auto a=northTheater();
        std::swap(a.bases[0],a.bases[1]);std::swap(a.ports[0],a.ports[1]);
        return a;
    }();
    static const Arena northern=[](){
        auto a=northTheater();
        a.bases={NorthMission::quay,NorthMission::port};
        a.ports={NorthMission::gate,P{-12,-103}};
        return a;
    }();
    return command==D::South?southern:command==D::Occupation?northern:northTheater();
}
}
// The same decision clock as the garrison controls when hidden crews
// move up to the headland. They require real team intel (including a
// destroyer or a spotter), not just an advancing mission counter.
void NorthMission::coastalOrders(Game& g){
    for(auto& post:outposts){
        if(post.engagedAt)continue;
        bool contact=false;
        for(auto& e:g.entities)if(e.ready()&&e.playerOwned()&&close(e.p,post.lookout,23)&&g.hasIntel(1,e)){
            contact=true;break;
        }
        if(!contact)continue;
        post.engagedAt=g.frame;
        for(size_t i=1;i<post.troops.size();++i)if(auto* u=g.find(post.troops[i])){
            auto p=g.grid.nearest(post.lookout+P{0,i==1?0.f:-2.5f},3);
            if(p==World::invalid||g.grid.separateIslands(u->p,p))continue;
            g.assign(*u,{Act::Move,p});++occupation.orders;
        }
        g.notify(L"东侧岛礁发现岚翼伏兵！护住登陆艇",2,4);
        g.cue(Cue::Siren,post.lookout,.62f);
    }
}
// The arena engine expects its commander in seat 1. Give each officer a
// private view of the current tick, including actual team vision. Ids stay
// stable, but allied detachments cannot be selected, staffed or reinforced.
// Only tactical orders and skill requests return to the authoritative game.
// Neither this translation nor the chapter runs in a normal bot match.
void NorthMission::think(Game& g,Commander& staff,int side,D command){
    const bool guard=command==D::Occupation;
    const int level=staff.level;
    if(guard&&portTakenAt)return;
    const bool plan=g.clock>=staff.brain.next;
    const bool react=level>0&&(g.frame-1)%responseTicks(level)==0;
    if(!plan&&!react)return;
    ++staff.calls;
    if(plan)++staff.decisions;
    if(guard)coastalOrders(g);
    auto outpost=[&](Id id)->const Outpost*{
        if(guard)for(auto& camp:outposts)if(contains(camp.troops,id))return &camp;
        return nullptr;
    };
    Game v(level,true,false,true,true,false,false,g.factions[1-side],g.factions[side],
           false,false,false,&perspective(command));
    v.started=true;v.frame=g.frame;v.clock=g.clock;
    v.nativePlan=guard?Game::Watch:Game::Pressure;
    v.fieldScreen=level>=2;v.noExhibition=true;
    v.brain=staff.brain;v.expert=staff.expert;
    v.entities=g.entities;v.houses=g.houses;
    v.opponentFog=side?g.opponentFog:g.fog;
    v.memory[1]=g.memory[side];
    v.grid.walk=g.grid.walk;v.water.walk=g.water.walk;v.littoral.walk=g.littoral.walk;
    v.grid.revision=g.grid.revision;v.water.revision=g.water.revision;v.littoral.revision=g.littoral.revision;
    auto project=[&](Entity& e){
        if(e.side<0)return;
        if((e.side==side&&e.commandGroup!=command)||contains(airPatrol,e.id)||contains(channelGuard,e.id)||
           (guard?(e.p.z> -88&&e.p.x<55):e.p.z< -92)){
            e.alive=false;e.carrier=0;return;
        }
        e.side=e.side==side?1:0;
        e.commandGroup=D::Main;
    };
    for(auto& e:v.entities)project(e);
    for(auto& e:v.houses)project(e);
    for(auto s:g.scans){s.side=int(s.side==side);v.scans.push_back(s);}
    for(auto s:g.shots){s.side=int(s.side==side);v.shots.push_back(s);}
    for(auto z:g.zones){z.side=int(z.side==side);v.zones.push_back(z);}
    v.sides[1]=command==D::Main?g.sides[side]:g.detachments[int(command)-1];
    v.sides[1].cash=0; // The scripted logistics officer owns the production lines.
    std::vector<SimEvent> requests;
    v.audit=&requests;
    v.bot();
    if(plan&&!guard)v.armadaAI();
    staff.brain=std::move(v.brain);staff.expert=std::move(v.expert);
    auto available=[&](Entity* e){
        if(guard&&e)if(auto* post=outpost(e->id);post&&
            (!post->engagedAt||(e->order.type==Act::Move&&g.frame-post->engagedAt<48)))return false;
        return e&&e->side==side&&e->commandGroup==command&&militaryUnit(e->kind)&&
            v.find(e->id)&&!e->courier()&&!transport(e->kind)&&!e->servicing();
    };
    for(auto& event:requests)if(std::string_view(event.event)=="use"){
        auto* u=g.find(event.actor);
        if(available(u)&&g.useSkill(u->id,event.at,event.target))++staff.skills;
    }
    // The theatre sets the objectives. Native AI retains focus fire, cover,
    // counterattacks, evasion, weapon choices, formation and reaction rate.
    for(auto& u:g.entities){
        if(!u.alive||!available(&u)||u.committing()||u.order.type==Act::Salvo)continue;
        const auto& nominee=v.entities[u.id-1];
        auto order=nominee.order;
        if(order.type!=Act::Move&&order.type!=Act::Advance&&order.type!=Act::Attack&&
           order.type!=Act::Crush&&order.type!=Act::Hold&&order.type!=Act::Ground)continue;
        if(order.target){
            auto* victim=g.find(order.target);
            if(!victim||victim->side==side||!g.hasIntel(side,*victim))continue;
            order.dest=victim->p;
        }
        if(auto* post=outpost(u.id)){
            // Honour the planner's fire choice, but never pursue a ship or
            // cross the beach into another commander's sector.
            if(order.type==Act::Attack){
                auto* enemy=g.find(order.target);
                if(!enemy||!g.eligible(u,*enemy)||enemy->gap(u.p)>u.range())order={Act::Hold};
            }else if(order.type!=Act::Hold&&(!close(order.dest,post->lookout,7)||
                 !g.grid.pass(order.dest)||g.grid.separateIslands(post->lookout,order.dest)))order={Act::Hold};
        }else if(guard){
            if(order.type!=Act::Hold&&(order.dest.z> -100||!g.grid.onLand(order.dest)||
                g.grid.separateIslands(port,order.dest)))continue;
        }else{
            // Before the pincer these are holding attacks, not a race to
            // demolish the other command post during a player's first sail.
            if(order.type!=Act::Hold&&(order.dest.z< -79||order.dest.x>55))continue;
            if(!blackOut&&order.type!=Act::Hold&&
               (side?order.dest.z>58:order.dest.z<8)){
                if(order.type==Act::Attack||order.type==Act::Crush)continue;
                order={Act::Advance,{bound(order.dest.x,-30.f,22.f),side?49.f:16.f}};
            }
        }
        if(u.order.type==order.type&&u.order.target==order.target&&
           (order.target||close(u.order.dest,order.dest,1.4f)))continue;
        u.orders.clear();
        g.assign(u,order);
        u.assault=!guard&&nominee.assault;
        ++staff.orders;
    }
}

void NorthMission::supply(Game& g,int side){
    auto command=side?D::Main:D::South;
    auto& staff=side?centre:south;
    int total=0,air=0,armour=0;
    for(auto& v:g.entities)if(v.alive&&v.side==side&&v.commandGroup==command){
        auto tally=[&](K k){
            if(!militaryUnit(k)||ship(k)||k==K::Hauler)return;
            ++total;
            if(flying(k))++air;
            if(vehicle(k))++armour;
        };
        tally(v.kind);
        for(auto& w:v.queue)tally(w.kind);
    }
    // A blacked-out production line can finish its current work at the
    // engine's low-power speed. Further dispatches require a powered plant.
    if(side&&blackOut&&!g.sides[side].online())return;
    const int limit=side?36:blackOut?34:25;
    for(auto& b:g.entities){
        if(total>=limit)break;
        if(b.side!=side||b.commandGroup!=command||!b.ready()||b.silenced()||!b.queue.empty())continue;
        K next=K::None;
        int n=staff.production;
        if(b.kind==K::Barracks){
            constexpr K troops[]={K::Rifle,K::Rocket,K::Medic,K::Rifle,K::Rocket,K::Skyguard,K::Rifle,K::Marksman};
            next=troops[(n+b.id)%std::size(troops)];
        }else if(b.kind==K::Factory&&armour<(side?13:9)){
            constexpr K tanks[]={K::Tank,K::Flak,K::Tank,K::Scout,K::Tank,K::Gun};
            next=tanks[(n+b.id)%std::size(tanks)];++armour;
        }else if(b.kind==K::Airfield&&air<(side?3:2)){
            next=air==1?K::Interceptor:K::Gunship;++air;
        }
        if(next==K::None)continue;
        // Negative receipts are non-refundable theatre supplies. They still
        // consume the actual building's time, runway, power and exit space.
        b.queue.push_back({next,0,-1});
        b.hasRally=b.attackRally=true;
        b.rally={-18.f+float((n*7)%27),blackOut?(side?-18.f:-30.f):(side?44.f:22.f)};
        ++staff.production;++total;
    }
}

void NorthMission::frontOrders(Game& g){
    think(g,occupation,1,D::Occupation);
    think(g,centre,1,D::Main);
    think(g,south,0,D::South);
    if(g.frame%20)return;
    supply(g,0);supply(g,1);
    for(auto& u:g.entities)if(u.ready()&&militaryUnit(u.kind)&&!u.playerOwned()&&
        !u.servicing()&&!u.committing()&&!u.courier()&&u.kind!=K::Hauler){
        const auto owner=u.commandGroup;
        if(owner==D::Occupation||owner==D::White)continue;
        if(contains(channelGuard,u.id)||contains(airPatrol,u.id)){
            if(!flying(u.kind)||u.order.type!=Act::Idle)continue;
            for(auto id:flotilla)if(auto* ship=g.find(id);ship&&close(ship->p,u.p,32)&&g.hasIntel(1,*ship)){
                g.assign(u,{Act::Advance,ship->p});break;
            }
            continue;
        }
        if(u.order.type==Act::Salvo||u.order.type==Act::Crush)continue;
        const bool rally=blackOut&&g.frame-changedAt<20;
        if(!rally&&(u.order.type!=Act::Idle||u.target))continue;
        P point=blackOut?(u.side?P{-17.f+float(u.id%25),8}:g.arena.bases[1]):
                         P{-18.f+float((u.id*7)%27),u.side?46.f:20.f};
        if(close(u.p,point,6)&&!blackOut)continue;
        g.assign(u,{Act::Advance,point});
    }
}
}
