#include "game.hpp"
#include "player_seats.hpp"
#include "baselines.hpp"
#include <numeric>
namespace forge {
Game::Game(int level,bool fogOfWar,bool training,bool combined,bool large,bool advanced,bool infantryStart,Faction player,Faction enemy,bool heroStart,bool coastStart,bool blitzStart,const Arena* theater)
    :factions{player,enemy},arena(theater?*theater:battlefield(large&&!training)),grid(false,arena.large,false,theater),
     water(true,arena.large,false,theater),littoral(false,arena.large,true,theater),
     mist(fogOfWar&&!training),started(training),drill(training),joint((blitzStart||combined||advanced||infantryStart||heroStart||coastStart)&&!training),
     arsenal(advanced&&!training),field((infantryStart||heroStart)&&!advanced&&!training),heroes(heroStart&&!advanced&&!training),coast(coastStart&&!training&&!arsenal&&!field),blitz(blitzStart&&!training),difficulty(training?-1:level) {
    int serial=0;
    if(!drill){
        for(auto p:arena.stations){
            auto& out=relays.emplace_back(K::Station,--serial,p);
            out.service=arena.facility(int(relays.size())-1);
            out.seaborne=offshore(p);out.hp=float(out.maxHealth());
        }
        for(auto p:arena.towns)houses.emplace_back(K::House,--serial,p);
    }
    brain.core=arena.bases[0];
    if(arena.north){
        sides[0].cash=sides[1].cash=0;
        for(auto& budget:detachments)budget.cash=0;
        return; // The chapter script supplies both forces and owns the result.
    }
    if(joint||drill)sides[0].cash=sides[1].cash=priorOpeningCash;
    if(joint){prepareFront();prepareArsenal();return;}
    if(drill){
        spawn(0,K::Tank,{-44,5});spawn(0,K::MCV,{-44,14});
        spawn(1,K::Rifle,{-37,5});spawn(1,K::Scout,{-30,5});
        spawn(1,K::Tank,{-37,14});spawn(1,K::MCV,{-30,14});
        spawn(0,K::Hauler,{-44,-3});
        spawn(1,K::Medic,{-39.75f,-3});spawn(1,K::Hauler,{-30,-3});
        refresh();visibility();return;
    }
    brain.wave=baseline(level).firstWave;
    for(int s=0;s<2;s++){
        float f=s?-1.f:1.f;
        auto add=[&](K k,float dx,float dz){return spawn(s,k,arena.bases[s]+P{dx,dz}*f);};
        add(K::MCV,0,0);
        add(K::Tank,9.2f,-2.1f);add(K::Scout,9.2f,2.1f);
        for(int i=0;i<4;i++)add(K::Rifle,5.4f+(i%2)*1.47f,-2.9f+(i/2)*1.53f);
        add(K::Rocket,5.5f,1);add(K::Rocket,5.5f,2.65f);
    }
    refresh();visibility();
}
Id Game::spawn(int side,K k,P p){
    Entity& e=entities.emplace_back();
    e.id=static_cast<Id>(entities.size());e.kind=k;e.side=side;e.faction=factions[side];e.upgrades=protocols[side].learned;e.hp=float(e.maxHealth());e.p=e.previous=p;
    e.yaw=e.turret=side?pi:0;e.altitude=cruiseHeight(k);
    e.seaborne=(building(k)||amphibious(k))&&offshore(p);
    if(k==K::Refinery)e.rallyMine=padAt(p);
    e.rounds=e.roundLimit();
    if(superweapon(k))e.cooldown=cooldowns[ix(k)];
    if(k==K::Shipyard)e.yaw=e.turret=angle(p);
    if(k==K::Airfield)e.yaw=e.turret=0;
    if(building(k))dirty=true;
    if(audit)audit->push_back({frame,side,"spawn",e.id,k,p});
    return e.id;
}
Entity* Game::first(int side,K kind){
    for(auto& e:entities)if(e.alive&&e.under(side)&&e.kind==kind)return &e;
    return nullptr;
}
Entity* Game::homeSite(int side){
    for(K k:{K::Base,K::MCV,K::Factory,K::Barracks,K::Refinery,K::Airfield,K::Shipyard})
        if(auto* e=first(side,k))return e;
    for(auto& e:entities)if(e.alive&&e.under(side)&&keepsInPlay(e.kind))return &e;
    return nullptr;
}
int Game::holdingCount(int side)const{
    return int(std::count_if(entities.begin(),entities.end(),[&](const auto& e){
        return e.alive&&e.under(side)&&keepsInPlay(e.kind);
    }));
}
int Game::count(int side,K kind,bool queued)const{
    int n=0;
    for(auto& e:entities)if((e.alive||e.carrier)&&e.under(side)){
        if(e.kind==kind)n++;
        if(queued)for(auto& w:e.queue)if(w.kind==kind)n++;
    }
    return n;
}
Group Game::military(int side)const{
    Group list;
    for(auto& e:entities)if(e.alive&&e.under(side)&&militaryUnit(e.kind)&&!e.courier())list.push_back(e.id);
    return list;
}
void Game::refresh(){
    if(dirty)checkQueues();
    assignHangars();
    for(auto& s:sides)s.power=s.used=s.pop=s.reserved=0;
    if(arena.north)for(auto& s:detachments)s.power=s.used=s.pop=s.reserved=0;
    std::vector<Footprint> bases,ports;
    for(const auto& b:entities)if(b.alive){
        auto& s=account(b);
        if(b.anchored)(atSea(b)?ports:bases).push_back({b.p,4.5f,4.5f});
        if(!building(b.kind)){if(b.kind!=K::MCV)s.pop+=1+int(b.passengers.size());continue;}
        (atSea(b)?ports:bases).push_back({b.p,b.spec().width,b.spec().depth});
        for(auto& w:b.queue)if((!building(w.kind)&&w.kind!=K::MCV)||w.kind==K::Refinery)s.reserved++;
        if(b.kind==K::Refinery&&b.deploy>0)s.reserved++;
        if(!b.ready())continue;
        int cost=b.mainForce()?powerDelta(b.side,b.kind):b.spec().power;
        if(cost<0)s.used-=cost;else s.power+=cost;
    }
    else if(b.feature==Special::Descending)++account(b).reserved;
    for(auto& h:houses)if(h.alive&&h.side>=0)account(h).pop+=int(h.passengers.size());
    for(auto& a:protocolFields)if(a.id==ProtocolId::Drop&&frame-a.begin<protocolSpec(a.id).delay)sides[a.side].reserved+=4;
    rosterChanged=false;
    if(dirty||grid.revision==0){
        for(auto& w:entities)if(w.alive&&w.kind==K::Wall){
            w.wallMask=0;
            for(auto& b:entities)if(b.alive&&b.kind==K::Wall&&w.side==b.side){
                P d=b.p-w.p;
                if(d.z==0)w.wallMask|=d.x==2?1:d.x==-2?2:0;
                if(d.x==0)w.wallMask|=d.z==2?4:d.z==-2?8:0;
            }
        }
        for(auto& s:relays)if(s.alive)(s.seaborne?ports:bases).push_back({s.p,s.spec().width,s.spec().depth});
        for(auto& h:houses)if(h.alive)bases.push_back({h.p,h.spec().width,h.spec().depth});
        grid.rebuild(bases);water.rebuild(ports);
        bases.insert(bases.end(),ports.begin(),ports.end());
        littoral.rebuild(bases);dirty=false;
    }
}
void Game::visibility(){
    for(const auto& s:scans)for(auto& u:entities)if(u.alive&&u.side!=s.side&&!u.hiddenSub()&&close(u.p,s.p,blastRadius(s.kind)))
        u.marked=std::max(u.marked,.2f);
    if(!mist){
        memory[0].clear();memory[1].clear();
        if(!fogRevision){fog.fill(2);opponentFog.fill(2);fogRevision++;}
        return;
    }
    for(auto& v:fog)if(v>1)v=1;
    opponentFog.fill(0);
    auto reveal=[&](int side,P at,float r,bool ocean=false){
        auto& cells=side?opponentFog:fog;
        int d=int(std::ceil(r)),cx=int(std::round(at.x)),cz=int(std::round(at.z));
        for(int z=std::max(-World::halfZ,cz-d);z<=std::min(World::halfZ,cz+d);z++)
        for(int x=std::max(-World::halfX,cx-d);x<=std::min(World::halfX,cx+d);x++){
            int n=World::id(x,z);
            if((!ocean||water.land[n])&&close(at,{float(x),float(z)},r))cells[n]=2;
        }
    };
    if(arena.north&&cameraRadius>0)reveal(0,cameraReveal,cameraRadius);
    for(auto& e:entities)if(e.alive){
        float r=e.kind==K::Marksman&&e.skill>0?23.f:e.kind==K::Scout&&e.skill>0?24.f:e.kind==K::Frigate&&e.skill>0?27.f:e.spec().sight;
        if(e.ready())r=std::max(r,e.reach());
        reveal(e.side,e.p,r);
        if(e.kind==K::Base&&e.ready())reveal(e.side,e.p,dockRadius,true);
    }
    for(auto* group:{&relays,&houses})for(auto& s:*group)if(s.alive&&s.side>=0)reveal(s.side,s.p,s.spec().sight);
    if(impossible()){
        // These limited public broadcasts light the terrain for the human
        // viewer only. They cannot expand the AI's vision or mark a target.
        if(expert.showing()){
            if(expert.parades)reveal(0,expert.square,12.4f);
            if(auto* replica=find(expert.copyId))reveal(0,replica->p,5.7f);
            if(auto* sample=find(expert.trialUnit);sample&&sample->side&&sample->capturedDesign)
                if(auto* factory=find(expert.trialPlant);factory&&close(sample->p,factory->p,13))reveal(0,sample->p,3.7f);
        }
        if(clock<expert.broadcastUntil)reveal(0,expert.broadcast,12);
    }
    for(const auto& a:protocolFields)if(a.id==ProtocolId::Survey||a.id==ProtocolId::Flare)
        reveal(a.side,a.p,protocolSpec(a.id).radius);
    for(const auto& s:scans)reveal(s.side,s.p,blastRadius(s.kind));
    // Only the actual impact illuminates the site. The warning reticle cannot
    // be used to scout, and the afterglow confers no damage multiplier.
    for(const auto& f:effects)if(f.kind==Fx::Beam||f.kind==Fx::Shock||f.kind==Fx::Shards||f.kind==Fx::Disrupt)reveal(f.side,f.a,f.radius);
    for(auto& u:entities)if(superweapon(u.kind)&&u.ready())reveal(1-u.side,u.p,5.f);
    if(!legacy&&!drill)rememberSites();
    ++fogRevision;
}
bool Game::visible(P p)const{return !mist||(arena.inside(p)&&fog[World::id(p)]==2);}
bool Game::seen(P p)const{return !mist||(arena.inside(p)&&fog[World::id(p)]>0);}
void Game::notify(std::wstring text,int tone,float life){
    std::erase_if(messages,[&](const Message& m){return m.text==text;});
    messages.push_back({std::move(text),clock+life,tone});
    while(messages.size()>3)messages.pop_front();
}
void Game::cue(Cue c,P p,float level){
    if(sounds.size()<45)sounds.push_back({c,p,level});
}
int Game::nearestOre(P p)const{
    int best=0;
    for(int i=1;i<int(arena.mines.size());i++)if(norm2(p-arena.mines[i].p)<norm2(p-arena.mines[best].p))best=i;
    return best;
}
Entity* Game::producer(int side,K k,Id preferred){
    K maker=rule(k).factory;
    if(maker==K::None)return nullptr;
    Entity* best=nullptr;
    for(auto& e:entities)if(e.ready()&&e.under(side)&&e.kind==maker){
        if(fixedWing(k)&&e.slots>=hangarSlots)continue;
        if(e.id==preferred)return &e;
        if(!best||(maker==K::Base?(best->lane(k)>=0&&e.lane(k)<0):e.queue.size()<best->queue.size()))best=&e;
    }
    return best;
}
std::wstring Game::requirement(int side,K k,Id preferred){
    if(auto* reason=restriction(side,k))return reason;
    if(arena.north&&preferred)if(auto* e=find(preferred);e&&!e->under(side))return L"无权调用其他部队的生产线";
    if(k==K::None||k==K::Base||civic(k))return L"无法直接生产";
    if(blitz&&(k==K::Plant||k==K::Refinery||k==K::Hauler))return L"巅峰决战无需采矿或供电";
    auto& s=sides[side];
    auto* b=producer(side,k,preferred);
    if(!b&&fixedWing(k)&&built(side,K::Airfield))return L"固定翼机位已满，需增建机场";
    if(!b)return rule(k).factory==K::Base?L"先展开基地车":std::wstring(L"需要")+roster(side,rule(k).factory).shortName;
    if(K need=missing(side,k);need!=K::None)return std::wstring(L"需要")+roster(side,need).name;
    if(k==K::Hero&&count(side,k,true))return L"每方限一位英雄，含训练中和登乘中";
    if(superweapon(k)&&count(side,k,true))return L"每方限建一座同型超级武器";
    if(k==K::MCV&&count(side,K::MCV,true)+count(side,K::Base)>=3)return L"基地已达上限";
    if(building(k)&&b->lane(k)>=0)return b->queue[b->lane(k)].fraction>=1?L"请先放置本栏建筑":defensiveKit(k)?L"防御栏预制中":L"建筑栏预制中";
    if(!blitz&&s.cash<rule(k).cost)return L"资金不足";
    if((k==K::Refinery||(!building(k)&&k!=K::MCV))&&s.pop+s.reserved>=maxUnits)return L"已达单位上限";
    if(b->queue.size()>=10)return L"生产队列已满";
    return {};
}
bool Game::train(int side,K k,Id preferred){
    if(drill||k==K::None||k==K::Base||winner!=-1)return false;
    auto reason=requirement(side,k,preferred);
    if(!reason.empty()){if(!side){notify(reason,2);cue(Cue::Reject);}return false;}
    auto& s=sides[side];
    Entity& b=*producer(side,k,preferred);
    b.queue.push_back({k,0,++lastReceipt});
    if(audit)audit->push_back({frame,side,"train",b.id,k,b.p});
    if(!blitz){s.cash-=rule(k).cost;s.spent+=rule(k).cost;}
    started=true;
    if(!side)cue(Cue::Order);
    refresh();return true;
}
bool Game::cancel(Id id,int i){
    Entity* b=find(id);if(!b||!b->mainForce()||i<0||i>=int(b->queue.size()))return false;
    int bill=blitz?0:rule(b->queue[i].kind).cost;
    if(audit)audit->push_back({frame,b->side,"cancel",id,b->queue[i].kind,b->p,0,i});
    sides[b->side].cash+=bill;sides[b->side].spent-=bill;
    b->queue.erase(b->queue.begin()+i);refresh();
    if(!b->side){notify(L"生产取消，资金已退回");cue(Cue::Select);}
    return true;
}
std::wstring Game::site(int side,K k,P p,Id ignored,bool observedOnly,bool planAroundTroops)const{
    if(!building(k)||civic(k))return L"建筑无效";
    if(auto* reason=restriction(side,k))return reason;
    p=snapped(p);
    if(blitz&&(k==K::Plant||k==K::Refinery))return L"巅峰决战无需采矿或供电";
    if(k==K::Refinery){
        int index=padAt(p);
        if(index<0)return L"请在金矿旁的专用地基放置精炼厂";
        if(auto* ref=refineryAt(index);ref&&ref->id!=ignored&&(!observedOnly||hasIntel(side,*ref)))return L"该金矿已经配有精炼厂";
    }
    if(k!=K::Refinery&&!blitz){
        if(blocksHaulRoute(p,rule(k).width,rule(k).depth))return L"请为精炼厂和矿车通道留出空间";
        const float passage=siteGap(k,K::Refinery);
        for(auto& district:arena.mines)if(std::abs(district.pad.x-p.x)<(rule(k).width+rule(K::Refinery).width)*.5f+passage&&
           std::abs(district.pad.z-p.z)<(rule(k).depth+rule(K::Refinery).depth)*.5f+passage)return L"请为精炼厂预留建筑间距";
    }
    bool dock=k==K::Shipyard,sea=offshore(p);
    if(dock&&!sea)return L"船厂需要完整海面";
    if(sea&&landOnly(k))return L"兵营、重工厂和机场需要平整陆地";
    if(k!=K::Base){
        bool inRange=false;
        for(const auto& a:entities)if(a.under(side)&&a.ready()&&(building(a.kind)||a.anchored)){
            float reach=a.reach(sea);
            if(reach>0&&close(a.p,p,reach)){inRange=true;break;}
        }
        if(!inRange)return dock?L"请在建造范围内的海面选址":L"超出基地建造范围";
        if(humanControls(side)&&!dock&&!(side?canSee(side,p):visible(p)))return L"需要己方视野";
    }
    auto& spec=rule(k);
    float w=spec.width*.5f,d=spec.depth*.5f;
    for(int i=int(std::floor(-w));i<=int(std::ceil(w));i++)
        for(int j=int(std::floor(-d));j<=int(std::ceil(d));j++)
            if(!(sea?water:grid).onLand(p+P{float(i),float(j)}))return sea?L"需要完整海面，请避开岸边和礁石":L"需要平整陆地，请避开矿床和岩石";
    if(dock){
        if(std::abs(p.x)>arena.halfX-9||std::abs(p.z)>arena.halfZ-9)return L"请为舰船保留出航空间";
    }
    for(auto* group:{&relays,&houses})for(auto& t:*group)if(t.alive&&(!observedOnly||hasIntel(side,t))&&
        std::abs(t.p.x-p.x)<w+t.spec().width*.5f+2.4f&&std::abs(t.p.z-p.z)<d+t.spec().depth*.5f+2.4f)
        return L"请为中立建筑留出通道";
    for(auto& a:entities)if(a.alive&&a.id!=ignored&&!flying(a.kind)&&(!observedOnly||hasIntel(side,a))){
        float x=std::abs(a.p.x-p.x),z=std::abs(a.p.z-p.z);
        if(a.anchored&&x<w+2.8f&&z<d+2.8f)return L"请为施工信标留出通道";
        bool base=building(a.kind)||(a.kind==K::MCV&&a.transform>0);
        auto& other=a.kind==K::MCV&&base?rule(K::Base):a.spec();
        float margin=siteGap(k,a.kind);
        if(base&&x<w+other.width*.5f+margin&&z<d+other.depth*.5f+margin)return L"建筑之间需要留出通道";
        // A survey may include a pad defended by a friendly platoon.
        // Actual placement always requires every unit to be clear.
        if(planAroundTroops&&k==K::Refinery&&a.side==side&&a.ready()&&militaryUnit(a.kind)&&!a.anchored)continue;
        if(!base&&x<w+collider(a.kind)+.35f&&z<d+collider(a.kind)+.35f)return L"部署范围内有单位";
    }
    return {};
}
std::vector<P> Game::wallPlan(P origin,P end)const{
    origin=snapped(origin);
    P d=snapped(end)-origin;
    bool horizontal=std::abs(d.x)>=std::abs(d.z);
    P stride=horizontal?P{d.x<0?-2.f:2.f,0}:P{0,d.z<0?-2.f:2.f};
    int last=bound(int(std::round(std::abs(horizontal?d.x:d.z)*.5f)),0,24);
    std::vector<P> points;
    for(int i=0;i<=last;i++)points.push_back(origin+stride*float(i));
    return points;
}
Group Game::placeWall(Id id,P origin,P end){
    auto* hq=find(id);
    if(!hq||!hq->mainForce()||hq->kind!=K::Base||!hq->ready()||hq->readyKit(K::Wall)<0)return {};
    const auto line=wallPlan(origin,end);
    int side=hq->side,bill=(int(line.size())-1)*rule(K::Wall).cost;
    if(blitz)bill=0;
    auto reason=bill>sides[side].cash?std::wstring(L"连建围墙资金不足"):std::wstring{};
    for(P p:line)if(reason.empty())reason=site(side,K::Wall,p);
    // Commit the whole preview or nothing. The first piece is already paid.
    if(!reason.empty()){if(!side){notify(reason,2);cue(Cue::Reject);}return {};}
    sides[side].spent+=bill;sides[side].cash-=bill;
    hq->queue.erase(hq->queue.begin()+hq->readyKit(K::Wall));
    Group placed;
    for(P p:line){
        auto wall=spawn(side,K::Wall,p);find(wall)->deploy=.65f;
        effects.push_back({Fx::Deploy,p,p,clock,.65f,side,1.1f});
        placed.push_back(wall);
    }
    refresh();
    if(!side){
        std::erase_if(messages,[&](const Message& m){return m.text.starts_with(roster(side,K::Wall).name);});
        cue(Cue::Place);notify(L"围墙部署完成",1);
    }
    return placed;
}
Id Game::place(Id id,P p,K requested){
    Entity* b=find(id);
    if(!b||!b->mainForce()||b->kind!=K::Base||!b->ready())return 0;
    int slot=b->readyKit(requested);
    if(slot<0)return 0;
    K k=b->queue[slot].kind;int side=b->side;p=snapped(p);
    if(restriction(side,k)||missing(side,k)!=K::None||(superweapon(k)&&count(side,k)))return 0;
    auto reason=site(side,k,p);
    if(!reason.empty()){if(!side){notify(reason,2);cue(Cue::Reject);}return 0;}
    bool foreign=side==1&&impossible()&&expert.copyReceipt>0&&b->queue[slot].receipt==expert.copyReceipt;
    b->queue.erase(b->queue.begin()+slot);
    Id result=spawn(side,k,p);
    if(audit)audit->push_back({frame,side,"place",id,k,p,result});
    auto& placed=*find(result);placed.deploy=1.1f;
    if(foreign){
        placed.capturedDesign=true;placed.faction=expert.designer;
        placed.hp=float(placed.maxHealth());
        expert.copyReceipt=0;expert.copyId=result;expert.reproduced=k;expert.replicas++;
        expert.say(std::wstring(L"图纸到手 · ")+placed.spec().shortName,clock,p);visibility();
    }
    refresh();
    effects.push_back({Fx::Deploy,p,p,clock,1.1f,side,rule(k).width*.68f});
    if(!side){
        auto label=std::wstring(roster(side,k).name);
        std::erase_if(messages,[&](const Message& m){return m.text.starts_with(label+L"  预制完成");});
        cue(Cue::Place);notify(label+L"  已部署",1);
    }
    return result;
}
void Game::clearRally(Entity& b){
    if(!b.mainForce())return;
    b.hasRally=b.attackRally=false;
    if(b.kind!=K::Refinery)b.rallyMine=-1;
}
bool Game::rally(Id id,P dest,int oreId,bool advance){
    auto* e=find(id);if(!e||!e->mainForce()||!productionSite(e->kind)||!arena.inside(dest))return false;
    if(oreId<0||oreId>=int(arena.mines.size())||e->kind!=K::Refinery)oreId=-1;
    if(e->kind==K::Refinery&&(oreId<0||oreId!=e->rallyMine)){
        if(!e->side)notify(L"精炼厂只能服务配套金矿",2);
        return false;
    }
    K type=e->kind==K::Airfield?K::Interceptor:e->kind==K::Shipyard?K::Cutter:K::Tank;
    P goal=oreId>=0?arena.mines[oreId].p:destination(type,dest,32);
    if(goal==World::invalid){if(!e->side)notify(L"集结点不可达",2);return false;}
    e->hasRally=true;e->rally=goal;e->rallyMine=oreId;
    e->attackRally=advance&&e->kind!=K::Refinery;
    if(audit)audit->push_back({frame,e->side,"rally",id,e->kind,goal,0,oreId});
    if(e->kind==K::Refinery)updateHaulers(*e);
    if(!e->side){
        cue(Cue::Order);
        notify(oreId>=0?L"已检查配套金矿的矿车":e->attackRally?L"新部队将沿途接敌":L"集结点已设置",1);
    }
    return true;
}
void Game::stop(Entity& e,Act a){
    e.channel=0;e.chargeUntil=0;
    if(e.flight==Flight::Dropping)returnToBase(e);
    e.order={a};e.path.clear();e.target=0;e.rethink=e.reroute=0;e.stalled=0;e.bestHop=1e6f;
    e.harvest=0;e.work=0;e.revision=-1;e.burst=0;e.extraAtLaunch=0;e.lowering=0;
}
void Game::assign(Entity& e,Order o){
    // Capture the start on execution, so a patrol queued after a march
    // returns to the end of that march and not the original base.
    if(o.leg==Leg::PatrolStart){
        o.leg=Leg::Normal;
        Order home{Act::Patrol,e.p};home.leg=Leg::PatrolHome;
        auto end=std::find_if(e.orders.begin(),e.orders.end(),[](const Order& q){return q.type!=Act::Patrol;});
        e.orders.insert(end,home);
    }
    stop(e,o.type);e.order=o;
    if(audit)audit->push_back({frame,e.side,"order",e.id,e.kind,o.dest,o.target,o.mine,nullptr,o.type});
    if((e.bracedHull()||(braced(e.kind)&&!e.redline()))&&o.type!=Act::Hold&&o.type!=Act::Attack&&o.type!=Act::Idle)e.skill=0;
    if(o.type==Act::Mine){e.home=o.refinery;e.harvest=0;e.order.approach=World::invalid;}
    if(o.type==Act::Attack)e.target=o.target;
    if(o.type==Act::Salvo){e.extraAtLaunch=e.extraBombs();e.burst=e.burstCount();e.shot=0;}
}
void Game::dispatch(Entity& e){
    stop(e);
    while(!e.orders.empty()){
        auto o=e.orders.front();e.orders.pop_front();
        if(o.target&&!find(o.target))continue;
        assign(e,o);break;
    }
}
int Game::undoWaypoint(std::span<const Id> ids){
    int count=0;
    for(auto id:ids)if(auto* e=find(id);e&&humanControls(e->side)&&e->mainForce()&&!building(e->kind)){
        auto& q=e->orders;
        auto it=std::find_if(q.rbegin(),q.rend(),[](const Order& o){
            return o.leg!=Leg::PatrolHome&&o.leg!=Leg::ResumeMine;
        });
        if(it==q.rend())continue;
        // The return leg always needs one outward destination.
        if(e->order.leg==Leg::PatrolHome&&it->type==Act::Patrol&&it.base()==q.begin()+1)continue;
        q.erase(std::prev(it.base()));++count;
    }
    return count;
}
int Game::give(std::span<const Id> ids,Order o,bool queue){
    if(o.type==Act::BuildFort||o.type==Act::Rush||o.type==Act::Dive)return 0;
    if(o.type==Act::Board)return board(ids,o.target);
    if(o.type==Act::Unload||o.type==Act::Salvo)return 0; // Require use() to validate targeted abilities.
    // Separate formation slots by movement layer. Ships and aircraft should not
    // push ground forces away from a requested point, or from the same rally flag.
    if(formationMove(o.type)){
        // A mixed escort ordered into open water sails as one formation.
        // Sending scouts independently still lets them take an amphibious shortcut.
        if(arena.north&&!o.convoy&&water.pass(o.dest)){
            Id slowest=0;int ships=0;
            for(auto id:ids)if(auto* e=find(id);e&&e->playerOwned()&&ship(e->kind)){
                if(!slowest||speedOf(*e)<speedOf(*find(slowest)))slowest=e->id;
                ++ships;
            }
            if(ships>=2)o.convoy=slowest;
        }
        std::array<Group,4> wings;
        for(Id id:ids)if(auto* e=find(id);e&&e->mainForce()&&!building(e->kind)){
            bool escort=o.convoy&&e->kind==K::Scout&&e->seaborne&&water.pass(e->p);
            wings[escort?int(Layer::Sea):amphibious(e->kind)?3:int(plane(e->kind))].push_back(id);
        }
        if(std::count_if(wings.begin(),wings.end(),[](const auto& a){return !a.empty();})>1){
            int total=0;for(int i=0;i<4;i++)if(!wings[i].empty()){
                auto section=o;
                if(i!=int(Layer::Sea))section.convoy=0;
                total+=give(wings[i],section,queue);
            }
            return total;
        }
    }
    Group live;
    for(Id id:ids){
        Entity* e=find(id);if(!e||!e->mainForce()||!e->ready()||e->courier())continue;
        if(building(e->kind)&&(!tower(e->kind)||(o.type!=Act::Ground&&o.type!=Act::Idle)))continue;
        if((formationMove(o.type)||o.type==Act::Crush||o.type==Act::Garrison)&&!amphibious(e->kind)&&
           plane(e->kind)==Layer::Ground&&grid.separateIslands(e->p,o.dest))continue;
        if(o.type==Act::Ground){
            if(drill||!arena.inside(o.dest)||e->floorWeapon()==Hit::None)continue;
            if(o.memory){
                auto* seen=sighting(e->side,o.memory);
                if(!indirectFire(e->kind)||!seen||!seen->hidden||seen->p!=o.dest)continue;
            }
            if(building(e->kind)&&!close(e->p,o.dest,e->range()))continue;
            o.target=0;
        }
        if(o.type==Act::Mine){
            if(e->kind!=K::Hauler||!mineFree(o.mine,e->side,e->id))continue;
            o.dest=arena.mines[o.mine].p;o.refinery=refineryAt(o.mine)->id;
            if(queue&&std::any_of(e->orders.begin(),e->orders.end(),[](const Order& q){return q.type==Act::Mine;}))continue;
        }
        if(o.type==Act::Garrison){
            auto* h=find(o.target);
            if(!h||!h->garrisonable()||!infantry(e->kind)||(h->side>=0&&e->side!=h->side))continue;
            if(houseSeats(*h,e->side)<=int(live.size()))continue;
            o.dest=h->p;
        }
        if(o.type==Act::Follow){
            auto* t=find(o.target);
            if(!t||t->side!=e->side||t==e||!assists(e->kind,t->kind))continue;
            o.dest=t->p;
        }
        if(o.type==Act::Engineer){
            auto* t=find(o.target);
            if(!t||!engineerIssue(*e,*t).empty())continue;
            o.originalSide=t->side;o.dest=t->p;
        }
        if(o.type==Act::Attack){
            auto* t=find(o.target);
            if(!t||t->side==e->side||(!eligible(*e,*t)&&!(rammer(e->kind)&&e->canCrush(*t)&&hasIntel(e->side,*t))))continue;
        }
        if(o.type==Act::Crush){
            if(e->crushLevel()==0)continue;
            if(o.target){auto* t=find(o.target);if(!t||!e->canCrush(*t)||!hasIntel(e->side,*t))continue;}
        }
        if(drill&&(e->side||o.type==Act::Attack||o.type==Act::Salvo))continue;
        if(e->orders.size()<18||!queue)live.push_back(id);
    }
    if(live.empty())return 0;
    if(o.type==Act::Mine){
        auto* selected=find(*std::min_element(live.begin(),live.end(),[&](Id a,Id b){
            auto rank=[&](const Entity& e){return (e.order.type==Act::Mine?1000.f:0.f)+dist(e.p,o.dest);};
            return rank(*find(a))<rank(*find(b));
        }));
        if(selected->order.type==Act::Mine&&selected->order.mine==o.mine&&selected->home==o.refinery&&!selected->anchored)return 1;
        live={selected->id};
    }
    // A building can consume only one engineer. Other engineers keep their orders.
    if(o.type==Act::Engineer){
        auto score=[&](Id id){const auto& e=*find(id);return dist(e.p,o.dest)+(e.order.type==Act::Engineer?1000.f:0);};
        Id pick=*std::min_element(live.begin(),live.end(),[&](Id a,Id b){return score(a)<score(b);});
        live={pick};
    }
    started=true;
    int n=int(live.size()),sent=0;
    float gap=std::all_of(live.begin(),live.end(),[&](auto id){return infantry(find(id)->kind);})?1.45f:2.62f;
    K mover=o.convoy?K::Lander:find(live.front())->kind;
    bool sea=ship(mover),air=flying(mover);
    if(sea)gap=4.35f;
    if(air)gap=3.85f;
    float spacing=sea?3.82f:air?3.25f:gap>2?2.23f:1.1f;
    if(formationMove(o.type)){
        auto point=destination(mover,o.dest,sea?39:24);
        if(point==World::invalid)return 0;
        if(air||!map(mover).pass(o.dest))o.dest=point;
    }
    auto origin=[&](Id id){
        auto& v=*find(id);
        auto& tail=v.orders.empty()?v.order:v.orders.back();
        if(queue&&(formationMove(tail.type)||tail.type==Act::Crush))return tail.dest;
        return v.p;
    };
    int cols=int(std::ceil(std::sqrt(float(n)))),rows=(n+cols-1)/cols;
    std::vector<P> assigned;
    for(int j=0;j<n;j++){
        Order cmd=o;
        auto pos=live.begin();
        if(formationMove(o.type)||o.type==Act::Crush){
            int r=j/cols,w=std::min(cols,n-r*cols);
            P local{(j%cols-(w-1)*.5f)*gap,(r-(rows-1)*.5f)*gap};
            P end=air?arena.confine(o.dest+local,2.55f):map(mover).nearest(o.dest+local,20,[&](P q){
                for(P used:assigned)if(close(q,used,spacing))return true;
                return false;
            });
            if(end==World::invalid||(!sea&&!air&&!amphibious(mover)&&
               grid.separateIslands(find(live.front())->p,end)))continue;
            assigned.push_back(end);
            pos=std::min_element(live.begin(),live.end(),[&](auto a,auto b){return norm2(origin(a)-end)<norm2(origin(b)-end);});
            cmd.dest=end;
        }
        Entity& e=*find(*pos);live.erase(pos);
        if(!legacy&&cmd.type==Act::Idle&&indirectFire(e.kind))cmd.memory=-1;
        if(e.anchored&&cmd.type!=Act::Idle&&cmd.type!=Act::Hold)packRelay(e);
        if(e.bracedHull()&&cmd.type==Act::Idle)e.skill=0;
        if(rammer(e.kind)&&cmd.type==Act::Attack)cmd.type=Act::Crush;
        // A mineral run is persistent. A targeted ram is a detour, and shift
        // waypoints belong before the return leg, never behind a permanent order.
        bool hauling=e.kind==K::Hauler&&e.order.type==Act::Mine;
        bool returning=e.kind==K::Hauler&&!e.orders.empty()&&e.orders.back().type==Act::Mine;
        if(queue&&e.order.type!=Act::Idle&&!hauling&&(e.order.type!=Act::Hold||e.skill>0)){
            auto at=e.orders.end()-int(returning);
            Act previous=at==e.orders.begin()?e.order.type:std::prev(at)->type;
            if(cmd.type==Act::Patrol){
                if(previous!=Act::Patrol)cmd.leg=Leg::PatrolStart;
                else if(at!=e.orders.begin()&&std::prev(at)->leg==Leg::PatrolHome)--at;
            }
            e.orders.insert(at,cmd);
        }else{
            Order resume{};
            if(cmd.type==Act::Crush&&e.kind==K::Hauler){
                if(hauling){resume=e.order;resume.refinery=e.home;}
                else if(returning)resume=e.orders.back();
            }
            if(cmd.type==Act::Patrol)cmd.leg=Leg::PatrolStart;
            e.orders.clear();assign(e,cmd);
            if(resume.type==Act::Mine){resume.leg=Leg::ResumeMine;e.orders.push_back(resume);}
        }
        ++sent;
    }
    return sent;
}
bool Game::repair(Id id){
    auto* e=find(id);
    if(!e||!e->mainForce()||!building(e->kind)||civic(e->kind)||!e->ready())return false;
    if(e->hp>=e->maxHealth()&&!e->repair){if(!e->side)notify(L"建筑结构完好");return false;}
    e->repair=!e->repair;
    if(audit)audit->push_back({frame,e->side,e->repair?"repair_on":"repair_off",id,e->kind,e->p});
    if(!e->side)notify(e->repair?L"维修已开启  ·  持续消耗资金":L"停止结构维修",1);
    return true;
}
bool Game::sell(Id id){
    auto* e=find(id);if(!e||!e->mainForce()||!e->ready()||!building(e->kind)||civic(e->kind)||(legacy&&e->kind==K::Base))return false;
    int refund=blitz?0:e->saleValue();
    sides[e->side].cash+=refund;
    if(audit)audit->push_back({frame,e->side,"sell",id,e->kind,e->p});
    deactivate(*e,true);refresh();
    if(!e->side){
        if(legacy)notify(L"建筑已出售，资金到账",1);
        else notify(blitz?L"建筑已拆除  ·  无限资源无返款":L"建筑已出售  ·  回收 $"+std::to_wstring(refund),1);
        cue(Cue::Credit);
    }
    return true;
}
bool Game::use(Id id,P target,Id aimed){
    if(arena.north)if(auto* u=find(id);u&&!u->mainForce())return false;
    if(!audit)return useSkill(id,target,aimed);
    auto* e=find(id);
    if(!e)return false;
    SimEvent action{frame,e->side,"use",id,e->kind,target,aimed};
    if(!useSkill(id,target,aimed))return false;
    audit->push_back(action);return true;
}
bool Game::useSkill(Id id,P target,Id aimed){
    auto* v=find(id);if(!v||!v->ready()||winner!=-1||v->courier())return false;
    Entity& u=*v;
    auto fail=[&](std::wstring msg){if(u.playerOwned()){notify(msg,2);cue(Cue::Reject);}return false;};
    if(drill&&(u.side||(u.kind!=K::Tank&&u.kind!=K::Hauler)))return fail(L"演练时基地车只练习移动与碾压");
    if(civic(u.kind))return u.kind==K::House&&evacuate(u);
    if(transport(u.kind)){
        if(u.passengers.empty())return fail(L"先选中部队，右键运输单位登乘");
        if(reservedSeats(u)>0)return fail(L"仍有部队正在登乘");
        if(u.cooldown>0||u.silenced())return fail(L"当前无法卸载");
        auto beach=landing(u.kind,target);
        if(!beach.valid())return fail(u.kind==K::Lander?L"请选择海岸附近的平坦陆地":L"请指定可通行的陆地");
        if(arena.north&&u.kind==K::Lander){
            // Two landing craft ordered to the same beach need distinct
            // water berths, even if one reaches the point several ticks first.
            auto freeBerth=[&](Landing site){
                if(!site.valid())return false;
                for(auto& a:entities)if(a.alive&&a.id!=id&&a.kind==K::Lander&&a.sameCommand(u)){
                    if(a.order.type==Act::Unload&&close(a.order.approach,site.approach,4.6f))return false;
                    if(close(a.p,site.approach,4.1f)&&!a.moving)return false;
                }
                return true;
            };
            if(!freeBerth(beach)){
                float best=1.e8f;
                for(float radius:{4.f,6.f,8.f})for(int i=0;i<16;++i){
                    auto option=landing(u.kind,target+aim(i*pi/8)*radius);
                    if(!freeBerth(option)||grid.separateIslands(beach.ground,option.ground))continue;
                    float score=dist(option.approach,u.p)+.7f*dist(target,option.ground);
                    if(score<best){best=score;beach=option;}
                }
            }
        }
        u.orders.clear();assign(u,{Act::Unload,beach.ground,0,-1,beach.approach});
        if(u.playerOwned())cue(Cue::Order,u.p);
        started=true;return true;
    }
    if(u.kind==K::Hauler&&!drill)return relaySkill(u);
    if(globalSkill(u.kind))return launch(u,target);
    if(command(u.kind)){
        if(u.kind==K::MCV){
            auto reason=site(u.side,K::Base,u.p,u.id);
            if(!reason.empty())return fail(reason);
            u.p=snapped(u.p);
        }else{
            while(!u.queue.empty())cancel(id,0);
            u.repair=false;
        }
        stop(u);u.orders.clear();u.transform=3;u.skill=0;
        refresh();
        effects.push_back({Fx::Deploy,u.p,u.p,clock,3,u.side,4.4f});
        if(u.playerOwned()){cue(Cue::Motor,u.p);notify(u.kind==K::MCV?L"基地车展开中":L"指挥部收起中");}
    }else if(building(u.kind))return repair(id);
    else{
        if(magazine(u.kind)&&u.flight!=Flight::Ready)return fail(flightStatus(u));
        if(u.cooldown>0)return false;
        if(u.disarmed>0)return fail(L"武器受电磁封锁");
        if(u.aimKind()!=AimKind::None&&target!=World::invalid&&!drill)return targetedSkill(u,target,aimed);
        if(u.kind==K::Tank&&!drill){
            u.alternate=!u.alternate;u.shot=std::max(.65f,u.shot);u.cooldown=cooldownFor(u.kind,u.faction);u.rethink=0;u.reroute=0;
            effects.push_back({Fx::Deploy,u.p,u.p,clock,.75f,u.side,1.94f});
            if(u.playerOwned()){cue(Cue::Motor,u.p);notify(!u.alternate?L"主炮切换至穿甲弹":u.wing()?L"导弹舱展开，锁定重甲":L"短榴弹炮就绪，留意友军",1);}
            started=true;return true;
        }
        if(u.wing()&&(u.kind==K::Interceptor||u.kind==K::Sapper))return fail(L"请指定可见的敌方目标");
        if(specialActivation(u)){started=true;return true;}
        if(u.wing()&&u.kind==K::Sub)return fail(L"需要视野内的水面目标与畅通雷道");
        if(u.kind==K::Hero)return heroSkill(u,target);
        if(u.kind==K::Medic||u.kind==K::Engineer||u.kind==K::Sapper||u.kind==K::Mortar||u.kind==K::Warden)
            return fieldSkill(u,target);
        if(rangedSkill(u.kind)){
            const float distance=dist(u.p,target);
            if(distance<minSkillRange(u.kind)||distance>maxSkillRange(u.kind)||!arena.inside(target))
                return fail(L"目标不在技能射程内");
            u.orders.clear();assign(u,{Act::Salvo,target});
        }else if((braced(u.kind)&&!u.wing())||(u.kind==K::Siege&&!u.wing())){
            if(formationMove(u.order.type)||u.order.type==Act::Attack)
                u.orders.push_front(u.order);
            stop(u,Act::Hold);
        }
        u.skill=skillSeconds[ix(u.kind)];u.cooldown=drill?cooldowns[ix(u.kind)]:cooldownFor(u.kind,u.faction);
        effects.push_back({Fx::Pulse,u.p,u.p,clock,1.2f,u.side,u.kind==K::Scout?24.f:2.2f});
        if(u.redline())effects.push_back({Fx::Overload,u.p,u.p,clock,.88f,u.side,2.6f});
        if(u.bracedHull()){effects.push_back({Fx::Guard,u.p,u.p,clock,u.skill,u.side,shieldReach});doctrineStep();}
        if(u.kind==K::Scout){
            for(auto& e:entities)if(e.alive&&e.side!=u.side&&close(e.p,u.p,16)&&(!e.hiddenSub()||hasIntel(u.side,e)))e.marked=8;
            visibility();
        }
        if(u.kind==K::Frigate){
            if(u.wing()){
                u.marked=7;
                for(int i=0;i<6;i++){
                    P at=u.p+aim(u.yaw+i*pi/3)*4.78f;
                    if(offshore(at))damageArea(u.id,u.side,at,Hit::Depth,119,3.32f);
                }
            }else for(auto& torpedo:shots)if(torpedo.flight>0&&torpedo.ammo==Hit::Torpedo&&torpedo.side!=u.side&&
                  close(torpedo.end,u.p,12)){
                effects.push_back({Fx::Splash,torpedo.end,torpedo.end,clock,.6f,u.side,2.f});
                neutralize(torpedo,u.side);
            }
            for(auto& e:entities)if(e.alive&&e.side!=u.side&&ship(e.kind)&&close(e.p,u.p,27))e.marked=8;
            effects.push_back({Fx::Sonar,u.p,u.p,clock,1.65f,u.side,27});visibility();cue(Cue::Sonar,u.p);
        }
        if(u.kind==K::Sub){u.exposed=0;u.target=0;u.marked=0;}
        if(u.kind==K::Seeker){
            for(auto& e:entities)if(e.alive&&e.side!=u.side&&close(e.p,u.p,14)&&
                (vehicle(e.kind)||ship(e.kind)||flying(e.kind)||tower(e.kind)||superweapon(e.kind)))
                    e.disarmed=std::max(e.disarmed,4.f);
            effects.push_back({Fx::Emp,u.p,u.p,clock,1.12f,u.side,14,u.altitude});
            cue(Cue::Emp,u.p);
        }
        if(u.kind==K::Gunship)effects.push_back({Fx::Flare,u.p,u.p,clock,1.6f,u.side,4,u.altitude});
        if(u.playerOwned())cue(Cue::Skill,u.p);
    }
    started=true;return true;
}
void Game::transformStep(Entity& e){
    bool switching=e.transform>0;
    float& t=switching?e.transform:e.deploy;
    t=std::max(0.f,t-timeStep);
    if(t>.0001f)return;
    t=0;
    if(switching){
        if(e.kind==K::MCV){
            auto problem=site(e.side,K::Base,e.p,e.id);
            if(!problem.empty()){
                if(!e.side)notify(L"展开中断  ·  "+problem,2);
                return;
            }
            e.kind=K::Base;
        }else e.kind=K::MCV;
        e.hasRally=false;e.repair=false;dirty=true;
        if(audit)audit->push_back({frame,e.side,"transform",e.id,e.kind,e.p});
        if(!e.side){cue(Cue::Ready);notify(e.kind==K::Base?L"指挥部上线  ·  选择预制建筑":L"基地车就绪",1);}
    }
    refresh();
    if(e.kind==K::Refinery){exitFactory(e,K::Hauler);refresh();}
}
bool Game::exitFactory(Entity& b,K k){
    int mine=b.rallyMine>=0?b.rallyMine:nearestOre(b.p);
    P dest=k==K::Hauler?arena.mines[mine].p:b.hasRally?b.rally:b.p+P{b.side?-7.f:7.f,b.side?-2.f:2.f};
    auto& terrain=map(k);
    if(ship(k)&&!b.hasRally)dest=terrain.nearest(b.p+aim(b.yaw)*11.f,12);
    if(flying(k)&&!b.hasRally)dest=b.p+P{b.side?-9.f:9.f,b.side?4.f:-4.f};
    const unsigned join=humanControls(b.side)&&b.mainForce()&&militaryUnit(k)?squadBit(b.reinforce):0;
    bool rendezvous=false;
    if(join&&!b.hasRally){
        // Sample the destination at launch, never override later player orders.
        // A land objective cannot strand fresh ships on a beach or vice versa.
        for(auto& ally:entities)if(ally.ready()&&ally.sameCommand(b)&&(ally.groups&join)&&
                !building(ally.kind)&&plane(ally.kind)==plane(k)){
            const auto& route=ally.orders.empty()?ally.order:ally.orders.back();
            P p=route.type==Act::Move||route.type==Act::Advance?route.dest:ally.p;
            P goal=destination(k,p,10);
            if(goal!=World::invalid){dest=goal;rendezvous=true;break;}
        }
    }
    float facing=ship(k)?b.yaw:angle(dest-b.p);
    P out=World::invalid;
    if(flying(k)){
        out=runway(b);
        // Launching transports and fighters must not clip an occupied runway.
        for(const auto& plane:entities)if(plane.alive&&plane.onPad()&&plane.home==b.id){
            out+=P{b.side?-4.7f:4.7f,0};break;
        }
    }
    const bool staff=k==K::Hauler&&b.kind==K::Refinery&&
        (b.mainForce()?mineFree(mine,b.side):refineryAt(mine)==&b&&!minerAt(mine));
    if(staff&&arena.mines[mine].pad==b.p&&terrain.pass(arena.mines[mine].unloadPoint()))out=arena.mines[mine].unloadPoint();
    if(k==K::Hauler&&!staff)facing+=pi*.5f;
    for(int i=0;i<32&&out==World::invalid;i++){
        P dir=aim(facing+float((i+1)/2)*(i%2?-1.f:1.f)*pi/16);
        P p=b.p+P{dir.x*(b.spec().width*.5f+2.1f),dir.z*(b.spec().depth*.5f+2.1f)};
        out=terrain.nearest(p,2,[&](P q){
            if(k==K::Hauler&&!staff&&blocksHaulRoute(q,1,1))return true;
            for(auto& a:entities)if(a.alive&&plane(k)==plane(a.kind)&&!building(a.kind)&&close(q,a.p,collider(k)+collider(a.kind)))return true;
            return false;
        });
    }
    if(out==World::invalid)out=terrain.nearest(b.p);
    if(out==World::invalid)return false;
    Id id=spawn(b.side,k,out);
    Entity& e=*find(id);e.groups=join;e.commandGroup=b.commandGroup;
    if(!b.mainForce()){e.upgrades=0;e.hp=float(e.maxHealth());e.rounds=e.roundLimit();}
    if(b.capturedDesign){
        e.faction=b.faction;e.hp=float(e.maxHealth());e.capturedDesign=true;
        if(expert.showing()&&b.id==expert.trialPlant&&!b.queue.empty()&&b.queue.front().receipt==expert.trialReceipt){
            expert.trialUnit=id;expert.trialReceipt=0;
            expert.say(std::wstring(L"试产 · ")+e.spec().shortName,clock,out);
        }
    }
    if(flying(k)){
        e.altitude=padHeight(b.faction);cue(Cue::Fly,out,.71f);
        if(fixedWing(k))e.hangar=b.id;
        if(magazine(k))e.home=b.id;
    }
    if(ship(k))e.yaw=e.turret=b.yaw;
    if(k==K::Hauler){
        if(staff){
            Order run{Act::Mine,arena.mines[mine].p,0,mine};run.refinery=b.id;
            assign(e,run);e.yaw=e.turret=angle(arena.mines[mine].p-e.p);
        }else if(b.playerOwned())notify(L"备用矿车就绪，可前往分矿展开信标",1);
    }
    else{
        P offset=b.hasRally||rendezvous?P{}:P{0,float(id%3-1)*1.55f};
        bool advance=militaryUnit(k)&&(rendezvous||(b.hasRally&&b.attackRally));
        P goal=destination(k,dest+offset);
        if(goal!=World::invalid)assign(e,{advance?Act::Advance:Act::Move,goal});
    }
    if(b.playerOwned()){cue(Cue::Ready);notify(std::wstring(e.spec().name)+L"  已就绪",1);}
    return true;
}
void Game::structureStep(Entity& b){
    if(!b.ready()){transformStep(b);return;}
    auto& eco=account(b);
    if(b.silenced())return;
    if(b.repair&&frame%10==0&&(blitz||eco.cash>=9)){
        b.hp=std::min(float(b.maxHealth()),b.hp+16.f);
        if(!blitz){eco.cash-=9;eco.spent+=9;}
        effects.push_back({Fx::Heal,b.p,b.p,clock,.56f,b.side,1,b.spec().height});
        if(b.hp>=b.maxHealth())b.repair=false;
    }
    for(int i=0;i<int(b.queue.size())&&(b.kind==K::Base||i==0);++i){
        Work& job=b.queue[i];
        if(job.receipt>=0&&(restriction(b.side,job.kind)||missing(b.side,job.kind)!=K::None))continue;
        bool just=job.fraction<1;
        if(just){
            job.fraction+=timeStep*buildRate(job.kind,b.side)*(eco.online()?(b.mainForce()&&hasProtocol(b.side,ProtocolId::Grid)?1.2f:1.f):.38f)/roster(b.side,job.kind).seconds;
            if(job.fraction>.99998f)job.fraction=1;
        }
        if(job.fraction>=1){
            if(!building(job.kind)){
                if(exitFactory(b,job.kind)){b.queue.pop_front();refresh();}
                break;
            }else if(just&&!b.side){
                notify(std::wstring(roster(b.side,job.kind).name)+L"  预制完成，点亮起的建筑选址",1,5);
                cue(Cue::Ready);
            }
        }
    }
    if(!eco.online())return;
    if(tower(b.kind)&&b.order.type==Act::Ground){groundStep(b);return;}
    if(tower(b.kind)&&b.shot<=0&&!b.silenced()){
        auto* target=find(acquire(b,b.range()));
        if(target){
            float to=angle(target->p-b.p);
            b.turret=turn(b.turret,to,.31f);
            if(std::cos(to-b.turret)>.96f)fire(b,target,target->p);
        }else b.shot=.16f;
    }
    if((b.kind==K::Depot||b.kind==K::Shipyard||b.kind==K::Airfield)&&frame%10==0){
        auto service=[&](K k){return b.kind==K::Depot?vehicle(k):b.kind==K::Shipyard?ship(k):flying(k);};
        for(auto& v:entities)if(v.alive&&v.side==b.side&&service(v.kind)&&v.ratio()<1&&close(v.p,b.p,b.kind==K::Depot?8.f:10.f)){
            v.hp=std::min(float(v.maxHealth()),v.hp+9);
            effects.push_back({Fx::Heal,v.p,v.p,clock,.48f,v.side,1,v.top()});
        }
    }
}
void Game::tick(){
    if(!started||winner!=-1)return;
    ++frame;clock=frame*timeStep;
    protocolStep();
    std::erase_if(fallen,[&](const Fallen& f){return frame>=f.until;});
    std::erase_if(messages,[&](const Message& m){return m.expiry<clock;});
    std::erase_if(effects,[&](auto& f){return clock-f.begin>=f.life;});
    if(blitz&&frame%40==0)for(int s:{0,1})if(autoReinforce[s])reinforce(s);
    if(difficulty>=0){
        if(!legacy&&!blitz&&frame%20==0)salvageAI();
        if(impossible())expertStep();
        protocolAI();bot();
        if(!expert.showing()){
            armadaAI();
            strategicAI();
        }
    }
    const std::size_t n=entities.size();
    for(std::size_t i=0;i<n;i++){
        auto& e=entities[i];if(!e.alive&&!e.carrier)continue;
        e.previous=e.p;e.moving=false;
        auto decay=[](float& v){v=std::max(0.f,v-timeStep);};
        decay(e.momentum);decay(e.rooted);decay(e.stimulant);decay(e.bump);decay(e.shield);decay(e.skill);decay(e.marked);decay(e.slowed);
        if(e.kind==K::Hauler&&e.ratio()<.8f&&clock-e.lastHit<1&&e.cooldown<=0&&!e.silenced()){
            e.skill=skillSeconds[ix(K::Hauler)];e.cooldown=cooldowns[ix(K::Hauler)];
            effects.push_back({Fx::Pulse,e.p,e.p,clock,.75f,e.side,2.3f});
        }
        if(e.kind!=K::Engineer)decay(e.work);
        if(!superweapon(e.kind))decay(e.cooldown);
        else if(e.cooldown>0&&powered(e)){
            decay(e.cooldown);
            if(e.cooldown<.002f){
                e.cooldown=0;
                notify((e.side?L"敌方":L"己方")+std::wstring(e.spec().name)+L"  充能完成",e.side?2:1,5.f);
                cue(e.side?Cue::Siren:Cue::Ready,e.p);
            }
        }
        decay(e.disarmed);decay(e.exposed);decay(e.interceptTimer);
        if(e.carrier){e.shot=std::max(0.f,e.shot-timeStep);continue;}
        if(e.courier())continue; // Mission flight plan owns movement, normal weapons own damage.
        if(flying(e.kind)){
            if(!e.onPad())e.altitude=std::min(cruiseHeight(e.kind),e.altitude+.175f);
            e.bank*=.82f;e.pitch*=.8f;
        }
        e.shot=std::max(-.049f,e.shot-timeStep);e.rethink-=timeStep;e.reroute-=timeStep;
        if(e.stars()==3&&clock-e.lastHit>4)e.hp=std::min(float(e.maxHealth()),e.hp+e.maxHealth()*.006f*timeStep);
        if(e.anchored)continue;
        if(building(e.kind))structureStep(e);
        else if(!e.ready())transformStep(e);
        else if(e.servicing())flightStep(e);
        else mobileStep(e);
        if(amphibious(e.kind)&&e.moving)e.seaborne=offshore(e.p);
    }
    doctrineStep();fieldStep();garrisonStep();resolveShots();strategicStep();separation();relayStep();
    if(dirty||rosterChanged||frame%10==0)refresh();
    if(frame%3==0)visibility();
    bool contact=false,live[2]={};
    for(auto& e:entities)if(e.alive){
        if(keepsInPlay(e.kind))live[e.side]=true;
        if(e.side&&mist&&!superweapon(e.kind)&&shown(e))contact=true;
        if(!mist&&e.side==0&&!contact)for(auto& v:entities)if(v.alive&&v.side&&close(e.p,v.p,e.spec().sight)&&shown(v)){contact=true;break;}
    }
    if(!arena.north&&(!live[0]||!live[1])){
        winner=live[0]?0:live[1]?1:simultaneousDraw;
        notify(winner==simultaneousDraw?L"双方同时失去最后据点":winner==0?L"敌方建筑与基地车已全部清除":L"我方已无建筑或基地车",winner?2:1);
    }
    tension.tick(timeStep,contact,winner);
}
}
