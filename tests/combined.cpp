#include "driver.hpp"
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

using namespace forge;
namespace {
int checks=0;
void require(bool condition,const std::string& what){
    if(!condition)throw std::runtime_error(what);
    checks++;
}
void step(Game& g,int frames=1){
    for(int i=0;i<frames;i++){g.tick();g.sounds.clear();}
}
void battle(bool joint,int difficulty){
    auto mem=std::make_unique<Game>(difficulty,true,false,joint);
    Game& g=*mem;
    TestPilot defense(0);defense.next=1300;defense.fortify=difficulty==2;
    if(!joint)g.use(1);
    auto& ai=g.brain;
    float shipyard=0,airfield=0,seaAt=0,airAt=0,firstShip=0,firstPlane=0;
    bool airAttack=false,seaAttack=false,gotRelay=false;
    for(int i=0;i<20*1200&&g.winner<0;i++){
        step(g);if(!joint)defense.decide(g,i,true,difficulty==2);
        if(!joint&&difficulty==2&&i%20==0){
            for(auto& post:g.entities)if(!post.side&&post.ready()){
                if(building(post.kind)&&post.ratio()<.93f&&!post.repair)g.repair(post.id);
                if(post.target&&post.cooldown==0&&braced(post.kind))g.use(post.id);
                if((post.kind==K::Factory||post.kind==K::Barracks)&&!post.hasRally)
                    g.rally(post.id,{-27,9});
            }
        }
        if(i%10)continue;
        if(!shipyard&&g.first(1,K::Shipyard))shipyard=g.clock;
        if(!airfield&&g.first(1,K::Airfield))airfield=g.clock;
        if(!firstShip&&ai.vessels)firstShip=g.clock;
        if(!firstPlane&&ai.planes)firstPlane=g.clock;
        if(!seaAt&&ai.seaOrders)seaAt=g.clock;
        if(!airAt&&ai.airOrders)airAt=g.clock;
        for(auto& u:g.entities)if(u.side&&u.lastFire>0){
            airAttack|=flying(u.kind);
            seaAttack|=ship(u.kind);
        }
        gotRelay|=g.controlled(1)>0;
        if(g.sides[1].cash<0)throw std::runtime_error("enemy went into debt");
    }
    std::cout<<(joint?"joint":"standard")<<" difficulty "<<difficulty<<" time "<<g.clock
        <<" winner "<<g.winner<<" power "<<g.sides[1].used<<"/"<<g.sides[1].power
        <<" land "<<ai.purchased<<" treasury "<<g.sides[1].cash<<" income "<<g.sides[1].earned
        <<" port/airfield "<<shipyard<<"/"<<airfield<<" ship/plane queue "<<firstShip<<"/"<<firstPlane
        <<" built "<<ai.vessels<<"/"<<ai.planes<<" orders "<<ai.seaOrders<<"/"<<ai.airOrders
        <<" first "<<seaAt<<"/"<<airAt<<" naval/air fire "<<seaAttack<<"/"<<airAttack<<" relay "<<gotRelay<<" transport missions "<<ai.landings<<"/"<<ai.airdrops<<"\n";
    if(!joint){
        require(ai.attacks>0&&ai.purchased>0&&gotRelay,"AI skipped land or supply operations");
        require(g.winner==1,"AI did not defeat a defensive-only player");
        // A decisive T1 push can end an ordinary match before a shipyard
        // is affordable. The joint matches below cover full combined arms
        // at every level. Check the paid reinforcements here as well.
        if(!shipyard||!airfield){
            require(g.clock<430,"failure to diversify in a long match");
            return;
        }
    }
    require(shipyard&&airfield&&seaAt&&airAt,"AI failed to field both military branches");
    require(ai.seaOrders>0&&ai.airOrders>0&&airAttack&&seaAttack,"AI failed to attack by sea and air");
    require(gotRelay,"AI failed to take a supply station");
    if(joint)require(ai.landings>0&&ai.airdrops>0,"AI skipped transport missions");
    else require(ai.vessels>0&&ai.planes>0,"AI never recruited ships and aircraft");
    require(g.winner==1,"AI did not defeat a defensive-only player");
}
void counters(){
    require(kinds==51&&armorCount==12&&damageKinds==22,"catalogue mismatch");
    std::array<int,kinds> registered{};
    for(int branch=0;branch<4;branch++)for(auto k:catalogue(branch,true)){
        require(album(k)==branch,"wrong branch");registered[ix(k)]++;
    }
    for(int i=0;i<kinds;i++){
        K k=K(i);
        require(registered[i]==1,"incomplete archive");
        for(bool active:{false,true})require(crushLevelFor(k,active)<crushThreshold(k),"invalid self-crush profile");
        for(int target=0;target<kinds;target++){
            auto a=rule(K(target)).armor;
            auto h=weaponFor(k,a);
            int dmg=baseHit(h,a,rawDamage(k,h));
            require(targets(k,K(target))==(dmg>0),"target filter disagrees with damage");
        }
    }
    require(targets(K::Interceptor,K::Bomber)&&!targets(K::Interceptor,K::Rifle),"fighter attacked ground");
    require(targets(K::Gunship,K::Tank)&&!targets(K::Tank,K::Gunship),"gunship vs tank");
    require(targets(K::Flak,K::Rifle)&&!targets(K::Flak,K::Tank),"flak auxiliary weapon");
    require(!targets(K::Cruiser,K::Sub)&&!targets(K::Sub,K::Rifle),"sub versus naval gun");
    require(targets(K::Seeker,K::Sub)&&targets(K::Frigate,K::Sub)&&!targets(K::Bomber,K::Sub),"anti-sub armament");
    require(weaponFor(K::Frigate,Armor::Submerged)==Hit::Depth&&weaponFor(K::Frigate,Armor::Hull)==Hit::AntiShip,"frigate weapons");
    require(weaponFor(K::Cutter,Armor::Cloth)==Hit::Auto&&weaponFor(K::Cutter,Armor::Air)==Hit::Flak,"cutter weapons");
    require(baseHit(Hit::Torpedo,Armor::Hull,100)>baseHit(Hit::Torpedo,Armor::Boat,100),"torpedo counter");
    require(baseHit(Hit::Flak,Armor::Air,100)>baseHit(Hit::Flak,Armor::ArmoredAir,100),"flak counter");
    require(baseHit(Hit::Missile,Armor::ArmoredAir,100)>baseHit(Hit::Missile,Armor::Air,100),"AA missile counter");
    auto mem=std::make_unique<Game>(-1,false);auto& g=*mem;
    Id helicopter=g.spawn(0,K::Gunship,{-10,-4});
    Id sam=g.spawn(1,K::Sam,{3,-5});
    auto& h=*g.find(helicopter);
    float hp=h.hp;
    require(g.use(h.id),"flares unavailable");
    auto& launcher=*g.find(sam);
    const int preview=launcher.directHit(h);
    require(preview==baseHit(Hit::Missile,Armor::ArmoredAir,rule(K::Sam).baseDamage,.25f),"flare preview");
    g.hit(helicopter,sam,1,Hit::Missile,launcher.payload(Hit::Missile));
    require(hp-h.hp==preview,"displayed and applied damage differ");
    hp=h.hp;
    g.hit(helicopter,sam,1,Hit::Missile,200);
    require(hp-h.hp==baseHit(Hit::Missile,Armor::ArmoredAir,200,.25f),"flare reduction");
    hp=h.hp;g.hit(helicopter,sam,1,Hit::Flak,100);
    require(hp-h.hp==baseHit(Hit::Flak,Armor::ArmoredAir,100),"flares stopped flak");
    hp=h.hp;g.hit(helicopter,sam,1,Hit::Cannon,2000);g.damageArea(sam,1,h.p,Hit::Bomb,2000,8);
    require(hp==h.hp,"surface weapons damaged aircraft");
    Id tank=g.spawn(0,K::Tank,{-17,0}),jet=g.spawn(1,K::Interceptor,{-17,0});
    hp=g.find(tank)->hp;
    g.damageArea(helicopter,0,{-17,0},Hit::Bomb,1000,4);
    require(g.find(tank)&&hp-g.find(tank)->hp==baseHit(Hit::Bomb,rule(K::Tank).armor,1000,.5f)&&g.find(jet),"allied bomb splash or layer mismatch");
    require(!g.find(tank)->canCrush(*g.find(jet))&&!g.find(jet)->canCrush(*g.find(tank)),"cross-layer crush");
    require(!g.give(Group{tank,helicopter},{Act::Attack,{-17,0},jet}),"invalid attack accepted");
    Id aa=g.spawn(0,K::Flak,{-22,1});
    require(g.give(Group{tank,helicopter,aa},{Act::Attack,{-17,0},jet})==1,"mixed selection attack filtering");
    require(g.use(aa)&&g.find(aa)->range()==15,"deployed AA range");
    require(g.give(Group{aa},{Act::Move,{-28,4}})&&g.find(aa)->skill<=0,"AA did not fold legs");
}
void visibility(){
    for(bool fog:{true,false}){
        auto mem=std::make_unique<Game>(-1,fog);auto& g=*mem;
        Id sub=g.spawn(1,K::Sub,{-55,-39}),cruiser=g.spawn(0,K::Cruiser,{-63,-39});
        auto& hull=*g.find(sub);g.visibility();
        require(g.visible(hull.p)&&!g.shown(hull),"plain sight countered stealth");
        require(!g.eligible(*g.find(cruiser),hull),"cruiser targeted a submerged boat");
        Id frigate=g.spawn(0,K::Frigate,{-76,-39});g.visibility();
        require(!g.shown(hull),"passive sonar exceeded 15");
        require(g.use(frigate)&&g.shown(hull)&&hull.marked>0,"active sonar did not mark contact");
        require(g.use(sub)&&g.shown(hull)&&hull.silenced(),"silent running overrode active sonar");
        g.find(frigate)->p={-76,-9};g.visibility();
        require(!g.shown(hull),"sensor moved away without losing contact");
        Id seeker=g.spawn(0,K::Seeker,{-55,-25});g.visibility();
        require(g.eligible(*g.find(seeker),hull),"air sonar failed");
        require(!g.military(0).empty()&&g.give(Group{seeker},{Act::Attack,hull.p,sub}),"cannot assign depth charge");
        step(g,58);
        require(!g.find(sub)||hull.ratio()<1,"depth charge had no effect");
    }
}
void airSupport(){
    auto mem=std::make_unique<Game>(-1,false);auto& g=*mem;
    Id seeker=g.spawn(0,K::Seeker,{4,-2}),bomber=g.spawn(0,K::Bomber,{5,2});
    Id plant=g.spawn(1,K::Plant,{16,5}),defense=g.spawn(1,K::Sam,{13,-2}),rocket=g.spawn(1,K::Rocket,{10,2});
    Id aa=g.spawn(1,K::Flak,{9,-4}),tank=g.spawn(1,K::Tank,{24,3});
    g.refresh();
    require(g.use(seeker)&&g.find(aa)->silenced()&&g.find(defense)->silenced(),"EMP missed air defense");
    require(!g.find(plant)->silenced()&&!g.find(rocket)->silenced()&&!g.find(tank)->silenced(),"EMP damaged invalid targets");
    require(!g.use(aa),"deployed disabled flak");
    require(!g.use(bomber,{28,14})&&g.use(bomber,{16,5}),"bomb release range");
    require(!g.use(bomber,{16,5}),"cooldown bypass");
    float hp=g.find(plant)->hp;
    step(g,9);require(g.find(plant)->hp==hp,"bomb instant impact");
    step(g,57);
    require(!g.find(plant)||g.find(plant)->hp<hp-600,"bomb salvo missed factory");
    require(g.find(bomber)->ratio()==1&&g.find(seeker)->ratio()==1,"disabled air defenses fired");
    step(g,49);require(g.find(aa)->lastFire>4,"flak did not resume after EMP");
    require(!g.find(seeker)||g.find(seeker)->ratio()<1||!g.find(bomber)||g.find(bomber)->ratio()<1,"air defenses never damaged aircraft");
}
void transportOperations(){
    for(auto kind:{K::Lander,K::Lift}){
        auto mem=std::make_unique<Game>(-1,true,false,true);auto& g=*mem;
        int original=g.sides[0].pop;
        auto& ferry=*g.first(0,kind);
        auto& passenger=*g.first(0,K::Rifle);
        passenger.hp=94;passenger.killValue=270;
        auto* tank=g.first(0,K::Tank);
        Group soldiers;
        for(auto& u:g.entities)if(u.alive&&!u.side&&plane(u.kind)==Layer::Ground)soldiers.push_back(u.id);
        int n=g.board(soldiers,ferry.id);
        std::cout<<"boarding "<<ix(kind)<<" accepted "<<n<<" reserved "<<g.reservedSeats(ferry)<<"\n";
        require(n==(kind==K::Lander?4:3),"passenger class/slot limit");
        require(!g.board(soldiers,ferry.id),"overbooked transport");
        for(int j=0;j<500&&g.reservedSeats(ferry);j++)step(g);
        std::cout<<"  embarked "<<ferry.passengers.size()<<" at "<<g.clock<<"s, seats "<<ferry.occupied<<" position "<<ferry.p.x<<","<<ferry.p.z<<"\n";
        require(int(ferry.passengers.size())==n,"embarkation stalled");
        require(g.sides[0].pop==original,"embarking freed population");
        require(kind!=K::Lift||g.find(tank->id),"airlifted a tank");
        if(kind==K::Lander){require(ferry.occupied==8,"vehicle points");require(!g.use(ferry.id,{0,0}),"ship landed inland");}
        require(!g.use(ferry.id,{0,-54}),"transport landed offshore");
        P beach=kind==K::Lift?P{-6,-13}:P{-23,-29};
        auto point=g.landing(kind,beach);
        require(point.valid()&&g.use(ferry.id,beach),"legal destination rejected");
        auto carried=ferry.passengers;
        for(int i=0;i<700&&!ferry.passengers.empty();i++){
            step(g);
            if(kind==K::Lander&&!g.water.pass(ferry.p))throw std::runtime_error("landing craft left sea");
        }
        std::cout<<"  arrival "<<g.clock<<"s, remaining "<<ferry.passengers.size()<<" point "<<point.ground.x<<","<<point.ground.z<<"\n";
        require(ferry.passengers.empty()&&ferry.cooldown>0,"passengers did not disembark");
        for(Id id:carried){
            auto* v=g.find(id);
            require(v&&g.grid.pass(v->p)&&close(v->p,point.ground,6.5f),"passenger stranded or lost");
        }
        require(passenger.hp==94&&passenger.killValue==270&&passenger.stars()==1&&g.sides[0].pop==original,"transport altered unit attributes");
        if(kind==K::Lift){
            require(g.board(carried,ferry.id)==int(carried.size()),"re-embarking denied");
            step(g,65);require(ferry.passengers.size()==carried.size(),"second boarding");
            int before=g.sides[0].pop;
            g.hit(ferry.id,g.first(1,K::Sam)->id,1,Hit::Missile,20000);
            step(g);
            require(!g.find(passenger.id)&&!passenger.carrier&&passenger.hp==0,"passenger survived transport loss");
            require(g.sides[0].pop==before-n-1&&g.sides[0].losses==n+1&&g.sides[1].kills==n+1,"passenger loss accounting");
        }
    }
}
void cancelBoarding(){
    for(auto k:{K::Lander,K::Lift}){
        auto mem=std::make_unique<Game>(-1,true,false,true);auto& g=*mem;
        auto& ferry=*g.first(0,k);
        auto& rifle=*g.first(0,K::Rifle);
        Group squad{rifle.id};
        require(g.board(squad,ferry.id)==1,"first transport booking failed");
        require(g.reservedSeats(ferry)==1&&!g.board(squad,ferry.id),"duplicate transport booking");
        require(g.give(Group{ferry.id},{Act::Move,{-66,35}})==1,"cannot redirect carrier");
        step(g,3);
        require(!g.reservedSeats(ferry)&&!ferry.occupied&&rifle.order.type!=Act::Board,"redirected ferry kept reservation");
        require(g.board(squad,ferry.id)==1,"cannot board a redirected carrier");
        require(g.give(squad,{Act::Move,{-21,10}})==1,"cannot cancel boarding");
        step(g,3);
        require(!g.reservedSeats(ferry)&&!ferry.occupied&&rifle.alive,"redirected unit kept reservation");
    }
}
void embarkAcrossCoasts(){
    // Move an empty carrier to the shore or fly inland to collect a full
    // squad. Keep the other team idle and far enough away for a clean test.
    constexpr P coasts[]={{-78,5},{-42,-51},{-22,-45},{-20,45},{-53,44},{0,-53},{-67,-32},{-56,18}};
    for(K k:{K::Lander,K::Lift})for(auto startPoint:coasts){
        auto mem=std::make_unique<Game>(-1,true);auto& g=*mem;
        auto p=k==K::Lift?startPoint:g.water.nearest(startPoint);
        require(p!=World::invalid,"no navigable sea for boarding test");
        auto id=g.spawn(0,k,p);
        auto& ferry=*g.find(id);
        Group squad;
        for(auto& u:g.entities)if(!u.side&&infantry(u.kind))squad.push_back(u.id);
        if(k==K::Lander){
            squad.push_back(g.spawn(0,K::Rifle,{-29,16}));
            squad.push_back(g.spawn(0,K::Rocket,{-30,17}));
        }
        g.refresh();
        auto count=g.board(squad,id);
        require(count==capacity(k),"failed to reserve full squad at "+std::to_string(int(p.x))+","+std::to_string(int(p.z)));
        for(int i=0;i<1100&&g.reservedSeats(ferry);i++)step(g);
        if(ferry.occupied!=capacity(k)){
            std::cerr<<ix(k)<<" start "<<p.x<<","<<p.z<<" end "<<ferry.p.x<<","<<ferry.p.z<<" loaded "<<ferry.occupied<<" remaining "<<g.reservedSeats(ferry)<<"\n";
            for(auto i:squad)if(auto* v=g.find(i))std::cerr<<"   troop "<<i<<" at "<<v->p.x<<","<<v->p.z<<" order "<<int(v->order.type)<<" dest "<<v->order.dest.x<<","<<v->order.dest.z<<"\n";
        }
        require(ferry.occupied==capacity(k),"full infantry squad could not embark");
        require(g.use(id,{-23,-29}),"full transport could not depart");
        for(int i=0;i<1250&&ferry.occupied;i++)step(g);
        require(!ferry.occupied&&g.lastLanding.size()==squad.size(),"incomplete beach landing");
    }
}
void patrols(){
    {
        auto mem=std::make_unique<Game>(-1,true);auto& g=*mem;
        Id sub=g.spawn(0,K::Sub,{-61,-40});
        Id cruiser=g.spawn(1,K::Cruiser,{-50,-40});
        g.visibility();
        require(!g.hasIntel(1,*g.find(sub))&&g.hasIntel(0,*g.find(cruiser)),"symmetric fog/stealth");
        require(g.give(Group{sub},{Act::Attack,g.find(cruiser)->p,cruiser})==1,"torpedo order");
        step(g,3);
        require(g.find(sub)->exposed>4&&g.hasIntel(1,*g.find(sub)),"sub didn't surface after firing");
        require(!g.shots.empty()&&g.shots[0].ammo==Hit::Torpedo,"no torpedo in flight");
        require(g.use(sub)&&!g.hasIntel(1,*g.find(sub)),"failed to dive");
        step(g,110);
        require(g.find(cruiser)->hp==rule(K::Cruiser).hp-baseHit(Hit::Torpedo,Armor::Hull,241),"torpedo damage or silent-running extra shot");
        require(!g.torpedoLine({-39,-48},{-31,-42})&&!g.torpedoLine({-58,0},{58,0}),"torpedo crossed reef or land");
        require(g.torpedoLine({-59,-40},{-50,-40}),"open sea blocked");
        auto* scout=g.first(1,K::Scout);scout->p={-49,-34};g.use(scout->id);
        require(!g.hasIntel(1,*g.find(sub)),"ground radar countered submerged boat");
        scout->p=start[1];g.visibility();
        require(!g.hasIntel(1,*g.first(0,K::Tank)),"AI can see unseen armour");
    }
    {
        auto mem=std::make_unique<Game>(-1,false);auto& g=*mem;
        Id cruiser=g.spawn(0,K::Cruiser,{-11,-43});
        Id target=g.spawn(1,K::Barracks,{-11,-25});
        Id planeAbove=g.spawn(1,K::Interceptor,{-11,-25});
        Id ally=g.spawn(0,K::Scout,{-14,-25});
        g.refresh();g.begin();
        require(!g.use(cruiser,{-11,-38})&&!g.use(cruiser,{-11,-10}),"impossible naval salvo");
        require(g.use(cruiser,{-11,-25}),"shore bombardment denied");
        int fired=0;float prev=-1;
        for(int i=0;i<78;i++){
            step(g);
            float firedAt=g.find(cruiser)->lastFire;
            if(firedAt>prev){prev=firedAt;fired++;}
        }
        require(fired==3&&g.find(target)&&g.find(target)->hp<550,"three-shell shore barrage");
        require(g.find(planeAbove)->ratio()==1&&g.find(ally)&&g.find(ally)->ratio()<1,"naval splash must hit nearby friendly ground forces only");
        require(g.tension.mood!=Mood::Build,"shore bombardment did not heat up soundtrack");
    }
    {
        auto mem=std::make_unique<Game>(-1,true);auto& g=*mem;
        auto* ferry=g.find(g.spawn(0,K::Lander,{-5,46}));ferry->hp-=150;
        auto* red=g.find(g.spawn(1,K::Lander,{5,46}));
        g.begin();step(g,140);
        require(!g.relays[1].contested&&!g.controlled(0)&&!g.controlled(1),"ships must not automatically control stations");
        Id blueTech=g.spawn(0,K::Engineer,{-4,46}),redTech=g.spawn(1,K::Engineer,{4,46});
        require(g.use(blueTech,relaySites[1])&&g.use(redTech,relaySites[1]),"station task");
        step(g,35);require(g.relays[1].contested,"opposing engineers should contest");
        g.give(Group{redTech},{Act::Move,{17,47}});red->p={19,47};step(g,75);
        require(!g.controlled(0),"instant capture");
        step(g,61);
        require(g.controlled(0)==1&&ferry->hp>rule(ferry->kind).hp-150&&g.sides[0].seaIncome==500,"supply, repairs or income missing");
        red->p={5,46};step(g,105);
        require(g.sides[0].seaIncome==530,"healthy station stopped producing");
        ferry->p={-15,45};require(g.use(redTech,relaySites[1]),"retake order");step(g,225);
        require(g.controlled(1)==1&&g.controlled(0)==0,"supply station cannot be recaptured");
    }
    {
        auto mem=std::make_unique<Game>(-1,false);auto& g=*mem;
        Id dock=g.spawn(0,K::Shipyard,portSites[0]);
        Id runway=g.spawn(0,K::Airfield,{-36,19});
        Id flak=g.spawn(0,K::Sam,{-29,17});
        Id invader=g.spawn(1,K::Interceptor,{-18,19});
        Id shipId=g.spawn(0,K::Cutter,{-71,12});
        Id planeId=g.spawn(0,K::Interceptor,{-44,19});
        g.find(shipId)->hp-=120;g.find(planeId)->hp-=120;
        g.refresh();g.begin();step(g,22);
        require(!g.sides[0].online()&&g.find(flak)->lastFire<0&&g.find(invader)->ratio()==1,"unpowered SAM fired");
        require(g.find(shipId)->hp==495&&g.find(planeId)->hp==345,"unpowered dock repaired fleet");
        g.spawn(0,K::Plant,{-45,11});g.refresh();step(g,30);
        require(g.sides[0].online()&&g.find(flak)->lastFire>0&&g.find(invader)->ratio()<1,"SAM never engaged");
        require(g.find(shipId)->hp>495&&g.find(planeId)->hp>345,"repairs missing");
        g.rally(dock,{-71,26});g.rally(runway,{-60,9});
        require(g.train(0,K::Frigate)&&g.train(0,K::Lift),"cannot recruit naval/air units");
        step(g,313);
        auto* shipUnit=g.first(0,K::Frigate);auto* lift=g.first(0,K::Lift);
        require(shipUnit&&g.water.pass(shipUnit->p)&&close(shipUnit->p,{-71,26},3.1f),"ship rally");
        require(lift&&lift->altitude>4&&close(lift->p,{-60,9},1.4f),"airfield rally or takeoff");
    }
}
void routes(){
    auto mem=std::make_unique<Game>(-1,true,false,true);
    auto& g=*mem;
    for(auto& v:g.entities){
        if(flying(v.kind))continue;
        if(!building(v.kind)){
            require(g.map(v.kind).pass(v.p),"mobile unit on blocked tile "+std::to_string(ix(v.kind)));
            continue;
        }
        auto warning=g.site(v.side,v.kind,v.p,v.id);
        require(warning.empty(),"invalid starting footprint for kind "+std::to_string(ix(v.kind)));
    }
    Group navy;
    // The F5 harbour contains four warships and an empty landing craft.
    // Only the F9 opening includes the tier 2 tender and tier 3 carrier.
    for(K k:{K::Cutter,K::Frigate,K::Cruiser,K::Sub}){
        require(g.first(0,k)!=nullptr,"missing starting ship "+std::to_string(ix(k)));
        navy.push_back(g.first(0,k)->id);
    }
    require(g.give(navy,{Act::Move,relaySites[0]})==4,"fleet did not accept northern objective");
    require(g.use(g.spawn(0,K::Engineer,{-27,7}),relaySites[0]),"order engineer to sea");
    auto* plane0=g.first(0,K::Interceptor);
    require(g.give(Group{plane0->id},{Act::Move,{10,-53}})==1,"air crossing failed");
    bool crossedSea=false,crossedCoast=false;
    float arrival=0;
    for(int n=0;n<900;n++){
        step(g);
        for(auto id:navy){
            auto* hull=g.find(id);
            if(!hull||!g.water.pass(hull->p))throw std::runtime_error("ship grounded while rounding island");
        }
        if(inland(plane0->p)<0)crossedSea=true;
        if(inland(plane0->p)>8)crossedCoast=true;
        if(!arrival&&g.controlled(0))arrival=g.clock;
    }
    std::cout<<"blue fleet reached north at "<<arrival<<"s, income "<<g.sides[0].seaIncome<<" final distances";
    for(auto id:navy)std::cout<<" "<<dist(g.find(id)->p,relaySites[0]);
    std::cout<<"\n";
    require(crossedSea&&crossedCoast&&close(plane0->p,{10,-53},1),"interceptor failed to cross island and water");
    require(g.sides[0].seaIncome>=530&&g.controlled(0)==1,"no passive sea income");
    for(auto id:navy)require(close(g.find(id)->p,relaySites[0],9),"ship did not reach northern supply station");
}
}
int main(){
    try{
        for(bool joint:{false,true})for(int d=0;d<3;++d)battle(joint,d);
        routes();counters();visibility();airSupport();transportOperations();cancelBoarding();embarkAcrossCoasts();patrols();
        std::cout<<"combined arms checks: "<<checks<<" OK\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}
}
