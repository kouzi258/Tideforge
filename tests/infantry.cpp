#include "game.hpp"
#include <iostream>
#include <memory>
#include <stdexcept>

using namespace forge;
namespace {
void check(bool condition,const char* message){
    if(!condition)throw std::runtime_error(message);
}
std::unique_ptr<Game> battle(bool mist=false,bool large=false){
    auto g=std::make_unique<Game>(-1,mist,false,false,large);
    g->entities.clear();
    g->spawn(0,K::MCV,{-45,-20});g->spawn(1,K::MCV,{44,20});
    g->refresh();g->visibility();g->begin();
    return g;
}
void step(Game& g,int ticks){for(int i=0;i<ticks;i++)g.tick();}
void harvest(){
    auto ptr=battle();auto& g=*ptr;
    auto ref=g.spawn(0,K::Refinery,g.arena.mines[0].pad);
    auto h=g.spawn(0,K::Hauler,{-40,-2});
    auto foot=g.spawn(1,K::Engineer,{-40,-4.8f});
    g.refresh();Entity& truck=*g.find(h);
    check(truck.crushLevel()==1&&crushThreshold(truck.kind)==2,"harvester profile");
    check(g.give(Group{h},{Act::Mine,{},0,0})==1,"ore order");
    step(g,28);
    check(!g.find(foot)&&truck.order.type==Act::Mine&&g.sides[0].crushed==1,"passive mining crush");
    step(g,116);
    check(truck.cargo==g.arena.mines[0].value,"ore not collected");
    auto ambush=g.spawn(1,K::Medic,{-35,-5});
    auto light=g.spawn(1,K::Scout,{-32,-5});g.find(light)->shot=90;
    check(g.use(h)&&!truck.canCrush(*g.find(light)),"armour boosted crush");
    check(!g.give(Group{h},{Act::Attack,{},light}),"light unit ram accepted");
    check(g.give(Group{h},{Act::Attack,g.find(ambush)->p,ambush})&&truck.order.type==Act::Crush,"right click ram");
    check(g.give(Group{h},{Act::Move,{-36,-4}},true)&&truck.orders.size()==2&&truck.orders.back().type==Act::Mine,
          "shift should insert before return");
    step(g,57);
    check(!g.find(ambush)&&truck.cargo>0,"cargo lost on ram");
    step(g,115);
    check(truck.order.type==Act::Mine&&truck.order.mine==0&&truck.home==ref&&
          g.sides[0].earned==g.arena.mines[0].value,"return to original mine failed");
    auto v=g.spawn(1,K::Rifle,{-31,-6});
    check(g.give(Group{h},{Act::Crush,g.find(v)->p,v}),"explicit ram");
    g.hit(v,h,0,Hit::Rifle,400);step(g,1);
    check(truck.order.type==Act::Mine,"dead ram target did not resume work");
    check(g.give(Group{h},{Act::Crush,{-35,-6}}),"ground ram");
    check(g.give(Group{h},{Act::Idle})&&truck.orders.empty(),"stop did not clear return");
    std::cout<<"Hauler: loaded, direct, passive, cancelled and queued crush OK\n";
}
void territory(){
    for(bool large:{false,true}){
        auto ptr=battle(true,large);auto& g=*ptr;
        auto checkSource=[&](K kind,int reach,bool dock){
            bool found=false;
            for(int x=-g.arena.halfX+14;x<=-8&&!found;x++)for(int z=-24;z<24&&!found;z+=4){
                P from{float(x),float(z)},delta{dock?-1.f:1.f,0};
                if(!g.grid.pass(from))continue;
                P edge=from+delta*float(reach),beyond=edge+delta;
                auto k=dock?K::Shipyard:K::Barracks;
                if(!g.map(k).pass(edge)||!g.map(k).pass(beyond))continue;
                auto& site=g.entities.emplace_back();
                site.id=int(g.entities.size());site.kind=kind;site.side=0;site.p=from;site.hp=100;
                site.deploy=2;
                check(!g.site(0,k,edge).empty(),"unfinished extension");
                site.deploy=0;g.visibility();
                if(g.site(0,k,edge).empty()){
                    found=true;
                    check(g.visible(edge),"extended ring is hidden in fog");
                    check(!g.site(0,k,beyond).empty(),"range exceeded by one tile");
                    site.side=1;
                    check(!g.site(0,k,edge).empty(),"enemy grants territory");
                }
                g.entities.pop_back();
            }
            check(found,"no valid site on boundary");
        };
        checkSource(K::Base,27,false);checkSource(K::Plant,18,false);checkSource(K::Base,44,true);
        check(constructionRadius(K::Shipyard)==0&&constructionRadius(K::Tank)==0&&
              constructionRadius(K::Plant,true)==extensionRadius&&constructionRadius(K::Wall)==0,"wrong extension provider");
    }
    std::cout<<"Construction: both maps, exact limits, fog, unfinished and enemy providers OK\n";
}
void licensing(){
    auto ptr=battle();auto& g=*ptr;
    auto barracks=g.spawn(0,K::Barracks,{-20,-6});g.spawn(0,K::Plant,{-33,0});g.refresh();
    int n=0;
    for(int k=0;k<kinds;k++)if(infantry(K(k))){
        ++n;
        check(crushThreshold(K(k))==(K(k)==K::Hero?4:1)&&seatCost(K::Lift,K(k))==1&&seatCost(K::Lander,K(k))==1,"infantry classification");
    }
    check(n==10&&std::size(platoon)==9&&barracksRoster.size()==10,"roster size");
    for(auto k:platoon)check(g.requirement(0,k).empty()==(tier(k)==1),"tier one gate");
    auto a=g.spawn(0,K::Academy,{-30,10});g.refresh();
    for(auto k:platoon)check(g.requirement(0,k).empty()==(tier(k)<=2),"tier two gate");
    g.spawn(0,K::Lab,{-30,18});g.refresh();
    for(auto k:platoon)check(g.train(0,k,barracks),"troop training");
    int before=g.sides[0].cash;
    g.hit(a,0,1,Hit::Bomb,5000);g.refresh();
    int refund=0;
    for(auto k:platoon)if(tier(k)>1)refund+=rule(k).cost;
    check(g.sides[0].cash==before+refund&&g.find(barracks)->queue.size()==5,"technology refund");
    step(g,620);
    for(auto k:platoon)check(g.count(0,k)==int(tier(k)==1),"production completion");
    std::cout<<"Barracks: all 9 infantry, 3 technology levels, transport and refunds OK\n";
}
void triage(){
    auto ptr=battle();auto& g=*ptr;
    auto& doctor=*g.find(g.spawn(0,K::Medic,{-14,-6}));
    check(!g.use(doctor.id)&&doctor.cooldown==0,"empty heal should not spend cooldown");
    auto& low=*g.find(g.spawn(0,K::Rifle,{-12,-6}));low.hp=10;
    auto& hurt=*g.find(g.spawn(0,K::Rocket,{-10,-6}));hurt.hp=55;hurt.slowed=4;
    auto& other=*g.find(g.spawn(0,K::Tank,{-17,-6}));other.hp=200;
    auto& far=*g.find(g.spawn(0,K::Rifle,{-5,-6}));far.hp=5;
    step(g,20);
    check(low.hp==20&&hurt.hp==55&&other.hp==200&&far.hp==5,"passive triage chooses most injured infantry");
    check(g.use(doctor.id)&&!g.use(doctor.id)&&low.hp==55&&hurt.hp==90&&hurt.slowed==0,
          "mass heal or suppression cleanse");
    check(other.hp==200&&far.hp==5,"medic healed non-infantry or distant squad");
    std::cout<<"Medic: triage, caps, cooldown and cleanse OK\n";
}
void escort(){
    auto ptr=battle();auto& g=*ptr;
    auto& m=*g.find(g.spawn(0,K::Medic,{-18,-6}));
    auto& p=*g.find(g.spawn(0,K::Rocket,{-12,-6}));
    auto tank=g.spawn(0,K::Tank,{-13,2});
    auto foe=g.spawn(1,K::Rifle,{34,5});
    check(!g.give(Group{m.id},{Act::Follow,{},tank})&&!g.give(Group{m.id},{Act::Follow,{},foe})&&
          !g.give(Group{m.id},{Act::Follow,{},m.id}),"invalid escort");
    check(g.give(Group{m.id},{Act::Follow,{},p.id})&&g.give(Group{p.id},{Act::Move,{-3,-6}}),"follow order");
    p.hp=24;step(g,200);
    check(close(m.p,p.p,4)&&m.order.type==Act::Follow&&p.ratio()==1,"medic did not heal on the move");
    g.hit(p.id,foe,1,Hit::Rifle,400);step(g,2);
    check(m.order.type==Act::Idle,"escort did not break after death");
    std::cout<<"Follow: mobile healing, movement and loss of escort target OK\n";
}
void engineering(){
    auto ptr=battle();auto& g=*ptr;
    Id a=g.spawn(0,K::Engineer,{-17,-6}),spare=g.spawn(0,K::Engineer,{-19,-6});
    auto& academy=*g.find(g.spawn(1,K::Academy,{-6,-6}));
    auto& barracks=*g.find(g.spawn(1,K::Barracks,{-6,-15}));
    auto& hq=*g.find(g.spawn(1,K::Base,{29,4}));
    auto& tower=*g.find(g.spawn(1,K::Pulse,{35,-12}));
    auto& yard=*g.find(g.spawn(1,K::Shipyard,{63,-11}));
    g.refresh();
    check(g.engineerIssue(*g.find(a),yard).empty(),"amphibious engineer denied shipyard");
    for(auto id:{hq.id,tower.id})
        check(!g.give(Group{a},{Act::Engineer,{},id}),"protected structure captured");
    check(!g.give(Group{1},{Act::Engineer,{},academy.id}),"non-engineer work");
    int money=g.sides[1].cash;
    check(g.train(1,K::Mortar,barracks.id),"enemy mortar queue");
    check(g.give(Group{spare,a},{Act::Engineer,{},academy.id})==1&&g.find(a)->order.type==Act::Engineer,
          "wrong number of engineers sent");
    step(g,60);
    check(g.find(a)&&g.find(a)->work>0&&academy.side==1,"approach or capture delay");
    check(g.give(Group{a},{Act::Idle})&&g.find(a)->work==0,"aborted capture");
    check(g.use(a,academy.p),"ability targeting building");
    step(g,79);check(academy.side==1,"instant capture");
    step(g,2);
    check(!g.find(a)&&g.find(spare)&&academy.side==0&&g.technology(0)==2&&g.technology(1)==1,"technology transfer");
    check(barracks.queue.empty()&&g.sides[1].cash==money&&g.sides[1].reserved==0&&g.sides[0].losses==0,
          "capture did not refund tech orders");
    check(!g.use(spare,academy.p),"undamaged friendly structure");
    academy.hp=200;
    check(g.use(spare,academy.p),"repair order");step(g,150);
    check(!g.find(spare)&&std::abs(academy.hp-(200+academy.spec().hp*.35f))<1,"engineer repair amount");
    Id third=g.spawn(0,K::Engineer,{-9,-15});
    check(g.train(1,K::Rocket,barracks.id)&&g.train(1,K::Rifle,barracks.id),"factory queue");
    g.rally(barracks.id,{-15,-14});check(g.use(third,barracks.p),"capture production building");step(g,85);
    check(barracks.side==0&&barracks.queue.empty()&&!barracks.hasRally&&g.sides[1].cash==money&&
          !g.sides[1].reserved&&g.sides[0].used==15,"factory queue transfer");
    Id old=g.spawn(1,K::Refinery,g.arena.mines[0].pad),other=g.spawn(1,K::Refinery,g.arena.mines[1].pad);
    auto& truck=*g.find(g.spawn(1,K::Hauler,{-35,-5}));truck.order={Act::Mine,{},0,0};truck.home=old;
    g.find(old)->side=0;
    step(g,1);check(!truck.home&&truck.order.type==Act::Idle,"lost ownership should end collection");
    check(g.give(Group{truck.id},{Act::Mine,{},0,1})&&truck.home==other,"resume at an owned mine");
    std::cout<<"Engineer: legal targets, interruption, capture, repair, queues and power OK\n";
}
void traps(){
    auto ptr=battle();auto& g=*ptr;
    const P at{-14,-6};
    Id sapper=g.spawn(0,K::Sapper,at);g.find(sapper)->shot=50;
    check(g.use(sapper)&&!g.use(sapper)&&g.traps.size()==1,"sapper cooldown");
    check(g.mineVisible(0,g.traps[0])&&!g.mineVisible(1,g.traps[0]),"hidden trap");
    auto& scout=*g.find(g.spawn(1,K::Scout,{-4,-6}));scout.shot=50;
    check(g.use(scout.id)&&g.mineVisible(1,g.traps[0]),"scout detection");
    Id ally=g.spawn(0,K::Tank,at+P{1.7f,0}),foot=g.spawn(1,K::Rocket,at+P{-1.6f,0}),plane=g.spawn(1,K::Gunship,at);
    for(Id id:{ally,foot,plane})g.find(id)->shot=90;
    step(g,48);
    check(g.traps.size()==1,"allies/foot/air set off mine");
    auto& enemy=*g.find(g.spawn(1,K::Tank,at+P{0,1.1f}));enemy.shot=90;
    step(g,1);
    check(g.traps.empty()&&enemy.hp==enemy.spec().hp-460&&enemy.slowed>3.9f,"hostile vehicle did not trigger mine");
    for(Id id:{ally,foot,plane,sapper})check(g.find(id)&&g.find(id)->ratio()==1,"mine collateral damage");
    g.traps.push_back({sapper,0,{-8,-6},g.clock});
    auto e=g.spawn(1,K::Engineer,{-9,-6});step(g,1);
    check(g.find(e)&&g.traps.empty(),"mine clearing");
    g.find(sapper)->cooldown=0;
    for(int i=0;i<mineLimit;i++)g.traps.push_back({sapper,0,{float(i),-18},g.clock});
    check(!g.use(sapper)&&g.find(sapper)->cooldown==0,"mine limit");
    std::cout<<"Sapper: friendly safety, detection, arming, triggering, engineer clearing and limit OK\n";
}
void smokeAndMortar(){
    auto ptr=battle();auto& g=*ptr;
    Id mortar=g.spawn(0,K::Mortar,{-18,-6});
    auto& squad=*g.find(g.spawn(0,K::Rifle,{-9,-6}));
    auto& enemy=*g.find(g.spawn(1,K::Tank,{-5,-6}));
    for(auto& u:g.entities)u.shot=50;
    check(!g.use(mortar,{-16,-6})&&!g.use(mortar,{6,-6})&&g.use(mortar,{-8,-6}),"smoke annulus");
    check(squad.smoked&&enemy.smoked&&!g.find(mortar)->smoked,"smoke coverage");
    float hp=squad.hp;int dmg=enemy.directHit(squad);
    g.hit(squad.id,enemy.id,1,Hit::Cannon,enemy.payload(Hit::Cannon));
    check(hp-squad.hp==dmg&&dmg==17&&squad.incoming(Hit::HE,100)==151,"smoke protection preview");
    enemy.p={2,-6};step(g,1);check(!enemy.smoked,"left cloud remains protected");
    step(g,240);check(!squad.smoked&&g.smoke.empty(),"smoke expiry");
    auto& gun=*g.find(mortar);gun.shot=0;
    enemy.p={-16,-6};step(g,10);check(g.shots.empty(),"mortar minimum range");
    enemy.p={-6,-6};hp=enemy.hp;step(g,43);check(enemy.hp<hp,"mortar failed to fire");
    std::cout<<"Mortar: indirect damage, dead zone, both sides of smoke and expiry OK\n";
}
void specialists(){
    auto ptr=battle();auto& g=*ptr;
    auto& aa=*g.find(g.spawn(0,K::Skyguard,{-18,-6}));
    auto& target=*g.find(g.spawn(1,K::Bomber,{-3,-6}));target.shot=50;
    auto& tank=*g.find(g.spawn(1,K::Tank,{-13,-6}));tank.shot=50;
    check(!targets(aa.kind,tank.kind)&&!g.give(Group{aa.id},{Act::Attack,{},tank.id}),"anti-air ground targeting");
    step(g,10);check(g.shots.empty(),"normal anti-air range");
    check(g.use(aa.id)&&aa.doubleShot()&&aa.range()==15.5f,"bracing");
    int damage=aa.directHit(target);step(g,10);check(g.shots.size()==2,"paired missiles");
    step(g,14);check(target.spec().hp-target.hp==damage,"paired missile preview");
    check(g.give(Group{aa.id},{Act::Move,{-24,-6}})&&aa.skill==0&&!aa.doubleShot(),"shoulder brace release");
    auto& w=*g.find(g.spawn(0,K::Warden,{-19,-6}));
    Id b=g.spawn(1,K::Tank,{-10,-6}),c=g.spawn(1,K::Tank,{-7,-6}),d=g.spawn(1,K::Tank,{-4,-6});
    for(Id id:{b,c,d})g.find(id)->shot=90;
    check(g.use(w.id)&&tank.disarmed==4&&g.find(b)->disarmed==0,"pulse radius");
    check(g.give(Group{w.id},{Act::Attack,tank.p,tank.id}),"arc attack");
    step(g,5);
    check(tank.hp<g.find(b)->hp&&g.find(b)->hp<g.find(c)->hp&&g.find(c)->ratio()<1&&g.find(d)->ratio()==1,
          "three separate arc victims and falloff");
    check(tank.canCrush(w),"EMP should not remove crush");
    std::cout<<"Skyguard and Warden: double shot, arc falloff, EMP and counterplay OK\n";
}
}
int main(){
    try{
        harvest();territory();licensing();triage();escort();engineering();traps();smokeAndMortar();specialists();
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
}
