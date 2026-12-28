#pragma once
#include "protocols.hpp"
#include "campaign_types.hpp"
#include <deque>
#include <optional>
namespace forge {
using Id=int;
using Group=std::vector<Id>;
inline constexpr int squadCount=10;
constexpr unsigned squadBit(int slot){return slot>0&&slot<=squadCount?1u<<(slot-1):0;}
enum class Act { Idle,Move,Advance,Attack,Hold,Crush,Mine,Salvo,Board,Unload,Engineer,Follow,Patrol,Garrison,Ground,BuildFort,Rush,Dive };
constexpr bool engagesOnRoute(Act a){return a==Act::Advance||a==Act::Patrol;}
constexpr bool formationMove(Act a){return a==Act::Move||engagesOnRoute(a);}
enum class Leg { Normal,PatrolStart,PatrolHome,ResumeMine };
struct Order {Act type=Act::Idle;P dest={};Id target=0;int mine=-1;P approach=World::invalid;int originalSide=-1;Id refinery=0;Leg leg=Leg::Normal;Id memory=0;Id convoy=0;};
struct Landing {P ground=World::invalid,approach=World::invalid;bool valid()const{return approach!=World::invalid;}};
struct Work {K kind=K::None;float fraction=0;int receipt=0;};
// Return and service take precedence over the normal order, which is kept
// for the next sortie. Movement orders never refill a bomb bay.
enum class Flight { Ready,Dropping,Return,Holding,Landing,Loading,Takeoff,Stranded };
struct Entity {
    Faction faction=Faction::Seawall;
    Flight flight=Flight::Ready;
    int returnTicket=0,wallMask=0;
    Id hangar=0;
    int slots=0;
    int rounds=0;
    // Freeze the release pattern at dispatch. Research during flight
    // applies to the next sortie without redirecting bombs already queued.
    int extraAtLaunch=0;
    unsigned upgrades=0;
    bool reinforcement=false;
    Special feature=Special::None;
    Detachment commandGroup=Detachment::Main;
    bool mainForce()const{return commandGroup==Detachment::Main;}
    bool playerOwned()const{return side==0&&mainForce();}
    bool under(int s)const{return side==s&&mainForce();}
    bool sameCommand(const Entity& v)const{return v.side==side&&v.commandGroup==commandGroup;}
    bool portHQ()const{return kind==K::Base&&(commandGroup==Detachment::White||commandGroup==Detachment::Occupation);}
    bool courier()const{return feature==Special::Courier;}
    bool drum()const{return feature==Special::Drum;}
    bool garrisonable()const{return kind==K::House&&!drum();}
    Service service=Service::Supply;
    bool claimed=false;
    int nextIncome=0;
    bool supply()const{return kind==K::Station&&service==Service::Supply;}
    float momentum=0;
    bool modified(ProtocolId key)const{return (upgrades&protocolBit(key))!=0;}
    int maxHealth()const{
        auto base=spec().hp;
        if(modified(ProtocolId::Aviation)&&flying(kind))return (base*120+50)/100;
        if(modified(ProtocolId::Hull)&&!command(kind)&&(vehicle(kind)||ship(kind)))return (base*118+50)/100;
        return base;
    }
    int roundLimit()const{
        return magazine(kind)+(kind==K::Interceptor?(modified(ProtocolId::Aviation)?2:modified(ProtocolId::Racks)?1:0):0);
    }
    int extraBombs()const{return kind!=K::Bomber?0:modified(ProtocolId::Racks)?2:modified(ProtocolId::Aviation)?1:0;}
    int burstCount()const{return burstSize(kind)+extraBombs();}
    P burstOffset(int index,P delta)const{return salvoOffset(kind,index,faction,delta,extraBombs());}
    float resupply=0,shield=0,bump=0;
    bool anchored=false,alternate=false,fieldFort=false;
    float expires=0,stimulant=0,rooted=0,chargeUntil=0,channel=0;
    bool guarding()const{return !wing()&&skill>0&&!silenced()&&(kind==K::Flak||kind==K::Cutter||kind==K::Interceptor||kind==K::Skyguard); }
    bool bracedHull()const{return kind==K::Siege&&!wing()&&skill>0&&!silenced();}
    bool committing()const{return order.type==Act::Rush||order.type==Act::Dive;}
    bool volatileTroop()const{return wing()&&kind==K::Sapper;}
    bool redline()const{return wing()&&skill>0&&overdrive(kind);}
    float reach(bool sea=false)const{return anchored?relayReach:constructionRadius(kind,sea);}
    int capacityInside()const{return drum()?0:fieldFort?3:houseCapacity;}
    AimKind aimKind()const{return aimedSkill(kind,faction);}
    bool wing()const{return faction==Faction::Gale;}
    bool emptyBomber()const{return kind==K::Bomber&&flight!=Flight::Ready&&flight!=Flight::Takeoff;}
    bool servicing()const{return magazine(kind)>0&&flight!=Flight::Ready&&flight!=Flight::Dropping;}
    bool onPad()const{return flight==Flight::Landing||flight==Flight::Loading||flight==Flight::Takeoff;}
    // Membership follows the soldier aboard transports; a passenger is not dead.
    unsigned groups=0;
    int reinforce=0;
    bool attackRally=false;
    bool capturedDesign=false,parading=false,seaborne=false;
    Id id=0; int side=0;
    K kind=K::Rifle;
    P p{},previous{};
    float hp=0,yaw=0,turret=0,shot=0,rethink=0,lastHit=-100,lastFire=-100,step=0;
    bool alive=true,moving=false,repair=false,hasRally=false,assault=false;
    P rally{};
    int rallyMine=-1;
    Order order{};
    std::deque<Order> orders;
    std::vector<P> path;
    int revision=-1,routePower=-1; float reroute=0,stalled=0,bestHop=1e6f; P pathGoal{};
    Id target=0,home=0;
    int cargo=0;
    // Embarked troops are off the map but still cost population. Their ids,
    // health and veteran experience survive the trip.
    Id carrier=0;
    Group passengers;
    int occupied=0;
    float lowering=0;
    float interceptTimer=0;
    float harvest=0,work=0;
    bool smoked=false;
    std::deque<Work> queue;
    // Receipts stay in chronological order for cancellation. Each base runs
    // at most one main and one defensive job concurrently.
    int lane(K requested)const{
        for(int i=0;i<int(queue.size());++i)
            if(defensiveKit(queue[i].kind)==defensiveKit(requested))return i;
        return -1;
    }
    int readyKit(K requested=K::None)const{
        for(int i=0;i<int(queue.size());++i)
            if(queue[i].fraction>=1&&(requested==K::None||queue[i].kind==requested))return i;
        return -1;
    }
    // Ability timers, statuses and deployment share the same deterministic simulation clock.
    float skill=0,cooldown=0,slowed=0,marked=0,transform=0,deploy=0,repairFx=0;
    int killValue=0; // Enemy production value finished by this unit, separate from protocol XP.
    int burst=0;
    float altitude=0,bank=0,pitch=0,disarmed=0,exposed=0;
    float top()const{return altitude+spec().height;}
    bool hiddenSub()const{return kind==K::Sub&&exposed<=0&&marked<=0;}
    bool silenced()const{return disarmed>0||(kind==K::Sub&&!wing()&&skill>0);}
    const Rule& spec()const{
        if(feature!=Special::None){
            if(courier())return courierRule;
            if(drum())return drumRule;
            if(portBuilding(feature))return portBuildings[int(feature)-int(Special::Customs)];
        }
        if(kind==K::Station){
            if(service==Service::Hospital)return hospitalRule;
            if(service==Service::Workshop)return workshopRule;
            return seaborne?stationRule:landSupplyRule;
        }
        return fieldFort?fortRule:rule(kind,faction);
    }
    Hit weapon(Armor armor)const{return alternate&&kind==K::Tank?(wing()?Hit::ATGM:Hit::HE):weaponFor(kind,armor,faction);}
    Hit floorWeapon()const{return alternate&&kind==K::Tank?weapon(Armor::Concrete):groundWeapon(kind,faction);}
    float interval()const{return alternate&&kind==K::Tank?tankCycle(wing()):spec().interval;}
    float ratio()const{return hp/maxHealth();}
    int saleValue()const{
        int gain=int(std::round((kind==K::Base?rule(K::MCV,faction).cost:spec().cost)*ratio()*.5f));
        for(auto& w:queue)gain+=rule(w.kind).cost;
        return gain;
    }
    int unitCost()const{return kind==K::Base?rule(K::MCV,faction).cost:fieldFort?fortPrice:spec().cost;}
    int bounty()const{return reinforcement?0:unitCost();}
    bool promotes()const{return !building(kind)&&spec().cost>0;}
    int stars()const{
        if(!killValue||!promotes())return 0;
        int c=unitCost();
        return killValue>=rankThreshold(c,3)?3:killValue>=rankThreshold(c,2)?2:killValue>=rankThreshold(c,1)?1:0;
    }
    float range()const{
        if(alternate&&kind==K::Tank)return tankReach(wing());
        return spec().range+(skill<=0?0.f:kind==K::Marksman?5.f:kind==K::Rocket?3.f:kind==K::Flak||kind==K::Skyguard?4.f:kind==K::Interceptor?2.f:0.f);
    }
    bool deckScreen()const{return kind==K::Carrier&&!wing();}
    float interceptRange(Hit incoming)const{
        if(!ready()||silenced()||servicing()||committing())return 0;
        if(deckScreen())return (incoming==Hit::AntiShip||incoming==Hit::Drone||incoming==Hit::Torpedo)?10.f:0;
        if(spec().hit!=Hit::Flak&&spec().hit!=Hit::Missile)return 0;
        if(incoming==Hit::Drone)return range()*.78f;
        if(!guarding())return 0;
        if(incoming==Hit::Torpedo)return kind==K::Cutter?range()*.78f:0;
        return incoming==Hit::ATGM||incoming==Hit::AntiShip||incoming==Hit::Salvo||incoming==Hit::Missile?range()*.78f:0;
    }
    int payload(Hit type,bool special=false)const{
        float factor=1+.115f*stars();
        if(kind==K::Rocket&&skill>0)factor*=wing()?1.06f:1.25f;
        if(kind==K::Marksman&&skill>0)factor*=wing()?1.f:1.30f;
        float burstScale=!special?1.f:type==Hit::Bomb?.62f:type==Hit::Salvo?.67f:type==Hit::Drone?.75f:.81f;
        return int(std::round((alternate&&kind==K::Tank?tankCharge(wing()):rawDamage(kind,type,faction))*factor*burstScale));
    }
    Armor protection(Hit h)const{
        if(seaborne&&(vehicle(kind)||building(kind))&&(h==Hit::Torpedo||h==Hit::AntiShip||h==Hit::Depth))
            return building(kind)?Armor::Hull:Armor::Boat;
        return spec().armor;
    }
    bool canHit(const Entity& t)const{
        auto h=weapon(t.spec().armor);
        return h!=Hit::None&&damageTable[int(h)][int(t.protection(h))]>0;
    }
    int incoming(Hit type,int raw,float scale=1.f)const{
        if(type!=Hit::Crush){
            if(skill>0&&!wing()&&kind==K::Gunship&&type==Hit::Missile)scale*=.25f;
            if(smoked&&smokeProtects(type))scale*=.5f;
            if(marked>0)scale*=1.2f;
            if(skill>0&&kind==K::Rifle&&!wing())scale*=.68f;
            if(redline()||stimulant>0)scale*=stimulant>0?1.36f:kind==K::Siege?1.30f:kind==K::Cutter?1.18f:1.36f;
            if(skill>0&&kind==K::Hauler)scale*=.3f;
            if(bracedHull())scale*=.57f;
            else if(shield>0)scale*=.55f;
            scale*=1-.065f*stars();
        }
        return baseHit(type,protection(type),raw,scale);
    }
    bool doubleShot()const{return twinGun(kind,faction)||(kind==K::Skyguard&&skill>0);}
    bool kneeling()const{return infantry(kind)&&!moving&&(skill>0||work>0);}
    int directHit(const Entity& t)const{
        auto ammo=weapon(t.spec().armor);
        return t.incoming(ammo,payload(ammo))*(doubleShot()?2:1);
    }
    float gap(P from)const{return building(kind)?rectDistance(p-from,spec().width,spec().depth):std::max(0.f,dist(from,p)-collider(kind));}
    bool ready()const{return alive&&transform<=0&&deploy<=0;}
    int crushLevel()const{return crushLevelFor(kind,skill>0||alternate);}
    bool canCrush(const Entity& t) const {
        return alive&&t.alive&&t.side!=side&&!seaborne&&!t.seaborne&&plane(kind)==Layer::Ground&&plane(t.kind)==Layer::Ground&&!building(t.kind)&&crushAllowed(crushLevel(),crushThreshold(t.kind));
    }
};
inline constexpr int minOpeningCash=4000, maxOpeningCash=50000, priorOpeningCash=4400;
struct Economy{
    int cash=minOpeningCash,earned=0,spent=0,kills=0,losses=0,used=0,power=0,pop=0,reserved=0,crushed=0;
    int seaIncome=0;
    bool online()const{return power>=used;}
};
enum class Mood { Build,Contact,Battle,Pressure,Push,Win,Loss };
inline constexpr const wchar_t* moodTitle[]={L"建设",L"接敌",L"交火",L"受压",L"占优",L"凯旋",L"失守"};
inline constexpr int tempos[]={92,110,132,144,126,112,76};
struct Tension {
    float heat=0,balance=0,alert=0,baseAlarm=0,hold=0;
    Mood mood=Mood::Build;
    void tick(float dt,bool contact,int winner);
    void impact(float harm,int attacker,bool core,bool destroyed);
};
enum class Cue { Select,Order,Place,Ready,Credit,Reject,Skill,Siren,Gun,Burst,Rocket,Shell,Blast,Crush,Motor,Rank,Sonar,Launch,Torpedo,Depth,Emp,Fly,Charge,Beam,Shock,Rainfall,Surge };
struct Sound {Cue id;P p;float volume=1;};
struct Message {std::wstring text;float expiry;int tone=0;};
enum class Fx { Fire,Boom,Dust,Pulse,Heal,Income,Hit,Deploy,Promotion,Sonar,Emp,Flare,Splash,Beam,Shock,RepairLink,Intercept,Scan,Arc,Bulwark,Dash,Signal,Overload,Impact,Guard,Airburst,Shards,Disrupt,Scorch };
struct Effect {
    Fx kind; P a,b;float begin,life;int side;float radius=1,h=1,h2=.6f;Hit ammo=Hit::None;int value=0;
};
struct Shot { Id from,victim;int side;P start,end;float time,flight;Hit ammo;int amount;float radius;bool empowered=false;};
struct Beacon {Id source;int side;K kind;P p;float start,duration;bool exhibition=false,wing=false;Id tracked=0;};
struct Rain {
    Id source;int side;P p;float start;bool own;
    int next=0;
    static constexpr int pieces=7;
    static float radius(int n){return n?7.2f:7.6f;}
    static P offset(int n){return n?aim((n-1)*pi/3)*8.8f:P{};}
    static float delay(int n){return n?.25f+float(n-1)*.14f:0.f;}
    static int sector(P delta){
        int nearest=0;float best=norm2(delta);
        for(int i=1;i<pieces;++i){
            float d=norm2(delta-offset(i));
            if(d<best-.001f){nearest=i;best=d;}
        }
        return nearest;
    }
    static int power(int piece){return piece<0?2100:piece==0?2270:840;}
    static float falloff(float gap,float reach){
        return bound(1.f-(gap-2.5f)/(reach-2.5f)*.82f,.18f,1.f);
    }
};
struct FieldMine {Id from;int side;P p;float armed;};
struct Smoke {int side;P p;float begin,until;};
struct Fallen {P p;float yaw;int side;bool wing,hero,wet;int pose,until;};
struct Relay : Entity {
    int occupant=-1;
    float progress=0;
    bool contested=false;
    Relay(K k,Id key,P where){
        id=key;kind=k;side=-1;p=previous=where;hp=float(spec().hp);seaborne=k==K::Station;
    }
};
enum class Intent { Contest, Respite, Capture, Parade, Fireworks, Finish };
struct Observation {Id id;K kind;P p;float value,seen;bool armedTower;};
struct Ambush {Id target;P p;float until;};
struct RadioLine {std::wstring text;float when;P point=World::invalid;};
struct Expert {
    static constexpr int ranks=27;
    Intent mode=Intent::Contest;
    float next=0,nextScout=4,advantage=-1,showStart=-1,baseSeen=-999;
    float strength=0,opposition=0,nextCapture=0,nextTaunt=0,gathered=-1,nextStunt=0,lastWarning=-1;
    int enemyArmor=0,enemyInfantry=0,enemyAircraft=0,enemyNavy=0,enemyTech=1;
    int retreats=0,focusOrders=0,captures=0,replicas=0,parades=0,selfShots=0,enemyShots=0;
    int speeches=0,copyReceipt=0,trialReceipt=0,paradeLosses=0;
    Id scout=0,engineer=0,prize=0,copyId=0,trialPlant=0,trialUnit=0;
    K blueprint=K::None,reproduced=K::None;
    Faction designer=Faction::Seawall;
    P square=World::invalid,broadcast=World::invalid;
    float broadcastUntil=0;
    std::array<Id,ranks> ranksById{};
    std::array<P,ranks> posts{};
    std::vector<Observation> observed;
    std::vector<Ambush> ambushes;
    std::deque<RadioLine> radio;
    bool showing()const{return mode!=Intent::Contest&&mode!=Intent::Finish;}
    bool restrain()const{return showing();}
    void say(std::wstring text,float clock,P where=World::invalid){
        if(radio.size()>=16)radio.pop_front();
        radio.push_back({std::move(text),clock,where});
    }
};
struct Brain {
    float next=0,wave=0,lastDefend=0,combinedThink=0,nextStrategic=0,attackAfter=0;
    int strategicFired=0,savings=0;
    int attacks=0,purchased=0;
    int wallRuns=0,ramOrders=0,breaches=0;
    P wallA=World::invalid,wallB=World::invalid;
    float wallAfter=0,fortAfter=0;
    float sortie=0,seaWave=0,groundAlert=0;
    int planes=0,vessels=0,seaOrders=0,airOrders=0,landings=0,airdrops=0;
    P core=start[0];
    bool airThreat=false,navalThreat=false;
    int airLoad=0,expansions=0,claims=0,objectiveRuns=0,extraOrders=0;
    float airUntil=0,nextExpedition=0,nextClaim=0,expandSince=0,nextMobilize=0;
    Id pioneer=0;
    int expansion=-1,avoidMine=-1;
    float avoidUntil=0;
    std::vector<Observation> sites;
    std::array<int,3> searchIndex{};
    std::array<int,2> coastLeg{};
    bool visited=false;
    P outpost=World::invalid;
    float expireOutpost=0;
    Id roller=0;
    P rollerHome=World::invalid;
    float chargeUntil=0,chargeAfter=0;
};
struct Contact {
    P p{};
    K victim=K::None;
    float when=-100;
    bool recent(float clock)const{return victim!=K::None&&clock-when<=45;}
};
// Optional observer for post-match telemetry. It never feeds simulation or saves.
struct SimEvent {
    int tick,side;
    const char* event;
    Id actor=0;
    K kind=K::None;
    P at=World::invalid;
    Id target=0;
    int index=-1;
    const char* protocol=nullptr;
    Act order=Act::Idle;
};
// A last sighting belongs to the observer. Never read hidden entities
// to position a ghost or aim a shell at it.
struct Sighting {
    Id id=0;
    K kind=K::None;
    Faction faction=Faction::Seawall;
    P p{};
    int seen=0;
    bool hidden=false;
};
constexpr bool indirectFire(K k){
    return k==K::Gun||k==K::Mortar||k==K::Barrage||k==K::Bombard||k==K::Cruiser;
}
struct Game {
    bool legacy=false;
    // Public match metadata. The balance itself is part of each side's serialized economy.
    int openingCash=minOpeningCash;
    void fundOpening(int value){
        if(frame||joint||drill||value<minOpeningCash||value>maxOpeningCash)return;
        openingCash=sides[0].cash=sides[1].cash=value;
    }
    bool classicPace=false; // Derived from the replay header, outside the state checksum.
    // Zero preserves the exact conduct of a pre-rotation replay.
    // Applications select once, before the first simulation tick.
    enum Opening { Legacy=0, Watch=1, Pressure=2, Develop=3, Aviation=4 };
    int nativePlan=Legacy;
    // Optional native AI revision. Old films keep their own deployment logic.
    bool fieldScreen=false;
    int nextFootScout=0;
    // The two teams can contest a neutral house until somebody gets inside.
    // Older films use their original shared reservations.
    bool garrisonRace=true;
    bool preciseGround=true; // Keep the old waypoint tolerance when replaying earlier films.
    std::vector<Sighting> memory[2];
    void rememberSites();
    const Sighting* sighting(int side,Id id)const;
    const Sighting* silhouette(int side,P pos)const;
    bool blindFire(Entity& unit);
    void salvageAI();
    Group prepareSquads();
    std::vector<SimEvent>* audit=nullptr;
    Faction factions[2];
    const Rule& roster(int side,K k)const{return rule(k,factions[side]);}
    const Arena& arena;
    World grid,water,littoral;
    std::vector<Relay> relays,houses;
    std::vector<Fallen> fallen;
    std::vector<Beacon> missions,scans;
    std::vector<Rain> rains;
    std::vector<FieldMine> traps;
    std::vector<Smoke> smoke;
    struct Zone {Id origin;int side;P p;float begin,until,next;};
    std::vector<Zone> zones;
    int launches[2]{},intercepted[2]{};
    std::deque<Entity> entities;
    Economy sides[2];
    std::array<Economy,3> detachments{};
    Economy& account(const Entity& u){
        return u.mainForce()?sides[u.side]:detachments[int(u.commandGroup)-1];
    }
    const Economy& account(const Entity& u)const{
        return u.mainForce()?sides[u.side]:detachments[int(u.commandGroup)-1];
    }
    ProtocolState protocols[2];
    std::deque<ProtocolField> protocolFields;
    bool hasProtocol(int side,ProtocolId id)const{return side>=0&&side<2&&protocols[side].has(id);}
    int powerDelta(int side,K kind)const{
        if(blitz)return 0;
        return roster(side,kind).power+(kind==K::Plant&&hasProtocol(side,ProtocolId::Grid)?15:0);
    }
    bool learnProtocol(int side,ProtocolId id);
    std::wstring protocolIssue(int side,ProtocolId id,P p=World::invalid)const;
    bool castProtocol(int side,ProtocolId id,P p);
    bool inProtocol(int side,ProtocolId id,P p)const;
    bool canSee(int side,P p)const{return arena.inside(p)&&(!mist||(side?opponentFog:fog)[World::id(p)]==2);}
    ByteMap fog{World::cells},opponentFog{World::cells};
    int fogRevision=0;
    P cameraReveal=World::invalid;
    float cameraRadius=0;
    bool mist=true,started=false,drill=false,joint=false,arsenal=false,field=false,heroes=false,coast=false;
    // Match-level tournament rule. The replay header keeps this choice on restore.
    bool noExhibition=false;
    bool blitz=false;
    bool autoReinforce[2]{true,true};
    void reinforce(int side);
    static float blitzRate(Faction faction);
    float buildRate(K kind,int side=0)const{return blitz&&!building(kind)?blitzRate(factions[side]):1.f;}
    Expert expert;
    bool impossible()const{return difficulty==3;}
    static constexpr int simultaneousDraw=2;
    int difficulty=1,winner=-1,frame=0,lastReceipt=0;
    float clock=0;
    Tension tension;
    Brain brain;
    Group lastLanding;
    std::array<Contact,4> contacts{};
    std::vector<Effect> effects;
    std::vector<Shot> shots;
    std::vector<Sound> sounds;
    std::deque<Message> messages;
    Game(int level=1,bool fogOfWar=true,bool training=false,bool combined=false,bool large=false,bool advanced=false,bool infantryStart=false,
         Faction player=Faction::Seawall,Faction enemy=Faction::Seawall,bool heroStart=false,bool coastStart=false,bool blitzStart=false,const Arena* theater=nullptr);
    std::wstring flightStatus(const Entity& u)const;
    P runway(const Entity& airfield)const;
    std::wstring dashIssue(const Entity& u,P p)const;
    bool built(int side,K kind)const;
    const wchar_t* restriction(int side,K kind)const;
    int technology(int side)const;
    K missing(int side,K kind)const;
    bool powered(const Entity& u)const;
    std::wstring strategicStatus(const Entity& u)const;
    const Beacon* pending(Id source)const;
    bool scanned(int side,P p)const;
    void prepareArsenal();
    void strategicAI();
    World& map(K k){return amphibious(k)?littoral:afloat(k)?water:grid;}
    const World& map(K k)const{return amphibious(k)?littoral:afloat(k)?water:grid;}
    bool offshore(P p)const{return arena.shore(p)<0;}
    bool atSea(const Entity& u)const{return afloat(u.kind)||((building(u.kind)||amphibious(u.kind))&&u.seaborne);}
    Layer layer(const Entity& u)const{return atSea(u)?Layer::Sea:plane(u.kind);}
    P destination(K k,P p,int radius=26)const;
    bool hasIntel(int side,const Entity& target)const;
    bool eligible(const Entity& u,const Entity& target)const;
    bool torpedoLine(P a,P b)const;
    P shipyardSite(int side)const;
    int controlled(int side)const;
    Landing landing(K k,P target)const;
    int board(std::span<const Id> units,Id transportId);
    int reservedSeats(const Entity& ferry)const;
    void tick();
    void begin(){started=true;}
    // Map structures own a disjoint, stable negative id space. The normal
    // roster and its two-player accounting never contain a neutral faction.
    Relay* objective(Id id){
        if(id>=0)return nullptr;
        auto i=std::size_t(-(id+1));
        if(i<relays.size())return &relays[i];
        i-=relays.size();
        return i<houses.size()?&houses[i]:nullptr;
    }
    Entity* find(Id id){
        if(auto* obj=objective(id))return obj->alive?obj:nullptr;
        return id>0&&std::size_t(id)<=entities.size()&&entities[id-1].alive?&entities[id-1]:nullptr;}
    const Entity* find(Id id)const{return const_cast<Game*>(this)->find(id);}
    Entity* first(int side,K kind);
    Entity* homeSite(int side);
    int holdingCount(int side)const;
    int count(int side,K kind,bool queued=false)const;
    Group military(int side)const;
    Id spawn(int side,K k,P pos);
    Relay* objectiveAt(P pos);
    int houseSeats(const Entity& house,int side=0)const;
    bool evacuate(Entity& house,bool collapse=false);
    void refresh();
    void visibility();
    bool visible(P p)const;
    bool seen(P p)const;
    bool observerDraw=false; // Scoped to the spectator's render pass, never a simulation tick.
    bool shown(const Entity& e)const{return observerDraw?e.alive:hasIntel(0,e);}
    void notify(std::wstring text,int tone=0,float life=3);
    void cue(Cue c,P p={},float level=1);
    int nearestOre(P p)const;
    bool blocksHaulRoute(P p,float w,float d)const;
    int padAt(P p)const;
    P padCursor(P p)const;
    const Entity* refineryAt(int mine)const;
    const Entity* minerAt(int mine,Id except=0)const;
    bool mineFree(int mine,int side,Id except=0)const;
    float speedOf(const Entity& u)const{return u.spec().speed*travelFactor(u.kind,arena.large);}
    Entity* producer(int side,K k,Id preferred=0);
    std::wstring requirement(int side,K k,Id preferred=0);
    bool train(int side,K k,Id preferred=0);
    bool cancel(Id factory,int index);
    std::wstring site(int side,K k,P pos,Id ignored=0,bool observedOnly=false,bool planAroundTroops=false)const;
    Id place(Id yard,P pos,K requested=K::None);
    std::vector<P> wallPlan(P startAt,P end)const;
    Group placeWall(Id yard,P startAt,P end);
    bool rally(Id id,P dest,int oreId=-1,bool advance=false);
    void clearRally(Entity& building);
    int undoWaypoint(std::span<const Id> ids);
    int give(std::span<const Id> ids,Order o,bool queue=false);
    bool use(Id id,P target=World::invalid,Id aimed=0);
    std::wstring skillIssue(const Entity& u,P target,Id aimed=0)const;
    std::wstring relayIssue(const Entity& u)const;
    const Entity* contactAt(const Entity& u,P target,Id aimed=0)const;
    bool mineVisible(int side,const FieldMine& mine)const;
    std::wstring engineerIssue(const Entity& u,const Entity& site)const;
    bool repair(Id id);
    bool sell(Id id);
    void hit(Id victim,Id from,int side,Hit ammo,int raw,float scale=1);
    void reactAI();
    void coverCrossingAI(Group& home);
    void planFrontAI(Group& home);
    K counterUnitAI(K fallback)const;
    void harvesterGuardAI();
    bool knowsOrbitalAI()const;
    void bot();
    int economyAI(Entity& base,bool threatened,bool groundRaid);
    bool deployVehicleAI(Entity& rig,P desired);
    int recoverCommandAI();
    bool counterChargeAI();
    int reserveYardAI(Entity& base,bool danger);
    void lastStandAI();
    void trackSitesAI();
    P searchSectorAI(const Entity& u);
    void pursueAI(Entity& u);
    void expandAI(Entity& base,int desired);
    void claimAI(const Entity& base,int reserve);
    void mobilizeAI(int reserve);
    bool defendSky(Entity& unit,const Entity& base);
    bool dominanceAllowed(bool existing)const;
    void tacticsAI();
    bool dodgeAI(Entity& u);
    void guardSitesAI(Group& available);
    bool interceptionRisk(const Entity& u,const Entity& target,Hit shot)const;
    bool risksAllies(int side,P p,K launcher,Hit ammo,bool salvo=false,const Entity* gun=nullptr)const;
    void damageArea(Id from,int side,P p,Hit ammo,int raw,float radius);
private:
    friend struct NorthMission;
    bool useSkill(Id id,P target,Id aimed);
    void earnProtocol(int side,int gain,bool loss);
    void protocolLoss(Entity& u);
    void protocolStep();
    void protocolAI();
    void embarkStep(Entity& passenger);
    void packRelay(Entity& u);
    bool relaySkill(Entity& u);
    bool targetedSkill(Entity& u,P target,Id aimed);
    void specialStep(Entity& u);
    void doctrineStep();
    void orbitalImpact(Id source,int side,P p,bool own,int piece=-1);
    void impactCharge(Entity& u,P point,bool crushed);
    bool specialActivation(Entity& u);
    void assignHangars();
    void flightStep(Entity& u);
    void returnToBase(Entity& u);
    bool heroSkill(Entity& u,P target);
    void heroAI(Entity& u);
    void unloadStep(Entity& ferry);
    void prepareFront();
    void checkQueues();
    void service(Entity& u);
    bool maintainSupport(Entity& u);
    void engineerStep(Entity& u);
    void enterHouse(Entity& u);
    void garrisonStep();
    void destroyObjective(Entity& site);
    void groundStep(Entity& u);
    void pointImpact(Id from,int side,P at,Hit ammo,int raw);
    void fieldStep();
    void updateSmoke();
    bool fieldSkill(Entity& u,P target);
    void discharge(Entity& u,Entity& victim,P from,float height,int damage);
    void strategicStep();
    bool launch(Entity& u,P target);
    void relayStep();
    void armadaAI();
    void protectApproach(Entity& base);
    void expertStep();
    void respondToStrike();
    void assessBattle();
    void recon();
    void coordinate();
    void exhibition();
    void endExhibition(bool threat);
    void engineerRaid();
    void raidHazards(std::vector<Blocker>& zones)const;
    void parade();
    void stageWeapons();
    void copyDesign(Entity& site);
    void copyPending(Entity& base);
    void applyHit(Entity& t,Id from,int side,Hit ammo,int raw,float scale);
    void stop(Entity& e,Act a=Act::Idle);
    void assign(Entity& e,Order o);
    void dispatch(Entity& e);
    void structureStep(Entity& b);
    void mobileStep(Entity& u);
    void transformStep(Entity& e);
    bool travel(Entity& u,P end,bool track=false);
    void updateHaulers(const Entity& ref);
    void gather(Entity& e);
    bool exitFactory(Entity& b,K k);
    void separation();
    void neutralize(Shot& p,int defender);
    void resolveShots();
    void fire(Entity& u,Entity* victim,P at,bool special=false);
    Id acquire(Entity& u,float radius);
    void deactivate(Entity& e,bool sold=false,bool alliedLoss=false);
    bool dirty=false,rosterChanged=false;
};
}
