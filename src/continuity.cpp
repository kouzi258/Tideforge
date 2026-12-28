#include "game.hpp"
#include "baselines.hpp"

namespace forge {
// Prefer a legal site at the exit. A factory launch point is often too
// close to its footprint for the larger deployed yard.
bool Game::deployVehicleAI(Entity& rig,P desired){
    if(!rig.ready())return false;
    if(close(rig.p,desired,3.f)&&use(rig.id))return true;
    if(rig.order.type==Act::Move&&rig.moving)return false;
    for(int radius=0;radius<=22;radius++){
        for(int z=-radius;z<=radius;z++)for(int x=-radius;x<=radius;x++){
            if(std::max(std::abs(x),std::abs(z))!=radius)continue;
            P p=snapped(desired)+P{float(x),float(z)};
            if(!arena.inside(p)||!site(1,K::Base,p,rig.id,true).empty())continue;
            if(snapped(rig.p)==p&&use(rig.id))return true;
            if(close(p,rig.p,.55f))continue;
            if(give(Group{rig.id},{Act::Move,p}))return false;
        }
    }
    return false;
}

int Game::recoverCommandAI(){
    if(auto* rig=first(1,K::MCV)){
        deployVehicleAI(*rig,rig->p);
        return 0;
    }
    if(count(1,K::MCV,true)>0)return 0;
    auto* factory=producer(1,K::MCV);
    if(!factory)return 0;
    const int cost=rule(K::MCV).cost;
    if(blitz||sides[1].cash>=cost){
        train(1,K::MCV,factory->id);
        return 0;
    }
    // Do not reserve money forever on a stranded, non-producing position.
    if((count(1,K::Refinery)&&count(1,K::Hauler,true))||
        std::any_of(relays.begin(),relays.end(),[](const auto& v){return v.alive&&v.side==1&&v.supply();}))return cost;
    return 0;
}

// Allocate the nearest suitable local defenders by threat. A scout at one
// entrance should not draw the whole screen away from another expansion.
void Game::guardSitesAI(Group& available){
    struct Alert {const Entity* foe; float urgency; int cap;};
    std::vector<Alert> threats;
    for(auto& v:entities){
        if(!v.ready()||v.side||building(v.kind)||!hasIntel(1,v))continue;
        bool thief=v.kind==K::Engineer;
        if(!thief&&!militaryUnit(v.kind)&&v.kind!=K::MCV)continue;
        float nearest=1e6f;K site=K::None;
        for(auto& b:entities)if(b.alive&&b.side&&(keepsInPlay(b.kind)||b.kind==K::Hauler)){
            if(thief&&(command(b.kind)||superweapon(b.kind)||!building(b.kind)))continue;
            float d=b.gap(v.p);
            if(d<nearest){nearest=d;site=b.kind;}
        }
        if(nearest>(thief?15.f:12.f))continue;
        float danger=(thief?37.f:v.kind==K::MCV?21.f:v.kind==K::Sapper?20.f:vehicle(v.kind)?14.f:9.f)-nearest;
        if(site==K::Factory||site==K::Refinery||site==K::Hauler)danger+=3;
        threats.push_back({&v,danger,thief?3:v.kind==K::MCV?4:vehicle(v.kind)?3:2});
    }
    if(threats.empty())return;
    std::stable_sort(threats.begin(),threats.end(),[](const Alert& a,const Alert& b){return a.urgency>b.urgency;});
    for(auto& contact:threats){
        auto& foe=*contact.foe;
        for(int sent=0;sent<contact.cap&&!available.empty();sent++){
            auto best=available.end();float cost=1e6f;
            for(auto it=available.begin();it!=available.end();++it){
                auto* u=find(*it);if(!u||!eligible(*u,foe))continue;
                float gap=dist(u->p,foe.p);
                if(gap>29||(!amphibious(u->kind)&&grid.separateIslands(u->p,foe.p)))continue;
                if(foe.kind==K::Engineer&&(u->kind==K::Rifle||u->kind==K::Marksman||u->kind==K::Scout))gap-=4;
                if(u->target==foe.id)gap-=2;
                if(gap<cost){best=it;cost=gap;}
            }
            if(best==available.end())break;
            auto* unit=find(*best);
            if(unit->order.type!=Act::Attack||unit->order.target!=foe.id)
                give(Group{unit->id},{Act::Attack,foe.p,foe.id});
            available.erase(best);
        }
    }
}

// React to the visible heading, never the opponent's order or its target.
// Flank the track once, then resume the original movement or attack.
bool Game::dodgeAI(Entity& u){
    if(!difficulty||u.seaborne||u.rooted>0||u.volatileTroop()||u.silenced()||!infantry(u.kind)||u.committing())return false;
    for(auto& rig:entities){
        if(rig.side||!rig.moving||!rig.canCrush(u)||!close(rig.p,u.p,difficulty==1?5.f:8.f)||
           (difficulty==1&&rig.kind!=K::MCV)||!hasIntel(1,rig))continue;
        P heading=unit(rig.p-rig.previous),delta=u.p-rig.p;
        float along=heading.x*delta.x+heading.z*delta.z;
        float offset=heading.z*delta.x-heading.x*delta.z;
        if(along<.25f||std::abs(offset)>collider(rig.kind)+collider(u.kind)+.7f)continue;
        if(u.order.type==Act::Move&&u.moving&&std::abs((u.order.dest.x-rig.p.x)*heading.z-(u.order.dest.z-rig.p.z)*heading.x)>3)return true;
        float side=std::abs(offset)<.2f?(u.id%2?1.f:-1.f):(offset>0?1.f:-1.f);
        for(float sign:{side,-side}){
            P dest=snapped(u.p+P{heading.z,-heading.x}*(sign*4.5f)+heading*1.5f);
            if(!grid.pass(dest)||!grid.pass((dest+u.p)*.5f)||grid.separateIslands(u.p,dest))continue;
            if(u.orders.size()<16&&(u.order.type==Act::Advance||u.order.type==Act::Attack))
                u.orders.push_front(u.order);
            assign(u,{Act::Move,dest});
            return true;
        }
    }
    return false;
}

// If there is no construction yard the remaining production lanes, refinery
// and army still function. Protect the rebuild budget only while it is viable.
void Game::lastStandAI(){
    auto& ai=brain;
    auto& eco=sides[1];
    // Preserve the normal opening. The initial deployment is not a last stand.
    if(clock<4.f&&first(1,K::MCV)){recoverCommandAI();return;}
    if(!built(1,K::Base)){
        for(auto& u:entities)if(u.side==1&&u.ready()&&u.kind==K::Refinery&&u.rallyMine>=0&&mineFree(u.rallyMine,1)){
            updateHaulers(u);
            if(!minerAt(u.rallyMine)&&u.queue.empty())train(1,K::Hauler,u.id);
        }
    }
    ai.savings=recoverCommandAI();
    auto* home=homeSite(1);
    if(!home)return;
    Entity* threat=nullptr;float nearest=32.f;
    for(auto& v:entities)if(v.alive&&!v.side&&hasIntel(1,v)){
        if(flying(v.kind))ai.airThreat=true;
        float r=dist(home->p,v.p);
        if(!building(v.kind)&&r<nearest){nearest=r;threat=&v;}
    }
    const int target=baseline(difficulty).productionTarget;
    for(auto& f:entities)if(f.side&&f.ready()&&f.queue.empty()&&productionSite(f.kind)&&eco.pop+eco.reserved<target){
        auto buy=[&](K k){
            if(rule(k).factory!=f.kind||eco.cash<rule(k).cost+ai.savings||!train(1,k,f.id))return false;
            ai.purchased++;return true;
        };
        if(f.kind==K::Barracks){
            if(threat&&flying(threat->kind)&&buy(K::Skyguard))continue;
            if(ai.purchased%3==2&&buy(K::Rifle))continue;
            if(!buy(K::Rocket))buy(K::Rifle);
        }else if(f.kind==K::Factory){
            if(!buy(threat&&flying(threat->kind)?K::Flak:K::Tank))buy(K::Scout);
        }else if(f.kind==K::Airfield)buy(K::Gunship);
        else if(f.kind==K::Shipyard){if(!buy(K::Cruiser))buy(K::Cutter);}
    }
    int available=0;
    for(auto& u:entities)if(u.side&&u.ready()&&militaryUnit(u.kind)&&!support(u.kind)&&u.spec().hit!=Hit::None)available++;
    const bool offensive=available>=std::max(3,6-difficulty)||eco.cash<rule(K::Rifle).cost+ai.savings||
        (!built(1,K::Barracks)&&!built(1,K::Factory));
    for(auto& u:entities)if(u.side&&u.ready()&&militaryUnit(u.kind)&&!u.servicing()&&!u.committing()&&
        !transport(u.kind)&&u.spec().hit!=Hit::None&&u.order.type!=Act::Crush&&u.order.type!=Act::Board){
        if(dodgeAI(u))continue;
        if(threat&&eligible(u,*threat)&&close(u.p,home->p,32.f)){
            if(u.order.type!=Act::Attack||u.order.target!=threat->id)give(Group{u.id},{Act::Attack,threat->p,threat->id});
        }else if(offensive)pursueAI(u);
    }
}

namespace {
float priority(K k){
    if(k==K::Factory||k==K::Airfield)return 15;
    if(k==K::Refinery||k==K::Barracks||k==K::Shipyard)return 13;
    if(superweapon(k))return 19;
    if(k==K::Base)return 14;
    if(k==K::MCV)return 11;
    return tower(k)?9.f:7.f;
}
}

// Scout memory contains no live pointers. Seeing a packed yard replaces its
// previous observation under the same ID. A newly built rig gets its own ID.
void Game::trackSitesAI(){
    auto& ai=brain;
    if(canSee(1,arena.bases[0]))ai.visited=true;
    auto& sites=ai.sites;
    for(auto& v:entities)if(v.alive&&!v.side&&keepsInPlay(v.kind)&&hasIntel(1,v)){
        auto it=std::find_if(sites.begin(),sites.end(),[&](auto& a){return a.id==v.id;});
        Observation sight{v.id,v.kind,v.p,priority(v.kind),clock,tower(v.kind)};
        if(it==sites.end())sites.push_back(sight);else *it=sight;
        if(v.seaborne)ai.navalThreat=true;
    }
    std::erase_if(sites,[&](auto& a){
        if(a.seen>=clock)return false;
        // The current view of the old footprint, not find(id) in fog, tells
        // the commander when to discard a previously sighted building.
        return canSee(1,a.p)||(a.kind==K::MCV&&clock-a.seen>14);
    });
    if(!sites.empty()){
        float best=-1e6f;P next=ai.core;
        for(auto& v:sites){
            float score=v.value+((v.seen==clock)?6.f:0.f)-std::min(7.f,dist(ai.core,v.p)*.095f);
            if(difficulty==0&&command(v.kind))score+=5;
            if(score>best){best=score;next=v.p;}
        }
        ai.core=next;
    }
}

// First sweep the rim of the old base, then mineral districts and ports.
// A coarse-to-fine grid eventually covers quiet corners between resources.
P Game::searchSectorAI(const Entity& u){
    auto& ai=brain;
    // Two aircraft fly the perimeter in opposite directions. A full loop
    // is interleaved with resource and interior sweeps, so the only available
    // helicopter will still investigate islands and refineries. Use only
    // the map and the rank among friendly aircraft, never a hidden position.
    if(arena.large&&u.kind==K::Gunship&&ai.visited&&ai.sites.empty()){
        int wing=0;
        for(auto& a:entities)if(a.id<u.id&&a.ready()&&a.side==u.side&&a.kind==u.kind)++wing;
        if(wing<2){
            auto& cursor=ai.coastLeg[wing];
            const int leg=cursor-(wing==0?4:0);
            // A lone aircraft flying in the same direction as a fast target
            // may finish a full circuit without closing the gap. Double back.
            const bool alone=wing==0&&count(1,K::Gunship)==1;
            cursor=(cursor+1)%(alone?16:12);
            // The shared sector counter can hand a distant island to a slow
            // ground scout. Inspect the three islands nearest the opponent
            // independently before the lead aircraft leaves for open water.
            if(wing==0&&leg<0&&leg>=-3){
                std::vector<P> islands;
                for(auto& island:arena.islands)islands.push_back(island.p);
                const P home=arena.bases[1-u.side];
                std::stable_sort(islands.begin(),islands.end(),[&](P a,P b){return dist(a,home)<dist(b,home);});
                const int i=leg+3;
                if(i<int(islands.size())&&!canSee(u.side,islands[i]))return islands[i];
            }
            if(leg>=0&&leg<(alone?9:5)){
                // Fly just inside the sight radius of the edge, leaving
                // time to react to an opponent passing in the other direction.
                const float inset=std::max(4.f,float(u.spec().sight)-1.f);
                const float x=arena.halfX-inset,z=arena.halfZ-inset;
                const P corners[]={{-x,-z},{x,-z},{x,z},{-x,z}};
                int waypoint=wing==0?(leg<=4?leg:8-leg)%4:(6-leg)%4;
                if(!close(u.p,corners[waypoint],6.f))return corners[waypoint];
            }
        }
    }
    static constexpr P rim[]={{0,-24},{0,24},{-23,0},{23,0},{-21,-21},{-21,21},{21,-21},{21,21},
        {0,-48},{0,48},{-44,0},{44,0},{-32,-36},{-32,36},{32,-36},{32,36},{-11,60},{11,-60}};
    int radiusCount=arena.large?int(std::size(rim)):8;
    int mineCount=int(arena.mines.size());
    // Sweep nearby resource clusters before long cross-map trips. Mobile
    // reconnaissance checks offshore districts first while infantry sweeps land.
    std::vector<int> districts;
    for(int i=0;i<mineCount;i++)districts.push_back(i);
    bool flexible=flying(u.kind)||amphibious(u.kind)||ship(u.kind);
    auto priority=[&](int i){
        auto& m=arena.mines[i];
        bool distant=offshore(m.pad)||grid.separateIslands(arena.bases[0],m.pad);
        return dist(m.pad,arena.bases[0])+(flexible==distant?0.f:120.f);
    };
    std::stable_sort(districts.begin(),districts.end(),[&](int a,int b){return priority(a)<priority(b);});
    std::vector<P> sweep;
    if(flexible){
        // Survey island interiors too. A rig is much smaller than a refinery
        // and can park on the far shore outside the pad's sight circle.
        for(auto& isle:arena.islands)sweep.push_back(isle.p);
        for(int i:districts)sweep.push_back(arena.mines[i].pad);
        std::stable_sort(sweep.begin(),sweep.end(),[&](P a,P b){return dist(a,arena.bases[0])<dist(b,arena.bases[0]);});
        for(auto& isle:arena.islands)for(float dx:{-1.f,1.f})for(float dz:{-1.f,1.f})
            sweep.push_back(isle.p+P{dx*isle.w*.52f,dz*isle.h*.52f});
    }else{
        for(int i:districts)sweep.push_back(arena.mines[i].pad);
    }
    int patrols=int(sweep.size());
    int cols=(arena.halfX*2+15)/16,rows=(arena.halfZ*2+15)/16;
    const int count=radiusCount+patrols+2+cols*rows;
    auto& index=ai.searchIndex[ship(u.kind)?2:flying(u.kind)||amphibious(u.kind)?1:0];
    for(int trial=0;trial<34;trial++){
        int n=index;index=(index+1)%count;
        P target{};
        if(n<radiusCount+patrols){
            bool district=flexible?n<patrols:n>=radiusCount;
            if(district)target=sweep[flexible?n:n-radiusCount];
            else target=arena.bases[0]+rim[flexible?n-patrols:n];
        }else if((n-=radiusCount+patrols)<2)target=arena.ports[n];
        else{
            n-=2;
            // A serpentine sweep, alternating rows to keep the routes short.
            int row=n/cols,col=n%cols;
            if(row%2)col=cols-1-col;
            target={float(col*16+8-arena.halfX),float(row*16+8-arena.halfZ)};
        }
        if(!arena.inside(target)||canSee(1,target)||close(u.p,target,6.f))continue;
        P dest=destination(u.kind,target,9);
        if(dest==World::invalid||canSee(1,dest))continue;
        if(!amphibious(u.kind)&&!flying(u.kind)&&map(u.kind).separateIslands(u.p,dest))continue;
        return dest;
    }
    return World::invalid;
}

void Game::pursueAI(Entity& u){
    auto& ai=brain;
    if(u.committing()||u.servicing()||u.target||clock-u.lastHit<1.f||u.order.type==Act::Attack||
       (u.order.type!=Act::Idle&&u.order.type!=Act::Advance)||expert.restrain())return;
    if(ai.visited&&ai.sites.empty()){
        if(u.order.type==Act::Advance&&u.moving&&!close(u.p,u.order.dest,3))return;
        P p=searchSectorAI(u);
        if(p!=World::invalid){
            if(give(Group{u.id},{Act::Advance,p}))u.assault=true;
        }
        return;
    }
    if(u.order.type==Act::Advance&&u.moving&&(!ai.visited||!u.orders.empty()||close(u.order.dest,ai.core,10)))return;
    const Entity* objective=nullptr;float best=-1e6f;
    for(auto& a:ai.sites){
        if(a.seen!=clock)continue;
        auto* target=find(a.id);
        if(!target||!eligible(u,*target))continue;
        const float gap=target->gap(u.p);
        if(gap>u.range()+9)continue;
        float score=priority(a.kind)-gap*1.35f+(1-target->ratio())*4;
        if(a.kind==K::MCV&&gap<7)score+=5;
        if(score>best){best=score;objective=target;}
    }
    if(objective){
        give(Group{u.id},{Act::Attack,objective->p,objective->id});
        return;
    }
    P goal=destination(u.kind,ai.core,ship(u.kind)?65:22);
    if(goal==World::invalid||close(u.p,goal,1.2f)||
       (!amphibious(u.kind)&&!flying(u.kind)&&map(u.kind).separateIslands(u.p,goal))){
        if(ai.visited&&u.order.type==Act::Idle)goal=searchSectorAI(u);else return;
    }
    if(goal!=World::invalid&&give(Group{u.id},{Act::Advance,goal}))u.assault=true;
}

// A second yard belongs on a different income line. Its construction reach
// can serve the ordinary planner. The spare lane also protects that line.
int Game::reserveYardAI(Entity& base,bool danger){
    if(difficulty<1||expert.restrain())return 0;
    auto& ai=brain;auto& eco=sides[1];
    if(auto* rig=first(1,K::MCV)){
        if(!rig->ready())return 0;
        if(ai.outpost==World::invalid){
            const Entity* mine=nullptr;
            for(auto& v:entities)if(v.side&&v.ready()&&v.kind==K::Refinery&&!v.seaborne&&
               dist(base.p,v.p)>25&&(!mine||dist(base.p,v.p)>dist(base.p,mine->p)))mine=&v;
            P candidate=mine?mine->p+unit(mine->p-ai.core)*12.f:
                base.p+P{arena.large?-18.f:3.f,base.p.z<0?37.f:-37.f};
            ai.outpost=arena.confine(candidate,8);
            ai.expireOutpost=clock+50;
        }
        if(clock>=ai.expireOutpost||rig->ratio()<.55f)ai.outpost=rig->p;
        if(deployVehicleAI(*rig,ai.outpost))ai.outpost=World::invalid;
        return 0;
    }
    ai.outpost=World::invalid;
    if(count(1,K::Base)>1){
        for(auto& b:entities)if(b.side&&b.ready()&&b.kind==K::Base&&b.id!=base.id){
            if(!b.queue.empty()){
                auto w=b.queue.front();
                if(w.fraction<1||w.kind==K::Wall)continue;
                P near=b.p+unit(ai.core-b.p)*10.f;
                Id id=0;
                for(int r=0;r<=15&&!id;r++)for(int z=-r;z<=r&&!id;z++)for(int x=-r;x<=r;x++){
                    if(std::max(std::abs(x),std::abs(z))!=r)continue;
                    P p=near+P{float(x),float(z)};
                    if(site(1,w.kind,p,0,true).empty()&&(id=place(b.id,p,w.kind)))break;
                }
                if(!id)cancel(b.id,0);
            }else if(eco.cash>ai.savings+940&&eco.online()){
                bool defended=false;
                for(auto& v:entities)if(v.alive&&v.side&&tower(v.kind)&&v.kind!=K::Sam&&close(v.p,b.p,19))defended=true;
                if(!defended&&eco.power>=eco.used+6)train(1,K::Turret,b.id);
            }
        }
        return 0;
    }
    if(danger||!eco.online()||count(1,K::MCV,true)>0||count(1,K::Refinery)<2||!built(1,K::Factory))return 0;
    const float earliest=impossible()?185.f:difficulty==2?275.f:425.f;
    if(clock<earliest)return 0;
    int cost=rule(K::MCV).cost;
    bool surplus=eco.cash>=cost+1000;
    bool established=difficulty>=2&&eco.pop>=12&&count(1,K::Hauler)>=2&&clock>earliest+40;
    // A solvent second yard is insurance. Do not postpone an imminent
    // laboratory or the economy needed to work two production lanes.
    if(!surplus&&!count(1,K::Lab,true)&&!ai.visited)return 0;
    if(!surplus&&!established)return 0;
    if(eco.cash>=cost+350&&train(1,K::MCV))return 0;
    return established?cost+350:0;
}

// The last viable site is never risked on a ramming run. A roll-out cancels
// production, so commit only a free lane or a base already under pressure.
bool Game::counterChargeAI(){
    auto& ai=brain;
    if(difficulty<2||expert.restrain())return false;
    if(ai.roller){
        auto* rig=find(ai.roller);
        if(!rig||rig->side!=1||(rig->ready()&&rig->kind!=K::MCV)){
            ai.roller=0;return false;
        }
        if(!rig->ready())return true;
        Entity* best=nullptr;
        float bestScore=-1e6f;int volleys=0;
        for(auto& v:entities)if(v.alive&&!v.side&&hasIntel(1,v)&&close(v.p,rig->p,15)){
            if(v.kind==K::Rocket)++volleys;
            if(!rig->canCrush(v)||v.volatileTroop()||!close(v.p,ai.rollerHome,22))continue;
            float value=(v.kind==K::Rocket?3.f:0.f)-dist(v.p,rig->p)+(v.id==rig->order.target?2:0);
            if(value>bestScore){bestScore=value;best=&v;}
        }
        if(best&&clock<ai.chargeUntil&&rig->ratio()>.36f&&
            (volleys<6||close(best->p,rig->p,4))){
            if(rig->order.type!=Act::Crush||rig->order.target!=best->id){
                if(give(Group{rig->id},{Act::Crush,best->p,best->id}))++ai.ramOrders;
            }
            return true;
        }
        // Disengage, then unpack. Do not bounce between chasing and unpacking.
        ai.chargeUntil=0;
        if(clock>ai.chargeAfter-30)ai.rollerHome=rig->p;
        if(deployVehicleAI(*rig,ai.rollerHome))ai.roller=0;
        return true;
    }
    if(clock<ai.chargeAfter||clock<12||holdingCount(1)<2||first(1,K::MCV))return false;
    for(auto& b:entities)if(b.side&&b.kind==K::Base&&b.ready()&&!b.seaborne&&b.ratio()>.60f){
        int infantryCount=0,rockets=0,screen=0;bool risk=false;
        for(auto& u:entities)if(u.alive&&close(u.p,b.p,25)){ 
            if(!u.side&&hasIntel(1,u)){
                if(u.volatileTroop()||u.kind==K::Siege||u.kind==K::Hero||u.kind==K::Bombard||u.kind==K::Barrage)risk=true;
                if(u.kind==K::Rocket)++rockets;
                if(infantry(u.kind)&&!u.seaborne&&u.kind!=K::Hero&&close(u.p,b.p,12))++infantryCount;
            }else if(u.side&&u.ready()&&close(u.p,b.p,16)&&(u.kind==K::Rifle||u.kind==K::Tank||u.kind==K::Scout||
                      (tower(u.kind)&&u.kind!=K::Sam&&powered(u))))++screen;
        }
        if(risk||rockets>=(impossible()?5:4)||infantryCount<std::max(screen+2,impossible()?3:5))continue;
        if(!b.queue.empty()&&clock-b.lastHit>3)continue;
        if(use(b.id)){
            ai.roller=b.id;ai.rollerHome=b.p;ai.chargeUntil=clock+16;ai.chargeAfter=clock+63;
            return true;
        }
    }
    return false;
}
}
