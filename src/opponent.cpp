#include "game.hpp"
#include "baselines.hpp"
namespace forge {
namespace {
bool airspaceClear(const Game& game){
    if(!game.impossible()||game.joint)return false;
    const auto& sightings=game.expert.observed;
    return std::none_of(sightings.begin(),sightings.end(),[](const auto& e){
        return e.kind==K::Sam||e.kind==K::Skyguard||e.kind==K::Flak||e.kind==K::Interceptor;
    });
}
}
// The local defence pass spends no money and has no access to unseen contacts.
// Only nearby units can intercept. Do not recall the attackers on the other front.
void Game::reactAI(){
    if(expert.showing())return;
    if(nativePlan)harvesterGuardAI();
    std::vector<const Entity*> threats;
    for(const auto& t:entities){
        if(!t.alive||t.side||building(t.kind)||t.kind==K::Hauler||!hasIntel(1,t))continue;
        if(!militaryUnit(t.kind)&&t.kind!=K::Engineer&&t.kind!=K::MCV)continue;
        if(!nativePlan&&difficulty==1&&t.kind!=K::Engineer&&t.kind!=K::Scout&&t.kind!=K::Gunship)continue;
        for(const auto& b:entities)if(b.side==1&&b.alive&&
            (b.kind==K::Hauler||b.kind==K::Refinery||b.kind==K::Base||
            (t.kind==K::Engineer&&building(b.kind)&&b.kind!=K::Wall))&&close(t.p,b.p,12.f)){
            threats.push_back(&t);break;
        }
    }
    for(auto& u:entities){
        if(!u.ready()||u.side!=1||u.carrier||!militaryUnit(u.kind)||plane(u.kind)!=Layer::Ground||
           u.committing()||u.servicing()||u.silenced()||u.order.type==Act::Board||u.order.type==Act::BuildFort||
           u.order.type==Act::Garrison||u.order.type==Act::Engineer||u.order.type==Act::Crush)continue;
        if(dodgeAI(u)||threats.empty()||u.id==expert.scout||!u.orders.empty()||
           (u.order.type!=Act::Idle&&u.order.type!=Act::Hold&&u.order.type!=Act::Advance&&u.order.type!=Act::Attack))continue;
        const Entity* choice=nullptr;
        float best=1.e6f;
        for(auto* t:threats){
            if(!close(u.p,t->p,std::min(u.range()+4.f,20.f))||!eligible(u,*t))continue;
            const float score=dist(u.p,t->p)+t->ratio()*2-(t->kind==K::Engineer?15.f:0.f);
            if(score<best){best=score;choice=t;}
        }
        if(!choice||u.order.target==choice->id||u.target==choice->id)continue;
        if(auto* current=find(u.order.target);u.order.type==Act::Attack&&current&&eligible(u,*current)&&
           close(current->p,u.p,u.range())&&choice->kind!=K::Engineer)continue;
        if(u.order.type==Act::Advance)u.orders.push_front(u.order);
        assign(u,{Act::Attack,choice->p,choice->id});
    }
}
void Game::bot(){
    Brain& ai=brain;
    const bool old=legacy||classicPace;
    if(nativePlan&&frame==1){
        const float offset=nativePlan==Pressure?-12.f:nativePlan==Develop?13.f:nativePlan==Aviation?5.f:0.f;
        ai.wave=std::max(5.f,ai.wave+offset*(blitz?.27f:1.f));
        expert.nextScout=impossible()?2.f:12.f;
    }
    if(!old&&difficulty>0&&(frame-1)%responseTicks(difficulty)==0)reactAI();
    if(clock<ai.next)return;
    ai.next=old||difficulty<=1?clock+classicSeconds(difficulty):
        (frame+int(baseline(difficulty).decisionSeconds/timeStep+.5f))*timeStep;
    trackSitesAI();
    if(nativePlan&&difficulty==2&&!joint&&clock>=expert.nextScout)recon();
    if(counterChargeAI()){mobilizeAI(0);return;}
    auto* base=first(1,K::Base);
    if(!base){
        lastStandAI();
        return;
    }
    if(!base->ready()||expert.showing())return;
    tacticsAI();
    auto& eco=sides[1];
    // The spawn point is public. Technology and relocated command vehicles
    // become known only after a friendly unit or a captured relay sees them.
    int raiders=0,armour=0,defenders=0;
    for(auto& v:entities)if(v.alive&&plane(v.kind)==Layer::Ground&&!building(v.kind)&&close(v.p,base->p,28.f)){
        if(v.side){if(v.spec().hit!=Hit::None&&v.kind!=K::Skyguard)++defenders;}
        else if(hasIntel(1,v)&&militaryUnit(v.kind)){++raiders;if(vehicle(v.kind))++armour;}
    }
    bool threatened=difficulty>0&&raiders>0&&defenders<raiders+(difficulty>=2?6:2);
    if(raiders>=3)ai.groundAlert=clock+36.f;
    bool groundRaid=difficulty>=2&&clock<ai.groundAlert&&!joint;
    int aircraft=0;
    for(const auto& e:entities)if(!e.side&&e.alive&&hasIntel(1,e)){
        ai.airThreat|=flying(e.kind)||e.kind==K::Airfield;
        if(flying(e.kind)&&!transport(e.kind))++aircraft;
        ai.navalThreat|=afloat(e.kind);
    }
    if(clock>=ai.airUntil)ai.airLoad=0;
    if(aircraft){ai.airLoad=std::max(ai.airLoad,aircraft);ai.airUntil=clock+40.f;}
    const int reserveYard=blitz?0:reserveYardAI(*base,threatened||groundRaid||clock<ai.airUntil);
    const int hold=std::max(reserveYard,economyAI(*base,threatened,groundRaid));
    ai.savings=hold;
    constexpr K mix[]={K::Rifle,K::Rocket,K::Scout,K::Rifle,K::Tank,K::Rocket,K::Rifle,K::Tank,K::Scout,K::Gun,K::Rocket,K::Tank,K::Rifle};
    constexpr K fieldMix[]={K::Rocket,K::Rifle,K::Medic,K::Skyguard,K::Mortar,K::Tank,K::Warden,
                            K::Sapper,K::Marksman,K::Rifle,K::Engineer,K::Scout,K::Rocket};
    auto canBuy=[&](K k){
        auto* f=producer(1,k);return f&&f->queue.size()<2&&eco.cash>=rule(k).cost+hold;
    };
    // An early orbital warning brings production forward. Purchases still
    // respect the same reserve for essential structures and the queue limit.
    bool mobilize=expert.lastWarning>=0||clock>(field&&difficulty==0?47.f:22.f);
    if(!blitz&&eco.pop+eco.reserved<baseline(difficulty).productionTarget&&mobilize){
        K next=mix[ai.purchased%std::size(mix)];
        int tech=technology(1);
        if(tech==1&&next==K::Gun)next=K::Tank;
        if(difficulty>=2&&tech>1&&ai.purchased%7==1)next=K::Gun;
        if(tech>1&&ai.purchased%9==4)next=K::Marksman;
        if(tech>1&&ai.purchased%13==1&&!count(1,K::Mechanic,true))next=K::Mechanic;
        if(tech==3&&ai.purchased%11==2)next=K::Siege;
        if(tech==3&&ai.purchased%10==3)next=K::Barrage;
        int enemyArmor=0,enemyInf=0;
        for(auto& a:entities)if(!a.side&&a.alive&&clock-a.lastFire<8&&hasIntel(1,a)){
            if(infantry(a.kind))enemyInf++;else if(vehicle(a.kind))enemyArmor++;
        }
        if(difficulty>=2&&ai.purchased%3==1){
            if(enemyArmor>=3)next=K::Rocket;
            else if(enemyInf>5)next=K::Scout;
        }
        if(ai.purchased>=6&&ai.purchased%10==6&&!count(1,K::Medic,true))next=K::Medic;
        if(tech>=2&&ai.purchased%12==8)next=enemyArmor>=3?K::Sapper:K::Mortar;
        if(tech>=2&&ai.purchased%16==7)next=K::Sapper;
        if(tech==3&&ai.purchased%14==5)next=K::Warden;
        if(ai.purchased>=10&&ai.purchased%18==10&&!count(1,K::Engineer,true))next=K::Engineer;
        if(ai.airThreat&&count(1,K::Flak,true)<2&&ai.purchased%3==0)
            next=count(1,K::Skyguard,true)<2&&count(1,K::Barracks)?K::Skyguard:K::Flak;
        if(field){
            // Opening platoons establish an infantry line. Once repeated
            // assaults make contact, support the line with paid counters
            // instead of cycling the same short-range wave indefinitely.
            next=fieldMix[ai.purchased%std::size(fieldMix)];
            if(difficulty>=2&&ai.attacks>=2&&enemyArmor<=enemyInf&&enemyInf>=3){
                constexpr K coverFire[]={K::Scout,K::Marksman,K::Mortar,K::Rifle,K::Gun,K::Medic,K::Tank,K::Marksman};
                next=coverFire[ai.purchased%std::size(coverFire)];
            }
            if(missing(1,next)!=K::None)next=K::Rocket;
        }
        if(impossible()&&!threatened){
            int phase=ai.purchased%4;
            if(phase==0&&expert.enemyAircraft>=2&&count(1,K::Flak,true)+count(1,K::Skyguard,true)<expert.enemyAircraft+1)
                next=producer(1,K::Flak)?K::Flak:K::Skyguard;
            else if(phase!=0&&expert.enemyArmor>expert.enemyInfantry/2+1)
                next=phase==3&&tech==3?K::Warden:K::Rocket;
            else if(phase==2&&expert.enemyInfantry>=5)next=tech>1?K::Marksman:K::Scout;
            else if(phase==3&&tech==3&&count(1,K::Tank,true)>1)next=K::Barrage;
            if(!producer(1,next)||missing(1,next)!=K::None)next=K::Rocket;
        }
        if(!threatened)next=counterUnitAI(next);
        // During an actual ground attack, a queued cruiser is a poor
        // substitute for a gun line at the door. Buy affordable counters.
        if(threatened){
            if(armour&&(!count(1,K::Rocket,true)||ai.purchased%2==0))next=K::Rocket;
            else if(tech>=2&&!count(1,K::Mortar,true)&&defenders>=2)next=K::Mortar;
            else if(raiders>armour&&ai.purchased%3==1)next=K::Scout;
            else if(difficulty>=2&&tech>=2&&raiders>=3&&!armour&&defenders>=2&&ai.purchased%3==2)
                next=count(1,K::Marksman,true)<2?K::Marksman:K::Gun;
            else next=armour?K::Rocket:K::Rifle;
        }
        // Keep room for the first hulls and aircraft after a new yard opens.
        int reserve=0;
        if((built(1,K::Shipyard)&&technology(1)>=2)&&
            (ai.vessels<2||(!joint&&!count(1,K::Cruiser,true))))reserve=rule(K::Cruiser).cost+70;
        if(count(1,K::Airfield)&&ai.planes<2)reserve=std::max(reserve,rule(K::Gunship).cost+60);
        if(threatened||(field&&clock<(difficulty==0?144.f:75.f)))reserve=0;
        bool cover=groundRaid&&built(1,K::Airfield)&&!count(1,K::Gunship,true)&&!ai.airThreat;
        if(groundRaid&&airspaceClear(*this)&&built(1,K::Airfield)&&!ai.airThreat&&eco.online()){
            // The regular sortie planner pauses while the HQ is under
            // attack. The reserve must still buy actual close air support.
            cover=count(1,K::Gunship,true)<2&&(!threatened||defenders>=3||eco.cash>=rule(K::Gunship).cost);
            if(cover&&eco.cash>=rule(K::Gunship).cost&&train(1,K::Gunship))++ai.planes;
        }
        if(cover)reserve=rule(K::Gunship).cost;
        if(threatened){
            if(!cover)ai.savings=std::max(ai.savings,950);
            if(!canBuy(next)&&canBuy(armour?K::Rocket:K::Rifle))next=armour?K::Rocket:K::Rifle;
        }
        if(tech==3&&difficulty>=2&&!threatened&&count(1,K::Orbital,true)&&
           !count(1,K::Sentinel,true)&&!scanned(1,ai.core)&&producer(1,K::Sentinel)&&eco.online()){
            // Pay for a reconnaissance pass so an isolated public silo
            // doesn't spend the battle charged with no visible target.
            ai.savings=std::max(ai.savings,rule(K::Sentinel).cost);
            next=K::Sentinel;reserve=0;
        }else if(tech==3&&difficulty>0&&!count(1,K::Hero,true)&&clock>(heroes?45.f:field?125.f:95.f)){
            // A steady stream of cheap units would otherwise spend every ore
            // delivery before one hero was affordable. Keep construction,
            // replacing harvesters and emergency defence ahead of this saving.
            if(!threatened&&!cover&&eco.online()&&producer(1,K::Hero)&&count(1,K::Hauler)>0){
                ai.savings=std::max(ai.savings,rule(K::Hero).cost);
                next=K::Hero;reserve=0;
            }else if(canBuy(K::Hero)&&eco.cash>=reserve+rule(K::Hero).cost)next=K::Hero;
        }
        if(canBuy(next)&&eco.cash>=(nativePlan&&flying(next)?0:reserve)+rule(next).cost&&train(1,next)){
            if(nativePlan&&flying(next))++ai.planes;
            else ++ai.purchased;
        }
        else if(!producer(1,next)&&clock>70&&canBuy(K::Rifle)&&
                (!nativePlan||threatened||count(1,K::Rifle,true)<4||enemyInf>=5)){train(1,K::Rifle);ai.purchased++;}
    }
    int funds=std::max(hold,ai.savings);
    if(!threatened&&ai.airUntil<=clock){
        if(built(1,K::Shipyard)&&technology(1)>=2&&(!ai.vessels||(!joint&&!count(1,K::Cruiser,true)&&ai.vessels<3)))
            funds=std::max(funds,rule(K::Cruiser).cost+70);
        if(built(1,K::Airfield)&&!ai.planes)funds=std::max(funds,rule(K::Gunship).cost+60);
    }
    mobilizeAI(funds);
    Group home;Entity* intruder=nullptr;
    for(auto& t:entities)if(t.alive&&!t.side&&!building(t.kind)&&hasIntel(1,t)){
        if(close(t.p,base->p,17)){intruder=&t;break;}
        if(!intruder)for(auto& v:entities)if(v.alive&&v.side&&close(t.p,v.p,9)&&(v.kind==K::Hauler||building(v.kind))){intruder=&t;break;}
    }
    for(auto& u:entities)if(u.ready()&&u.side&&(militaryUnit(u.kind)&&plane(u.kind)==Layer::Ground)){
        if(u.committing()||u.order.type==Act::Crush||u.order.type==Act::Garrison||u.order.type==Act::BuildFort||
           (u.order.type==Act::Attack&&find(u.order.target)&&find(u.order.target)->kind==K::Wall)||u.order.type==Act::Board||u.order.type==Act::Engineer||u.id==expert.scout||
           (impossible()&&u.order.type==Act::Move&&u.ratio()<.42f))continue;
        if(dodgeAI(u)||defendSky(u,*base))continue;
        if(u.kind==K::Engineer){
            Entity* best=nullptr;float score=1e5f;
            for(auto& b:entities)if(b.ready()&&building(b.kind)&&close(u.p,b.p,16.f)){
                if(b.side&&b.ratio()>.42f)continue;
                if(!engineerIssue(u,b).empty())continue;
                float value=dist(b.p,u.p)-(b.kind==K::Academy||b.kind==K::Lab?5.f:0.f);
                if(value<score){score=value;best=&b;}
            }
            if(best&&give(Group{u.id},{Act::Engineer,best->p,best->id}))continue;
        }
        if(u.cooldown<=0&&difficulty>0){
            if(u.kind==K::Hero)heroAI(u);
            else if(u.kind==K::Medic){
                for(auto& v:entities)if(v.side&&v.alive&&infantry(v.kind)&&v.ratio()<.6f&&close(u.p,v.p,aidRadius)){
                    use(u.id);break;
                }
            }else if(u.kind==K::Mortar&&u.wing()){
                if(auto* foe=find(u.target);foe&&hasIntel(1,*foe)&&!risksAllies(1,foe->p,u.kind,Hit::HE))use(u.id,foe->p);
            }else if(u.kind==K::Mortar){
                // Put out a visible fire first, including one just in front
                // of a retreating vehicle. New incendiaries can reignite it.
                auto fire=std::find_if(zones.begin(),zones.end(),[&](const Zone& z){
                    return z.side!=u.side&&clock>=z.begin+.42f&&close(u.p,z.p,maxSkillRange(u.kind))&&
                        !close(u.p,z.p,minSkillRange(u.kind))&&std::any_of(entities.begin(),entities.end(),
                        [&](const Entity& a){return a.ready()&&a.side&&close(a.p,z.p,5.5f);});
                });
                if(fire!=zones.end()&&use(u.id,fire->p))continue;
                // Cover the friendly line, not the target of our barrage.
                for(auto& v:entities)if(v.side&&v.alive&&infantry(v.kind)&&!v.smoked&&clock-v.lastHit<1.7f&&
                        close(u.p,v.p,maxSkillRange(u.kind))&&!close(u.p,v.p,minSkillRange(u.kind))){
                    use(u.id,v.p);break;
                }
            }else if(u.volatileTroop()){
                Entity* prize=nullptr;
                for(auto& foe:entities)if(foe.side==0&&foe.alive&&(vehicle(foe.kind)||tower(foe.kind)||foe.kind==K::Wall)&&
                    hasIntel(1,foe)&&!atSea(foe)&&foe.gap(u.p)<(u.ratio()<.5f?6.f:10.f)&&
                    (!prize||foe.gap(u.p)<prize->gap(u.p)))prize=&foe;
                if(prize&&!expert.restrain()&&use(u.id,prize->p,prize->id))continue;
            }else if(u.kind==K::Sapper){
                bool vehicleNear=std::any_of(entities.begin(),entities.end(),[&](const Entity& v){
                    return !v.side&&v.alive&&vehicle(v.kind)&&close(v.p,u.p,14)&&hasIntel(1,v);
                });
                if(vehicleNear||(!u.moving&&close(u.p,base->p,22)))use(u.id);
            }else if(u.kind==K::Warden){
                for(auto& v:entities)if(!v.side&&v.ready()&&!v.silenced()&&hasIntel(1,v)&&
                        (vehicle(v.kind)||v.kind==K::Turret||v.kind==K::Sam)&&close(u.p,v.p,overloadRadius)){
                    use(u.id);break;
                }
            }
        }
        if(u.committing())continue;
        if(difficulty>0&&u.kind==K::Mechanic&&u.cooldown<=0){
            for(auto& ally:entities)if(ally.side&&ally.ready()&&vehicle(ally.kind)&&ally.id!=u.id&&(ally.ratio()<.74f||(!u.wing()&&(ally.disarmed>0||ally.marked>0||ally.slowed>0)))&&close(ally.p,u.p,7.f)){
                use(u.id);break;
            }
        }
        if(difficulty>0&&u.cooldown<=0&&u.kind!=K::Hero&&u.kind!=K::Mortar&&u.kind!=K::Warden&&u.kind!=K::Sapper&&
            u.target&&find(u.target)&&hasIntel(1,*find(u.target))){
            auto* t=find(u.target);
            if(t&&rangedSkill(u.kind)&&dist(u.p,t->p)>minSkillRange(u.kind)&&dist(u.p,t->p)<maxSkillRange(u.kind)&&!risksAllies(1,t->p,u.kind,u.spec().hit,true,&u))use(u.id,t->p);
            else if(t&&!rangedSkill(u.kind)&&u.kind!=K::Tank&&t->gap(u.p)<u.range())use(u.id);
            else if(t&&u.kind==K::Tank&&u.order.type!=Act::Crush){
                bool wantAlt=u.wing()?((vehicle(t->kind)||ship(t->kind)||tower(t->kind))&&!interceptionRisk(u,*t,Hit::ATGM)):(infantry(t->kind)&&
                    t->gap(u.p)>4&&!risksAllies(1,t->p,K::Tank,Hit::HE));
                if(wantAlt!=u.alternate)use(u.id);
            }
        }
        if(u.assault){
            pursueAI(u);
        }else if(u.order.type!=Act::Salvo&&u.order.type!=Act::Crush)home.push_back(u.id);
    }
    if(difficulty>=2||(nativePlan&&difficulty==1))guardSitesAI(home);
    else if(intruder&&clock>=ai.lastDefend){
        ai.lastDefend=clock+3.4f;
        std::sort(home.begin(),home.end(),[&](auto a,auto b){return dist(find(a)->p,intruder->p)<dist(find(b)->p,intruder->p);});
        for(int i=0;i<std::min(6,int(home.size()));i++){
            auto* v=find(home[i]);
            if(eligible(*v,*intruder)&&(!v->target||v->kind==K::Scout))assign(*v,{Act::Attack,intruder->p,intruder->id});
        }
    }
    if(nativePlan&&!intruder)planFrontAI(home);
    if(threatened||clock<ai.wave||int(home.size())<6)return;
    if(intruder&&difficulty>=2&&int(home.size())<11)return;
    if(impossible()&&clock<ai.groundAlert&&int(home.size())<14)return;
    // If the last raid was entirely airborne, the air defences already
    // guarding the base are not counted in this land strike force.
    bool counter=impossible()&&!joint&&clock>=170&&ai.airThreat&&
        expert.enemyArmor+expert.enemyInfantry<3&&count(1,K::Sam)>=1&&
        count(1,K::Flak)+count(1,K::Skyguard)>=2&&clock>=ai.groundAlert;
    const bool window=nativePlan==Pressure&&clock<160&&
        std::any_of(ai.sites.begin(),ai.sites.end(),[&](const auto& s){
            return s.kind==K::Refinery&&clock-s.seen<14;
        })&&expert.enemyArmor+expert.enemyInfantry<=4;
    const int muster=window?8:clock<160?12:clock<235?10:8;
    if(impossible()&&!joint&&!counter&&int(home.size())<muster&&expert.mode!=Intent::Finish)return;
    if(nativePlan&&difficulty==2&&!joint&&!window&&int(home.size())<(clock<150?9:8))return;
    P attackPoint=ai.core;
    int wave=std::min(int(home.size())-(impossible()?(joint||counter||expert.mode==Intent::Finish?2:3):difficulty>=2?4:3),(difficulty==0?4:difficulty==1?7:10)+2*ai.attacks);
    std::sort(home.begin(),home.end(),[&](auto a,auto b){return dist(find(a)->p,attackPoint)<dist(find(b)->p,attackPoint);});
    home.resize(wave);
    for(Id id:home)find(id)->assault=true;
    // Alternate flanks as rally points; the pathfinder decides the actual route.
    const int route=(ai.attacks+(nativePlan?nativePlan-1:0))%3;
    if(route==0&&difficulty>0){
        give(home,{Act::Advance,{-4,-13}});
        give(home,{Act::Advance,attackPoint},true);
    }else if(route==1&&difficulty>0){
        give(home,{Act::Advance,{2,15}});
        give(home,{Act::Advance,attackPoint},true);
    }else give(home,{Act::Advance,attackPoint});
    ai.attacks++;ai.wave=clock+baseline(difficulty).waveInterval*(blitz?.48f:1.f);
    notify(L"战场情报  ·  敌军正在集结",2,4.f);
}
void Game::armadaAI(){
    Brain& ai=brain;
    if(clock<ai.combinedThink)return;
    ai.combinedThink=clock+(difficulty>=2?.91f:1.52f);
    auto* base=first(1,K::Base);
    if(!base)base=homeSite(1);
    if(!base||!base->ready())return;
    auto& eco=sides[1];
    int sea=0,air=0,enemyVessels=0,enemyPlanes=0;
    int heavyShips=0,attackHelis=0;Entity* cruiser=nullptr;
    Entity *spottedPort=nullptr,*spottedMine=nullptr;
    Entity *raid=nullptr,*hostileSub=nullptr;
    for(auto& u:entities)if(u.alive){
        if(u.side){attackHelis+=u.ready()&&u.kind==K::Gunship;sea+=ship(u.kind)&&!transport(u.kind);air+=flying(u.kind)&&!transport(u.kind);}
        else if(hasIntel(1,u)){
            enemyPlanes+=flying(u.kind);enemyVessels+=ship(u.kind);
            if(u.kind==K::Cruiser||u.kind==K::Carrier){++heavyShips;if(!cruiser||u.ratio()<cruiser->ratio())cruiser=&u;}
            if(u.kind==K::Shipyard&&!spottedPort)spottedPort=&u;
            if(u.kind==K::Refinery&&(!spottedMine||u.ratio()<spottedMine->ratio()))spottedMine=&u;
            if(u.kind==K::Sub)hostileSub=&u;
            if(flying(u.kind)&&close(u.p,base->p,32))raid=&u;
        }
    }
    // Common cash pool. Let the construction AI reserve money for technology
    // before adding discretionary combat units.
    auto buy=[&](K kind,int floor){
        auto* f=producer(1,kind);
        return f&&f->queue.empty()&&eco.cash>=std::max(floor,ai.savings)+rule(kind).cost&&train(1,kind,f->id);
    };
    const bool secureAir=airspaceClear(*this);
    if(!blitz&&eco.online()&&eco.pop<78&&(!field||clock>(difficulty==0?144.f:75.f))&&
        (!impossible()||clock>ai.groundAlert||raid||hostileSub)){
        // After one hull has launched, give an empty airfield first
        // refusal on the next delivery. Replacing lost cruisers every
        // cycle would otherwise starve aviation on a contested coast.
        bool firstSortie=difficulty>=1&&!joint&&ai.vessels&&!ai.planes&&built(1,K::Airfield);
        if(sea<4+difficulty*2&&!firstSortie){
            constexpr K hulls[]={K::Cruiser,K::Frigate,K::Cutter,K::Sub,K::Cruiser,K::Cutter};
            auto k=hulls[ai.vessels%std::size(hulls)];
            if(enemyVessels>1&&!count(1,K::Frigate,true))k=K::Frigate;
            else if(enemyPlanes>1&&!count(1,K::Cutter,true))k=K::Cutter;
            else if(!count(1,K::Cruiser,true))k=K::Cruiser;
            if(technology(1)==3&&ai.vessels>=2&&!count(1,K::Carrier,true)&&eco.cash>=3500)k=K::Carrier;
            else if(technology(1)>1&&ai.vessels%5==4&&!count(1,K::Tender,true))k=K::Tender;
            if(missing(1,k)!=K::None)k=ai.vessels%2==0?K::Frigate:K::Cutter;
            const bool saveForBombardment=!joint&&k==K::Cruiser&&!count(1,K::Cruiser,true);
            if(buy(k,saveForBombardment?0:ai.vessels<2?70:750))ai.vessels++;
        }
        if(air<4+difficulty*2&&(ai.planes<=ai.vessels||!count(1,K::Shipyard)||sea>=4+difficulty*2)){
            constexpr K wings[]={K::Gunship,K::Interceptor,K::Bomber,K::Seeker,K::Interceptor,K::Gunship};
            auto k=wings[ai.planes%std::size(wings)];
            if(enemyPlanes&&!count(1,K::Interceptor,true))k=K::Interceptor;
            else if(hostileSub&&!count(1,K::Seeker,true))k=K::Seeker;
            if(technology(1)>1&&enemyVessels>1&&!count(1,K::Mariner,true))k=K::Mariner;
            if(technology(1)>1&&ai.planes>=2&&!count(1,K::Sentinel,true))k=K::Sentinel;
            if(secureAir&&ai.airUntil<=clock&&count(1,K::Gunship,true)<4)k=K::Gunship;
            if(missing(1,k)!=K::None)k=K::Gunship;
            if(nativePlan&&difficulty>=2&&heavyShips&&technology(1)>=2&&count(1,K::Mariner,true)<std::min(4,heavyShips+1))k=K::Mariner;
            int cashFloor=ai.planes<2?60:680;
            if(!joint&&!firstSortie&&count(1,K::Shipyard,true)&&!count(1,K::Cruiser,true))cashFloor=rule(K::Cruiser).cost;
            if(fixedWing(k)&&!producer(1,k))k=K::Gunship;
            // This initial sortie takes priority over saving for a hero or
            // superweapon. A brownout or a threatened base still overrides it.
            if(firstSortie&&clock>=ai.groundAlert&&eco.power>eco.used){
                if(auto* apron=producer(1,k);apron&&apron->queue.empty()&&
                    eco.cash>=roster(1,k).cost&&train(1,k,apron->id))++ai.planes;
            }else if(buy(k,cashFloor))ai.planes++;
        }
    }
    if(!joint&&difficulty>0&&clock>200&&ai.planes>=2&&ai.vessels>=2&&eco.online()){
        if(!count(1,K::Lander,true)&&!ai.landings)buy(K::Lander,580);
        if(!count(1,K::Lift,true)&&!ai.airdrops)buy(K::Lift,700);
    }
    bool sendSea=clock>=ai.seaWave&&sea>0;
    bool sendAir=clock>=ai.sortie&&air>0;
    auto* port=nativePlan?spottedPort:first(0,K::Shipyard);
    if(port&&!hasIntel(1,*port))port=nullptr;
    const P sortieGoal=ai.airOrders%2==0&&spottedMine?spottedMine->p:ai.core;
    // A distant AA unit must not keep an entire wing grounded. A new
    // sighting on the intended approach can call a lone flight back.
    int cover=0;bool regrouping=false;
    if(nativePlan&&impossible()&&!joint&&attackHelis&&expert.mode!=Intent::Finish){
        for(const auto& v:entities)if(!v.side&&v.ready()&&
                (v.kind==K::Sam||v.kind==K::Skyguard||v.kind==K::Flak||v.kind==K::Interceptor)&&
                hasIntel(1,v)&&close(v.p,sortieGoal,v.range()+16.f))++cover;
        if(!cover)for(const auto& m:expert.observed)if(clock-m.seen<16&&
                (m.kind==K::Sam||m.kind==K::Skyguard||m.kind==K::Flak||m.kind==K::Interceptor)&&
                close(m.p,sortieGoal,25)){++cover;break;}
    }
    Group surface,strike;
    for(auto& u:entities)if(u.ready()&&u.side&&(ship(u.kind)||flying(u.kind))){
        if(u.servicing()||u.id==expert.scout)continue;
        if(nativePlan&&difficulty>=2&&u.kind==K::Mariner&&cruiser&&eligible(u,*cruiser)&&!u.silenced()){
            if(u.order.type!=Act::Attack||u.order.target!=cruiser->id)
                give(Group{u.id},{Act::Attack,cruiser->p,cruiser->id});
            continue;
        }
        if(impossible()&&u.kind==K::Gunship){
            Entity* intruder=nullptr;
            for(auto& v:entities)if(v.alive&&!v.side&&militaryUnit(v.kind)&&plane(v.kind)==Layer::Ground&&
                (!nativePlan||hasIntel(1,v))&&close(v.p,base->p,37)&&eligible(u,v)&&(!intruder||dist(base->p,v.p)<dist(base->p,intruder->p)))intruder=&v;
            if(intruder){
                if(u.order.type!=Act::Attack||u.order.target!=intruder->id)
                    give(Group{u.id},{Act::Attack,intruder->p,intruder->id});
                continue;
            }
            if(cover&&attackHelis<std::min(4,cover+2)&&!u.target){
                regrouping=true;
                if(u.order.type==Act::Advance&&close(u.order.dest,sortieGoal,15)&&!close(u.p,base->p,25)){
                    P rendezvous=base->p+unit(sortieGoal-base->p)*15.f;
                    if(give(Group{u.id},{Act::Move,rendezvous}))u.assault=false;
                }
                continue;
            }
            if(!joint&&clock<112&&count(1,K::Gunship)<=2){
                if(!u.target&&u.order.type==Act::Idle&&!close(u.p,arena.home(1,{24,-6}),7))
                    give(Group{u.id},{Act::Advance,arena.home(1,{24,-6})});
                continue;
            }
        }
        if(transport(u.kind)){
            // The opponent issues the same boarding and beach orders as a player.
            if(u.assault||u.order.type==Act::Unload||reservedSeats(u)||u.silenced())continue;
            bool shipborne=u.kind==K::Lander;
            if(!u.passengers.empty()){
                auto beach=shipborne?(arena.large?P{-82,-66}:P{-23,-29}):arena.home(0,{-33,-10});
                if(use(u.id,beach)){
                    u.assault=true;
                    if(shipborne)ai.landings++;else ai.airdrops++;
                }
            }else if(clock>=(shipborne?27.f:43.f)+(2-difficulty)*14.f){
                Group squad;
                for(const auto& q:entities)if(q.side&&q.ready()&&!q.assault&&q.order.type!=Act::Board&&q.order.type!=Act::Engineer&&
                        q.kind!=K::Hero&&!q.target&&close(q.p,base->p,27)&&seatCost(u.kind,q.kind)){
                    if(shipborne&&infantry(q.kind))continue;
                    squad.push_back(q.id);
                    if(squad.size()==(shipborne?1u:3u))break;
                }
                if(!squad.empty())board(squad,u.id);
            }
            continue;
        }
        auto* foe=find(u.target);
        if(foe&&!eligible(u,*foe))foe=nullptr;
        if(!u.silenced()&&u.cooldown<=0&&difficulty>0){
            if(rangedSkill(u.kind)&&foe&&dist(u.p,foe->p)>minSkillRange(u.kind)&&dist(u.p,foe->p)<maxSkillRange(u.kind)&&!risksAllies(1,foe->p,u.kind,u.spec().hit,true,&u))use(u.id,foe->p);
            else if(u.kind==K::Tender){
                for(auto& ally:entities)if(ally.side&&ally.ready()&&ship(ally.kind)&&ally.id!=u.id&&ally.ratio()<.76f&&close(ally.p,u.p,10)){
                    use(u.id);break;
                }
            }
            else if(u.kind==K::Frigate&&(hostileSub||foe||clock-u.lastHit<2))use(u.id);
            else if(u.kind==K::Gunship&&clock-u.lastHit<2)use(u.id);
            else if(u.kind==K::Sub&&u.ratio()<.35f&&clock-u.lastHit<1.8f)use(u.id);
            else if(u.kind==K::Seeker){
                for(auto& e:entities)if(e.alive&&!e.side&&hasIntel(1,e)&&(e.kind==K::Sam||e.kind==K::Flak||e.kind==K::Interceptor||ship(e.kind))&&close(u.p,e.p,u.wing()?16.f:14.f)){use(u.id);break;}
            }else if((u.kind==K::Cutter||u.kind==K::Interceptor)&&foe)use(u.id);
        }
        if(u.order.type==Act::Salvo)continue;
        if(u.kind==K::Interceptor&&(raid||(clock<ai.airUntil&&difficulty>=2))){
            if(raid){
                if(u.order.target!=raid->id)assign(u,{Act::Attack,raid->p,raid->id});
            }else if(!foe&&!close(u.p,base->p,15)&&u.order.type!=Act::Move)assign(u,{Act::Move,base->p});
            continue;
        }
        if(foe)continue;
        if(ai.visited&&clock>=ai.attackAfter&&!expert.restrain()&&
           (u.kind==K::Gunship||u.kind==K::Bomber||u.kind==K::Cruiser||u.kind==K::Carrier)){
            if(!u.assault){
                if(ship(u.kind))++ai.seaOrders;else ++ai.airOrders;
                u.assault=true;
            }
            if(u.order.type==Act::Idle||u.order.type==Act::Advance)pursueAI(u);
            continue;
        }
        if(ship(u.kind)){
            if(sendSea||(!u.assault&&ai.seaOrders>0)){
                u.assault=true;
                if(u.kind==K::Cruiser||u.kind==K::Carrier){
                    P coastal=destination(u.kind,ai.core,65);
                    // Aim for the known landing coast if the nearest tile by
                    // grid index is in a diagonal bay away from shore targets.
                    if(coastal!=World::invalid&&dist(coastal,ai.core)>u.range()+2){
                        float best=dist(coastal,ai.core);
                        for(int x=-30;x<=30;++x)for(int z=-30;z<=30;++z){
                            P candidate=snapped(ai.core+P{float(x),float(z)});
                            if(water.pass(candidate)&&dist(candidate,ai.core)<best){
                                coastal=candidate;best=dist(candidate,ai.core);
                            }
                        }
                    }
                    if(coastal!=World::invalid)assign(u,{Act::Advance,coastal});
                }else if(u.kind==K::Sub&&port)assign(u,{Act::Attack,port->p,port->id});
                else if(u.kind==K::Sub)assign(u,{Act::Advance,arena.ports[0]});
                else surface.push_back(u.id);
            }
        }else if(sendAir)strike.push_back(u.id);
    }
    if(sendSea||!surface.empty()){
        P goal=port?port->p:arena.ports[0];
        for(int i=0;i<int(relays.size());++i){
            auto& post=relays[(ai.seaOrders+i)%relays.size()];
            if(post.alive&&post.seaborne&&post.side!=1){goal=post.p;break;}
        }
        if(!surface.empty())give(surface,{Act::Advance,goal});
        if(sendSea){ai.seaWave=clock+(difficulty==0?64.f:43.f);ai.seaOrders++;}
    }
    if(sendAir){
        if(regrouping&&strike.empty()){ai.sortie=clock+3.f;return;}
        if(!nativePlan){
            auto* mark=ai.airOrders%2==0?first(0,K::Refinery):nullptr;
            if(!strike.empty())give(strike,{Act::Advance,mark&&hasIntel(1,*mark)?mark->p:ai.core});
        }else if(!strike.empty())give(strike,{Act::Advance,sortieGoal});
        ai.sortie=clock+(difficulty==0?91.f:difficulty==1?66.f:44.f);ai.airOrders++;
        if(!strike.empty())notify(L"空情警报  ·  敌方机群出动",2,3.f);
    }
}
void Game::strategicAI(){
    auto& ai=brain;
    if(clock<ai.nextStrategic)return;
    ai.nextStrategic=clock+1.4f;
    // A scan is a real ability with a cooldown. Only real, visible enemy
    // objects contribute to the target score, even when the HQ has moved.
    bool poised=false;
    for(const auto& e:entities)if(e.side&&superweapon(e.kind)&&powered(e)&&e.cooldown<=0)poised=true;
    if(auto* planeUnit=first(1,K::Sentinel);planeUnit&&planeUnit->ready()&&planeUnit->cooldown<=0&&
        (clock+2>=ai.attackAfter||!poised))use(planeUnit->id,ai.core);
    if(!poised||clock<ai.attackAfter||expert.restrain())return;
    for(K k:{K::Pulse,K::Orbital}){
        Entity* gun=first(1,k);
        if(!gun||!powered(*gun)||gun->cooldown>0)continue;
        P target=World::invalid;float best=0;
        for(auto& anchor:entities)if(!anchor.side&&anchor.alive&&hasIntel(1,anchor)&&
            (building(anchor.kind)||vehicle(anchor.kind)||ship(anchor.kind))){
            float score=0;
            for(auto& e:entities)if(!e.side&&e.alive&&hasIntel(1,e)){
                float d=e.gap(anchor.p),radius=blastRadius(k);
                if(d>radius||infantry(e.kind)||(k==K::Orbital&&(flying(e.kind)||e.kind==K::Sub)))continue;
                float priority=command(e.kind)?5.f:superweapon(e.kind)?4.5f:building(e.kind)?2.f:1.f;
                score+=priority*(1.f-.7f*d/radius);
            }
            // A detected launch site is a sustained threat. The primary
            // projectile has to land on it to guarantee a disabling hit.
            if(difficulty>0&&k==K::Orbital&&anchor.kind==K::Orbital&&clock>=300)score+=18;
            if(k==K::Orbital&&command(anchor.kind)&&anchor.hp<=anchor.incoming(Hit::Orbital,2100))score+=30;
            if(score>best){target=anchor.p;best=score;}
        }
        if(target!=World::invalid&&use(gun->id,target)){
            ++ai.strategicFired;
            ai.attackAfter=clock+(k==K::Pulse?7.5f:15.f);
            break;
        }
    }
}
}
