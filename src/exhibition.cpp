#include "game.hpp"

namespace forge {
namespace {
int stealPriority(K k){
    switch(k){
    case K::Academy: return 11;
    case K::Lab: return 10;
    case K::Factory: case K::Airfield: return 8;
    case K::Barracks: return 7;
    case K::Depot: case K::Sam: return 5;
    case K::Plant: return 4;
    case K::Turret: return 3;
    case K::Refinery: return 2;
    default: return 0;
    }
}
}

void Game::parade(){
    auto& ai=expert;
    constexpr int required=Expert::ranks;
    constexpr const char* shape[]={
        "####..###.",
        "#.....#..#",
        "####..###.",
        "...#..#..#",
        "####..###."
    };
    if(ai.square==World::invalid){
        // Prefer unobstructed ground between the armies. Do not require a
        // specific lane or map. Keep both letters clear of visible towers.
        P origin=arena.large?P{30,12}:P{5,12};
        for(int r=0;r<50&&ai.square==World::invalid;r+=2)
        for(int z=-r;z<=r&&ai.square==World::invalid;z+=2)for(int x=-r;x<=r;x+=2){
            if(std::max(std::abs(x),std::abs(z))!=r)continue;
            P center=origin+P{float(x),float(z)};
            if(close(center,brain.core,31)||close(center,arena.bases[1],26))continue;
            bool safe=true;
            for(auto& s:ai.observed)if(s.kind==K::Turret&&close(s.p,center,23))safe=false;
            if(!safe)continue;
            for(int row=-6;row<=6&&safe;row++)for(int col=-10;col<=10;col++)
                if(!grid.pass(center+P{float(col),float(row)})){safe=false;break;}
            if(!safe)continue;
            ai.square=center;
            int i=0;
            for(int row=0;row<5;row++)for(int col=0;col<10;col++)if(shape[row][col]=='#')
                ai.posts.at(i++)=center+P{(col-4.5f)*2,(row-2.f)*2.5f};
            break;
        }
        if(ai.square==World::invalid)return;
    }
    int rifles=count(1,K::Rifle,true);
    for(auto& b:entities)if(b.side&&b.ready()&&b.kind==K::Barracks&&rifles<required&&b.queue.size()<2){
        if(train(1,K::Rifle,b.id))++rifles;
    }
    if(clock-ai.showStart<12.f)return;
    for(auto& craft:entities)if(craft.side&&craft.ready()&&flying(craft.kind)&&!craft.servicing()&&
        !craft.occupied&&close(craft.p,ai.square,17)&&
        (craft.order.type!=Act::Move||close(craft.order.dest,ai.square,18))){
        P holding=arena.home(1,{32.f+4.5f*(craft.id%5),-26.f-4.f*(craft.id%3)});
        give(Group{craft.id},{Act::Move,holding});
    }
    for(auto& e:entities)if(e.side&&e.ready()&&!e.parading&&plane(e.kind)==Layer::Ground&&!building(e.kind)&&
            e.kind!=K::Hauler&&e.kind!=K::Engineer&&e.kind!=K::Rifle&&e.order.type==Act::Idle&&close(e.p,ai.square,13)){
        auto p=destination(e.kind,ai.square+P{16.f,float(e.id%9-4)*2},11);
        if(p!=World::invalid)assign(e,{Act::Move,p});
    }
    int present=0;
    for(int i=0;i<required;i++){
        P goal=ai.posts[i];auto& id=ai.ranksById[i];
        auto* actor=find(id);
        if(!actor){
            for(auto& e:entities)if(e.ready()&&e.side&&e.kind==K::Rifle&&!e.parading&&e.order.type!=Act::Board&&
                (!actor||dist(e.p,goal)<dist(actor->p,goal)))actor=&e;
            if(!actor)continue;
            id=actor->id;actor->parading=true;actor->assault=false;
            actor->orders.clear();assign(*actor,{Act::Move,goal});
        }
        if(close(actor->p,goal,.37f))present++;
    }
    if(present==required&&!ai.parades){
        ai.gathered=clock;++ai.parades;
        ai.say(L"看这里",clock,ai.square);visibility();
    }
}

// Called only on a completed hostile engineering operation. The original
// structure transfers as usual. Its blueprint is a separate paid order.
void Game::copyDesign(Entity& site){
    auto& ai=expert;
    ai.captures++;ai.prize=0;ai.engineer=0;ai.nextCapture=clock+3.2f;
    if(ai.replicas<2&&!ai.copyReceipt&&stealPriority(site.kind)>stealPriority(ai.blueprint)){
        ai.blueprint=site.kind;ai.designer=site.faction;
    }
    ai.say(std::wstring(L"换色 · ")+site.spec().shortName,clock,site.p);
}
void Game::copyPending(Entity& base){
    auto& ai=expert;
    auto& money=sides[1];
    // The copy has its own queue. Let the player see the foreign silhouette
    // on a real unit. It costs the same as any other production order.
    if(auto* plant=find(ai.copyId);plant&&plant->side&&plant->capturedDesign&&
       plant->ready()&&plant->id!=ai.trialPlant&&plant->queue.empty()){
        K sample=plant->kind==K::Factory?K::Tank:plant->kind==K::Airfield?K::Gunship:
                 plant->kind==K::Barracks?K::Rifle:K::None;
        if(sample!=K::None&&train(1,sample,plant->id)){
            ai.trialPlant=plant->id;ai.trialReceipt=plant->queue.front().receipt;
            // Prefer an open exit over a congested default rally point.
            if(sample==K::Tank){
                float best=-1;
                P rallyPoint=World::invalid;
                for(int j=0;j<24;j++){
                    P dir=aim(j*pi/12);
                    P ramp=plant->p+dir*(plant->spec().width*.5f+2.1f);
                    P point=snapped(plant->p+dir*9.5f);
                    if(!grid.pass(ramp)||!grid.line(ramp,point)||close(point,ai.square,14))continue;
                    float space=12;
                    for(const auto& u:entities)if(u.alive&&u.id!=plant->id&&u.side){
                        space=std::min(space,u.gap(point));
                        space=std::min(space,u.gap(ramp)+2.f);
                    }
                    if(space>best){best=space;rallyPoint=point;}
                }
                if(rallyPoint!=World::invalid)rally(plant->id,rallyPoint);
            }
        }
    }
    if(int slot=base.readyKit();slot>=0){
        auto job=base.queue[slot];
        P where=base.p+P{-10.f,12.f};
        if(job.kind==K::Refinery)for(auto& m:arena.mines)if(site(1,K::Refinery,m.pad).empty()){where=m.pad;break;}
        if(job.kind==K::Plant&&job.receipt==ai.copyReceipt)where=base.p+P{15,-5};
        else if(job.kind==K::Plant){
            // Isolate spare capacity from the critical buildings. The
            // exhibition may risk a real utility only if the grid can take it.
            float best=-1;
            for(float radius:{29.f,25.f,21.f})for(int i=0;i<40;i++){
                P p=snapped(base.p+aim(i*pi/20)*radius);
                if(!grid.onLand(p)||close(p,ai.square,29.f)||!site(1,K::Plant,p).empty())continue;
                float free=30;
                for(const auto& b:entities)if(b.alive&&b.side&&building(b.kind))free=std::min(free,b.gap(p));
                if(free>best){best=free;where=p;}
            }
        }
        if(superweapon(job.kind))where=base.p+P{-13,-9};
        if(job.kind==K::Barracks)where=base.p+P{-12,6};
        if(job.receipt==ai.copyReceipt&&job.kind==K::Factory)where=base.p+P{-5,34};
        Id placed=0;
        if(job.kind==K::Shipyard){
            P spot=shipyardSite(1);
            if(spot!=World::invalid)placed=place(base.id,spot,job.kind);
        }else{
            for(int r=0;r<=28&&!placed;++r)for(int z=-r;z<=r&&!placed;++z)for(int x=-r;x<=r;++x){
                if(std::max(std::abs(x),std::abs(z))!=r)continue;
                P p=where+P{float(x),float(z)};
                if(close(p,ai.square,16.f)||!site(1,job.kind,p).empty())continue;
                if((placed=place(base.id,p,job.kind)))break;
            }
        }
        if(!placed)cancel(base.id,slot);
    }
    if(std::none_of(base.queue.begin(),base.queue.end(),[&](const Work& job){return job.receipt==ai.copyReceipt;}))ai.copyReceipt=0;
    const bool reproduce=ai.blueprint!=K::None&&ai.blueprint!=ai.reproduced;
    int headroom=money.power-money.used;
    for(auto& e:entities)if(e.side&&e.alive&&building(e.kind)){
        if(!e.ready())headroom+=powerDelta(1,e.kind);
        if(e.kind==K::Base)for(auto& w:e.queue)headroom+=powerDelta(1,w.kind);
    }
    K next=K::None;
    if(!count(1,K::Refinery))next=K::Refinery;
    else if(!money.online()||headroom<26)next=K::Plant;
    else if(!count(1,K::Barracks))next=K::Barracks;
    else if(reproduce&&missing(1,ai.blueprint)==K::None)next=ai.blueprint;
    else if(count(1,K::Refinery)<2&&std::any_of(arena.mines.begin(),arena.mines.end(),[&](const Ore& m){return site(1,K::Refinery,m.pad).empty();}))next=K::Refinery;
    else if(count(1,K::Barracks)<2)next=K::Barracks;
    else if(!count(1,K::Academy))next=K::Academy;
    else if(!count(1,K::Lab))next=K::Lab;
    else if(!count(1,K::Pulse))next=K::Pulse;
    else if(!count(1,K::Orbital))next=K::Orbital;
    else if(headroom<74&&!ai.selfShots)next=K::Plant;
    if(next==K::None)return;
    if(headroom+powerDelta(1,next)<18&&next!=K::Plant)next=K::Plant;
    if(base.lane(next)<0&&train(1,next,base.id)&&next==ai.blueprint&&reproduce)
        ai.copyReceipt=base.queue.back().receipt;
}
void Game::raidHazards(std::vector<Blocker>& out)const{
    for(const auto& sight:expert.observed){
        if(sight.armedTower)out.push_back({sight.p,rule(sight.kind).range+1.5f});
        // A recently seen mobile anti-infantry weapon can cover the last
        // few metres even when the workshop itself is outside tower range.
        if(!building(sight.kind)&&clock-sight.seen<16&&targets(sight.kind,K::Engineer,factions[0])){
            const auto& unit=roster(0,sight.kind);
            out.push_back({sight.p,unit.range+1.1f});
        }
    }
    for(const auto& loss:expert.ambushes)if(clock<loss.until)
        out.push_back({loss.p,8.f});
}
void Game::engineerRaid(){
    auto& ai=expert;
    if(clock<ai.nextCapture)return;
    std::erase_if(ai.ambushes,[&](auto& loss){return clock>=loss.until;});
    std::vector<Blocker> hazards;
    raidHazards(hazards);
    int available=count(1,K::Engineer,true);
    const Observation* target=nullptr;
    float best=-1e6f;
    for(auto& sight:ai.observed){
        int priority=stealPriority(sight.kind);
        if(!priority||clock-sight.seen>(arena.large?154.f:83.f))continue;
        // Leave the last refinery working during the initial grace period.
        if(sight.kind==K::Refinery&&clock-ai.showStart<76)continue;
        if(sides[1].power-sides[1].used+powerDelta(1,sight.kind)<4)continue;
        // Avoid a defended work site. A route around the gun is of little
        // use when the engineer still has to stand in its fire for 4 seconds.
        if(std::any_of(hazards.begin(),hazards.end(),[&](auto& z){return close(z.p,sight.p,z.radius+.5f);}))continue;
        if(std::any_of(ai.ambushes.begin(),ai.ambushes.end(),[&](auto& loss){return loss.target==sight.id;}))continue;
        float score=priority*100.f-dist(sight.p,arena.bases[1]);
        if(sight.id==ai.prize)score+=180;
        if(score>best){best=score;target=&sight;}
    }
    if(!target){
        // A new sighting can invalidate a route that was safe at dispatch.
        if(auto* u=find(ai.engineer);u&&u->order.type==Act::Move){
            P safe=destination(u->kind,arena.home(1,{25,-6}));
            if(safe!=World::invalid)give(Group{u->id},{Act::Move,safe});
        }
        if(auto* u=find(ai.engineer);!u||u->order.type!=Act::Engineer)ai.engineer=ai.prize=0;
        return;
    }
    if(available<3&&sides[1].cash>=rule(K::Engineer).cost){
        auto* site=producer(1,K::Engineer);
        if(site&&site->queue.size()<2)train(1,K::Engineer,site->id);
    }
    auto* painter=find(ai.engineer);
    if(!painter||!painter->side||painter->kind!=K::Engineer){
        painter=nullptr;
        for(auto& u:entities)if(u.side&&u.ready()&&u.kind==K::Engineer&&u.order.type!=Act::Board&&
            (!painter||dist(u.p,target->p)<dist(painter->p,target->p)))painter=&u;
    }
    if(!painter||painter->order.type==Act::Engineer)return;
    // On the expanded strait the advance guard may be a minute behind
    // the first scout. Send a small escort on the real approach, under
    // the same cease-fire against structures as the rest of the display.
    if(arena.large&&!ai.engineer&&ai.captures==0){
        for(const auto& seen:ai.observed)if(!building(seen.kind)&&clock-seen.seen<16&&close(target->p,seen.p,30)){
            auto* threat=find(seen.id);
            if(!threat||!hasIntel(1,*threat)||!targets(threat->kind,K::Engineer,threat->faction))continue;
            Entity* escort=nullptr;
            for(auto& a:entities)if(a.side&&a.ready()&&!a.parading&&!a.servicing()&&!a.committing()&&
                !building(a.kind)&&!ship(a.kind)&&eligible(a,*threat)&&(!escort||dist(a.p,threat->p)<dist(escort->p,threat->p)))
                escort=&a;
            if(escort)give(Group{escort->id},{Act::Attack,threat->p,threat->id});
            break;
        }
        Group guards;
        for(auto& u:entities)if(u.side&&u.ready()&&!u.parading&&!u.servicing()&&u.order.type!=Act::Attack&&
            (u.kind==K::Tank||u.kind==K::Flak||u.kind==K::Gunship||u.kind==K::Scout)){
            guards.push_back(u.id);
            if(guards.size()==4)break;
        }
        if(!guards.empty())give(guards,{Act::Advance,target->p+unit(arena.bases[1]-target->p)*6});
    }
    bool redirected=ai.prize&&ai.prize!=target->id;
    ai.engineer=painter->id;ai.prize=target->id;
    // Approach from the AI side on remembered coordinates. Issuing the
    // capture still requires current vision, reachability and the work timer.
    auto* goal=find(target->id);
    if(clock-ai.showStart>=17.f&&goal&&hasIntel(1,*goal)&&goal->side==0&&
        engineerIssue(*painter,*goal).empty()){
        give(Group{painter->id},{Act::Engineer,goal->p,goal->id});return;
    }
    if((redirected||painter->order.type!=Act::Move)&&!close(painter->p,target->p,8)){
        P approach=destination(K::Engineer,target->p+unit(arena.bases[1]-target->p)*6.5f,16);
        if(approach!=World::invalid)give(Group{painter->id},{Act::Move,approach});
    }
}

void Game::stageWeapons(){
    auto& ai=expert;
    if(clock<ai.nextStunt||!missions.empty())return;
    auto ready=[&](K k)->Entity*{
        auto* b=first(1,k);
        return b&&powered(*b)&&b->cooldown<=0?b:nullptr;
    };
    if(!ai.enemyShots)if(auto* pulse=ready(K::Pulse)){
        P target=World::invalid;float score=-1;
        for(auto& s:ai.observed)if(!infantry(s.kind)&&clock-s.seen<40){
            float priority=superweapon(s.kind)?8.f:s.kind==K::Turret||s.kind==K::Sam?6.f:
                vehicle(s.kind)||ship(s.kind)?5.f:command(s.kind)?4.f:2.f;
            if(priority>score){target=s.p;score=priority;}
        }
        if(target==World::invalid&&clock-ai.baseSeen<95)target=brain.core;
        if(target!=World::invalid&&use(pulse->id,target)){
            missions.back().exhibition=true;++ai.enemyShots;
            ai.say(L"送你一发脉冲",clock,target);ai.nextStunt=clock+23;
            return;
        }
    }
    if(ai.selfShots)return;
    auto* beam=ready(K::Orbital);
    auto* base=first(1,K::Base);
    if(!beam||!base)return;
    // Pick a peripheral structure and place the impact on its outer edge.
    // The player may still interrupt the six-second channel.
    float best=-1e6f;P point=World::invalid;
    const float radius=blastRadius(K::Orbital);
    int spare=sides[1].power-sides[1].used;
    for(auto& e:entities)if(e.side&&e.alive&&building(e.kind)){
        if(!e.ready())spare+=std::min(0,powerDelta(1,e.kind));
        if(e.kind==K::Base)for(auto& job:e.queue)spare+=std::min(0,powerDelta(1,job.kind));
    }
    for(const auto& site:entities)if(site.side&&site.ready()&&building(site.kind)&&!command(site.kind)&&close(site.p,base->p,32)&&
        !afloat(site.kind)&&!superweapon(site.kind)&&!site.capturedDesign&&site.kind!=K::Lab&&site.kind!=K::Academy&&site.kind!=K::Refinery){
        P dir=unit(site.p-base->p);
        for(int i=0;i<=14;++i){
            P p=site.p+dir*(float(i)*.5f);
            if(!arena.inside(p)||!grid.onLand(p)||site.gap(p)>2.5f||close(p,ai.square,radius+12))continue;
            // Use the real central payload and nearest-sector rule. A
            // peripheral target between shards might otherwise survive.
            if(beam->wing()&&Rain::sector(site.p-p)!=0)continue;
            if(site.incoming(Hit::Orbital,Rain::power(beam->wing()?0:-1))<site.hp)continue;
            float score=dist(site.p,base->p)*2.f-i*4.f+(site.kind==K::Plant?110.f:0.f);
            int headroom=spare-std::max(0,powerDelta(1,site.kind)),bystanders=0;
            bool allowed=true;
            for(const auto& e:entities)if(e.side&&e.alive&&e.id!=site.id&&e.gap(p)<=radius){
                // Calculate collateral with the same falloff and sector rules
                // as orbitalImpact. Aircraft may safely cross the blast area.
                float damage=0;
                for(int part=beam->wing()?0:-1;part<(beam->wing()?Rain::pieces:0);++part){
                    if(part>=0&&building(e.kind)&&Rain::sector(e.p-p)!=part)continue;
                    float range=part<0?radius:Rain::radius(part);
                    float gap=e.gap(part<0?p:p+Rain::offset(part));
                    if(gap<=range)damage+=e.incoming(Hit::Orbital,Rain::power(part),Rain::falloff(gap,range));
                }
                if(!damage)continue;
                if(command(e.kind)||e.kind==K::Hero||e.kind==K::Refinery||e.parading||
                   ((superweapon(e.kind)||e.kind==K::Lab||e.kind==K::Academy||e.capturedDesign)&&damage>=.5f*e.hp)){
                    allowed=false;break;
                }
                if(damage>=e.hp){
                    if(building(e.kind))headroom-=std::max(0,powerDelta(1,e.kind));
                    ++bystanders;
                }
                score-=.12f*e.spec().cost*std::min(1.f,damage/e.hp);
            }
            if(allowed&&headroom>=16&&bystanders<=2&&score>best){best=score;point=p;}
        }
    }
    if(point!=World::invalid&&use(beam->id,point)){
        missions.back().exhibition=true;++ai.selfShots;
        ai.broadcast=point;ai.broadcastUntil=clock+warnTime(K::Orbital)+4.f;
        visibility();
        ai.say(L"这发打我自己",clock,point);
        ai.nextStunt=clock+23;
    }
}
}
