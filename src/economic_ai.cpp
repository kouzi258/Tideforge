#include "game.hpp"
#include "baselines.hpp"

namespace forge {
namespace {
bool airDefense(K k){return k==K::Skyguard||k==K::Flak;}
bool miningRange(const Game& g,P pad){
    return std::any_of(g.entities.begin(),g.entities.end(),[&](const Entity& e){
        return e.side==1&&e.ready()&&(building(e.kind)||e.anchored)&&e.reach(g.offshore(pad))>0&&
               close(pad,e.p,e.reach(g.offshore(pad)));
    });
}
void clearSurvey(Game& g,P pad){
    const auto& r=rule(K::Refinery);
    for(auto& u:g.entities){
        if(!u.ready()||!u.side||!militaryUnit(u.kind)||flying(u.kind)||u.anchored||u.committing()||
           u.order.type==Act::Engineer||u.order.type==Act::Move||u.order.type==Act::BuildFort)continue;
        const float margin=collider(u.kind)+.35f;
        if(std::abs(u.p.x-pad.x)>=r.width*.5f+margin||std::abs(u.p.z-pad.z)>=r.depth*.5f+margin)continue;
        P guard=pad+unit(g.brain.core-pad)*7.f+P{0,float((u.id%5)-2)};
        g.give(Group{u.id},{Act::Move,guard});
    }
}
bool onShift(const Entity& u){
    return u.order.type==Act::Mine||std::any_of(u.orders.begin(),u.orders.end(),[](const Order& o){return o.type==Act::Mine;});
}
}

// Select from public resource locations. A distant pad is a project, not a
// teleport: a spare, paid hauler must get there and deploy its beacon first.
void Game::expandAI(Entity& base,int desired){
    auto& ai=brain;
    auto& eco=sides[1];
    auto* pioneer=find(ai.pioneer);
    auto release=[&](float cooldown){
        if(pioneer&&pioneer->side==1&&pioneer->kind==K::Hauler){
            if(pioneer->anchored)packRelay(*pioneer);
            if(!onShift(*pioneer))stop(*pioneer);
        }
        ai.pioneer=0;ai.expansion=-1;ai.nextExpedition=clock+cooldown;
    };
    auto unsafe=[&](P p){
        int risk=0;
        for(auto& e:entities)if(e.ready()&&!e.side&&close(e.p,p,17)&&hasIntel(1,e)){
            if(command(e.kind)||tower(e.kind))return true;
            if(militaryUnit(e.kind)&&e.spec().hit!=Hit::None)++risk;
        }
        return risk>=3;
    };
    int refs=count(1,K::Refinery);
    if(ai.expansion>=0){
        auto& district=arena.mines[ai.expansion];
        auto* occupant=refineryAt(ai.expansion);
        if(occupant&&occupant->side){
            if(occupant->ready()){
                if(refs>1)++ai.expansions;
                release(12);
            }
            return;
        }
        if((occupant&&hasIntel(1,*occupant))||unsafe(district.pad)||
           (ai.pioneer&&(!pioneer||onShift(*pioneer)))||
           (clock-ai.expandSince>64&&!miningRange(*this,district.pad))){
            ai.avoidMine=ai.expansion;
            // Repelled raiders should not keep a safe home deposit off
            // the map as long as a lost overseas expedition.
            ai.avoidUntil=clock+(impossible()&&!joint&&miningRange(*this,district.pad)?14:55);
            release(4);return;
        }
    }
    if(refs>=desired||clock<ai.nextExpedition)return;
    if(ai.expansion<0){
        float best=1e8f;
        for(int i=0;i<int(arena.mines.size());++i){
            const P pad=arena.mines[i].pad;
            auto* occupant=refineryAt(i);
            if((occupant&&hasIntel(1,*occupant))||(i==ai.avoidMine&&clock<ai.avoidUntil)||unsafe(pad))continue;
            bool local=miningRange(*this,pad);
            if(!local&&!refs&&!pioneer&&!count(1,K::Hauler))continue;
            if(local&&!site(1,K::Refinery,pad,0,true,impossible()&&!joint).empty())continue;
            float distance=dist(pad,base.p);
            for(auto& e:entities)if(e.side&&e.ready()&&e.kind==K::Refinery)distance=std::min(distance,dist(pad,e.p)+5);
            float score=distance+(local?0.f:30.f)+dist(pad,base.p)*.3f;
            if(score<best){best=score;ai.expansion=i;}
        }
        ai.expandSince=clock;
    }
    if(ai.expansion<0)return;
    const P pad=arena.mines[ai.expansion].pad;
    if(miningRange(*this,pad)){
        if(impossible()&&!joint&&clock>=ai.groundAlert)clearSurvey(*this,pad);
        return;
    }
    if(!pioneer){
        Entity* producerRef=nullptr;
        for(auto& e:entities)if(e.ready()&&e.side){
            if(e.kind==K::Hauler&&!e.anchored&&!onShift(e)&&e.order.type==Act::Idle&&
               (!pioneer||dist(e.p,pad)<dist(pioneer->p,pad)))pioneer=&e;
            if(e.kind==K::Refinery&&e.queue.empty()&&minerAt(e.rallyMine)&&
               (!producerRef||dist(e.p,pad)<dist(producerRef->p,pad)))producerRef=&e;
        }
        if(!pioneer){
            if(producerRef&&count(1,K::Hauler,true)==count(1,K::Hauler)&&eco.cash>=rule(K::Hauler).cost){
                train(1,K::Hauler,producerRef->id);ai.expandSince=clock;
            }
            return;
        }
        ai.pioneer=pioneer->id;ai.expandSince=clock;
    }
    if(pioneer->anchored)packRelay(*pioneer);
    if(pioneer->order.type==Act::Move)return;
    if(close(pioneer->p,pad,relayReach-1)&&!close(pioneer->p,pad,6.9f)&&
       !blocksHaulRoute(pioneer->p,4.5f,4.5f)&&relayIssue(*pioneer).empty()&&use(pioneer->id))return;
    P dock=World::invalid;float best=1e7f;
    for(float radius:{9.f,12.f,15.f})for(int j=0;j<20;++j){
        const P p=snapped(pad+aim(j*pi/10)*radius);
        if(!littoral.pass(p)||blocksHaulRoute(p,4.5f,4.5f)||close(p,pioneer->p,1))continue;
        Entity snapshot=*pioneer;snapshot.p=p;
        if(!relayIssue(snapshot).empty())continue;
        float score=dist(p,pioneer->p)+radius*.65f;
        if(score<best){dock=p;best=score;}
    }
    if(dock==World::invalid||!give(Group{pioneer->id},{Act::Move,dock})){
        ai.avoidMine=ai.expansion;ai.avoidUntil=clock+32;release(3);
    }
}

void Game::claimAI(const Entity& base,int reserve){
    auto& ai=brain;
    float claim=joint?10.f:difficulty>=2?15.f:difficulty==1?40.f:90.f;
    if(nativePlan&&!joint){
        if(nativePlan==Develop)claim*=.65f;
        if(nativePlan==Pressure)claim+=12;
        if(difficulty==2)claim+=9;
        if(difficulty==0)claim+=25;
    }
    if(clock<ai.nextClaim||clock<claim)return;
    int inFlight=0;
    Entity* free=nullptr;std::vector<Id> underway;
    for(auto& e:entities)if(e.side&&e.ready()&&e.kind==K::Engineer){
        if(e.order.type==Act::Engineer){
            if(e.order.target<0){underway.push_back(e.order.target);++inFlight;}
        }else if(e.id!=expert.engineer&&!e.assault&&!e.carrier&&e.order.type!=Act::Board)free=&e;
    }
    if(inFlight>=(difficulty>=2?2:1))return;
    const P startAt=free?free->p:base.p;
    Relay* goal=nullptr;float best=1e8f;
    bool medical=false,motor=false,exposed=false;
    int controlled=0;
    for(auto& s:relays)if(s.side==1&&s.alive){
        controlled+=s.supply();
        medical|=s.service==Service::Hospital;motor|=s.service==Service::Workshop;
    }
    for(auto& s:relays){
        if((blitz&&s.supply())||!s.alive||s.side==1||std::find(underway.begin(),underway.end(),s.id)!=underway.end())continue;
        float score=dist(s.p,startAt);
        // The first supply prize can pay for the expedition itself. Once
        // occupied, medical coverage competes with sea routes for engineers.
        if(s.supply()){
            score-=(!s.claimed?90.f:29.f)+(s.seaborne?0.f:35.f);
            // On the strait the journey to the sea is much longer. Treat the
            // first two prizes as investments when the opening is peaceful.
            if(impossible()&&!joint&&controlled<2&&!s.claimed)score-=arena.large?83.f:24.f;
        }
        else if((s.service==Service::Hospital?medical:motor))score+=75;
        else score-=s.service==Service::Hospital?29.f:18.f;
        if(s.side==0)score-=15;
        bool danger=false;
        for(auto& enemy:entities)if(!enemy.side&&enemy.ready()&&enemy.spec().hit!=Hit::None&&
           close(s.p,enemy.p,14)&&hasIntel(1,enemy)){score+=55;danger=true;}
        if(score<best){best=score;goal=&s;exposed=danger;}
    }
    if(!goal)return;
    if(free){
        if(give(Group{free->id},{Act::Engineer,goal->p,goal->id})){
            ++ai.objectiveRuns;ai.nextClaim=clock+(difficulty>=2?19.f:40.f);
        }
        return;
    }
    const bool first=ai.objectiveRuns==0;
    // On a short approach there is time for only two reinforcements
    // before the opening platoon arrives. Keep those slots at the front.
    if(first&&impossible()&&!arena.large&&!joint&&clock<43&&ai.purchased<2)return;
    if(first&&difficulty>=2)reserve=0;
    // An uncontested, unclaimed station more than pays for the engineer.
    // Send one while saving for the next pad, but never raid the air budget.
    if(impossible()&&!joint&&goal->supply()&&!goal->claimed&&clock>60&&
       clock>=ai.groundAlert&&clock>=ai.airUntil&&ai.objectiveRuns<4&&!exposed&&controlled<2)reserve=0;
    if(count(1,K::Engineer,true)>count(1,K::Engineer)||sides[1].cash<reserve+rule(K::Engineer).cost)return;
    if(auto* b=producer(1,K::Engineer);b&&b->queue.size()<(first?2u:1u)&&train(1,K::Engineer,b->id))ai.nextClaim=clock+3;
}

// A paid main job and a paid defence job may both finish on the same tick.
int Game::economyAI(Entity& base,bool threatened,bool groundRaid){
    auto& ai=brain;auto& eco=sides[1];
    const bool high=difficulty>=2;
    const bool alarm=ai.airUntil>clock;
    const bool emergency=threatened||alarm;
    const bool naval=ai.navalThreat||joint;
    const int tech=technology(1);
    auto have=[&](K k){return count(1,k,true);};
    auto anchor=[&](K k){
        int n=count(1,k);
        P offset;
        switch(k){
            case K::Plant:offset=n==0?P{12,0}:n==1?P{13,12}:n==2?P{5,17}:P{-7,-18};break;
            case K::Barracks:offset=n?P{-2,14}:P{-9,10};break;
            case K::Airfield:offset={-1,-12};break;
            case K::Factory:offset={10,-12};break;
            case K::Academy:offset={-19,-10};break;
            case K::Lab:offset={18,13};break;
            case K::Orbital:offset={-17,15};break;
            case K::Pulse:offset={18,-15};break;
            case K::Sam:{
                if(!n)return base.p+P{-7,5};
                if(n==1)return base.p+P{5,-7};
                for(auto& r:entities)if(r.side&&r.ready()&&r.kind==K::Refinery){
                    bool covered=std::any_of(entities.begin(),entities.end(),[&](const Entity& e){
                        return e.alive&&e.side&&e.kind==K::Sam&&close(e.p,r.p,14);
                    });
                    if(!covered)return r.p+unit(ai.core-r.p)*7;
                }
                offset={-14,-4};break;
            }
            case K::Turret:
                // Cover the direct approach before extending the defensive line.
                if(impossible()&&!joint&&!n)return base.p+unit(ai.core-base.p)*11.f;
                [[fallthrough]];
            case K::Bastion:case K::Citadel:offset={-13.f-3*(n%3),n%2?7.f:-3.f};break;
            default:offset={-13,2};break;
        }
        return base.p+offset;
    };
    for(bool defense:{false,true}){
        int slot=base.lane(defense?K::Wall:K::Plant);
        if(slot<0||base.queue[slot].fraction<1)continue;
        K k=base.queue[slot].kind;
        if(k==K::Wall)continue;
        Id placed=0;
        if(k==K::Refinery){
            if(ai.expansion>=0){
                P p=arena.mines[ai.expansion].pad;
                if(site(1,k,p).empty())placed=place(base.id,p,k);
                else if(miningRange(*this,p)&&impossible()&&!joint)clearSurvey(*this,p);
                else if(miningRange(*this,p)){
                    for(auto& u:entities)if(u.ready()&&u.side&&!building(u.kind)&&!flying(u.kind)&&
                       !u.anchored&&!onShift(u)&&close(u.p,p,5)&&u.order.type!=Act::Engineer)
                        give(Group{u.id},{Act::Move,p+P{0,8}});
                }
            }
            if(!placed&&ai.expansion>=0&&clock-ai.expandSince<155&&!threatened)continue;
            if(!placed){ai.avoidMine=ai.expansion;ai.avoidUntil=clock+55;ai.expansion=-1;}
        }else if(k==K::Shipyard){
            P berth=shipyardSite(1);
            if(berth!=World::invalid)placed=place(base.id,berth,k);
        }else{
            P where=anchor(k);
            bool scatter=difficulty>0&&(launches[0]||knowsOrbitalAI())&&(k==K::Academy||k==K::Lab||superweapon(k));
            for(int r=0;r<=30&&!placed;++r)for(int z=-r;z<=r&&!placed;++z)for(int x=-r;x<=r;++x){
                if(std::max(std::abs(x),std::abs(z))!=r)continue;
                P p=where+P{float(x),float(z)};
                if(k!=K::Airfield&&!count(1,K::Airfield)&&std::abs(p.x-anchor(K::Airfield).x)<rule(k).width*.5f+5.f&&
                   std::abs(p.z-anchor(K::Airfield).z)<rule(k).depth*.5f+4.5f)continue;
                if(scatter&&r<20){
                    if(close(p,base.p,20))continue;
                    bool crowded=false;
                    for(auto& b:entities)if(b.alive&&b.side&&(b.kind==K::Lab||b.kind==K::Academy||superweapon(b.kind))&&close(b.p,p,18)){
                        crowded=true;break;
                    }
                    if(crowded)continue;
                }
                if(site(1,k,p).empty()&&(placed=place(base.id,p,k)))break;
            }
        }
        if(!placed)cancel(base.id,slot);
        else if(k==K::Barracks||k==K::Factory)rally(placed,base.p+P{-13,0});
    }
    if(blitz){
        claimAI(base,0);
        // No ore, power or research loop. Rebuild one lost production site at a
        // time. Never pin a siege in place by endlessly replacing defences.
        if(base.lane(K::Factory)<0&&clock>=30.f)
            for(K k:{K::Factory,K::Barracks,K::Airfield,K::Shipyard})
                if(!have(k)&&train(1,k,base.id))break;
        return 0;
    }
    // Replace actual vacancies, not the difference between two aggregate counts.
    // Restore power before buying replacements or technology. Cancel a
    // queued job only if it blocks the lane or pays for an urgent restart.
    if(!eco.online()&&count(1,K::Plant,true)==count(1,K::Plant)){
        auto generator=rule(K::Plant).cost;
        int job=base.lane(K::Plant);
        if(job>=0&&base.queue[job].kind!=K::Plant&&
           (base.queue[job].kind!=K::Refinery||count(1,K::Refinery)||eco.cash<generator))cancel(base.id,job);
        int shield=base.lane(K::Wall);
        if(eco.cash<generator&&shield>=0)cancel(base.id,shield);
        if(base.lane(K::Plant)<0&&eco.cash>=generator)train(1,K::Plant,base.id);
        if(base.lane(K::Plant)<0)return generator;
    }
    int hold=0;
    for(auto& e:entities)if(e.side&&e.ready()&&e.kind==K::Refinery&&e.rallyMine>=0&&mineFree(e.rallyMine,1)){
        updateHaulers(e);
        if(!minerAt(e.rallyMine)&&e.queue.empty()&&!train(1,K::Hauler,e.id))hold=rule(K::Hauler).cost;
    }
    const int refs=count(1,K::Refinery);
    int desired=1;
    const bool liquid=nativePlan&&high&&eco.cash>=rule(K::Refinery).cost+rule(K::Tank).cost+900;
    float second=joint?25.f:high?43.f:difficulty==1?96.f:190.f;
    if(nativePlan&&!joint){
        if(difficulty==2)second+=9;
        if(nativePlan==Develop)second*=.65f;
        if(nativePlan==Pressure)second+=16;
        if(liquid)second=std::min(second,32.f);
    }
    if(clock>=second)desired=2;
    if(clock>=(liquid?(impossible()?108.f:154.f):high?208.f:280.f)&&difficulty>0)desired=3;
    if((high&&clock>=345||difficulty==1&&arena.large&&clock>=450)&&technology(1)>=2)desired=4;
    if(impossible()&&arena.large&&clock>=470&&technology(1)>=3)desired=5;
    const int aa=have(K::Flak)+have(K::Skyguard);
    const bool safeExpansion=!refs||(!threatened&&(!alarm||aa>=std::max(2,ai.airLoad)));
    // The refinery itself can build a survey vehicle. On a quiet front
    // a second income stream pays for the factory and its first squad.
    // A confirmed ground opening leaves a short window for expansion.
    // Keep mobile cover, then add the static battery as income doubles.
    const bool landFront=(impossible()||(nativePlan&&high))&&!joint&&refs==1&&!ai.airThreat&&ai.groundAlert>0&&clock<200;
    // With mobile AA already covering the first refinery and no sign
    // of an air opening, the next 690 may be better spent on a screen.
    const bool fieldReserve=fieldScreen&&!joint&&refs==1&&clock<116&&!alarm&&
        !ai.airThreat&&aa>0&&!liquid&&have(K::Barracks);
    const bool invest=nativePlan==Develop&&difficulty>0&&!joint&&!emergency&&!groundRaid&&
        refs==1&&have(K::Barracks)&&clock>=second&&!ai.airThreat&&clock<168;
    const bool prospect=invest|| (high&&!joint&&refs==1&&(clock<175||(ai.expansion>=0&&clock<250))&&!alarm&&!ai.airThreat&&
        !groundRaid&&(have(K::Sam)||landFront)&&aa>0);
    if(impossible()&&!joint&&refs==2&&tech<2&&!have(K::Academy))desired=2;
    bool setup=prospect||(have(K::Factory)&&(!high||aa>=1));
    if((safeExpansion&&(refs==0||setup))||ai.expansion>=0)expandAI(base,desired);
    // Defend against the opening platoon first. A sighted airfield brings
    // the anti-air screen forward, before aircraft can arrive at the HQ.
    const bool screen=high&&!joint&&!alarm&&!ai.airThreat&&(clock<50||threatened||groundRaid);
    int targetSam=alarm?std::min(4,2+ai.airLoad/3):high?1:ai.airThreat||clock>155?1:0;
    if(landFront||fieldReserve)targetSam=0;
    if(refs>1&&high&&ai.airThreat)targetSam=std::max(targetSam,2);
    int guards=screen?0:alarm?std::clamp(ai.airLoad+1,3,8):impossible()?2:high||ai.airThreat?1:0;
    if(landFront||(impossible()&&!joint&&!ai.airThreat&&have(K::Sam)&&clock<240))guards=std::min(1,guards);
    auto recruit=[&](K k){
        auto* f=producer(1,k);
        if(!f||!f->queue.empty()||missing(1,k)!=K::None)return false;
        if(eco.cash<rule(k).cost){hold=std::max(hold,rule(k).cost);return false;}
        if(train(1,k,f->id)){++ai.purchased;return true;}
        return false;
    };
    if(screen&&refs&&have(K::Barracks)&&clock<48&&!threatened&&ai.purchased<2&&nativePlan!=Develop)
        recruit((ai.purchased!=0)!=(nativePlan==Watch)?K::Rocket:K::Rifle);
    if(have(K::Barracks)&&refs>0&&aa<guards&&(alarm||clock>24)){
        if((alarm||!aa||!high)&&have(K::Skyguard)<(alarm?std::max(2,guards/2):1))recruit(K::Skyguard);
        if(built(1,K::Factory)&&have(K::Flak)+have(K::Skyguard)<guards)recruit(K::Flak);
    }
    if(fieldReserve&&clock>=48&&clock<100&&ai.expansion<0&&
       !have(K::Factory)&&have(K::Rifle)+have(K::Rocket)<10&&eco.cash>=480)
        recruit(have(K::Rocket)<3?K::Rocket:K::Rifle);
    if(alarm&&ai.airLoad>=2&&have(K::Interceptor)<std::min(4,ai.airLoad/2+1)&&recruit(K::Interceptor))++ai.planes;
    const bool ahead=clock>=(joint?50.f:high?125.f:165.f);
    K main=K::None,defense=K::None;
    auto choose=[&](K k,int n=1){
        auto& pick=defensiveKit(k)?defense:main;
        if(pick==K::None&&have(k)<n&&missing(1,k)==K::None)pick=k;
    };
    if(ai.expansion>=0&&refs==0)choose(K::Refinery);
    bool coastAttack=false;
    if(nativePlan&&high&&!joint&&refs&&!threatened){
        for(const auto& v:entities)if(v.ready()&&!v.side&&(v.kind==K::Cruiser||v.kind==K::Carrier)&&hasIntel(1,v))
            coastAttack=true;
        if(impossible()&&!coastAttack)for(const auto& sight:expert.observed)
            if((sight.kind==K::Cruiser||sight.kind==K::Carrier)&&clock-sight.seen<30)coastAttack=true;
    }
    // A pressure build can open infantry before power. Refinery plus
    // barracks still fit under the starting yard's output.
    if(nativePlan==Pressure&&refs&&eco.online())choose(K::Barracks);
    choose(K::Plant);
    if(coastAttack){choose(K::Airfield);choose(K::Academy);}
    // A sortie has to be funded after the runway. In a poor opener
    // guard the drill first, even when the preferred doctrine is air.
    const bool flightWindow=!high||liquid||have(K::Factory)||refs>=2||clock>=155;
    if(nativePlan==Aviation&&refs&&!joint&&!emergency&&high&&liquid&&
       eco.cash>=rule(K::Airfield).cost+rule(K::Gunship).cost+rule(K::Barracks).cost)choose(K::Airfield);
    choose(K::Barracks);
    if(refs||have(K::Refinery)){
        if(threatened||groundRaid||(screen&&(!nativePlan||nativePlan==Watch||nativePlan==Pressure||(nativePlan==Aviation&&!liquid))))choose(K::Turret);
        if(!screen&&(high||alarm))choose(K::Sam,targetSam);
    }
    // Secure the means to search a vacated mainland. No target information
    // beyond the scouted spawn and already observed structures is needed.
    bool beyondCoast=ai.visited&&(ai.sites.empty()||offshore(ai.core)||grid.separateIslands(base.p,ai.core));
    if(refs&&beyondCoast&&!threatened)choose(K::Airfield);
    if(liquid&&!joint&&!emergency&&!groundRaid&&have(K::Barracks)&&refs>=1&&
       clock>(impossible()?42.f:80.f)&&eco.pop>=8)choose(K::Academy);
    if(nativePlan==Aviation&&flightWindow&&difficulty>0&&!joint&&!emergency&&refs&&clock>=(high?60.f:110.f))choose(K::Airfield);
    if(high&&!joint&&refs>=2&&tech==1&&!emergency&&clock>(nativePlan&&impossible()?125.f:175.f))choose(K::Academy);
    if(refs>=2&&arena.large&&high&&tech>=2&&!emergency&&!joint&&!groundRaid){
        if(!ai.vessels)choose(K::Shipyard);
        if(!ai.planes)choose(K::Airfield);
    }
    if(refs&&(!high||!joint)&&!prospect)choose(K::Factory);
    if(refs>=2&&high&&tech==2&&clock>(liquid?160.f:240.f)&&!emergency&&!joint&&eco.pop>=9)choose(K::Lab);
    if(alarm&&ai.airLoad>=3&&have(K::Flak)>=2)choose(K::Airfield);
    if(ai.expansion>=0&&safeExpansion&&refs>0&&refs<desired&&miningRange(*this,arena.mines[ai.expansion].pad))
        choose(K::Refinery,desired);
    if(joint&&refs)choose(K::Factory);
    if(refs&&ahead&&!threatened&&(refs>=2||clock>=205)){
        if(naval)choose(K::Shipyard);
        if(impossible()&&!joint&&!alarm&&!ai.airThreat&&refs>=2&&tech==1)choose(K::Airfield);
        else if(impossible()&&!alarm&&clock<205)choose(K::Airfield);
        choose(K::Academy);choose(K::Airfield);
        if(!alarm&&tech>=2&&clock>225&&!impossible())choose(K::Shipyard);
        if(tech>=2&&clock>(joint?140:215))choose(K::Lab);
        if(naval||clock>=250)choose(K::Shipyard);
        if(tech>=2&&clock>245)choose(K::Depot);
        if(eco.cash>2000&&clock>270)choose(K::Barracks,2);
        if(eco.cash>3000&&clock>335)choose(K::Factory,2);
    }
    if(refs&&clock>70&&!screen)choose(K::Sam,targetSam);
    if(refs&&clock>(high?135:165)&&(!alarm||have(K::Sam)>1))choose(K::Turret);
    if(tech>=3&&!emergency&&sides[1].online()){
        if(knowsOrbitalAI()&&difficulty>0)choose(K::Orbital);
        if(clock>284)choose(K::Pulse);
        if(clock>333)choose(K::Orbital);
    }
    if(tech>=2&&refs>=2&&clock>240&&!alarm)choose(K::Bastion);
    if(tech==3&&refs>=3&&clock>340)choose(K::Citadel);
    // Account for both works in progress and structures still deploying.
    int net=eco.power-eco.used;
    for(auto& b:entities)if(b.alive&&b.side&&building(b.kind)){
        if(!b.ready())net+=powerDelta(1,b.kind);
        if(b.kind==K::Base)for(auto& w:b.queue)net+=powerDelta(1,w.kind);
    }
    if(main!=K::None&&base.lane(main)<0)net+=powerDelta(1,main);
    if(defense!=K::None&&base.lane(defense)<0)net+=powerDelta(1,defense);
    if(net<0&&main!=K::Refinery&&main!=K::Plant)main=K::Plant;
    if(net<0&&main==K::Refinery&&refs>0)main=K::Plant;
    if(!eco.online()&&base.lane(K::Plant)>=0&&base.queue[base.lane(K::Plant)].kind!=K::Plant&&net<0){
        // Do not leave a dark base locked into a minute of unpowered research.
        auto i=base.lane(K::Plant);
        if(base.queue[i].fraction<.65f&&base.queue[i].kind!=K::Refinery)cancel(base.id,i);
    }
    auto begin=[&](K k,bool urgent){
        if(k==K::None||base.lane(k)>=0)return;
        if(k==K::Shipyard&&shipyardSite(1)==World::invalid)return;
        if(eco.cash<rule(k).cost+(urgent?0:hold)){
            hold=std::max(hold,rule(k).cost);return;
        }
        train(1,k,base.id);
    };
    const bool protect=emergency||defense==K::Sam||(screen&&defense==K::Turret);
    if(protect&&refs&&eco.online())begin(defense,true);
    // Once a new branch is online, reserve its first combat unit before
    // another optional structure consumes every delivery. In a raid, keep
    // the money available for power, replacement workers and local counters.
    K debut=K::None;
    if(refs>=2&&!joint&&!emergency&&!groundRaid&&eco.online()&&hold==0&&
       eco.pop+eco.reserved<baseline(difficulty).productionTarget){
        if(coastAttack&&tech>=2&&built(1,K::Airfield)&&!have(K::Mariner))debut=K::Mariner;
        else if(tech>=3&&difficulty>0&&!have(K::Hero)&&built(1,K::Barracks))debut=K::Hero;
        else if(!ai.planes&&built(1,K::Airfield))debut=K::Gunship;
        else if(!ai.vessels&&tech>=2&&built(1,K::Shipyard)){
            // Start with a picket when heavy bombardment would consume the
            // entire air budget. The first cruiser remains a follow-up.
            debut=high&&arena.large&&!ai.planes&&eco.cash<rule(K::Cruiser).cost?K::Cutter:K::Cruiser;
        }
    }
    if(debut!=K::None){
        if(auto* plant=producer(1,debut);plant&&plant->queue.empty()){
            if(eco.cash<rule(debut).cost)hold=rule(debut).cost;
            else if(train(1,debut,plant->id)){
                if(ship(debut))++ai.vessels;
                else if(flying(debut))++ai.planes;
                else ++ai.purchased;
            }
        }
    }
    begin(main,main==K::Plant||!refs);
    if(!protect&&refs)begin(defense,false);
    // A goal that cannot be started yet reserves only its own price. A
    // genuine counterattack gets immediate access to the working balance.
    if(ai.expansion>=0&&refs<desired&&setup&&safeExpansion&&!have(K::Lab)&&
       !miningRange(*this,arena.mines[ai.expansion].pad)&&(!ai.pioneer||prospect))
        hold=std::max(hold,ai.pioneer?rule(K::Refinery).cost:rule(K::Hauler).cost);
    if(base.lane(K::Wall)>=0&&base.queue[base.lane(K::Wall)].kind==K::Wall&&ai.wallA!=World::invalid)
        hold=std::max(hold,(int(wallPlan(ai.wallA,ai.wallB).size())-1)*rule(K::Wall).cost);
    if(!threatened&&(!alarm||aa>0))claimAI(base,hold);
    for(auto& e:entities)if(e.side&&e.ready()&&building(e.kind)&&difficulty>0){
        bool vital=command(e.kind)||e.kind==K::Sam||e.kind==K::Plant||e.kind==K::Refinery;
        if(e.ratio()<(vital?.88f:.68f)&&!e.repair&&eco.cash>(vital?200:hold+500))repair(e.id);
        if(e.repair&&!vital&&eco.cash<200)repair(e.id);
    }
    if(threatened&&refs>0&&eco.online())hold=0;
    ai.savings=hold;
    return hold;
}

bool Game::defendSky(Entity& u,const Entity& base){
    if(!airDefense(u.kind)||difficulty==0)return false;
    int rank=0;
    for(auto& e:entities)if(e.side&&e.ready()&&e.kind==u.kind&&e.id<u.id)++rank;
    const bool alert=clock<brain.airUntil;
    if(rank>=(alert?std::max(2,(brain.airLoad+2)/2):difficulty>=2?1:0))return false;
    Entity* foe=nullptr;float best=1e8f;
    for(auto& t:entities)if(!t.side&&t.ready()&&flying(t.kind)&&hasIntel(1,t)&&eligible(u,t)){
        bool near=close(t.p,base.p,32);
        if(!near)for(auto& b:entities)if(b.side&&b.ready()&&(b.kind==K::Refinery||b.kind==K::Plant)&&close(b.p,t.p,19)){
            near=true;break;
        }
        if(!near)continue;
        float priority=dist(u.p,t.p)+dist(t.p,base.p)*.4f+t.ratio()*3.f-(t.kind==K::Gunship||t.kind==K::Bomber?8.f:0.f);
        if(priority<best){best=priority;foe=&t;}
    }
    u.assault=false;
    if(foe){
        if(u.order.target!=foe->id&&u.order.type!=Act::Salvo)assign(u,{Act::Attack,foe->p,foe->id});
        if(u.cooldown<=0&&!u.silenced()&&foe->gap(u.p)<=u.range()+3.75f)use(u.id);
    }else{
        P station=base.p+P{u.kind==K::Flak?-8.f:-5.f,u.kind==K::Flak?-5.f:8.f};
        if(rank>0){
            int i=0;for(auto& ref:entities)if(ref.kind==K::Refinery&&ref.ready()&&ref.side&&++i==rank){
                station=ref.p+unit(base.p-ref.p)*7.f;break;
            }
        }
        station=destination(u.kind,station,14);
        if(station!=World::invalid&&u.order.type!=Act::Hold&&u.skill<=0&&!close(u.p,station,3.5f)&&
           (u.order.type!=Act::Move||!close(u.order.dest,station,2)))give(Group{u.id},{Act::Move,station});
    }
    return true;
}

void Game::mobilizeAI(int reserve){
    if(blitz){
        if(clock<brain.nextMobilize||difficulty==0)return;
        brain.nextMobilize=clock+(difficulty==1?12.f:difficulty==2?7.f:4.f);
        if(sides[1].pop+sides[1].reserved>=43+6*difficulty)return;
        const bool air=clock<brain.airUntil;
        for(K k:{air?K::Flak:K::Bombard,air?K::Skyguard:K::Rocket,K::Cruiser,K::Gunship,K::Siege}){
            if(count(1,k,true)>=(k==K::Bombard?3:k==K::Cruiser?4:6))continue;
            if(auto* b=producer(1,k);b&&b->queue.empty()&&train(1,k,b->id))break;
        }
        return;
    }
    auto& ai=brain;auto& eco=sides[1];
    if(clock<ai.nextMobilize||!eco.online())return;
    ai.nextMobilize=clock+(nativePlan?(difficulty==0?7.f:difficulty==1?4.f:impossible()?1.f:2.5f):(difficulty>=2?1.5f:3.2f));
    const int limit=baseline(difficulty).productionTarget;
    const int tech=technology(1);
    const bool alert=clock<ai.airUntil;
    const bool fleetPressure=nativePlan&&difficulty>=2&&tech>=2&&std::any_of(entities.begin(),entities.end(),[&](auto& e){
        return e.ready()&&!e.side&&(e.kind==K::Carrier||e.kind==K::Cruiser)&&hasIntel(1,e);
    });
    auto needsAA=[&](){
        return alert&&count(1,K::Skyguard,true)+count(1,K::Flak,true)<std::clamp(ai.airLoad+1,3,8);
    };
    for(auto& b:entities)if(b.side&&b.ready()&&b.queue.empty()&&productionSite(b.kind)&&b.kind!=K::Refinery){
        int balance=eco.cash-reserve;
        if(eco.pop+eco.reserved>=limit||balance<(alert?300:eco.cash>=2500?350:850))break;
        auto send=[&](std::initializer_list<K> options){
            for(K k:options)if(k!=K::None&&rule(k).cost<=balance&&missing(1,k)==K::None&&train(1,k,b.id)){
                if(flying(k))++ai.planes;else if(ship(k))++ai.vessels;else ++ai.purchased;
                ++ai.extraOrders;return;
            }
        };
        if(b.kind==K::Factory)send({needsAA()?K::Flak:K::None,tech==3&&ai.extraOrders%4==0?K::Siege:K::None,
                                    ai.extraOrders%3==0?K::Gun:K::Tank,K::Tank,K::Scout});
        else if(b.kind==K::Barracks)send({needsAA()&&count(1,K::Skyguard,true)<5?K::Skyguard:K::None,
             tech==3&&!count(1,K::Hero,true)?K::Hero:K::None,ai.extraOrders%3?K::Rocket:K::Marksman,K::Rifle});
        else if(b.kind==K::Airfield)send({fleetPressure&&count(1,K::Mariner,true)<3?K::Mariner:K::None,alert&&count(1,K::Interceptor,true)<std::min(4,ai.airLoad/2+1)?K::Interceptor:K::None,tech==3?K::Bomber:K::None,K::Gunship,K::Interceptor});
        else if(b.kind==K::Shipyard&&balance>1750&&(ai.navalThreat||ai.vessels<5))send({K::Cruiser,K::Frigate,K::Cutter});
    }
}
}
