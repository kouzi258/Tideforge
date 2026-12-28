#include "game.hpp"

namespace forge {
// A probe must physically enter sight range. Only the public starting point
// and the last sighting of a command vehicle are known before contact.
void Game::recon(){
    auto& ai=expert;
    if(!joint)if(auto* scout=find(ai.scout);scout&&(scout->kind==K::Scout||(fieldScreen&&scout->kind==K::Rifle))){
        // Break contact as soon as the patrol has found a gun line. Keep
        // the car alive to help the infantry blunt the opening rush.
        bool contact=std::any_of(entities.begin(),entities.end(),[&](auto& t){
            return t.ready()&&!t.side&&t.spec().hit!=Hit::None&&hasIntel(1,t)&&
                close(scout->p,t.p,std::max(13.f,t.range()+4.f));
        });
        if(contact||clock-scout->lastHit<1.5f){
            if(scout->kind==K::Scout&&scout->cooldown<=0&&!scout->wing())use(scout->id,brain.core);
            P home=first(1,K::Base)?first(1,K::Base)->p:arena.bases[1];
            give(Group{scout->id},{Act::Move,home+P{-13,5}});
            ai.scout=0;ai.nextScout=clock+(nativePlan?(impossible()?14.f:23.f):49.f);
            return;
        }
    }
    if(clock<ai.nextScout)return;
    ai.nextScout=clock+3;
    if(auto* scout=find(ai.scout);scout&&scout->ratio()>.32f){
        if(close(scout->p,brain.core,24)&&scout->cooldown<=0&&(!fieldScreen||scout->kind!=K::Rifle))use(scout->id);
        if(scout->order.type!=Act::Idle)return;
    }
    ai.scout=0;
    if(auto* awacs=first(1,K::Sentinel);awacs&&awacs->ready()&&!awacs->silenced()&&awacs->cooldown<=0){
        use(awacs->id,brain.core);ai.nextScout=clock+15;return;
    }
    if(clock-ai.baseSeen<12)return;
    for(auto k:{K::Scout,K::Interceptor,K::Lift}){
        if(k==K::Interceptor&&brain.airUntil>clock)continue;
        if(!joint&&k==K::Scout&&brain.groundAlert>clock)continue;
        auto* unit=first(1,k);
        if(!unit||!unit->ready()||unit->ratio()<=.32f||unit->occupied||reservedSeats(*unit)||
           (!joint&&(unit->target||unit->assault||unit->order.type==Act::Crush)))continue;
        if(k==K::Lift&&std::any_of(entities.begin(),entities.end(),[&](const Entity& e){
            return e.alive&&e.side&&e.order.type==Act::Board&&e.order.target==unit->id;
        }))continue;
        // Vary the approach even while the main force is still at home.
        const bool survey=nativePlan&&!joint&&arena.large&&k==K::Scout;
        const int pass=survey?int(clock/36.f):0;
        float flank=(brain.attacks+nativePlan+pass)%2?-1.f:1.f;
        if(survey&&pass>0){
            auto surveyMine=std::min_element(arena.mines.begin(),arena.mines.end(),[&](const Ore& a,const Ore& b){
                return dist(a.pad,brain.core)<dist(b.pad,brain.core);
            });
            if(surveyMine!=arena.mines.end()&&close(surveyMine->pad,brain.core,45)){
                P side=grid.nearest(surveyMine->pad+P{51,flank*33.f},12);
                auto target=grid.nearest(surveyMine->pad+P{7,flank*6.f},10);
                if(side!=World::invalid&&target!=World::invalid&&give(Group{unit->id},{Act::Move,side})){
                    ai.scout=unit->id;
                    give(Group{unit->id},{Act::Move,target},true);
                    give(Group{unit->id},{Act::Move,arena.home(1,{23,-9})},true);
                    return;
                }
            }
        }
        P point=brain.core+P{7,flank*(nativePlan==Aviation?15.f:7.f)};
        if(give(Group{unit->id},{Act::Move,point})){
            ai.scout=unit->id;
            give(Group{unit->id},{Act::Move,brain.core+P{14,-flank*6}},true);
            give(Group{unit->id},{Act::Move,arena.home(1,{23,-9})},true);
            return;
        }
    }
    if(count(1,K::Scout,true))return;
    if(sides[1].cash>=brain.savings+rule(K::Scout).cost&&train(1,K::Scout))return;
    // A lost scout does not imply a clear road. Before a factory is
    // affordable, use one idle rifleman to check the nearest approach.
    if(!fieldScreen||joint||clock<25||frame<nextFootScout||brain.groundAlert>clock||
       count(1,K::Rifle)<3||!count(1,K::Refinery)||clock-ai.baseSeen<32)return;
    const auto* base=first(1,K::Base);
    if(!base)return;
    const auto toward=unit(brain.core-base->p);
    const P side={-toward.z,toward.x};
    const float sign=(int(clock/54)+nativePlan)%2?1.f:-1.f;
    auto point=grid.nearest(brain.core-toward*13.f+side*(sign*8.f),9);
    if(point==World::invalid||grid.separateIslands(base->p,point))return;
    const Entity* runner=nullptr;
    for(const auto& e:entities){
        if(e.side!=1||e.kind!=K::Rifle||!e.ready()||e.target||e.assault||e.silenced()||
           e.occupied||!e.orders.empty()||e.order.type!=Act::Idle||e.ratio()<.73f||
           !close(e.p,base->p,36)||grid.separateIslands(e.p,point))continue;
        if(!runner||dist(e.p,point)<dist(runner->p,point))runner=&e;
    }
    if(!runner)return;
    auto id=runner->id;
    if(give(Group{id},{Act::Move,point})){
        ai.scout=id;
        nextFootScout=frame+(impossible()?1160:1540);
        auto fallback=grid.nearest(base->p+toward*9.f,8);
        if(fallback!=World::invalid)give(Group{id},{Act::Move,fallback},true);
    }
}

void Game::expertStep(){
    if(clock<expert.next)return;
    expert.next=clock+.5f;
    assessBattle();
    respondToStrike();
    if(expert.showing())exhibition();
    else {recon();coordinate();}
}

// React to the public orbital warning, after a human-scale delay. Copy the
// warning before launching anything: launch() may reallocate missions.
void Game::respondToStrike(){
    auto alert=std::find_if(missions.begin(),missions.end(),[&](const Beacon& b){
        return b.side==0&&b.kind==K::Orbital&&b.start>expert.lastWarning&&clock-b.start>=.75f;
    });
    if(alert==missions.end())return;
    const auto strike=*alert;
    expert.lastWarning=strike.start;
    float remaining=strike.start+strike.duration-clock;
    const float radius=blastRadius(K::Orbital);
    int exposure=0;
    for(const auto& v:entities)if(v.side&&v.alive&&!flying(v.kind)&&v.kind!=K::Sub&&v.gap(strike.p)<=radius)
        exposure+=command(v.kind)?5000:v.spec().cost;
    if(!exposure)return;
    if(expert.showing()&&exposure>=1800)endExhibition(true);
    if(exposure>=1100&&remaining>warnTime(K::Pulse)+.12f){
        auto* battery=first(1,K::Pulse);
        auto* source=find(strike.source);
        if(battery&&source&&powered(*battery)&&battery->cooldown<=0&&hasIntel(1,*source)){
            bool jammedFirst=std::any_of(missions.begin(),missions.end(),[&](const Beacon& b){
                return b.side==0&&b.kind==K::Pulse&&battery->gap(b.p)<=blastRadius(K::Pulse)&&
                       b.start+b.duration<=clock+warnTime(K::Pulse);
            });
            if(!jammedFirst&&use(battery->id,source->p))++brain.strategicFired;
        }
        brain.attackAfter=std::min(brain.attackAfter,clock+7.f);
    }
    if(expert.showing())return;
    // Interception can fail after the launch. Vacate the footprint with
    // ordinary movement. Never move a structure, teleport or grant immunity.
    std::vector<P> exits;
    for(auto& e:entities)if(e.side&&e.ready()&&!building(e.kind)&&!flying(e.kind)&&e.kind!=K::Sub&&
            e.gap(strike.p)<=radius&&e.order.type!=Act::Board&&e.order.type!=Act::Unload){
        float heading=angle(e.p-strike.p);
        P refuge=World::invalid;float best=1e6f;
        for(int j=0;j<24;j++){
            P ray=aim(heading+j*pi/12);
            P p=snapped(strike.p+ray*(radius+collider(e.kind)+3.f));
            if(!map(e.kind).pass(p))continue;
            float cost=dist(e.p,p)+(map(e.kind).line(e.p,p)?0.f:18.f);
            for(P taken:exits)if(close(taken,p,3.f))cost+=6.f;
            if(cost<best){best=cost;refuge=p;}
        }
        if(refuge==World::invalid)continue;
        Order previous=e.order;
        if(!give(Group{e.id},{Act::Move,refuge}))continue;
        exits.push_back(refuge);e.assault=false;
        if(previous.type==Act::Mine)e.orders.push_back(previous);
    }
}

namespace {
float battleValue(const Entity& u){
    if(!u.ready())return 0;
    if(u.kind==K::Turret||u.kind==K::Sam)return 520.f*u.ratio();
    if(!militaryUnit(u.kind)||transport(u.kind))return 0;
    float value=std::max(140.f,float(u.spec().cost))*(.26f+.74f*u.ratio());
    if(u.spec().hit==Hit::None)value*=.45f;
    return value*(ship(u.kind)?.46f:u.servicing()?.65f:1.f);
}
}
// The match referee can veto a celebration. No hidden coordinates, orders,
// target IDs or army counts are returned to scouting or purchasing routines.
bool Game::dominanceAllowed(bool existing)const{
    if(technology(1)<3||!sides[1].online()||clock<150||sides[1].kills<8||
       sides[1].kills-sides[1].losses<(existing?3:6))return false;
    float army[2]{},reserve[2]{};
    int income[2]{},weaponCount=0;
    for(auto& e:entities)if(e.alive||e.carrier){
        int s=e.side;
        if(!s&&superweapon(e.kind)&&powered(e)&&e.cooldown<35)return false;
        if(s&&(command(e.kind)||e.kind==K::Refinery)&&
           (e.ratio()<(existing?.65f:.82f)||clock-e.lastHit<12))return false;
        if(e.kind==K::Refinery&&e.ready()&&minerAt(e.rallyMine))++income[s];
        if(militaryUnit(e.kind)&&!transport(e.kind)&&e.spec().hit!=Hit::None){
            army[s]+=e.spec().cost*(.35f+.65f*e.ratio());
            if(s)++weaponCount;
        }else if(tower(e.kind)&&powered(e))army[s]+=e.spec().cost*.7f*e.ratio();
        if(!s)for(auto& job:e.queue)if(!building(job.kind)||tower(job.kind))reserve[s]+=rule(job.kind).cost;
    }
    if(weaponCount<10||income[1]<income[0]||!income[1])return false;
    float defending=army[0]+reserve[0]+std::min(float(sides[0].cash),5000.f)*.55f;
    return army[1]>=(existing?2.f:2.8f)*defending+(existing?1600.f:3000.f);
}

void Game::assessBattle(){
    auto& ai=expert;auto* base=first(1,K::Base);
    ai.strength=ai.opposition=0;
    ai.enemyInfantry=ai.enemyAircraft=ai.enemyArmor=ai.enemyNavy=0;
    ai.enemyTech=1;int raiders=0;
    // Observations are refreshed only with actual contact. A relocated army
    // gradually fades from the estimate instead of vanishing at a fog boundary.
    for(const auto& e:entities)if(e.alive){
        if(e.side){ai.strength+=battleValue(e);continue;}
        if(!hasIntel(1,e))continue;
        if(command(e.kind)){brain.core=e.p;ai.baseSeen=clock;}
        if(base&&militaryUnit(e.kind)&&e.spec().hit!=Hit::None&&close(e.p,base->p,25))++raiders;
        auto it=std::find_if(ai.observed.begin(),ai.observed.end(),[&](auto& s){return s.id==e.id;});
        Observation fresh{e.id,e.kind,e.p,battleValue(e),clock,tower(e.kind)&&e.kind!=K::Sam&&powered(e)};
        if(it==ai.observed.end())ai.observed.push_back(fresh);else *it=fresh;
    }
    std::erase_if(ai.observed,[&](const Observation& s){
        float age=clock-s.seen;
        if(age>0&&building(s.kind)&&(!mist||opponentFog[World::id(s.p)]==2))return true;
        return age>(building(s.kind)?(arena.large?180.f:105.f):38.f)||(!mist&&age>0);
    });
    for(auto& s:ai.observed){
        float age=clock-s.seen;
        ai.opposition+=s.value*(building(s.kind)?1.f:bound(1.5f-age/26.f,.20f,1.f));
        if(s.kind==K::Academy)ai.enemyTech=std::max(ai.enemyTech,2);
        if(s.kind==K::Lab||tier(s.kind)>=3)ai.enemyTech=3;
        if(!militaryUnit(s.kind))continue;
        if(infantry(s.kind))ai.enemyInfantry++;
        else if(flying(s.kind))ai.enemyAircraft++;
        else if(ship(s.kind))ai.enemyNavy++;
        else ai.enemyArmor++;
    }
    bool danger=!base||clock-base->lastHit<12||base->ratio()<.82f||raiders>0||brain.airUntil>clock;
    if(ai.showing()){
        bool contested=danger||!dominanceAllowed(true)||ai.paradeLosses>=5||(!sides[1].online()&&base->ratio()<.82f)||ai.strength<2050||
            ai.opposition>ai.strength*.77f;
        if(contested||clock-ai.showStart>=(arena.large?245.f:155.f))endExhibition(contested);
        return;
    }
    if(ai.mode==Intent::Finish)return;
    const bool winning=clock-ai.baseSeen<12&&!danger&&ai.strength>2.45f*ai.opposition+2500&&
        ai.strength>=8000&&dominanceAllowed(false);
    if(!winning){ai.advantage=-1;return;}
    if(ai.advantage<0)ai.advantage=clock;
    if(clock-ai.advantage<22.f)return;
    // Keep normal economy, scouting, decisions and combat. At the precise
    // would-be show transition, retain the army orders and press to finish.
    if(noExhibition){endExhibition(true);return;}
    ai.mode=Intent::Respite;ai.showStart=clock;ai.nextTaunt=clock+17;
    ai.nextStunt=clock+30;ai.scout=0;
    ai.say(L"EZ",clock);
    for(auto& e:entities)if(e.side&&e.alive){
        e.target=0;
        if(!militaryUnit(e.kind)||e.order.type==Act::Unload||e.order.type==Act::Board)continue;
        e.orders.clear();stop(e);e.assault=false;
        if((e.kind!=K::Engineer)&&!ship(e.kind)&&close(e.p,brain.core,36)){
            auto p=destination(e.kind,brain.core+P{39.f+e.id%7,(e.id%9-4)*2.f},24);
            if(p!=World::invalid)assign(e,{Act::Move,p});
        }
    }
}
void Game::endExhibition(bool threat){
    auto& ai=expert;ai.mode=Intent::Finish;ai.advantage=-1;
    for(auto& e:entities)if(e.alive&&e.side&&e.parading){
        e.parading=false;e.assault=false;stop(e);
    }
    if(!threat)ai.say(L"GG",clock);
    brain.wave=brain.sortie=brain.seaWave=brain.nextStrategic=brain.attackAfter=clock;
    brain.next=brain.combinedThink=ai.nextScout=clock;
}
void Game::exhibition(){
    auto& ai=expert;
    auto* base=first(1,K::Base);
    if(!base)return;
    float elapsed=clock-ai.showStart;
    ai.mode=elapsed<17?Intent::Respite:Intent::Capture;
    copyPending(*base);
    engineerRaid();
    parade();
    if(ai.gathered>=0||elapsed>=48)ai.mode=Intent::Parade;
    stageWeapons();
    if(std::any_of(missions.begin(),missions.end(),[](auto& b){return b.exhibition;}))ai.mode=Intent::Fireworks;
    if(clock>=ai.nextTaunt&&ai.speeches<2){
        ai.say(ai.speeches?L"LOL":L"菜",clock);
        ++ai.speeches;ai.nextTaunt=clock+31;
    }
}

void Game::coordinate(){
    std::vector<float> committed(entities.size()+1);
    for(auto& gun:entities)if(gun.side&&gun.ready()&&!gun.silenced()&&!gun.servicing()&&
            !gun.committing()&&gun.order.type!=Act::BuildFort&&(!nativePlan||gun.order.type!=Act::Garrison)&&gun.spec().hit!=Hit::None&&gun.id!=expert.scout&&gun.order.type!=Act::Salvo&&
            gun.order.type!=Act::Board&&gun.order.type!=Act::Crush&&gun.order.type!=Act::Move){
        // A damaged frontliner can actually reach a friendly repair radius.
        // Retreat orders use regular movement and can be intercepted.
        if(!building(gun.kind)&&!flying(gun.kind)&&gun.ratio()<.32f){
            const Entity* aid=nullptr;
            for(auto& v:entities)if(v.side&&v.ready()&&v.id!=gun.id&&
                (assists(v.kind,gun.kind)||(v.kind==K::Depot&&vehicle(gun.kind))||
                 (v.kind==K::Shipyard&&ship(gun.kind)))&&close(v.p,gun.p,46)&&
                (!aid||dist(v.p,gun.p)<dist(aid->p,gun.p)))aid=&v;
            if(aid&&aid->gap(gun.p)>4.2f){
                P end=destination(gun.kind,aid->p+unit(gun.p-aid->p)*3.1f,9);
                if(end!=World::invalid){
                    give(Group{gun.id},{Act::Move,end});gun.assault=false;
                    ++expert.retreats;continue;
                }
            }
        }
        if(gun.order.type==Act::Attack)continue;
        float top=-1e6f;Id choice=0;
        for(auto& foe:entities)if(foe.alive&&!foe.side&&close(foe.p,gun.p,gun.range()+6)&&eligible(gun,foe)){
            float gap=foe.gap(gun.p);
            if(gap>gun.range()+.05f||gap<lowRange(gun.kind))continue;
            if(gun.kind==K::Sub&&!torpedoLine(gun.p,foe.p))continue;
            float remaining=foe.hp-committed[foe.id];
            float harm=float(gun.directHit(foe));
            float score=std::min(1.f,harm/std::max(1.f,remaining))*12.f - gap*.48f;
            if(remaining<=0)score-=100;
            else if(harm>=remaining)score+=17;
            if(foe.kind==K::Hero||foe.kind==K::Gun||foe.kind==K::Barrage)score+=6.f;
            if(foe.kind==K::Engineer&&foe.order.type==Act::Engineer)score+=18;
            if(superweapon(foe.kind))score+=pending(foe.id)?20.f:6.f;
            if(foe.kind==K::Medic||foe.kind==K::Mechanic)score+=3.2f;
            if(foe.kind==K::Sam&&flying(gun.kind))score+=9;
            if(foe.spec().hit!=Hit::None&&targets(foe.kind,gun.kind,foe.faction))
                score+=std::min(9.f,float(foe.directHit(gun))/std::max(12.f,gun.hp)*11.f);
            if(command(foe.kind))score+=expert.mode==Intent::Finish?23.f:2.f;
            if(foe.id==gun.target)score+=1.2f;
            if(score>top){top=score;choice=foe.id;}
        }
        if(!choice)continue;
        if(gun.target!=choice){
            gun.target=choice;gun.path.clear();gun.reroute=0;++expert.focusOrders;
        }
        gun.rethink=.57f;
        committed[choice]+=gun.directHit(*find(choice));
    }
}
}
