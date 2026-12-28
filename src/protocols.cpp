#include "protocol_targets.hpp"

namespace forge {
namespace {
using D=ProtocolId;
bool passiveLoss(const Entity& e){
    return !e.reinforcement&&militaryUnit(e.kind);
}
constexpr int maxMerit=protocolThresholds.back();
}

void Game::earnProtocol(int side,int gain,bool loss){
    auto& t=protocols[side];
    if(drill||gain<=0||t.merit>=maxMerit)return;
    const int before=t.level();
    int actual=std::min(gain,maxMerit-t.merit);
    t.merit+=actual;
    if(loss)t.lossMerit+=actual;
    if(side==0&&t.level()>before){
        cue(Cue::Rank,{},.79f);
        notify(L"获得协议点  ·  点击左下角或按 F9 升级",1,4);
    }
}
void Game::protocolLoss(Entity& u){
    if(drill||u.reinforcement||u.side<0||!u.mainForce())return;
    int s=u.side;
    earnProtocol(s,lossValue(u.kind,u.spec().cost),true);
    if(!passiveLoss(u))return;
    auto pay=[&](int seat,D id,int percent){
        if(!hasProtocol(seat,id))return;
        if(blitz){
            for(auto& b:entities)if(b.side==seat&&b.ready()&&!b.silenced()&&productionSite(b.kind)&&!b.queue.empty()){
                auto& job=b.queue.front();
                if(!building(job.kind))job.fraction=std::min(1.f,job.fraction+blitzAdvance(id));
            }
            return;
        }
        int income=u.spec().cost*percent/100;
        sides[seat].cash+=income;sides[seat].earned+=income;
        if(canSee(seat,u.p))effects.push_back({Fx::Income,u.p,u.p,clock,1.25f,seat,1,u.top(),0,Hit::None,income});
    };
    pay(s,D::Recovery,18);
    pay(1-s,D::Bounty,12);
    if(hasProtocol(s,D::Reactor)&&(vehicle(u.kind)||ship(u.kind)))
        protocolFields.push_back({D::Reactor,s,u.p,frame});
}
bool Game::learnProtocol(int side,D id){
    if(side<0||side>1||winner>=0||drill||!validProtocol(id)||factions[side]!=protocolFaction(id))return false;
    auto& t=protocols[side];
    if(t.points()<=0||!t.parent(id)||t.has(id))return false;
    t.learned|=protocolBit(id);
    if(audit)audit->push_back({frame,side,"unlock",0,K::None,World::invalid,0,-1,protocolSpec(id).code});
    for(auto& e:entities)if((e.alive||e.carrier)&&e.under(side)){
        int hp=e.maxHealth(),capacityBefore=e.roundLimit();
        e.upgrades=t.learned;
        // Upgrading a wounded unit cannot repair it, nor rearm an empty
        // aircraft in the air. Only intact full magazines receive extra rounds.
        if(hp!=e.maxHealth())e.hp=std::min(float(e.maxHealth()),e.hp*e.maxHealth()/hp);
        if(e.kind==K::Interceptor&&e.flight==Flight::Ready&&e.rounds==capacityBefore)e.rounds=e.roundLimit();
    }
    if(id==D::Grid)refresh();
    if(!side){
        const auto& d=protocolSpec(id);
        notify(std::wstring(d.name)+(d.active()?L"  ·  左侧指挥栏已就绪":L"  ·  协议已生效"),1);
        cue(Cue::Rank,{},.68f);
    }
    return true;
}
bool Game::inProtocol(int side,D id,P at)const{
    for(const auto& area:protocolFields)if(area.side==side&&area.id==id){
        const auto& d=protocolSpec(id);
        int age=frame-area.begin-d.delay;
        if(age>=0&&age<d.duration&&close(area.p,at,d.radius))return true;
    }
    return false;
}
std::wstring Game::protocolIssue(int s,D id,P p)const{
    if(!hasProtocol(s,id)||drill||winner>=0)return L"尚未解锁此协议";
    const auto& d=protocolSpec(id);
    if(!d.active())return L"该协议自动生效";
    if(!started)return L"请先移动或展开基地车";
    if(protocols[s].remaining(id,frame))return L"协议充能中";
    if(id==D::Drop&&sides[s].pop+sides[s].reserved+4>maxUnits)return L"空降小队需要空余人口";
    if(id==D::Mines&&std::count_if(traps.begin(),traps.end(),[s](auto& m){return m.side==s;})>=mineLimit)
        return L"磁雷已达上限";
    if(p==World::invalid)return {};
    if(!arena.inside(p))return L"目标在战场外";
    if(!d.blind&&!canSee(s,p))return L"需要己方视野";
    if((id==D::Drop||id==D::Mines)&&!grid.onLand(p))return L"请选择一片陆地";
    if(id==D::Frenzy&&std::none_of(entities.begin(),entities.end(),[&](auto& e){
        return e.side==s&&rushingUnit(e)&&close(p,e.p,d.radius);}))return L"圈内没有可突击的友军";
    return {};
}
bool Game::castProtocol(int s,D id,P p){
    if(p==World::invalid||!protocolIssue(s,id,p).empty())return false;
    const auto& d=protocolSpec(id);
    auto& t=protocols[s];
    t.readyAt[protocolSlot(id)]=frame+d.cooldown*20;
    ++t.casts;
    if(audit)audit->push_back({frame,s,"support",0,K::None,p,0,-1,d.code});
    if(id==D::Frenzy){
        for(auto& u:entities)if(u.side==s&&rushingUnit(u)&&close(p,u.p,d.radius)){
            u.stimulant=std::max(u.stimulant,d.duration*timeStep);u.slowed=0;
            effects.push_back({Fx::Overload,u.p,u.p,clock,.65f,s,1.5f});
        }
        effects.push_back({Fx::Overload,p,p,clock,.97f,s,d.radius});
    }else{
        protocolFields.push_back({id,s,p,frame});
        if(id==D::Drop)refresh();
        if(id==D::Survey||id==D::Flare){
            if(id==D::Flare)for(auto& e:entities)if(e.alive&&e.side!=s&&close(p,e.p,d.radius))e.marked=std::max(e.marked,.3f);
            visibility();
        }
        if(id==D::Dome)for(auto& e:entities)if(e.alive&&e.side==s&&close(p,e.p,d.radius)&&!e.silenced())e.shield=std::max(e.shield,.12f);
    }
    if(!s||visible(p)){
        cue(d.delay?Cue::Launch:id==D::Survey||id==D::Flare?Cue::Sonar:Cue::Skill,p,.82f);
        if(!s)notify(std::wstring(d.name)+L"  ·  已下达",1,2.2f);
        else if(d.delay)notify(L"敌方"+std::wstring(d.name)+L"  ·  注意预警区域",2,2.5f);
    }
    return true;
}
void Game::protocolStep(){
    if(drill)return;
    if(frame%20==0)for(int s:{0,1})earnProtocol(s,protocolPerSecond,false);
    bool updateVision=false;
    // Wrecks can cause new timed explosions. Never resolve an event that was
    // appended during the current pass, even when several wrecks overlap.
    const size_t n=protocolFields.size();
    for(size_t i=0;i<n;++i){
        auto a=protocolFields[i];
        D id=a.id;int s=a.side;
        auto& d=protocolSpec(id);
        const int age=frame-a.begin-d.delay;
        if(age<0)continue;
        if(age>=d.duration){
            if(id==D::Survey||id==D::Flare)updateVision=true;
            continue;
        }
        P p=a.p;
        auto inside=[&](const Entity& e){return e.alive&&close(p,e.p,d.radius);};
        switch(id){
            case D::Dome:
                for(auto& u:entities)if(u.side==s&&inside(u)&&!u.silenced())u.shield=std::max(u.shield,.12f);
                break;
            case D::EMP:
                effects.push_back({Fx::Emp,p,p,clock,1.24f,s,d.radius});
                for(auto& u:entities)if(u.side!=s&&inside(u)&&empTarget(u)){
                    u.disarmed=std::max(u.disarmed,5.f);u.shield=0;
                    effects.push_back({Fx::Arc,p,u.p,clock,.34f,s,1,.45f,u.top()*.7f});
                }
                if(visible(p))cue(Cue::Emp,p);
                break;
            case D::Flare:
                for(auto& e:entities)if(e.side!=s&&inside(e))e.marked=std::max(e.marked,.3f);
                break;
            case D::Swarm:
                if(age%10==0)for(auto& u:entities)if(u.side==s&&inside(u)&&mechanical(u)){
                    if(u.ratio()<1||u.disarmed>0){
                        u.hp=std::min(float(u.maxHealth()),u.hp+u.maxHealth()*.0075f);
                        u.disarmed=0;
                        effects.push_back({Fx::Heal,u.p,u.p,clock,.59f,s,1,u.top()});
                    }
                }
                break;
            case D::Mines:{
                int seats=mineLimit-int(std::count_if(traps.begin(),traps.end(),[s](auto& m){return m.side==s;}));
                for(int j=0;j<5&&seats>0;++j){
                    P pos=grid.nearest(p+(j?aim((j-1)*pi/2+.55f)*3.42f:P{}),2);
                    if(pos==World::invalid||std::any_of(traps.begin(),traps.end(),[&](auto& m){return m.side==s&&close(pos,m.p,1.8f);}))continue;
                    traps.push_back({0,s,pos,clock+1.35f});--seats;
                    effects.push_back({Fx::Dust,pos,pos,clock,.43f,s,1});
                }
                break;
            }
            case D::Drop:{
                int j=0;
                for(K k:{K::Rifle,K::Rocket,K::Rifle,K::Sapper}){
                    P preferred=p+aim(.78f+j++*pi*.5f)*2.45f;
                    P pos=grid.nearest(preferred,7,[&](P at){
                        for(auto& e:entities)if(e.alive&&!flying(e.kind)&&!building(e.kind)&&close(e.p,at,collider(e.kind)+.56f))return true;
                        return false;
                    });
                    if(pos==World::invalid||!arena.inside(pos))continue;
                    auto key=spawn(s,k,pos);auto& person=*find(key);
                    person.reinforcement=true;
                    effects.push_back({Fx::Dust,pos,pos,clock,.7f,s,1.32f});
                }
                refresh();updateVision=true;
                if(visible(p))cue(Cue::Motor,p,.74f);
                break;
            }
            case D::Run:
                if(age%impactStrideTicks==0){
                    P at=strikePoint(arena,a,age/impactStrideTicks);
                    if(arena.inside(at))damageArea(0,s,at,Hit::Bomb,280,d.radius);
                }
                break;
            case D::Reactor:damageArea(0,s,p,Hit::HE,175,d.radius);break;
            default:break;
        }
    }
    std::erase_if(protocolFields,[&](auto& f){
        auto& d=protocolSpec(f.id);
        return frame>=f.begin+d.delay+d.duration;
    });
    if(updateVision)visibility();
}

void Game::protocolAI(){
    if(drill||difficulty<0||frame%20!=0||!first(1,K::Base))return;
    // The introductory opponent does not impose an opening combat buff.
    if(difficulty==0){
        if(clock>=120&&protocols[1].points()>0)learnProtocol(1,protocolAt(factions[1],3));
        return;
    }
    auto& t=protocols[1];
    const bool wing=factions[1]==Faction::Gale;
    if(t.points()>0){
        // Prefer the actual air arm if one is already operational.
        bool flyers=built(1,K::Airfield)&&count(1,K::Bomber)+count(1,K::Interceptor)>0;
        const std::array<int,9> plan=flyers?std::array{3,4,0,1,5,2,6,7,8}:
            wing?std::array{0,1,6,2,7,3,4,5,8}:std::array{0,1,6,7,2,3,4,8,5};
        for(int n:plan)if(learnProtocol(1,protocolAt(factions[1],n)))break;
    }
    if(expert.restrain()||frame%((4-difficulty)*20)!=0)return;
    auto available=[&](D p){return t.has(p)&&t.remaining(p,frame)==0;};
    auto scout=wing?D::Flare:D::Survey;
    if(available(scout)&&clock>27.f)castProtocol(1,scout,brain.core);
    Entity *aid=nullptr,*battle=nullptr,*target=nullptr;
    int harm=0;float value=0;
    for(auto& u:entities)if(u.alive){
        if(!u.side){
            if(!hasIntel(1,u)||!canSee(1,u.p)||u.kind==K::Wall)continue;
            float score=std::min(u.hp,1350.f)+(tower(u.kind)?560.f:0);
            if(score>value){target=&u;value=score;}
        }else{
            int wound=u.maxHealth()-int(u.hp);
            if(mechanical(u)&&wound>harm){aid=&u;harm=wound;}
            if(clock-u.lastHit<2.5f&&(!wing||rushingUnit(u))&&(!battle||u.spec().cost>battle->spec().cost))battle=&u;
        }
    }
    if(available(D::Swarm)&&aid&&harm>280)castProtocol(1,D::Swarm,aid->p);
    if(available(D::Dome)&&battle)castProtocol(1,D::Dome,battle->p);
    if(available(D::Frenzy)&&battle&&battle->stimulant<=0)castProtocol(1,D::Frenzy,battle->p);
    if(!target)return;
    P p=target->p;
    if(available(D::EMP)&&empTarget(*target))
        castProtocol(1,D::EMP,p);
    if(available(D::Run)){
        bool clear=true;
        for(int i=0;i<corridorCount&&clear;i++){
            P centre=p+corridorOffset(arena.bases[1],p,i,1);
            for(auto& u:entities)if(u.side&&u.alive&&!flying(u.kind)&&u.gap(centre)<protocolSpec(D::Run).radius){clear=false;break;}
        }
        if(clear)castProtocol(1,D::Run,p);
    }
    if(available(D::Mines)&&vehicle(target->kind))castProtocol(1,D::Mines,p);
    if(available(D::Drop)&&!flying(target->kind)){
        // Chosen from revealed terrain. Actual landing checks happen after warning.
        for(int i=0;i<8;++i)if(castProtocol(1,D::Drop,p+aim(i*pi*.25f)*5.5f))break;
    }
}
}
