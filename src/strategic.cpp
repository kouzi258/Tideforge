#include "game.hpp"
#include <stdexcept>
namespace forge {
bool Game::built(int side,K kind)const{
    for(const auto& e:entities)if(e.under(side)&&e.kind==kind&&e.ready())return true;
    return false;
}
// Mission limits live in the simulation so keyboard orders, queue repeats,
// construction plans and captured production lines follow the same rules.
// Existing ships can use their weapons even if no replacements are available.
const wchar_t* Game::restriction(int side,K k)const{
    if(!arena.north)return nullptr;
    if(superweapon(k))return L"本关所有阵营禁用超级武器";
    if(side!=0)return nullptr;
    if(k==K::Carrier)return L"航母由舰队配发，本关无法补造";
    // A positive list keeps new arena unlocks from leaking into chapter 1.
    switch(k){
        case K::Base:case K::Plant:case K::Refinery:case K::Barracks:case K::Factory:
        case K::Shipyard:case K::Airfield:case K::Depot:case K::Academy:
        case K::Wall:case K::Turret:case K::Sam:case K::Bastion:
        case K::Rifle:case K::Rocket:case K::Medic:case K::Engineer:case K::Skyguard:case K::Marksman:
        case K::Scout:case K::Tank:case K::Flak:case K::Hauler:case K::Gun:case K::Mechanic:
        case K::Cutter:case K::Frigate:case K::Lander:case K::Sub:case K::Tender:
        case K::Interceptor:case K::Gunship:case K::Lift:case K::Mariner:
        case K::Station:case K::House:case K::None:return nullptr;
        case K::MCV:return L"本关只可接管北港，不能增造基地车";
        case K::Lab:return L"本关未开放战略科技";
        default:return L"本关未配发该装备，研究所无法解锁";
    }
}
int Game::technology(int side)const{
    if(blitz)return 3;
    return !built(side,K::Academy)?1:!restriction(side,K::Lab)&&built(side,K::Lab)?3:2;
}
K Game::missing(int side,K kind)const{
    if(blitz)return K::None;
    for(K need:prerequisites(kind))if(need!=K::None&&!built(side,need))return need;
    return K::None;
}
// Orders are paid in full when placed, including queued units behind a
// different job. Release only invalid jobs, preserving unrelated progress.
void Game::checkQueues(){
    int refunds[2]{};
    for(auto& b:entities)if(b.alive&&building(b.kind)&&!b.queue.empty()){
        std::erase_if(b.queue,[&](const Work& w){
            if(w.receipt<0||(!restriction(b.side,w.kind)&&missing(b.side,w.kind)==K::None))return false;
            refunds[b.side]+=rule(w.kind).cost;
            return true;
        });
    }
    for(int s=0;s<2;s++)if(refunds[s]){
        sides[s].cash+=refunds[s];sides[s].spent-=refunds[s];
        if(!s){cue(Cue::Credit);notify(L"前置设施失效  ·  订单全额退回",2,5);}
    }
}
bool Game::powered(const Entity& u)const{
    return u.ready()&&!u.silenced()&&account(u).online()&&(!superweapon(u.kind)||(!restriction(u.side,u.kind)&&missing(u.side,u.kind)==K::None));
}
const Beacon* Game::pending(Id id)const{
    for(auto& b:missions)if(b.source==id)return &b;
    return nullptr;
}
std::wstring Game::strategicStatus(const Entity& u)const{
    if(auto* why=restriction(u.side,u.kind))return why;
    if(!u.ready())return L"部署中";
    if(auto k=missing(u.side,u.kind);k!=K::None)return std::wstring(L"缺")+roster(u.side,k).shortName;
    if(!account(u).online())return L"缺电暂停";
    if(u.silenced())return L"电磁封锁";
    if(pending(u.id))return L"引导中";
    if(u.cooldown<=0)return L"可发射";
    return u.cooldown<cooldowns[ix(u.kind)]*.12f?L"即将就绪":L"充能中";
}
bool Game::scanned(int side,P p)const{
    if(inProtocol(side,ProtocolId::Survey,p)||inProtocol(side,ProtocolId::Flare,p))return true;
    for(const auto& s:scans)if(s.side==side&&close(s.p,p,blastRadius(s.kind)))return true;
    return false;
}
bool Game::launch(Entity& u,P target){
    auto fail=[&](std::wstring text){
        if(!u.side){notify(std::move(text),2);cue(Cue::Reject);}
        return false;
    };
    if(auto* why=restriction(u.side,u.kind))return fail(why);
    if(!arena.inside(target))return fail(L"请在战区内指定位置");
    const auto k=u.kind;
    if(u.silenced()||u.cooldown>0||(superweapon(k)&&(!powered(u)||pending(u.id))))
        return fail(superweapon(k)?strategicStatus(u):L"预警机正在冷却或受封锁");
    if(k==K::Sentinel){
        u.skill=skillSeconds[ix(k)];u.cooldown=cooldowns[ix(k)];
        scans.push_back({u.id,u.side,k,target,clock,u.skill,false,u.wing()});
        if(u.wing()){
            // Follow the mobile contact nearest the cursor. The enemy sees
            // the emitting plane as long as the tracking link is active.
            float best=blastRadius(k);
            for(auto& foe:entities)if(foe.ready()&&foe.side!=u.side&&!building(foe.kind)&&!foe.hiddenSub()){
                float d=dist(foe.p,target);if(d>best)continue;
                scans.back().tracked=foe.id;best=d;
            }
            u.marked=std::max(u.marked,u.skill);
        }else effects.push_back({Fx::Scan,target,target,clock,u.skill,u.side,blastRadius(k)});
        visibility();cue(Cue::Sonar,u.p);
        if(!u.side)notify(L"远程扫描  ·  区域视野已接通",1);
    }else{
        missions.push_back({u.id,u.side,k,target,clock,warnTime(k),false,u.wing()});
        u.cooldown=cooldowns[ix(k)];
        ++launches[u.side];
        cue(u.wing()?Cue::Surge:Cue::Charge,target);cue(Cue::Siren,target,.84f);
        if(u.side)tension.baseAlarm=std::max(tension.baseAlarm,warnTime(k));
        if(!u.side)notify(L"已锁定  ·  "+std::wstring(u.spec().name)+L" 正在引导",1,warnTime(k));
    }
    started=true;
    return true;
}
void Game::orbitalImpact(Id source,int side,P p,bool own,int piece){
    const float radius=piece<0?blastRadius(K::Orbital):Rain::radius(piece);
    const int power=Rain::power(piece);
    auto strike=[&](Entity& u){
        if(!u.alive||u.gap(p)>radius)return;
        // A headquarters is wider than the space between shock fronts.
        // Resolve a stationary footprint in its nearest sector just once.
        if(piece>=0&&building(u.kind)){
            P centre=p-Rain::offset(piece);
            if(Rain::sector(u.p-centre)!=piece)return;
        }
        if(!own&&u.side==side){
            if(piece<0&&(vehicle(u.kind)||infantry(u.kind)))u.shield=std::max(u.shield,5.f);
            return;
        }
        float amount=Rain::falloff(u.gap(p),radius);
        if(own){if(u.side==side)applyHit(u,source,side,Hit::Orbital,power,amount);}
        else hit(u.id,source,side,Hit::Orbital,power,amount);
    };
    for(auto& u:entities)strike(u);
    if(!own)for(auto* group:{&relays,&houses})for(auto& post:*group)strike(post);
    if(piece>=0){
        effects.push_back({Fx::Airburst,p,p,clock,piece?1.4f:1.9f,side,radius});
        cue(Cue::Rainfall,p,piece?.48f:1.15f);
    }
}
void Game::strategicStep(){
    std::erase_if(scans,[&](Beacon& s){
        if(clock-s.start>=s.duration)return true;
        if(s.wing){
            auto* plane=find(s.source);
            if(!plane||plane->silenced())return true;
            if(auto* t=find(s.tracked);t&&t->side!=s.side&&!t->hiddenSub())s.p=t->p;
            else s.tracked=0;
        }
        return false;
    });
    std::erase_if(missions,[&](const Beacon& b){
        if(dirty)refresh();
        auto* gun=find(b.source);
        if(!gun||gun->side!=b.side||!powered(*gun)){
            notify((b.side?L"敌方":L"己方")+std::wstring(rule(b.kind,b.wing?Faction::Gale:Faction::Seawall).name)+L"  引导被打断",b.side?1:2,4);
            if(gun&&gun->side==b.side)gun->cooldown=cooldowns[ix(b.kind)]*.5f;
            return true;
        }
        if(clock+.001f<b.start+b.duration)return false;
        const float radius=blastRadius(b.kind);
        bool beam=b.kind==K::Orbital;
        Fx kind=beam?(b.wing?Fx::Shards:Fx::Beam):(b.wing?Fx::Disrupt:Fx::Shock);
        effects.push_back({kind,b.p,b.p,clock,beam?2.6f:2.15f,b.side,radius});
        gun->lastFire=clock;
        if(beam){
            const bool own=b.exhibition&&b.side==1&&impossible();
            if(b.wing){
                // The remaining bodies are in flight. A destroyed launcher
                // cannot stop them, but a moving army can leave the ring.
                orbitalImpact(b.source,b.side,b.p,own,0);
                rains.push_back({b.source,b.side,b.p,clock,own,1});
            }else{
                cue(Cue::Beam,b.p,1.13f);
                orbitalImpact(b.source,b.side,b.p,own);
            }
        }else{
            cue(b.wing?Cue::Surge:Cue::Shock,b.p,1.13f);
            for(auto& u:entities)if(u.alive&&u.gap(b.p)<=radius){
                if(u.side==b.side){
                    if(!b.wing){u.disarmed=0;u.slowed=0;u.rooted=0;}
                    else if(!building(u.kind)&&militaryUnit(u.kind))u.stimulant=std::max(u.stimulant,9.f);
                }else if(!infantry(u.kind)){
                    float duration=b.wing?9.f:14.f;
                    u.disarmed=std::max(u.disarmed,duration);
                    if(!building(u.kind))u.slowed=std::max(u.slowed,duration);
                }
            }
        }
        return true;
    });
    std::erase_if(rains,[&](Rain& r){
        while(r.next<Rain::pieces&&clock+.001f>=r.start+Rain::delay(r.next)){
            orbitalImpact(r.source,r.side,r.p+Rain::offset(r.next),r.own,r.next);
            ++r.next;
        }
        return r.next>=Rain::pieces;
    });
}
bool Game::maintainSupport(Entity& u){
    if(u.order.type==Act::Follow){
        auto* ally=find(u.order.target);
        if(!ally||ally->side!=u.side||!assists(u.kind,ally->kind)){
            dispatch(u);return true;
        }
        u.order.dest=ally->p;
        if(!close(u.p,ally->p,serviceRange(u.kind)*.61f))travel(u,ally->p,true);
        else u.path.clear();
        return true;
    }
    if(u.kind!=K::Medic||!engagesOnRoute(u.order.type))return false;
    // Stay with engaged infantry on attack-move. A plain move remains a
    // direct player override, even if a wounded squad is standing nearby.
    for(const auto& v:entities)if(v.alive&&v.side==u.side&&v.id!=u.id&&infantry(v.kind)&&
            v.spec().hit!=Hit::None&&close(u.p,v.p,aidRadius-.3f)&&
            (clock-v.lastFire<1.45f||(v.ratio()<1&&clock-v.lastHit<2.2f))){
        u.path.clear();return true;
    }
    return false;
}
void Game::service(Entity& u){
    if(u.silenced()||frame%10!=0)return;
    bool medic=u.kind==K::Medic,land=u.kind==K::Mechanic;
    bool boosted=!medic&&u.skill>0;
    if(boosted&&u.wing()&&u.hp<.25f*u.maxHealth())boosted=false;
    float radius=serviceRange(u.kind);
    std::vector<Entity*> targets;
    for(auto& v:entities)if(v.ready()&&v.side==u.side&&v.id!=u.id&&
        (v.ratio()<1||(boosted&&!u.wing()&&(v.slowed>0||v.disarmed>0||v.marked>0)))&&
        assists(u.kind,v.kind)&&close(u.p,v.p,radius))targets.push_back(&v);
    std::stable_sort(targets.begin(),targets.end(),[](auto* a,auto* b){return a->ratio()<b->ratio();});
    int limit=std::min(int(targets.size()),boosted?3:1);
    for(int i=0;i<limit;++i){
        auto& v=*targets[i];
        float amount=medic?5.f:(land?8.f:10.f)*(boosted?2.f:1.f);
        if(boosted&&u.wing()){
            // Gale repair crews exchange their own plating for an immediate
            // combat reset. They always retain enough hull to retreat.
            float bonus=std::min({amount*.62f,v.maxHealth()-v.hp,u.hp-u.maxHealth()*.2f});
            if(bonus>0){u.hp-=bonus;amount+=bonus;v.shot=std::max(0.f,v.shot-.22f);}
        }
        if(boosted&&!u.wing()){v.disarmed=std::max(0.f,v.disarmed-.75f);v.slowed=v.marked=0;}
        v.hp=std::min(float(v.maxHealth()),v.hp+amount);
        if(i==0)u.turret=angle(v.p-u.p);
        if(medic&&u.order.type!=Act::Move){
            u.work=.5f;u.yaw=u.turret;
        }
        const P at=medic?u.p+aim(u.turret)*(u.kneeling()?.98f:.83f)+aim(u.turret-pi/2)*.13f:u.p;
        effects.push_back({Fx::RepairLink,at,v.p,clock,.5f,u.side,1,medic?(u.kneeling()?.73f:1.09f):u.top()*.75f,v.top()*.68f});
        effects.push_back({Fx::Heal,v.p,v.p,clock,.52f,u.side,1,v.top()});
    }
}

// Extend both prebuilt openings symmetrically, using legal footprints even
// on the smaller map where the available land is tight.
void Game::prepareArsenal(){
    auto addPair=[&](K k,P anchor){
        P home=arena.home(0,anchor);
        for(int r=0;r<=40;++r)for(int z=-r;z<=r;++z)for(int x=-r;x<=r;++x){
            if(std::max(std::abs(x),std::abs(z))!=r)continue;
            P p=home+P{float(x),float(z)};
            if(!arena.inside(p))continue;
            if(blitz){
                if(!flying(k)&&!ship(k)&&!building(k)&&offshore(p))continue;
                // No enemy can already be inside a gun's range at tick 0.
                if(!arena.large&&p.x>(k==K::Bombard?-43.f:building(k)?-17.f:-16.f))continue;
            }
            if(building(k)){
                if(!site(0,k,p).empty()||!site(1,k,p*(-1)).empty())continue;
            }else{
                if(!flying(k)&&(!map(k).pass(p)||!map(k).pass(p*(-1))))continue;
                bool blocked=false;
                for(auto& e:entities)if(building(e.kind)||plane(k)==plane(e.kind)){
                    if(building(e.kind)){
                        const float clearance=collider(k)+.7f;
                        if(std::abs(p.x-e.p.x)<e.spec().width*.5f+clearance&&
                           std::abs(p.z-e.p.z)<e.spec().depth*.5f+clearance){blocked=true;break;}
                    }else if(close(e.p,p,collider(k)+collider(e.kind)+.57f)){blocked=true;break;}
                }
                if(blocked)continue;
            }
            for(int s=0;s<2;s++){
                auto id=spawn(s,k,s?p*(-1):p);
                if(superweapon(k))find(id)->cooldown=blitz?(k==K::Pulse?48.f:75.f):0.f;
            }
            refresh();visibility();return;
        }
        throw std::runtime_error("No legal starting footprint for type "+std::to_string(ix(k)));
    };
    if(!blitz){
        addPair(K::Academy,{-23,4});addPair(K::Lab,field?P{-35,-14}:P{-21,13});
    }
    if(blitz){
        // Mirrored positions are validated on both maps. Keep the gun line
        // behind the armour and leave the main exit clear for reinforcements.
        addPair(K::Citadel,{-19,13});addPair(K::Bastion,{-21,-6});
        addPair(K::Airfield,{-40,-12});
        addPair(K::Orbital,{-51,-7});addPair(K::Pulse,{-49,9});
        addPair(K::Academy,{-32,-11});addPair(K::Lab,{-52,20});
        addPair(K::Depot,{-37,-1});
        addPair(K::Sam,{-26,22});addPair(K::Turret,{-14,22});
        addPair(K::Sam,{-33,-12});
        // Three echelons on land.
        for(int dz:{-6,0,6})addPair(K::Tank,{-3,10.f+dz});
        for(int dz:{-6,0,6})addPair(K::Siege,{-8,10.f+dz});
        addPair(K::Gun,{-7,-1});addPair(K::Gun,{-7,21});
        addPair(K::Flak,{-12,6});addPair(K::Flak,{-12,15});
        addPair(K::Mechanic,{-13,10});addPair(K::Scout,{-3,23});
        addPair(K::Bombard,{-24,10});addPair(K::Barrage,{-21,16});addPair(K::Barrage,{-21,7});
        addPair(K::Hero,{-6,-7});addPair(K::Medic,{-12,-7});addPair(K::Marksman,{-10,-10});
        addPair(K::Skyguard,{-12,-10});addPair(K::Mortar,{-15,-9});addPair(K::Engineer,{-15,-5});
        for(int i=0;i<3;i++){
            addPair(K::Warden,{-4,-5.f-i*2});
            addPair(K::Rocket,{-8,-5.f-i*2});
        }
        // The carrier group can engage surface ships, aircraft and submarines.
        addPair(K::Carrier,{-72,23});addPair(K::Tender,{-67,21});
        addPair(K::Cruiser,{-71,11});addPair(K::Cruiser,{-71,2});
        addPair(K::Sub,{-69,16});addPair(K::Frigate,{-63,1});addPair(K::Cutter,{-67,5});
        addPair(K::Interceptor,{-39,30});addPair(K::Interceptor,{-34,30});
        addPair(K::Bomber,{-48,30});addPair(K::Bomber,{-53,30});
        addPair(K::Seeker,{-43,34});addPair(K::Mariner,{-58,27});addPair(K::Sentinel,{-30,31});
        addPair(K::Gunship,{-24,29});addPair(K::Gunship,{-19,29});
        for(auto& tree:protocols)tree.merit=protocolThresholds[2];
        brain.wave=difficulty==0?24.f:difficulty==1?15.f:7.f;
        brain.sortie=brain.wave*.55f;
        brain.attackAfter=48;
        messages.clear();
        notify(L"巅峰决战   ·   数字 1–5 调兵，F9 选择协议，Z / C 超武",1,7);
        return;
    }
    if(field){
        // Two mirrored platoons, working refineries and an unarmed transport.
        // Aircraft and armour can subsequently be purchased in the usual way.
        addPair(K::Medic,{-28,9});addPair(K::Engineer,{-28,12});addPair(K::Mortar,{-28,15});
        addPair(K::Rocket,{-25,9});addPair(K::Marksman,{-25,12});addPair(K::Skyguard,{-25,15});
        addPair(K::Rocket,{-22,9});addPair(K::Rifle,{-22,12});addPair(K::Sapper,{-22,15});
        addPair(K::Rifle,{-19,9});addPair(K::Warden,{-19,12});addPair(K::Rifle,{-19,15});
        if(heroes){
            addPair(K::Hero,{-16,12});addPair(K::Bomber,{-23,24});
            notify(L"双雄前线  ·  Y 定位英雄，F 发动技能，F8 选空军",1,7);
        }else notify(L"步兵前线  ·  点击右侧兵种单选，Tab 换组，F 施放技能",1,7);
        return;
    }
    if(coast){
        addPair(K::Plant,{-60,23});addPair(K::Plant,{-49,6});
        addPair(K::Bastion,{-17,4});addPair(K::Citadel,{-19,21});
        addPair(K::MCV,{-51,14});addPair(K::Mechanic,{-44,5});
        addPair(K::Scout,{-48,15});addPair(K::Bombard,{-30,20});
        addPair(K::Hero,{-27,6});addPair(K::Engineer,{-47,5});addPair(K::Engineer,{-47,7});
        addPair(K::Engineer,{-27,3});addPair(K::Rocket,{-25,14});
        addPair(K::Rifle,{-25,16});addPair(K::Rifle,{-24,15});
        // Locate a whole uninterrupted wall, keeping an open road through
        // the middle and enough room for the two commanders' reinforcements.
        bool placed=false;
        for(int x=-14;x<=-8&&!placed;x++)for(int z=14;z<=24&&!placed;z++){
            P origin=arena.home(0,{float(x),float(z)});
            auto sections=wallPlan(origin,origin+P{0,8});
            if(std::any_of(sections.begin(),sections.end(),[&](P p){
                return offshore(p)||!site(0,K::Wall,p).empty()||!site(1,K::Wall,p*(-1)).empty();
            }))continue;
            for(auto p:sections){spawn(0,K::Wall,p);spawn(1,K::Wall,p*(-1));}
            placed=true;
        }
        for(auto& s:sides)s.cash=8500;
        refresh();visibility();messages.clear();
        notify(L"海岸攻防   ·   工程师右键补给站，步兵右键驻军楼",1,7);
        return;
    }
    if(!arsenal)return;
    addPair(K::Plant,{-49,6});addPair(K::Plant,{-27,-5});
    addPair(K::Orbital,{-34,-8});addPair(K::Pulse,{-18,-5});
    addPair(K::Marksman,{-20,9});addPair(K::Mechanic,{-26,17});
    addPair(K::Siege,{-17,10});addPair(K::Barrage,{-20,18});
    addPair(K::Tender,{-64,22});addPair(K::Carrier,{-72,24});
    addPair(K::Mariner,{-34,24});addPair(K::Sentinel,{-27,22});
    for(auto& s:sides)s.cash=10800;
    // The opponent scouts before using the superweapons. There is no
    // unearned intel or extra damage in this opening.
    brain.attackAfter=impossible()?25.f:difficulty==2?36.f:difficulty==1?65.f:110.f;
    notify(L"决战开局  ·  两种超级武器已就绪，按 Z 或 C 瞄准",1,7);
}
}
