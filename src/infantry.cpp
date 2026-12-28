#include "game.hpp"

namespace forge {
std::wstring Game::engineerIssue(const Entity& u,const Entity& b)const{
    if(u.kind!=K::Engineer||!u.ready()||u.silenced())return L"工程师暂时无法作业";
    if(!building(b.kind)||!b.ready()||b.kind==K::House)return L"请选择已完工的建筑或补给站";
    if(b.kind==K::Station&&b.side!=u.side)return {};
    if(!hasIntel(u.side,b))return L"目标不在视野内";
    if(u.side==b.side)return (b.ratio()>=1&&(u.wing()||!b.silenced()))?L"己方建筑完好":L"";
    if(b.portHQ())return {};
    if(auto* reason=restriction(u.side,b.kind))return reason;
    if(command(b.kind)||superweapon(b.kind))return L"敌方指挥部和超级武器不可接管";
    return {};
}

void Game::engineerStep(Entity& u){
    Entity* b=find(u.order.target);
    // A route around a wall or battery can briefly leave sight. Keep
    // walking towards the last ordered position, never doing capture
    // work or discovering a new target through fog of war.
    if(b&&b->kind!=K::Station&&b->side==u.order.originalSide&&b->side!=u.side&&
       !u.silenced()&&!hasIntel(u.side,*b)){
        u.work=0;
        if(!travel(u,u.order.dest,true))return;
    }
    if(!b||b->side!=u.order.originalSide||!engineerIssue(u,*b).empty()){
        if(u.playerOwned())notify(L"作业条件变化，工程师已撤销任务");
        dispatch(u);return;
    }
    if(b->gap(u.p)>2.25f){
        u.work=0;
        if(travel(u,b->p,true)&&b->gap(u.p)>2.25f){
            if(u.playerOwned())notify(L"工程师无法接近建筑，请清理通道",2);
            dispatch(u);
        }
        return;
    }
    if(b->kind==K::Station&&std::any_of(entities.begin(),entities.end(),[&](const Entity& e){
        return e.ready()&&e.kind==K::Engineer&&e.side!=u.side&&!e.silenced()&&e.order.type==Act::Engineer&&
            e.order.target==b->id&&b->gap(e.p)<=2.25f;
    })){u.work=0;return;}
    bool hostile=u.side!=b->side;
    u.path.clear();u.turret=u.yaw=angle(b->p-u.p);
    if(u.work==0&&hostile&&!b->side){
        notify(std::wstring(L"注意敌方工程师  ·  ")+b->spec().name+L" 正被接管",2,4);
        cue(Cue::Siren,b->p);
    }
    if(frame%5==0){
        const P nozzle=u.p+aim(u.yaw)*.98f+aim(u.yaw-pi/2)*.13f;
        effects.push_back({Fx::RepairLink,nozzle,b->p,clock,.28f,u.side,1,.73f,b->top()*.52f});
    }
    u.work+=timeStep;
    if(u.work+.0001f<(hostile?4.f:2.f))return;
    if(hostile&&b->kind==K::Station){
        b->side=u.side;b->faction=u.faction;
        if(audit)audit->push_back({frame,u.side,"capture",u.id,b->kind,b->p,b->id});
        if(u.side==1)++brain.claims;
        const bool bounty=!blitz&&b->supply()&&!b->claimed;
        b->claimed=true;b->nextIncome=frame+supplyTicks;
        if(bounty){
            auto& eco=sides[u.side];eco.cash+=firstSupply;eco.earned+=firstSupply;eco.seaIncome+=firstSupply;
            effects.push_back({Fx::Income,b->p,b->p,clock,1.8f,u.side,1,b->top(),0,Hit::None,firstSupply});
        }
        auto label=std::wstring(u.side?L"敌方占领":L"已占领")+b->spec().shortName;
        if(!u.side)label+=bounty?L"  首占 +500":b->supply()?L"  补给恢复":b->service==Service::Hospital?L"  全图步兵恢复生命":L"  全图车辆缓慢维修";
        notify(label,u.side?2:1,4);
        cue(u.side?Cue::Siren:Cue::Credit,b->p,.8f);
        effects.push_back({Fx::Pulse,b->p,b->p,clock,1.3f,u.side,8});
    }else if(hostile){
        // Paid orders belong to the previous owner. The new owner inherits
        // the structure itself, never another player's troops or rally point.
        int refund=0;
        for(const auto& job:b->queue)if(job.receipt>=0)refund+=rule(job.kind).cost;
        auto& loser=account(*b);if(!blitz){loser.cash+=refund;loser.spent-=refund;}
        const float integrity=b->ratio();
        if(u.side&&expert.showing())copyDesign(*b);
        b->capturedDesign=false;
        b->queue.clear();b->side=u.side;b->faction=u.faction;b->commandGroup=u.commandGroup;
        if(audit)audit->push_back({frame,u.side,"capture",u.id,b->kind,b->p,b->id});
        b->upgrades=protocols[u.side].learned;b->hp=b->maxHealth()*integrity;
        b->groups=0;b->reinforce=0;b->attackRally=false;
        b->repair=b->hasRally=false;
        b->rally={};if(b->kind!=K::Refinery)b->rallyMine=-1;b->target=0;b->marked=0;
        dirty=true;
        if(u.wing()){
            // A stolen local network broadcasts its owner's surroundings.
            scans.push_back({u.id,u.side,K::Scout,b->p,clock,7});
            effects.push_back({Fx::Scan,b->p,b->p,clock,7,u.side,blastRadius(K::Scout)});
            visibility();
        }
        std::wstring message=std::wstring(u.side?L"设施失守  ·  ":L"成功接管  ·  ")+b->spec().name;
        if(refund&&u.side)message+=L"   资金已退回";
        notify(message,u.side?2:1,4.f);
        cue(u.side?Cue::Siren:Cue::Ready,b->p);
    }else{
        b->hp=std::min(float(b->maxHealth()),b->hp+.35f*b->maxHealth());
        if(!u.wing())b->disarmed=0;
        if(u.playerOwned()){notify(std::wstring(L"紧急抢修完成  ·  ")+b->spec().name,1);cue(Cue::Ready,b->p);}
    }
    effects.push_back({Fx::Deploy,b->p,b->p,clock,.95f,u.side,b->spec().width*.71f});
    deactivate(u,true);
    // Recompute population, power, technology, and visibility on the same tick.
    refresh();if(hostile)visibility();
}

bool Game::mineVisible(int side,const FieldMine& mine)const{
    if(mine.side==side||scanned(side,mine.p))return true;
    for(const auto& u:entities)if(u.side==side&&u.ready()){
        float r=u.kind==K::Engineer||u.kind==K::Sapper?8.f:u.kind==K::Scout&&u.skill>0?24.f:0.f;
        if(r>0&&close(u.p,mine.p,r))return true;
    }
    return false;
}

void Game::updateSmoke(){
    // A cloud belongs to the terrain. Both sides use the same non-stacking
    // modifier, even if the mortar squad has left the area or died.
    for(auto& e:entities){
        e.smoked=e.alive&&(infantry(e.kind)||vehicle(e.kind))&&std::any_of(smoke.begin(),smoke.end(),
            [&](const Smoke& s){return close(e.p,s.p,smokeRadius);});
    }
}

void Game::fieldStep(){
    std::erase_if(zones,[&](Zone& z){
        if(clock>=z.until)return true;
        if(clock>=z.next){
            damageArea(z.origin,z.side,z.p,Hit::HE,36,4.25f);
            z.next+=.85f;
        }
        return false;
    });
    if(!smoke.empty()){
        std::erase_if(smoke,[&](const Smoke& s){return clock>=s.until;});
        updateSmoke();
    }
    std::erase_if(traps,[&](const FieldMine& m){
        // Disarm before triggering. Infantry can escort armour across a
        // minefield, provided the engineer actually leads the column.
        for(auto& u:entities)if(u.ready()){
            if(building(u.kind)&&u.gap(m.p)<.15f)return true;
            if(u.side!=m.side&&u.kind==K::Engineer&&!u.silenced()&&close(m.p,u.p,2.6f)){
                effects.push_back({Fx::Pulse,m.p,m.p,clock,.65f,u.side,1.35f});
                if(u.playerOwned()){notify(L"工程师已拆除一枚磁雷",1);cue(Cue::Ready,m.p,.55f);}
                return true;
            }
        }
        if(clock<m.armed)return false;
        for(const auto& u:entities)if(u.alive&&u.side!=m.side&&vehicle(u.kind)&&
                close(u.p,m.p,collider(u.kind)+.74f)){
            for(auto& t:entities)if(t.alive&&t.side!=m.side&&vehicle(t.kind)&&t.gap(m.p)<=mineRadius)
                t.slowed=std::max(t.slowed,4.f);
            damageArea(m.from,m.side,m.p,Hit::Mine,460,mineRadius);
            if(u.playerOwned())notify(L"车辆触雷  ·  派工程师近距排雷",2);
            return true;
        }
        return false;
    });
}

bool Game::fieldSkill(Entity& u,P target){
    auto fail=[&](const wchar_t* why){
        if(u.playerOwned()){notify(why,2);cue(Cue::Reject);}
        return false;
    };
    float radius=2.f;
    switch(u.kind){
        case K::Engineer:
            if(auto* site=objectiveAt(target);site&&site->kind==K::Station){
                if(auto reason=engineerIssue(u,*site);!reason.empty())return fail(reason.c_str());
                return give(std::span(&u.id,1),{Act::Engineer,site->p,site->id})!=0;
            }
            for(auto& b:entities)if(b.alive&&building(b.kind)&&b.gap(target)<.1f){
                if(auto reason=engineerIssue(u,b);!reason.empty())return fail(reason.c_str());
                return give(std::span(&u.id,1),{Act::Engineer,b.p,b.id})!=0;
            }
            return fail(L"请选择已完工的建筑或中立设施");
        case K::Medic:{
            int count=0;
            if(u.wing()){
                for(auto& v:entities)if(v.alive&&v.id!=u.id&&v.side==u.side&&infantry(v.kind)&&
                      close(u.p,v.p,aidRadius)&&v.stimulant<1){
                    v.stimulant=6;v.slowed=0;++count;
                    v.hp=std::min(float(v.maxHealth()),v.hp+16);
                    effects.push_back({Fx::Overload,v.p,v.p,clock,.92f,u.side,1.4f});
                }
                if(!count)return fail(L"需要靠近可以突击的己方步兵");
                radius=aidRadius;break;
            }
            for(auto& v:entities)if(v.alive&&v.side==u.side&&infantry(v.kind)&&
                    (v.ratio()<1||v.slowed>0)&&close(u.p,v.p,aidRadius)){
                v.hp=std::min(float(v.maxHealth()),v.hp+35);v.slowed=0;++count;
                effects.push_back({Fx::Heal,v.p,v.p,clock,1.1f,u.side,1,v.top()});
            }
            if(!count)return fail(L"附近没有受伤或减速的己方步兵");
            radius=aidRadius;break;
        }
        case K::Sapper:{
            if(!grid.pass(u.p))return fail(L"请在可通行的陆地布雷");
            int n=0;
            for(const auto& m:traps)if(m.side==u.side){
                if(close(u.p,m.p,1.35f))return fail(L"距离己方磁雷过近");
                ++n;
            }
            if(n>=mineLimit)return fail(L"己方磁雷已达布设上限");
            traps.push_back({u.id,u.side,u.p,clock+2.f});radius=mineRadius;
            break;
        }
        case K::Mortar:{
            float d=dist(u.p,target);
            if(!arena.inside(target)||d<minSkillRange(u.kind)||d>maxSkillRange(u.kind))
                return fail(L"请选择施放圈内的落点");
            if(u.wing()){
                if(offshore(target))return fail(L"燃烧弹需要陆地落点");
                zones.push_back({u.id,u.side,target,clock,clock+6.4f,clock+.42f});
                u.yaw=u.turret=angle(target-u.p);
                effects.push_back({Fx::Fire,u.p,target,clock,.42f,u.side,1,1.2f,.3f,Hit::HE});
                if(!u.side||shown(u))cue(Cue::Shell,u.p,.6f);
                break;
            }
            // Only the initial foam burst smothers existing fires. A
            // subsequent incendiary round can still ignite this terrain.
            auto suppressed=std::erase_if(zones,[&](const Zone& z){
                return z.next>z.begin+.42f&&close(z.p,target,smokeRadius);
            });
            if(suppressed){
                effects.push_back({Fx::Splash,target,target,clock,.78f,u.side,3.5f});
                if(u.playerOwned())notify(L"泡沫烟幕扑灭了地面火焰",1);
            }
            smoke.push_back({u.side,target,clock,clock+12.f});updateSmoke();
            u.yaw=u.turret=angle(target-u.p);
            effects.push_back({Fx::Pulse,target,target,clock,.85f,u.side,smokeRadius});
            if(!u.side||shown(u))cue(Cue::Shell,u.p,.45f);
            break;
        }
        case K::Warden:{
            radius=overloadRadius;
            if(u.wing()){
                u.hp=std::max(1.f,u.hp-u.maxHealth()*.24f);
                for(auto& v:entities)if(v.alive&&v.side!=u.side&&close(v.p,u.p,radius)&&
                    (vehicle(v.kind)||tower(v.kind))){
                    effects.push_back({Fx::Arc,u.p,v.p,clock,.35f,u.side,1,1.4f,v.top()*.6f,Hit::Arc});
                    hit(v.id,u.id,u.side,Hit::Arc,164);
                }
            }
            for(auto& v:entities)if(v.alive&&v.side!=u.side&&close(v.p,u.p,radius)&&
                (vehicle(v.kind)||tower(v.kind)))v.disarmed=std::max(v.disarmed,u.wing()?1.7f:4.f);
            effects.push_back({Fx::Emp,u.p,u.p,clock,1.15f,u.side,radius,1.f});
            if(!u.side||shown(u))cue(Cue::Emp,u.p);
            break;
        }
        default:return false;
    }
    started=true;
    u.skill=skillSeconds[ix(u.kind)];u.cooldown=cooldowns[ix(u.kind)];
    if(u.kind!=K::Warden)effects.push_back({Fx::Pulse,u.p,u.p,clock,.92f,u.side,radius});
    if(!u.side)cue(Cue::Skill,u.p);
    return true;
}

void Game::discharge(Entity& u,Entity& victim,P from,float height,int damage){
    // Each jump picks the nearest new hostile chassis, stable by entity id.
    Entity* next=&victim;
    std::array<Id,3> struck{};
    for(int i=0;next&&i<3;++i){
        struck[i]=next->id;
        float endHeight=next->top()*.56f;
        effects.push_back({Fx::Arc,from,next->p,clock,.32f,u.side,1.f,height,endHeight,Hit::Arc});
        hit(next->id,u.id,u.side,Hit::Arc,damage,i==0?1.f:i==1?.65f:.4f);
        from=next->p;height=endHeight;
        if(i==2)break;
        next=nullptr;
        float best=4.8f*4.8f;
        for(auto& candidate:entities)if(candidate.alive&&candidate.side!=u.side&&vehicle(candidate.kind)&&
                std::find(struck.begin(),struck.end(),candidate.id)==struck.end()&&hasIntel(u.side,candidate)){
            float d=norm2(candidate.p-from);
            if(d<best){best=d;next=&candidate;}
        }
    }
}
}
