#include "game.hpp"

namespace forge {
// A site last seen under fog remains a hypothesis until revisited.
bool Game::knowsOrbitalAI()const{
    if(!nativePlan)return count(0,K::Orbital)>0;
    return std::any_of(brain.sites.begin(),brain.sites.end(),[](const auto& b){return b.kind==K::Orbital;});
}

// The hauler retains its claim to the ore and its actual load. It makes
// one cross-track detour only if a visible heavy is on a collision course.
void Game::harvesterGuardAI(){
    if(difficulty<2||blitz)return;
    for(auto& h:entities){
        if(!h.ready()||h.side!=1||h.kind!=K::Hauler||h.anchored||h.silenced()||
           h.order.type!=Act::Mine||!h.orders.empty())continue;
        for(const auto& rig:entities){
            if(rig.side||!rig.ready()||!rig.moving||!rig.canCrush(h)||
               !close(h.p,rig.p,impossible()?11.f:8.f)||!hasIntel(1,rig))continue;
            const P direction=unit(rig.p-rig.previous),offset=h.p-rig.p;
            const float along=direction.x*offset.x+direction.z*offset.z;
            const float across=direction.z*offset.x-direction.x*offset.z;
            if(along<=0||std::abs(across)>collider(h.kind)+collider(rig.kind)+.45f)continue;
            const P step=P{direction.z,-direction.x}*(across<0?-5.5f:5.5f);
            P safe=World::invalid;
            for(float sign:{1.f,-1.f}){
                P to=snapped(h.p+step*sign+direction*2.f);
                if(!arena.inside(to)||!littoral.pass(to)||!littoral.pass((h.p+to)*.5f))continue;
                safe=to;break;
            }
            if(safe==World::invalid)continue;
            auto job=h.order;job.leg=Leg::ResumeMine;
            if(give(Group{h.id},{Act::Move,safe})){h.orders.push_back(job);break;}
        }
    }
}

// Match purchases to a deficit, never to a raw count of all enemy actors.
// In a lull the opening is a tie breaker. Keep support units and tech funded.
K Game::counterUnitAI(K fallback)const{
    if(!nativePlan||difficulty==0||blitz||joint||fallback==K::Hero||fallback==K::Sentinel)return fallback;
    int armor=0,boots=0,choppers=0,artillery=0,ships=0,aa=0;
    for(const auto& e:entities){
        if(!e.ready()||e.side||!hasIntel(1,e))continue;
        if(e.kind==K::MCV){
            if(std::any_of(entities.begin(),entities.end(),[&](const auto& b){
                return b.side&&b.alive&&(b.kind==K::Refinery||b.kind==K::Base||b.kind==K::Hauler)&&close(e.p,b.p,26);}))armor+=3;
        }else if(e.kind==K::Gunship||e.kind==K::Bomber)++choppers;
        else if(e.kind==K::Cruiser||e.kind==K::Carrier)++ships;
        else if(e.kind==K::Bombard||e.kind==K::Gun||e.kind==K::Barrage)++artillery;
        else if(e.kind==K::Tank||e.kind==K::Siege||e.kind==K::Scout)++armor;
        else if(e.kind==K::Sam||e.kind==K::Skyguard||e.kind==K::Flak||e.kind==K::Interceptor)++aa;
        else if(infantry(e.kind))++boots;
    }
    auto have=[&](K k){return count(1,k,true);};
    auto available=[&](K k){return missing(1,k)==K::None&&have(k)<6;};
    const bool strong=difficulty>=2;
    if(choppers&&have(K::Skyguard)+have(K::Flak)<std::min(6,choppers+int(strong)))
        return have(K::Factory)&&have(K::Skyguard)?K::Flak:K::Skyguard;
    if(armor&&(strong||armor>=2)&&have(K::Rocket)+have(K::Tank)<std::min(8,armor+2))
        return have(K::Factory)&&have(K::Rocket)>=2&&sides[1].cash>rule(K::Tank).cost?K::Tank:K::Rocket;
    if(!strong)return fallback;
    if(ships&&technology(1)>=2&&have(K::Airfield)&&have(K::Mariner)<std::min(3,ships+1)&&available(K::Mariner))
        return K::Mariner;
    if(artillery&&!aa&&have(K::Airfield)&&have(K::Gunship)<2&&available(K::Gunship))return K::Gunship;
    if(boots>=4&&have(K::Scout)+have(K::Marksman)<std::min(4,boots/2)){
        if(technology(1)>=2&&have(K::Barracks))return K::Marksman;
        if(have(K::Factory))return K::Scout;
    }
    if(brain.purchased<5&&clock<140&&have(K::Barracks)){
        if(nativePlan==Watch&&have(K::Rocket)<3)return K::Rocket;
        if(nativePlan==Pressure&&have(K::Rifle)<6)return K::Rifle;
        if(nativePlan==Develop&&!have(K::Engineer)&&!brain.objectiveRuns&&clock>=25)return K::Engineer;
    }
    return fallback;
}

// A town near a public supply point can screen an engineer and reveal
// a crossing. Send a small detachment to the map coordinates. The name,
// occupants and even survival of the house remain unknown until sighted.
void Game::coverCrossingAI(Group& home){
    if(!nativePlan||difficulty<2||joint||!arena.large||clock>62||home.empty())return;
    const P startAt=arena.bases[1];
    P post=World::invalid;
    float best=1.e6f;
    for(int i=0;i<int(arena.stations.size());++i){
        if(arena.facility(i)!=Service::Supply)continue;
        for(auto p:arena.towns){
            const float gap=dist(p,arena.stations[i]);
            if(gap>17||grid.separateIslands(startAt,p))continue;
            float weight=gap*4+dist(startAt,p);
            if(weight<best){post=p;best=weight;}
        }
    }
    if(post==World::invalid)return;
    const Entity* visibleHouse=nullptr;
    for(const auto& h:houses)if(h.p==post&&hasIntel(1,h)){visibleHouse=&h;break;}
    const bool denied=visibleHouse&&visibleHouse->side==0;
    const P toward=unit(startAt-post),cross={-toward.z,toward.x};
    // Use the movement orders themselves as the roster so that saving
    // en route and restoring a game never sends a second detachment.
    int rifles=0,rockets=0;
    for(auto i=home.begin();i!=home.end();){
        auto* u=find(*i);
        if(!u||(u->kind!=K::Rifle&&u->kind!=K::Rocket)||u->order.type!=Act::Move||
           !close(u->order.dest,post,8)){++i;continue;}
        if(denied){
            const P fallback=grid.nearest(post+toward*27.f+cross*9.f,8);
            if(fallback!=World::invalid)give(Group{*i},{Act::Move,fallback});
        }else if(visibleHouse&&houseSeats(*visibleHouse,1)>0)
            give(Group{*i},{Act::Garrison,post,visibleHouse->id});
        if(u->kind==K::Rocket)++rockets;else ++rifles;
        i=home.erase(i);
    }
    if(clock>10||denied||home.size()<5||brain.groundAlert>clock)return;
    for(auto i=home.begin();i!=home.end()&&home.size()>4;){
        auto* u=find(*i);
        if(!u||u->target||u->order.type!=Act::Idle||!u->orders.empty()||!close(u->p,startAt,20)){++i;continue;}
        bool rocket=u->kind==K::Rocket;
        if(!(rocket?!rockets&&impossible():u->kind==K::Rifle&&!rifles)){++i;continue;}
        P gate=grid.nearest(post+toward*4.f+cross*(rocket?1.3f:-1.3f),4);
        if(gate==World::invalid||!give(Group{*i},{Act::Move,gate})){++i;continue;}
        if(rocket)++rockets;else ++rifles;
        i=home.erase(i);
    }
}

// Separate the mine picket from the mobile field force. One decoy must
// not peel the entire attacking wave away from the front.
void Game::planFrontAI(Group& home){
    coverCrossingAI(home);
    if(!difficulty||joint||home.size()<5)return;
    int remaining=impossible()?2:1;
    for(const auto& ref:entities){
        if(!remaining||home.size()<5)break;
        if(!ref.ready()||ref.side!=1||ref.kind!=K::Refinery||ref.rallyMine<0||!minerAt(ref.rallyMine))continue;
        const P aim=ref.p+unit(brain.core-ref.p)*7.f;
        P point=grid.nearest(aim,6);
        if(point==World::invalid||!close(point,ref.p,12))continue;
        float best=1e6f;auto slot=home.end();
        for(auto i=home.begin();i!=home.end();++i){
            auto* u=find(*i);
            if(!u||(u->kind!=K::Rocket&&u->kind!=K::Tank&&u->kind!=K::Rifle)||u->target||u->assault||
               !u->orders.empty()||(u->order.type!=Act::Idle&&!(u->order.type==Act::Advance&&close(u->order.dest,point,4))))continue;
            float d=dist(u->p,point);
            if(d>31||grid.separateIslands(u->p,point))continue;
            d+=u->kind==K::Rocket?0.f:u->kind==K::Tank?6.f:4.f;
            if(u->order.type==Act::Advance)d-=12;
            if(d<best){slot=i;best=d;}
        }
        if(slot==home.end())continue;
        auto* u=find(*slot);
        if(!close(u->p,point,4)&&u->order.type==Act::Idle)give(Group{*slot},{Act::Advance,point});
        home.erase(slot);--remaining;
    }
}
}
