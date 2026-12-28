#include "game.hpp"
#include "driver.hpp"
#include "observe_diagnostic.hpp"
#include "siege_driver.hpp"
#include <iostream>
#include <memory>
#include <stdexcept>
#include <array>

using namespace forge;
namespace {
void check(bool valid,const char* msg){if(!valid)throw std::runtime_error(msg);}
struct Record{
    bool hero[2]{},charged[2]{},used[2]{},landed[2]{};
    int outcome=-1;
};
void playerCommands(Game& g,const ObjectiveSweep& sweep,size_t& recon){
    // Only orders available to the player. No omniscient targeting, free money
    // or edited positions. The default command location is public on both maps.
    bool groundWave=!sweep.cleared&&(g.frame==0||g.frame%240==0);
    if(g.frame%10)return;
    auto* hq=g.first(0,K::Base);
    // Once both heroes have had time to deploy, use earned ore to
    // break an infantry stalemate. The short map can deadlock as well.
    bool siege=hq&&g.clock>200;
    int reserve=0;
    if(hq&&hq->queue.empty()){
        if(g.count(0,K::Refinery)<2){if(reachMine(g,2))g.train(0,K::Refinery);else reserve=rule(K::Refinery).cost;}
        else if(g.count(0,K::Plant)<3)g.train(0,K::Plant);
        else if(g.count(0,K::Barracks)<2)g.train(0,K::Barracks);
        else if(siege){
            for(auto [k,n]:std::initializer_list<std::pair<K,int>>{{K::Plant,5},{K::Orbital,1},{K::Pulse,1}}){
                if(g.count(0,k)>=n)continue;
                if(!g.train(0,k))reserve=rule(k).cost;
                break;
            }
        }
    }
    if(hq&&!hq->queue.empty()&&hq->queue.front().fraction==1){
        K k=hq->queue.front().kind;
        P origin=g.arena.home(0,k==K::Refinery?P{-22,18}:k==K::Plant?P{-47,5}:P{-27,13});
        if(k==K::Refinery)origin=g.arena.mines[2].pad;
        if(superweapon(k))origin=hq->p+P{10,11};
        for(int r=0;r<22&&!hq->queue.empty();r++)
        for(int z=-r;z<=r&&!hq->queue.empty();z++)for(int x=-r;x<=r;x++)if(std::max(std::abs(x),std::abs(z))==r){
            P location=origin+P{float(x),float(z)};
            if(g.site(0,k,location).empty()&&g.place(hq->id,location))break;
        }
    }
    // Once the public starting position has fallen, a test player should
    // not keep overriding the search with orders to bomb the cleared HQ.
    // Target only confirmed observations or charted mineral pads.
    auto objective=sweep.center(g);
    if(sweep.cleared){
        for(const auto& site:g.memory[0])if(keepsInPlay(site.kind)){
            objective=site.p;
            if(!site.hidden)break;
        }
    }
    Group attack;
    constexpr K group[]={K::Rocket,K::Medic,K::Mortar,K::Rifle,K::Skyguard,K::Rocket,K::Marksman};
    for(auto& u:g.entities)if(u.ready()&&u.side==0){
        if(superweapon(u.kind)&&!u.cooldown&&g.powered(u)){
            if(sweep.cleared&&g.memory[0].empty()&&!g.arena.mines.empty()){
                std::vector<P> pads;
                for(auto& mine:g.arena.mines)pads.push_back(mine.pad);
                std::stable_sort(pads.begin(),pads.end(),[&](P a,P b){
                    return dist(a,g.arena.bases[1])<dist(b,g.arena.bases[1]);
                });
                if(g.use(u.id,pads[recon%pads.size()]))++recon;
            }else g.use(u.id,objective);
        }
        if(u.kind==K::Barracks&&u.queue.empty()&&!reserve){
            K k=!g.count(0,K::Hero,true)&&g.sides[0].cash>2450?K::Hero:group[(u.id+g.frame/90)%std::size(group)];
            if(g.requirement(0,k,u.id).empty())g.train(0,k,u.id);
        }
        if(u.kind==K::Airfield&&!reserve&&u.queue.empty()&&g.sides[0].cash>2100&&!g.count(0,K::Bomber,true))
            g.train(0,K::Bomber);
        if(groundWave&&infantry(u.kind)&&u.order.type==Act::Idle)attack.push_back(u.id);
        if(u.kind==K::Bomber){
            if(u.flight!=Flight::Ready)continue;
            if(u.order.type==Act::Idle&&!sweep.cleared)g.give(Group{u.id},{Act::Advance,g.arena.bases[1]});
            if(auto* t=g.find(u.target);t&&g.shown(*t)&&!u.cooldown&&close(u.p,t->p,13))g.use(u.id,t->p);
        }
        if(!infantry(u.kind)||u.cooldown>0)continue;
        auto* target=g.find(u.target);
        if(u.kind==K::Medic&&g.clock-u.lastHit<2)g.use(u.id);
        if(!target||!g.shown(*target))continue;
        if(u.kind==K::Hero){
            if(u.wing()){
                P dest=target->p+unit(target->p-u.p)*2.7f;
                if(g.dashIssue(u,dest).empty())g.use(u.id,dest);
            }else if(target->gap(u.p)<heroRadius||g.clock-u.lastHit<1.75f)g.use(u.id);
        }
        if(braced(u.kind)||u.kind==K::Warden)g.use(u.id);
    }
    if(!attack.empty())g.give(attack,{Act::Advance,g.arena.bases[1]});
}
Record match(bool large,int level,Faction blue,bool attack){
    auto ptr=std::make_unique<Game>(level,true,false,true,large,false,false,blue,rival(blue),true);
    Game& g=*ptr;Record r;ObjectiveSweep sweep;size_t recon=0;
    for(int i=0;i<(large?30000:24000)&&g.winner==-1;i++){
        if(attack){playerCommands(g,sweep,recon);sweep.run(g);}
        g.tick();g.sounds.clear();
        for(auto& u:g.entities)if(u.alive){
            int s=u.side;
            if(u.kind==K::Hero){
                r.hero[s]|=u.lastFire>=0;r.used[s]|=u.cooldown>0;
                check(u.crushLevel()==0&&crushThreshold(u.kind)==4,"hero profile altered");
            }
            if(u.kind==K::Bomber){
                r.charged[s]|=u.lastFire>=0;r.landed[s]|=u.flight==Flight::Loading;
                if(u.onPad())check(u.flight==Flight::Takeoff||u.emptyBomber(),"armed while reloading");
            }
        }
        if(i%20==0)for(int s:{0,1}){
            check(g.count(s,K::Hero,true)<=1,"duplicate deployed/embarked/queued hero");
            check(g.sides[s].pop+g.sides[s].reserved<=100&&g.sides[s].cash>=0,"economy");
        }
    }
    if(g.winner<0)showBattle(g);
    r.outcome=g.winner;
    std::cout<<(large?"strait":"bay")<<" lvl "<<level<<" player "<<int(blue)<<(attack?" attack":" passive")
             <<" winner="<<r.outcome<<" elapsed="<<g.clock<<" heroes="<<r.hero[0]<<r.hero[1]
             <<" skills="<<r.used[0]<<r.used[1]<<" bomb="<<r.charged[0]<<r.charged[1]
             <<" landed="<<r.landed[0]<<r.landed[1]<<" kills="<<g.sides[0].kills<<"/"<<g.sides[1].kills<<std::endl;
    check(g.sides[0].earned>0&&g.sides[1].earned>0,"no harvest");
    return r;
}
// The regular menu entry starts with no base, aircraft or hero. Cover every
// pairing here too, including Gale as the computer and both mirror matches.
void fromMCV(bool large,Faction player,Faction opponent){
    auto ptr=std::make_unique<Game>(1,true,false,false,large,false,false,player,opponent);
    auto& g=*ptr;
    check(!g.joint&&!g.heroes&&!g.count(0,K::Hero,true)&&!g.count(1,K::Hero,true),"standard entry");
    check(g.use(1),"starting deployment");
    TestPilot army(1);
    Entrenched industry;industry.heroFund=true;
    bool fielded[2]{},purchased=false;
    int tier[2]={1,1};
    for(int i=0;i<28000&&g.winner<0;++i){
        g.tick();g.sounds.clear();
        if(large){
            if(!purchased&&i%10==0&&g.requirement(0,K::Hero).empty()){
                purchased=g.train(0,K::Hero);
                industry.heroFund=!purchased;
            }
            industry.run(g,i);
        }else army.decide(g,i);
        if(i%10==0)for(int side:{0,1}){
            tier[side]=std::max(tier[side],g.technology(side));
            check(g.count(side,K::Hero,true)<=1,"production limit in standard opening");
            if(auto* h=g.first(side,K::Hero)){
                check(tier[side]==3&&h->faction==g.factions[side],"hero with wrong faction or tech");
                fielded[side]=true;
            }
            check(g.sides[side].cash>=0,"negative cash in standard opening");
        }
    }
    std::cout<<"MCV "<<(large?"strait":"bay")<<" sides="<<int(player)<<int(opponent)
             <<" tier="<<tier[0]<<tier[1]<<" fielded="<<fielded[0]<<fielded[1]
             <<" winner="<<g.winner<<" elapsed="<<g.clock<<std::endl;
    check(g.sides[0].earned>0&&g.sides[1].earned>0&&g.winner!=-1,"standard match stalled");
    if(large){
        check(purchased&&fielded[0],"hero not trained in regular T3 match");
        check(fielded[1],"AI failed to save up for a T3 hero");
    }
}
}
int main(){
    try{
        for(auto faction:{Faction::Gale,Faction::Seawall}){
            bool enemySkill=false,enemyLanded=false,playerWon=false;
            for(bool big:{false,true}){
                for(int level:{1,0,2}){
                    auto r=match(big,level,faction,level!=1);
                    if(level==1)check(r.outcome==1,"AI must defeat passive defences");
                    check(r.outcome!=-1,"match stalled");
                    enemySkill|=r.used[1];enemyLanded|=r.landed[1];playerWon|=r.outcome==0;
                }
            }
            check(enemySkill&&enemyLanded,"AI failed to use a hero or land a bomber");
            check(playerWon,"player never won");
            for(auto enemy:{faction,rival(faction)})
                for(bool big:{false,true})fromMCV(big,faction,enemy);
        }
    }catch(std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
}
