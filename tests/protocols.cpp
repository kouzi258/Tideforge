#include "save.hpp"
#include "protocol_targets.hpp"
#include <iostream>
#include <stdexcept>
using namespace forge;
namespace {
using D=ProtocolId;
void check(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
void advance(Game& g,int ticks){g.begin();while(ticks-->0){g.tick();g.sounds.clear();}}
void full(Game& g,int s=0){g.protocols[s].merit=protocolThresholds.back();}
void learn(Game& g,D p,int s=0){check(g.learnProtocol(s,p),"upgrade failed");}
void progression(){
    Game g(-1,true,false,false,false,false,false,Faction::Seawall,Faction::Gale);
    auto& tree=g.protocols[0];
    check(tree.points()==1&&tree.level()==1,"opening point");
    check(!g.learnProtocol(0,D::Racks)&&!g.learnProtocol(0,D::Dome),"wrong tree or missing parent");
    auto* tank=g.first(0,K::Tank);
    tank->hp*=.5f;
    learn(g,D::Hull);
    check(tank->maxHealth()>tank->spec().hp&&std::abs(tank->ratio()-.5f)<.001f,"existing health ratio");
    auto& tank2=*g.find(g.spawn(0,K::Tank,{-33,9}));
    check(tank2.hp==tank->maxHealth()&&tank2.ratio()==1.f,"reinforcement");
    check(tree.points()==0&&!g.learnProtocol(0,D::Hull)&&!g.learnProtocol(0,D::Dome),"double spend");
    auto t=tree.merit;
    Id p=g.spawn(0,K::Plant,{-32,1});check(g.sell(p),"sell");
    check(t==tree.merit,"no credit for selling");
    g.damageArea(0,0,tank2.p,Hit::Bomb,50000,2);
    check(t==tree.merit,"no credit for friendly fire");
    for(int i=0;i<5;i++){
        if(i==4)check(tree.points()==0,"protocol accelerated too early");
        Id id=g.spawn(0,K::Tank,{-43,14});
        g.hit(id,0,1,Hit::Cannon,10000);
        check(tree.merit>t&&!g.find(id),"casualty merit");t=tree.merit;
    }
    check(tree.points()>0&&g.protocols[1].merit==0,"catch up");
    full(g);learn(g,D::Dome);learn(g,D::EMP);learn(g,D::Recovery);learn(g,D::Swarm);
    check(tree.points()==0&&!g.learnProtocol(0,D::Grid),"five point cap");
    Game c(-1);advance(c,20);
    check(c.protocols[0].merit==protocolPerSecond&&c.protocols[0].merit==c.protocols[1].merit,"steady clock");
}
void air(){
    for(bool wing:{false,true}){
        Game g(-1,false,false,false,false,false,false,wing?Faction::Gale:Faction::Seawall);
        auto& plane=*g.find(g.spawn(0,K::Bomber,{-32,30}));
        auto& jet=*g.find(g.spawn(0,K::Interceptor,{-34,30}));
        learn(g,wing?D::Racks:D::Aviation);
        check(plane.burstCount()>3&&jet.roundLimit()>4&&jet.rounds==jet.roundLimit(),"ammo allowance");
        check(wing||plane.maxHealth()>plane.spec().hp,"air armor");
        auto& airport=*g.find(g.spawn(0,K::Airfield,{-38,29}));
        g.spawn(0,K::Plant,{-44,23});g.refresh();
        Id enemy=g.spawn(1,K::Factory,{-26,30});
        g.give(Group{plane.id},{Act::Attack,{-26,30},enemy});
        advance(g,1);
        int n=0;for(auto& p:g.shots)if(p.from==plane.id&&p.ammo==Hit::Bomb)++n;
        check(n==(wing?3:2)&&plane.flight==Flight::Return&&plane.rounds==0,"real additional bombs then return");
        check(plane.hangar==airport.id,"keep hangar");
        if(!wing){full(g);learn(g,D::Survey);learn(g,D::Turnaround);}
        plane.hp*=.5f;
        int ticks=0;
        while(plane.flight!=Flight::Ready&&ticks++<850)advance(g,1);
        check(plane.flight==Flight::Ready&&plane.rounds==1,"return/reload");
        check(wing||plane.ratio()>.7f,"automatic field service");
    }
}
void support(){
    Game g(-1,true,false,false,true,false,false,Faction::Seawall,Faction::Gale);
    g.begin();full(g);full(g,1);
    learn(g,D::Aviation);learn(g,D::Survey);learn(g,D::Hull);learn(g,D::Dome);learn(g,D::EMP);
    P where=g.arena.bases[1];
    check(!g.visible(where)&&!g.castProtocol(0,D::EMP,where),"no blind disabling");
    check(g.castProtocol(0,D::Survey,where)&&g.visible(where),"remote recon");
    check(!g.castProtocol(0,D::Survey,where)&&!g.castProtocol(1,D::Survey,where),"cooldown and faction");
    check(g.castProtocol(0,D::EMP,where),"EMP order");
    auto id=g.spawn(1,K::Tank,where+P{2,1});g.refresh();g.visibility();
    check(g.castProtocol(0,D::Dome,g.first(0,K::Tank)->p),"dome order");
    advance(g,3);check(g.first(0,K::Tank)->shield>0&&!g.find(id)->silenced(),"telegraph before pulse");
    auto bytes=packSave(g,{});
    auto restored=unpackSave(bytes);
    check(bool(restored.game),"protocol load");
    check(bytes==packSave(*restored.game,restored.book),"protocol save not identical");
    advance(g,51);advance(*restored.game,51);
    check(g.find(id)->silenced()&&packSave(g,{})==packSave(*restored.game,restored.book),"pulse deterministic after load");
    advance(g,300);check(!g.visible(where)&&!g.find(id)->silenced(),"expire");
}
void gale(){
    Game g(-1,false,false,false,false,false,false,Faction::Gale,Faction::Seawall);
    g.begin();full(g);learn(g,D::Pursuit);learn(g,D::Frenzy);learn(g,D::Drop);learn(g,D::Bounty);learn(g,D::Mines);
    auto* leader=g.first(0,K::Tank);int cash=g.sides[0].cash;
    auto id=g.spawn(1,K::Tank,{28,10});
    g.hit(id,leader->id,0,Hit::Cannon,9000);
    check(leader->momentum>0&&g.sides[0].cash>cash,"kill recovery");
    check(g.castProtocol(0,D::Frenzy,leader->p)&&leader->stimulant>0,"redline order");
    P ground=g.arena.bases[0]+P{1,7};
    int old=g.sides[0].pop;
    check(g.castProtocol(0,D::Drop,ground),"airdrop");
    check(g.castProtocol(0,D::Mines,g.arena.bases[0]+P{8,2}),"mine drop");
    advance(g,63);check(g.sides[0].pop==old+4&&g.traps.size()>=3,"parachutes and traps");
    int points=g.protocols[0].lossMerit;
    for(auto& e:g.entities)if(e.reinforcement)g.hit(e.id,0,1,Hit::HE,9000);
    check(g.protocols[0].lossMerit==points,"free unit farm");
}
void industrial(){
    Game g(-1,false);g.begin();full(g);
    auto yard=g.spawn(0,K::Base,{-42,24});
    g.spawn(0,K::Plant,{-35,25});
    auto tank=g.first(0,K::Tank);tank->hp=tank->maxHealth()*.5f;tank->disarmed=6;
    auto* troop=g.first(0,K::Rifle);troop->hp*=.5f;float previous=troop->hp;
    g.refresh();int old=g.sides[0].power,cash=g.sides[0].cash;
    learn(g,D::Recovery);learn(g,D::Swarm);learn(g,D::Grid);
    check(g.sides[0].power==old+15,"grid online power");
    auto id=g.spawn(0,K::Scout,{-33,19});
    int refund=g.find(id)->spec().cost*18/100;
    g.hit(id,0,1,Hit::Cannon,10000);
    check(g.sides[0].cash==cash+refund,"recovery on combat loss");
    check(g.castProtocol(0,D::Swarm,tank->p),"repair drone launch");
    check(g.train(0,K::Plant,yard),"prebuild order");
    advance(g,20);
    check(std::abs(tank->ratio()-.515f)<.001f&&!tank->silenced()&&troop->hp==previous,"swarm cleanse and targets");
    check(std::abs(g.find(yard)->queue.front().fraction-1.2f/rule(K::Plant).seconds)<.001f,"grid online production");
}
void telegraph(){
    Game g(-1,false,false,false,false,false,false,Faction::Gale);
    const P line{-8,11};
    ProtocolField a{D::Run,0,line,200};
    const auto first=line+corridorOffset(g.arena.bases[0],line,0,0);
    const auto last=line+corridorOffset(g.arena.bases[0],line,6,0);
    auto& ally=*g.find(g.spawn(0,K::Rifle,first-P{3,0}));
    auto& hq=*g.find(g.spawn(0,K::Base,last+P{6,0}));
    auto& plane=*g.find(g.spawn(0,K::Bomber,line));
    const int eta=a.begin+protocolSpec(a.id).delay;
    StrikeFootprint ahead(g.arena,a,eta-1),rolling(g.arena,a,eta),after(g.arena,a,eta+24);
    check(ahead.count==7&&ahead.hits(ally)&&ahead.hits(hq),"missing friendly / building fringe");
    check(!ahead.hits(plane),"bombs do not hit aircraft");
    check(rolling.count==6&&!rolling.hits(ally)&&rolling.hits(hq),"expired blast still painted");
    check(!after.count&&!after.hits(hq),"corridor must end at last impact");
    a.p={g.arena.halfX-1.f,3};
    StrikeFootprint clipped(g.arena,a,a.begin);
    check(clipped.count>0&&clipped.count<7,"only on-map bombs should be previewed");
    for(int n=0;n<clipped.count;n++)check(g.arena.inside(clipped.points[n]),"out-of-bounds telegraph");
    check(!empTarget(ally)&&!empTarget(hq)&&empTarget(plane),"EMP target type");
    check(!rushingUnit(plane)&&rushingUnit(ally)&&!rushingUnit(hq),"Frenzy eligibility");
}
void ordnance(){
    Game g(-1,false,false,false,false,false,false,Faction::Gale);
    full(g);g.begin();learn(g,D::Racks);learn(g,D::Flare);learn(g,D::Run);
    auto pos=P{0,6};auto ally=g.spawn(0,K::Plant,pos+P{0,2});auto enemy=g.spawn(1,K::Plant,pos-P{0,2});
    g.refresh();int enemyHp=g.find(enemy)->maxHealth(),allyHp=g.find(ally)->maxHealth();
    check(g.castProtocol(0,D::Flare,pos)&&g.find(enemy)->marked>0&&!g.find(ally)->marked,"designator only marks enemy");
    check(g.castProtocol(0,D::Run,pos),"run launch");
    advance(g,47);check(g.find(enemy)->hp==enemyHp&&g.find(ally)->hp==allyHp,"no damage before telegraph ends");
    advance(g,5);
    auto saved=unpackSave(packSave(g,{}));check(bool(saved.game),"save during bomber pass");
    advance(g,30);advance(*saved.game,30);
    check(!g.find(enemy)||g.find(enemy)->hp<enemyHp,"carpet attack");
    check(g.find(ally)&&g.find(ally)->hp<allyHp&&(!g.find(enemy)||g.find(enemy)->hp<g.find(ally)->hp),"reduced friendly fire");
    check(packSave(*saved.game,{})==packSave(g,{}),"remaining impacts resumed once");
}
void wrecks(){
    Game g(-1,false,false,false,false,false,false,Faction::Gale);
    full(g);g.begin();learn(g,D::Bounty);learn(g,D::Mines);learn(g,D::Reactor);
    auto pos=P{-30,21};
    auto stun=g.spawn(0,K::Tank,pos);auto second=g.spawn(0,K::Tank,pos+P{1,0});
    auto victim=g.spawn(1,K::Tank,pos+P{2,0});
    // Isolate the timed blast from autonomous tank fire.
    for(auto& e:g.entities)e.disarmed=6;
    g.find(second)->hp=1;
    g.hit(stun,0,1,Hit::Cannon,50000);
    check(g.protocolFields.size()==1&&g.protocolFields.front().id==D::Reactor,"wreck warning");
    advance(g,22);
    check(g.find(second)&&g.find(victim)->ratio()==1,"reactor windup");
    advance(g,1);
    check(!g.find(second)&&g.find(victim)->ratio()<1,"reactor damages both sides");
    advance(g,2);check(g.protocolFields.empty(),"friendly loss cannot chain an extra wreck");
}
void airborne(){
    Game g(-1,false,false,false,false,false,false,Faction::Gale);
    full(g);g.begin();learn(g,D::Pursuit);learn(g,D::Frenzy);learn(g,D::Drop);
    const P point=g.arena.bases[0]+P{1,7};
    int old=g.sides[0].pop;
    check(!g.castProtocol(0,D::Drop,{-60,-36}),"airdrop water rejection");
    check(g.castProtocol(0,D::Drop,point),"valid airdrop");
    advance(g,23);auto resumed=unpackSave(packSave(g,{}));check(bool(resumed.game),"airdrop save");
    check(resumed.game->sides[0].reserved==4&&resumed.game->sides[0].pop==old,"population reserved during flight");
    advance(g,40);advance(*resumed.game,40);
    check(packSave(*resumed.game,{})==packSave(g,{})&&g.sides[0].pop==old+4&&!g.sides[0].reserved,"resumed drop");
}
void airSalvo(){
    for(int mode:{0,1,2}){
        Game g(-1,false,false,false,false,false,false,mode?Faction::Gale:Faction::Seawall);
        auto id=g.spawn(0,K::Bomber,{-32,30});auto* plane=g.find(id);
        g.spawn(0,K::Airfield,{-38,29});g.spawn(0,K::Plant,{-44,23});g.refresh();
        if(mode!=2)learn(g,mode?D::Racks:D::Aviation);
        int count=plane->burstCount();
        P aimAt{-23,30},axis=aimAt-plane->p;
        check(g.use(id,aimAt),"bomber special");
        int seen=0;
        for(int i=0;i<130;++i){
            advance(g,1);
            for(auto& shot:g.shots)if(shot.from==id&&shot.ammo==Hit::Bomb&&shot.time==g.clock){
                auto expected=aimAt+salvoOffset(K::Bomber,count-seen,plane->faction,axis,count-3);
                if(!close(expected,shot.end,.07f))throw std::runtime_error("bomb offset mode "+std::to_string(mode)+
                    ", bomb "+std::to_string(seen+1)+", expected X "+std::to_string(expected.x)+", got "+std::to_string(shot.end.x));
                ++seen;
                if(mode==2&&seen==1)learn(g,D::Racks);
            }
        }
        check(seen==count&&plane->rounds==0,"special consumes one bay and returns");
    }
}
void cadets(){
    for(int level:{1,2,3})for(auto faction:{Faction::Seawall,Faction::Gale}){
        Game g(level,true,false,false,false,false,false,rival(faction),faction);
        full(g,1);advance(g,160);
        const auto& t=g.protocols[1];
        check(t.points()==0&&std::popcount(t.learned)==5,"AI allocation");
        for(int i=0;i<protocolCount;i++)if(t.has(D(i)))
            check(t.parent(D(i))&&protocolFaction(D(i))==faction,"AI legal faction and prerequisites");
    }
}
}
int main(int argc,char** argv)try{
    if(argc>1){
        auto old=readSave(argv[1]);check(old.game&&old.game->protocols[0].points()==1,"v9 migration");
        advance(*old.game,3);
        check(bool(unpackSave(packSave(*old.game,old.book)).game),"resave v9");
    }
    progression();air();support();gale();industrial();telegraph();ordnance();wrecks();airborne();airSalvo();cadets();
    std::cout<<"Protocol checks passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
