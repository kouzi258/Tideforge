#include "save.hpp"
#include <windows.h>
#include <chrono>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <type_traits>
#include <cstring>
#include <source_location>

namespace forge {
namespace {
using namespace std;
namespace fs=std::filesystem;
// This is the Win64 little-endian format. Write individual fields, never
// padding, pointers, vtables, renderer caches or STL container internals.
constexpr uint32_t magic=0x53464454, lastHitLayout=111, version=114,blitzLayout=115,duelLayout=116,duelBlitzLayout=117,fundedLayout=118,nativeLayout=119,nativeBlitzLayout=120,raceLayout=121,raceBlitzLayout=122,fieldLayout=123;
constexpr size_t maxBytes=32u<<20;
static_assert(sizeof(int)==4&&sizeof(float)==4&&sizeof(wchar_t)==2);
void require(bool result,source_location here=source_location::current()){
    if(!result)throw runtime_error("invalid save field ("+to_string(here.line())+")");
}
uint32_t checksum(span<const uint8_t> bytes){
    uint32_t c=2166136261u;
    for(auto b:bytes)c=(c^b)*16777619u;
    return c;
}

template<bool Reading> struct Archive {
    SaveBytes out;
    span<const uint8_t> in;
    size_t left=1000000;
    uint32_t layout=version;
    template<class T>void raw(T* p,size_t size){
        if(!size)return;
        if constexpr(Reading){
            require(in.size()>=size);
            memcpy(p,in.data(),size);
            in=in.subspan(size);
        }else{
            require(out.size()+size<=maxBytes);
            auto at=reinterpret_cast<const uint8_t*>(p);
            out.insert(out.end(),at,at+size);
        }
    }
    template<class... T>void operator()(T&... fields){(value(fields),...);}
    template<class V>void value(V& v){
        using T=remove_cv_t<V>;
        if constexpr(is_same_v<T,bool>){
            uint8_t b=0;
            if constexpr(!Reading)b=v;
            raw(&b,1);require(b<=1);
            if constexpr(Reading)v=b!=0;
        }else if constexpr(is_arithmetic_v<T>||is_enum_v<T>){
            raw(&v,sizeof(T));
            if constexpr(is_floating_point_v<T>)require(isfinite(v));
        }else if constexpr(is_same_v<T,P>){
            (*this)(v.x,v.z);
            require(abs(v.x)<2048&&abs(v.z)<2048);
        }else if constexpr(is_same_v<T,ByteMap>){
            require(v.size()==World::cells);raw(v.data(),v.size());
        }else if constexpr(is_same_v<T,string>){
            uint32_t n=uint32_t(v.size());value(n);require(n<=1024*1024);
            if constexpr(Reading)v.resize(n);
            if(n)raw(v.data(),n);
        }else if constexpr(is_same_v<T,wstring>){
            uint32_t n=uint32_t(v.size());value(n);require(n<4096&&left>=n);left-=n;
            if constexpr(Reading)v.resize(n);
            raw(v.data(),sizeof(wchar_t)*n);
        }else if constexpr(is_array_v<T>||requires{tuple_size<T>::value;}){
            for(auto& item:v)value(item);
        }else if constexpr(is_same_v<T,BookMark>){
            // The camera flags byte was a single bool before the protocol
            // skirmish. Bit 0 retains that meaning for older saves.
            uint8_t flags=0;
            if constexpr(!Reading)flags=uint8_t(v.largeRadar)|(v.fullProtocols?2:0);
            (*this)(v.centre,v.zoom,v.elevation,v.speed,v.production,flags,v.infantryTab,v.radioVisible,v.selected);
            if(layout>=duelLayout){(*this)(v.rival,v.record,v.botState);require(v.rival>=0&&v.rival<=6);}
            require(flags<=(layout<11?1:3));
            if constexpr(Reading){v.largeRadar=(flags&1)!=0;v.fullProtocols=(flags&2)!=0;}
            require(v.zoom>.1f&&v.zoom<=100&&v.elevation>=.15f&&v.elevation<=1.58f&&v.speed>=0&&v.speed<=2&&v.production>=0&&v.production<=4);
        }else if constexpr(is_same_v<T,Order>){
            (*this)(v.type,v.dest,v.target,v.mine,v.approach,v.originalSide,v.refinery,v.leg);
            if(layout>=duelLayout)(*this)(v.memory);
            require(v.type>=Act::Idle&&v.type<=Act::Dive&&v.leg>=Leg::Normal&&v.leg<=Leg::ResumeMine);
        }else if constexpr(is_same_v<T,Work>){
            (*this)(v.kind,v.fraction,v.receipt);
            require(v.kind>=K::Rifle&&v.kind<K::Count&&v.fraction>=0&&v.fraction<=1);
        }else if constexpr(is_same_v<T,Entity>||is_same_v<T,Relay>){
            (*this)(v.id,v.side,v.kind,v.faction,v.p,v.previous,v.hp,v.yaw,v.turret,v.shot,v.rethink,
                v.lastHit,v.lastFire,v.step,v.alive,v.moving,v.repair,v.hasRally,v.assault,v.rally,v.rallyMine,
                v.groups,v.reinforce,v.attackRally,v.capturedDesign,v.parading,v.seaborne,v.flight,v.returnTicket,
                v.wallMask,v.hangar,v.slots,v.rounds,v.resupply,v.shield,v.bump,v.anchored,v.alternate,v.fieldFort,
                v.expires,v.stimulant,v.rooted,v.chargeUntil,v.channel,v.order,v.orders,v.path,
                v.revision,v.routePower,v.reroute,v.stalled,v.bestHop,v.pathGoal,v.target,v.home,v.cargo,v.carrier,
                v.passengers,v.occupied,v.lowering,v.interceptTimer,v.harvest,v.work,v.smoked,v.queue,v.skill,v.cooldown,
                v.slowed,v.marked,v.transform,v.deploy,v.repairFx);
            if constexpr(Reading){
                if(layout<lastHitLayout){
                    float prior=0;
                    value(prior);
                    // Old saves counted damage. Preserve earned ranks, never treat damage as money.
                    require(((v.kind>=K::Rifle&&v.kind<K::Count)||civic(v.kind))&&prior>=0);
                    const int rank=prior>=2150?3:prior>=1050?2:prior>=420?1:0;
                    v.killValue=rankThreshold(v.unitCost(),rank);
                }else value(v.killValue);
            }else value(v.killValue);
            require(v.killValue>=0&&v.killValue<1000000000);
            (*this)(v.burst,v.altitude,v.bank,v.pitch,v.disarmed,v.exposed);
            if(layout>=11)(*this)(v.momentum,v.reinforcement,v.extraAtLaunch);
            if(layout>=112){
                (*this)(v.service,v.claimed,v.nextIncome);
                require(v.service>=Service::Supply&&v.service<=Service::Workshop&&v.nextIncome>=0);
            }
            if constexpr(is_same_v<T,Relay>)(*this)(v.occupant,v.progress,v.contested);
        }else if constexpr(is_same_v<T,ProtocolState>){
            (*this)(v.learned,v.merit,v.lossMerit,v.casts,v.readyAt);
            if constexpr(Reading)if(layout<112){
                // Preserve the earned level and percentage toward the next point.
                constexpr std::array<int,5> old{0,520,1360,2580,4160};
                require(v.merit>=0&&v.merit<=old.back()&&v.lossMerit>=0&&v.lossMerit<=v.merit);
                const int stage=int(std::upper_bound(old.begin(),old.end(),v.merit)-old.begin())-1;
                if(stage==4)v.merit=protocolThresholds.back();
                else v.merit=protocolThresholds[stage]+(v.merit-old[stage])*
                     (protocolThresholds[stage+1]-protocolThresholds[stage])/(old[stage+1]-old[stage]);
            }
            require(v.merit>=0&&v.merit<=protocolThresholds.back()&&v.lossMerit>=0&&v.lossMerit<=v.merit&&v.casts>=0);
            require(v.points()>=0);
        }else if constexpr(is_same_v<T,ProtocolField>){
            (*this)(v.id,v.side,v.p,v.begin);
            require(v.side>=0&&v.side<=1&&validProtocol(v.id)&&v.begin>=0);
        }else if constexpr(is_same_v<T,Economy>){
            (*this)(v.cash,v.earned,v.spent,v.kills,v.losses,v.used,v.power,v.pop,v.reserved,v.crushed,v.seaIncome);
            require(v.cash>=0&&v.cash<1000000000);
        }else if constexpr(is_same_v<T,Tension>){
            (*this)(v.heat,v.balance,v.alert,v.baseAlarm,v.hold,v.mood);
            require(v.mood>=Mood::Build&&v.mood<=Mood::Loss);
        }else if constexpr(is_same_v<T,Message>)(*this)(v.text,v.expiry,v.tone);
        else if constexpr(is_same_v<T,Effect>){
            (*this)(v.kind,v.a,v.b,v.begin,v.life,v.side,v.radius,v.h,v.h2,v.ammo,v.value);
            require(v.kind>=Fx::Fire&&v.kind<=Fx::Scorch&&v.life>0&&v.ammo>=Hit::Rifle&&v.ammo<=Hit::None);
            require(v.side>=-1&&v.side<=1&&(v.kind!=Fx::Fire||v.side>=0));
        }else if constexpr(is_same_v<T,Shot>){
            (*this)(v.from,v.victim,v.side,v.start,v.end,v.time,v.flight,v.ammo,v.amount,v.radius,v.empowered);
            require(v.side>=0&&v.side<=1&&v.ammo>=Hit::Rifle&&v.ammo<Hit::None&&v.flight>=0);
        }else if constexpr(is_same_v<T,Beacon>){
            (*this)(v.source,v.side,v.kind,v.p,v.start,v.duration,v.exhibition,v.wing,v.tracked);
            require(v.side>=0&&v.side<=1&&v.kind>=K::Rifle&&v.kind<K::Count&&v.duration>0);
        }else if constexpr(is_same_v<T,Rain>){
            (*this)(v.source,v.side,v.p,v.start,v.own,v.next);
            require(v.side>=0&&v.side<=1&&v.next>=0&&v.next<Rain::pieces);
        }else if constexpr(is_same_v<T,FieldMine>){
            (*this)(v.from,v.side,v.p,v.armed);require(v.side>=0&&v.side<=1);
        }else if constexpr(is_same_v<T,Smoke>){
            (*this)(v.side,v.p,v.begin,v.until);require(v.side>=0&&v.side<=1);
        }else if constexpr(is_same_v<T,Game::Zone>){
            (*this)(v.origin,v.side,v.p,v.begin,v.until,v.next);require(v.side>=0&&v.side<=1);
        }else if constexpr(is_same_v<T,Fallen>){
            (*this)(v.p,v.yaw,v.side,v.wing,v.hero,v.wet,v.pose,v.until);
            require(v.side>=0&&v.side<=1&&v.pose>=0&&v.pose<2);
        }else if constexpr(is_same_v<T,Sighting>){
            (*this)(v.id,v.kind,v.faction,v.p,v.seen,v.hidden);
            require(v.id>0&&building(v.kind)&&!civic(v.kind)&&ix(v.kind)<kinds&&v.seen>=0&&
                (v.faction==Faction::Seawall||v.faction==Faction::Gale));
        }else if constexpr(is_same_v<T,Observation>){
            (*this)(v.id,v.kind,v.p,v.value,v.seen,v.armedTower);require(v.kind>=K::Rifle&&v.kind<K::Count);
        }else if constexpr(is_same_v<T,Ambush>)(*this)(v.target,v.p,v.until);
        else if constexpr(is_same_v<T,RadioLine>)(*this)(v.text,v.when,v.point);
        else if constexpr(is_same_v<T,Expert>){
            (*this)(v.mode,v.next,v.nextScout,v.advantage,v.showStart,v.baseSeen,v.strength,v.opposition,
                v.nextCapture,v.nextTaunt,v.gathered,v.nextStunt,v.lastWarning,v.enemyArmor,v.enemyInfantry,
                v.enemyAircraft,v.enemyNavy,v.enemyTech,v.retreats,v.focusOrders,v.captures,v.replicas,v.parades,
                v.selfShots,v.enemyShots,v.speeches,v.copyReceipt,v.trialReceipt,v.paradeLosses,v.scout,v.engineer,
                v.prize,v.copyId,v.trialPlant,v.trialUnit,v.blueprint,v.reproduced,v.designer,v.square,v.broadcast,
                v.broadcastUntil,v.ranksById,v.posts,v.observed,v.ambushes,v.radio);
            require(v.mode>=Intent::Contest&&v.mode<=Intent::Finish&&v.blueprint>=K::Rifle&&v.blueprint<=K::None&&
                v.reproduced>=K::Rifle&&v.reproduced<=K::None&&(v.designer==Faction::Gale||v.designer==Faction::Seawall));
        }else if constexpr(is_same_v<T,Brain>){
            (*this)(v.next,v.wave,v.lastDefend,v.combinedThink,v.nextStrategic,v.attackAfter,v.strategicFired,
                v.savings,v.attacks,v.purchased,v.wallRuns,v.ramOrders,v.breaches,v.wallA,v.wallB,v.wallAfter,
                v.fortAfter,v.sortie,v.seaWave,v.groundAlert,v.planes,v.vessels,v.seaOrders,v.airOrders,v.landings,
                v.airdrops,v.core,v.airThreat,v.navalThreat);
            if(layout>=112)(*this)(v.airLoad,v.expansions,v.claims,v.objectiveRuns,v.extraOrders,
                v.airUntil,v.nextExpedition,v.nextClaim,v.expandSince,v.nextMobilize,v.pioneer,v.expansion,v.avoidMine,v.avoidUntil);
            if(layout>=114){
                (*this)(v.sites,v.searchIndex,v.coastLeg,v.visited,v.outpost,v.expireOutpost,
                        v.roller,v.rollerHome,v.chargeUntil,v.chargeAfter);
                for(int cursor:v.searchIndex)require(cursor>=0&&cursor<2048);
                for(int cursor:v.coastLeg)require(cursor>=0&&cursor<16);
            }
        }else if constexpr(is_same_v<T,Contact>){
            (*this)(v.p,v.victim,v.when);require(v.victim>=K::Rifle&&v.victim<=K::House);
        }else{
            using E=typename T::value_type;
            constexpr int limit=is_same_v<E,Entity>?50000:is_same_v<E,Relay>?2000:
                is_same_v<E,Work>||is_same_v<E,Order>?96:is_same_v<E,P>?World::cells:64000;
            uint32_t n=uint32_t(v.size());value(n);require(n<=limit&&n<=left);left-=n;
            if constexpr(Reading){
                require(n<=in.size());
                if constexpr(is_same_v<E,Relay>)v.assign(n,Relay(K::House,-1,{}));
                else v.resize(n);
            }
            for(auto& item:v)value(item);
        }
    }
    template<class G>void world(G& g){
        (*this)(g.mist,g.started,g.drill,g.joint,g.arsenal,g.field,g.heroes,g.coast,g.winner,g.lastReceipt,
            g.clock,g.fogRevision,g.sides,g.tension,g.expert,g.brain,g.entities,g.relays,g.houses,g.fallen,
            g.missions,g.scans,g.rains,g.traps,g.smoke,g.zones,g.launches,g.intercepted,g.contacts,
            g.lastLanding,g.effects,g.shots,g.messages,g.fog,g.opponentFog,
            g.grid.revision,g.water.revision,g.littoral.revision);
        if(layout>=11)(*this)(g.protocols,g.protocolFields);
        if(layout==blitzLayout||layout==duelBlitzLayout||layout==nativeBlitzLayout||layout==raceBlitzLayout)(*this)(g.autoReinforce);
        if(layout>=duelLayout)(*this)(g.memory[0],g.memory[1],g.noExhibition);
    }
};

bool factionOk(Faction f){return f==Faction::Gale||f==Faction::Seawall;}
SaveSummary header(Archive<true>& ar){
    uint32_t tag=0,ver=0,size=0,sum=0;
    ar(tag,ver,size,sum);
    ar.layout=ver;
    require(tag==magic&&(ver==fieldLayout||ver==raceLayout||ver==raceBlitzLayout||ver==nativeLayout||ver==nativeBlitzLayout||ver==fundedLayout||ver==duelLayout||ver==duelBlitzLayout||ver==blitzLayout||ver==version||ver==112||ver==lastHitLayout||ver==11||ver==9)&&size==ar.in.size()&&size<=maxBytes&&checksum(ar.in)==sum);
    SaveSummary s;
    s.blitz=ver==blitzLayout||ver==duelBlitzLayout||ver==nativeBlitzLayout||ver==raceBlitzLayout;
    ar(s.large,s.difficulty,s.frame,s.player,s.enemy);
    require(s.difficulty>=-1&&s.difficulty<=3&&s.frame>=0&&s.frame<=100000000&&factionOk(s.player)&&factionOk(s.enemy));
    s.state=SlotState::Ready;
    return s;
}
// Existing battles keep their original objectives and IDs. Relocating a live
// refinery or a garrison would invalidate orders, projectiles and occupants.
void upgradeIndustry(Game& g){
    for(auto& s:g.relays){s.claimed=s.side>=0;s.nextIncome=g.frame+supplyTicks;}
    g.expert.advantage=-1;
    for(auto& e:g.entities)if(e.kind==K::Refinery)e.rallyMine=-1;
    for(auto& r:g.entities)if(r.alive&&r.kind==K::Refinery){
        int chosen=-1;float best=1e9f;
        for(int i=0;i<int(g.arena.mines.size());++i){
            float d=dist(g.arena.mines[i].pad,r.p);
            if(d<best&&!g.refineryAt(i)){best=d;chosen=i;}
        }
        r.rallyMine=chosen;r.nextIncome=g.frame+cycleTicks;
        if(chosen>=0)r.rally=g.arena.mines[chosen].p;
    }
    for(auto& t:g.entities)if(t.alive&&t.kind==K::Hauler){
        if(t.cargo)t.cargo=Ore::value;
        const bool mining=t.order.type==Act::Mine;
        std::erase_if(t.orders,[](const Order& o){return o.type==Act::Mine;});
        if(!mining)continue;
        t.path.clear();t.harvest=0;t.order={};
    }
    for(auto& r:g.entities)if(r.alive&&r.kind==K::Refinery&&r.rallyMine>=0&&r.ready()){
        Entity* closest=nullptr;float best=1e9f;
        for(auto& t:g.entities)if(t.alive&&t.side==r.side&&t.kind==K::Hauler&&!t.anchored&&t.order.type==Act::Idle){
            float score=dist(r.p,t.p)-(t.home==r.id?500.f:0.f);
            if(score<best){best=score;closest=&t;}
        }
        if(!closest)continue;
        closest->home=r.id;closest->order={Act::Mine,g.arena.mines[r.rallyMine].p,0,r.rallyMine};
        closest->order.refinery=r.id;
    }
}
void validate(const Game& g,const BookMark& book){
    require(g.winner>=-1&&g.winner<=Game::simultaneousDraw&&g.clock==g.frame*timeStep&&g.lastReceipt>=0);
    require(g.relays.size()==(g.drill?0:g.arena.stations.size())||
        (!g.drill&&g.relays.size()==(g.arena.large?4u:2u)&&
        std::all_of(g.relays.begin(),g.relays.end(),[](const Relay& e){return e.supply()&&e.seaborne;})));
    require(g.houses.size()>=(g.drill?0:g.arena.towns.size()));
    require(g.grid.revision>=0&&g.water.revision>=0&&g.littoral.revision>=0);
    require(g.brain.purchased>=0&&g.brain.attacks>=0&&g.brain.seaOrders>=0&&g.brain.airOrders>=0&&
        g.brain.planes>=0&&g.brain.vessels>=0);
    for(int s:{0,1}){
        const auto& t=g.protocols[s];unsigned allowed=0;
        for(int i=0;i<protocolsPerSide;i++){
            auto id=protocolAt(g.factions[s],i);
            allowed|=protocolBit(id);
            require(!t.has(id)||t.parent(id));
            require(t.readyAt[i]>=0&&t.readyAt[i]<=g.frame+protocolSpec(id).cooldown*20);
        }
        require((t.learned&~allowed)==0);
    }
    for(auto& event:g.protocolFields){
        auto& spec=protocolSpec(event.id);
        require(g.hasProtocol(event.side,event.id)&&event.begin<=g.frame&&g.frame-event.begin<=spec.delay+spec.duration);
        require((spec.active()||event.id==ProtocolId::Reactor)&&g.arena.inside(event.p));
    }
    auto validId=[&](Id id){return id>=-int(g.relays.size()+g.houses.size())&&id<=int(g.entities.size());};
    auto oreSlot=[&](int n){return n>=-1&&n<int(g.arena.mines.size());};
    require(oreSlot(g.brain.expansion)&&oreSlot(g.brain.avoidMine)&&validId(g.brain.pioneer));
    require(validId(g.brain.roller)&&(g.brain.rollerHome==World::invalid||g.arena.inside(g.brain.rollerHome)));
    require(g.brain.outpost==World::invalid||g.arena.inside(g.brain.outpost));
    for(auto& s:g.brain.sites)require(validId(s.id)&&s.id>0&&keepsInPlay(s.kind)&&g.arena.inside(s.p)&&s.seen<=g.clock);
    require(g.brain.airLoad>=0&&g.brain.airLoad<=10000);
    auto validOrder=[&](const Order& o){
        require(oreSlot(o.mine)&&(o.type!=Act::Mine||o.mine>=0)&&validId(o.target)&&validId(o.refinery));
        if(o.type==Act::Attack||o.type==Act::Engineer||o.type==Act::Board||o.type==Act::Garrison)require(o.target);
    };
    auto validateEntity=[&](const Entity& e,Id id,K kind=K::None){
        require(e.id==id&&e.side<2&&e.side>=(id<0?-1:0)&&factionOk(e.faction));
        require(id<0?e.kind==kind:e.kind>=K::Rifle&&e.kind<K::Count);
        require(!e.anchored||e.kind==K::Hauler);
        require(!e.alternate||e.kind==K::Tank);
        require(!e.fieldFort||e.kind==K::House);
        require(e.flight>=Flight::Ready&&e.flight<=Flight::Stranded&&World::within(e.p));
        require(e.wallMask>=0&&e.wallMask<16&&e.reinforce>=0&&e.reinforce<=squadCount);
        require(oreSlot(e.rallyMine)&&validId(e.target)&&validId(e.home)&&validId(e.carrier)&&validId(e.hangar));
        require(e.extraAtLaunch>=0&&e.extraAtLaunch<=e.extraBombs());
        require(e.rounds>=0&&e.rounds<=e.roundLimit()&&e.cargo>=0&&e.queue.size()<=10);
        validOrder(e.order);for(const auto& o:e.orders)validOrder(o);
        require(e.passengers.size()<=16);
        for(Id passenger:e.passengers){
            require(passenger>0&&validId(passenger));
            auto& member=g.entities[passenger-1];
            require(!member.alive&&member.carrier==e.id&&member.side==e.side);
        }
    };
    int id=0;
    for(auto& u:g.entities)validateEntity(u,++id);
    id=0;
    for(auto& u:g.relays)validateEntity(u,--id,K::Station);
    for(auto& u:g.houses)validateEntity(u,--id,K::House);
    for(auto& p:g.shots)require(validId(p.from)&&validId(p.victim));
    for(auto& b:g.missions)require(validId(b.source)&&superweapon(b.kind));
    for(auto& b:g.scans)require(validId(b.source)&&validId(b.tracked));
    for(Id selected:book.selected)require(validId(selected));
    if(book.fullProtocols)require(g.joint&&!g.drill&&g.protocols[0].merit==protocolThresholds.back()
                                  &&g.protocols[1].merit==protocolThresholds.back());
}
SaveBytes readBytes(const fs::path& path){
    ifstream stream(path,ios::binary|ios::ate);
    auto size=stream.tellg();
    require(size>0&&size<=streamoff(maxBytes+16));
    SaveBytes bytes(static_cast<size_t>(size));
    stream.seekg(0);
    require(bool(stream.read(reinterpret_cast<char*>(bytes.data()),bytes.size())));
    return bytes;
}
}
std::uint64_t replaySignature(const Game& g){
    // Use the exact field order of a save, never object addresses, capacity
    // or padding. Four interleaved lanes keep per-tick checks inexpensive
    // even with two full fog rasters. This is a drift check, not a signature
    // of authorship. The replay footer separately verifies the whole save.
    thread_local Archive<false> ar;
    ar.out.clear();ar.left=1000000;
    ar.out.reserve(640*1024);
    ar(g.arena.large,g.difficulty,g.frame,g.factions);
    ar.layout=g.legacy?(g.blitz?blitzLayout:version):(g.blitz?duelBlitzLayout:duelLayout);
    ar.world(g);
    if(g.nativePlan)ar(g.nativePlan,g.openingCash);
    if(g.fieldScreen)ar(g.nextFootScout);
    constexpr std::uint64_t prime=1099511628211ull;
    std::uint64_t h[4]={14695981039346656037ull,std::uint64_t(ar.out.size()),104729,65537};
    auto p=ar.out.data();
    std::size_t left=ar.out.size();
    while(left>=32){
        std::uint64_t words[4];memcpy(words,p,32);
        for(int j=0;j<4;++j)h[j]=(h[j]^words[j])*prime;
        p+=32;left-=32;
    }
    auto v=h[0];
    for(int i=1;i<4;++i)v=(v^h[i])*prime;
    for(std::size_t i=0;i<left;++i)v=(v^p[i])*prime;
    return v;
}
SaveBytes packSave(const Game& g,const BookMark& book,bool canonical){
    Archive<false> ar;
    ar.out.reserve(640*1024);
    ar.layout=g.legacy?(g.blitz?blitzLayout:version):(g.blitz?duelBlitzLayout:duelLayout);
    // Preserve the canonical .7 world layout for journal hashes and old films.
    // A saved standard game also needs the public starting budget after reload.
    if(!canonical&&!g.legacy&&!g.blitz&&!g.joint&&!g.drill)ar.layout=fundedLayout;
    if(g.nativePlan&&!g.legacy)ar.layout=g.blitz?nativeBlitzLayout:nativeLayout;
    // As with preciseGround the rule travels in the journal header. Keep
    // canonical world digests identical for identical simulated states.
    if(!canonical&&g.garrisonRace&&!g.legacy)ar.layout=g.blitz?raceBlitzLayout:raceLayout;
    if(g.fieldScreen)ar.layout=fieldLayout;
    ar(g.arena.large,g.difficulty,g.frame,g.factions,book);
    ar.world(g);
    if(ar.layout==fundedLayout)ar(g.openingCash);
    if(ar.layout>=nativeLayout)ar(g.nativePlan,g.openingCash);
    if(ar.layout==fieldLayout)ar(g.nextFootScout);
    uint32_t size=uint32_t(ar.out.size()),sum=checksum(ar.out);
    Archive<false> head;
    head.out.reserve(16+size);
    head(magic,ar.layout,size,sum);
    head.raw(ar.out.data(),size);
    return std::move(head.out);
}
Restored unpackSave(std::span<const std::uint8_t> data) noexcept try {
    Archive<true> ar;ar.in=data;
    auto s=header(ar);
    Restored result;
    ar(result.book);
    result.game=std::make_unique<Game>(s.difficulty,false,false,false,s.large,false,false,s.player,s.enemy);
    auto& g=*result.game;
    g.frame=s.frame;g.blitz=s.blitz;g.legacy=ar.layout<duelLayout;
    g.garrisonRace=ar.layout>=raceLayout;
    g.fieldScreen=ar.layout==fieldLayout;
    ar.world(g);
    if(ar.layout>=nativeLayout){
        ar(g.nativePlan,g.openingCash);
        if(g.fieldScreen){
            ar(g.nextFootScout);
            require(g.nativePlan&&g.difficulty>=2&&!g.joint&&!g.blitz&&g.nextFootScout>=0&&
                    int64_t(g.nextFootScout)<=int64_t(g.frame)+2400);
        }
        require(g.openingCash>=minOpeningCash&&g.openingCash<=maxOpeningCash);
        if(g.nativePlan||!g.garrisonRace){
            require(g.difficulty>=0&&g.difficulty<=3&&!g.drill&&(!g.joint||g.blitz));
            require(g.nativePlan>=Game::Watch&&g.nativePlan<=Game::Aviation);
        }
    }else if(ar.layout==fundedLayout){
        ar(g.openingCash);
        require(!g.joint&&!g.blitz&&!g.drill&&g.openingCash>=minOpeningCash&&g.openingCash<=maxOpeningCash);
    }else g.openingCash=priorOpeningCash;
    require(ar.in.empty());
    for(auto& u:g.entities){
        require(u.side==0||u.side==1);
        u.upgrades=g.protocols[u.side].learned;
    }
    if(ar.layout<112)upgradeIndustry(g);
    validate(g,result.book);
    for(auto& seen:g.memory)for(auto& b:seen)require(b.seen<=g.frame&&g.arena.inside(b.p));
    // Recreate only derived navigation/capacity caches. The counter values
    // identify paths interrupted by wall placement on the very next tick.
    int land=g.grid.revision,sea=g.water.revision,both=g.littoral.revision;
    g.grid.revision=0;g.refresh();
    g.grid.revision=land;g.water.revision=sea;g.littoral.revision=both;
    g.sounds.clear();
    return result;
}catch(...){return {};}
Restored readSave(const std::filesystem::path& path) noexcept try {
    return unpackSave(readBytes(path));
}catch(...){return {};}
SaveSummary readSummary(const std::filesystem::path& path) noexcept try {
    if(!std::filesystem::exists(path))return {};
    auto bytes=readBytes(path);
    Archive<true> ar;ar.in=bytes;
    auto result=header(ar);
    if(ar.layout>=duelLayout){BookMark book;ar(book);result.rival=book.rival;}
    auto stamp=std::filesystem::last_write_time(path);
    result.savedAt=std::chrono::system_clock::to_time_t(std::chrono::clock_cast<std::chrono::system_clock>(stamp));
    return result;
}catch(...){SaveSummary s;s.state=SlotState::Invalid;return s;}
bool writeSave(const std::filesystem::path& path,const Game& g,const BookMark& book,bool overwrite) noexcept try {
    // Mission scripts and in-flight state only live in temporary mission checkpoints.
    auto mission=[](const Entity& u){return u.feature!=Special::None;};
    if(std::any_of(g.houses.begin(),g.houses.end(),mission)||
       std::any_of(g.entities.begin(),g.entities.end(),mission))return false;
    auto bytes=packSave(g,book);
    if(!path.parent_path().empty())std::filesystem::create_directories(path.parent_path());
    auto tmp=path;
    tmp+=L"."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetTickCount64())+L".new";
    HANDLE file=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    DWORD written=0;
    bool ok=WriteFile(file,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr)
        &&written==bytes.size()&&FlushFileBuffers(file);
    CloseHandle(file);
    if(ok&&MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH|(overwrite?MOVEFILE_REPLACE_EXISTING:0)))return true;
    DeleteFileW(tmp.c_str());
    return false;
}catch(...){return false;}
}
