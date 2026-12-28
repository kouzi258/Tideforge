#include "state.hpp"
#include <tuple>

namespace forge::pvp {
namespace {
int local(int seat,int value){return value<0||value>1?value:value^seat;}
void number(Writer& out,std::size_t n){
    do{auto b=Byte(n&127);n>>=7;out(Byte(b|(n?128:0)));}while(n);
}
unsigned number(Reader& in){
    unsigned v=0;
    for(int i=0;i<4;i++){
        Byte b;in(b);v|=(b&127u)<<(7*i);if(b<128)return v;
    }
    throw Invalid();
}
template<class IO,class T,class Fn>void list(IO& io,T& t,int limit,Fn each){
    int n=int(t.size());io(n);require(n>=0&&n<=limit);
    if constexpr(!IO::writing)t.resize(n);
    for(auto& e:t)each(e);
}
template<class IO,class T>void group(IO& io,T& ids){
    list(io,ids,maxGroup,[&](auto& id){io(id);require(id>0&&id<=maxId);});
}
template<class IO,class T>void economy(IO& io,T& s){
    io(s.cash,s.earned,s.spent,s.kills,s.losses,s.used,s.power,s.pop,s.reserved,s.crushed,s.seaIncome);
}
template<class IO,class T>void protocol(IO& io,T& p){
    io(p.learned,p.merit,p.lossMerit,p.casts);
    for(auto& i:p.readyAt)io(i);
}
template<class IO,class T>void unit(IO& io,T& e,int seat,int mines){
    int side=local(seat,e.side);
    io(e.id,side,e.kind,e.faction,e.alive,e.p,e.previous,e.hp,e.yaw,e.turret,e.moving,e.step,e.seaborne);
    require(side>=-1&&side<2&&e.faction<=Faction::Gale&&e.kind<=K::House&&e.kind!=K::None);
    if constexpr(!IO::writing)e.side=side;
    io(e.flight,e.wallMask,e.upgrades,e.service,e.claimed,e.momentum,e.shield,e.bump,e.anchored,e.alternate,
       e.fieldFort,e.expires,e.stimulant,e.rooted,e.chargeUntil,e.channel,e.reinforcement,e.capturedDesign,
       e.shot,e.lastHit,e.lastFire,e.smoked,e.skill,e.cooldown,e.slowed,e.marked,e.transform,e.deploy,e.repairFx,
       e.killValue,e.altitude,e.bank,e.pitch,e.disarmed,e.exposed,e.repair);
    require(e.service<=Service::Workshop&&e.flight<=Flight::Stranded&&e.killValue>=0&&e.killValue<100000000);
    require(e.wallMask>=0&&e.wallMask<16&&e.hp>=0&&e.hp<100000&&e.step>=0&&e.step<1000000);
    // Enemy orders, rally points, production, cargo and control groups are
    // private even while the unit itself is visible.
    if(side!=0)return;
    io(e.groups,e.reinforce,e.attackRally,e.hasRally,e.rally,e.rallyMine,e.cargo,e.carrier,
       e.occupied,e.lowering,e.harvest,e.work,e.burst,e.target,e.home,e.nextIncome,e.slots,e.rounds,
       e.hangar,e.resupply,e.extraAtLaunch,e.interceptTimer);
    require(e.rallyMine>=-1&&e.rallyMine<mines&&e.reinforce>=0&&e.reinforce<=squadCount);
    group(io,e.passengers);
    auto order=[&](auto& o){
        int original=local(seat,o.originalSide);
        io(o.type,o.dest,o.target,o.mine,o.approach,original,o.refinery,o.leg,o.memory);
        require(o.type<=Act::Dive&&o.leg<=Leg::ResumeMine&&o.mine>=-1&&o.mine<mines);
        if constexpr(!IO::writing)o.originalSide=original;
    };
    order(e.order);list(io,e.orders,32,order);
    list(io,e.queue,12,[&](auto& w){
        io(w.kind,w.fraction,w.receipt);require(ix(w.kind)<kinds&&w.fraction>=0&&w.fraction<1.5f);
    });
}
template<class IO,class T>void relay(IO& io,T& r,int seat,int mines){
    unit(io,r,seat,mines);
    int occupant=local(seat,r.occupant);
    io(occupant,r.progress,r.contested);
    require(occupant>=-1&&occupant<=1&&r.id<0&&civic(r.kind));
    if constexpr(!IO::writing)r.occupant=occupant;
}
template<class IO,class T>void beacon(IO& io,T& b){
    io(b.source,b.side,b.kind,b.p,b.start,b.duration,b.wing,b.tracked);
    require(b.side>=0&&b.side<2&&ix(b.kind)<kinds&&b.duration>0);
}
template<class IO,class T>void effect(IO& io,T& e){
    io(e.kind,e.a,e.b,e.begin,e.life,e.side,e.radius,e.h,e.h2,e.ammo,e.value);
    require(e.kind<=Fx::Scorch&&e.ammo<=Hit::None&&e.life>0&&e.side>=-1&&e.side<2);
}
template<class IO,class T>void record(IO& io,T& f){
    io(f.id,f.kind,f.faction,f.p,f.seen,f.hidden);
    require(f.id>0&&ix(f.kind)<kinds&&f.faction<=Faction::Gale);
}
template<class IO,class T>void area(IO& io,T& a){
    io(a.id,a.side,a.p,a.begin);require(validProtocol(a.id)&&a.side>=0&&a.side<2);
}
template<class IO,class T>void contact(IO& io,T& a){
    io(a.p,a.victim,a.when);require(a.victim<=K::House);
}
template<class IO,class T>void fallen(IO& io,T& f){
    io(f.p,f.yaw,f.side,f.wing,f.hero,f.wet,f.pose,f.until);require((f.side==0||f.side==1)&&(f.pose==0||f.pose==1));
}
template<class IO,class T>void mine(IO& io,T& m){
    io(m.from,m.side,m.p,m.armed);require(m.side==0||m.side==1);
}
template<class IO,class T>void smoke(IO& io,T& s){
    io(s.side,s.p,s.begin,s.until);require(s.side==0||s.side==1);
}
template<class IO,class T>void zone(IO& io,T& z){
    io(z.origin,z.side,z.p,z.begin,z.until,z.next);require(z.side==0||z.side==1);
}
template<class IO,class T>void sound(IO& io,T& s){
    io(s.id,s.p,s.volume);require(s.id<=Cue::Surge&&s.volume>=0&&s.volume<=8);
}
// The derived collision grid needs rebuilding only if a footprint changed.
std::vector<std::tuple<int,int,float,float>> footprints(const Game& g){
    std::vector<std::tuple<int,int,float,float>> b;
    auto inspect=[&](auto& list){
        for(auto& e:list)if(e.alive&&(building(e.kind)||e.anchored))b.emplace_back(e.id,ix(e.kind),e.p.x,e.p.z);
    };
    inspect(g.entities);inspect(g.houses);inspect(g.relays);
    return b;
}
}

// A reliable WebSocket preserves ordering. Send only differing byte ranges,
// including a small unchanged gap where two headers would cost more.
void encodeChanges(Writer& out,const Bytes& before,const Bytes& current){
    require(current.size()<=maxState);
    out(U32(current.size()));
    auto same=[&](std::size_t i){return current[i]==(i<before.size()?before[i]:Byte(0));};
    std::size_t i=0,n=current.size();
    while(i<n){
        auto offset=i;
        while(i<n&&same(i))++i;
        number(out,i-offset);
        if(i==n)break;
        offset=i;
        std::size_t last=i+1;
        for(;i<n&&i<last+4;++i)if(!same(i))last=i+1;
        i=last;
        number(out,i-offset);
        out.raw(current.data()+offset,i-offset);
    }
}
Bytes decodeChanges(Reader& in,const Bytes& before){
    U32 size;in(size);require(size>0&&size<=maxState);
    auto current=before;current.resize(size);
    std::size_t i=0;
    while(i<size){
        auto skip=number(in);require(skip<=size-i);i+=skip;
        if(i==size)break;
        auto n=number(in);require(n&&n<=size-i);
        in.raw(current.data()+i,n);i+=n;
    }
    return current;
}

void Projection::sample(const Game& g,int side){
    if(revision!=g.fogRevision){
        revision=g.fogRevision;
        auto& visible=side?g.opponentFog:g.fog;
        Writer w;
        int first=0;Byte prev=0;
        for(int i=0;i<World::cells;i++){
            Byte next=visible[i]==2?2:known[i]?1:0;
            known[i]=next;
            if(prev==next)continue;
            if(prev)w(first,i-first,prev);
            first=i;prev=next;
        }
        if(prev)w(first,World::cells-first,prev);
        w(-1);terrain=w.finish();
    }
    Group arrived,inside;
    for(auto& e:g.entities)if(e.side==side){
        if(e.carrier>0)inside.push_back(e.id);
        if(!e.alive)continue;
        if(!e.carrier&&std::binary_search(aboard.begin(),aboard.end(),e.id))arrived.push_back(e.id);
        if(e.lastHit>=g.clock-timeStep*.6f){
            auto match=std::find_if(alerts.begin(),alerts.end(),[&](auto& a){return a.recent(g.clock)&&close(a.p,e.p,8);});
            if(match==alerts.end())match=std::prev(alerts.end());
            std::move_backward(alerts.begin(),match,match+1);
            alerts.front()={e.p,e.kind,g.clock};
        }
    }
    aboard=std::move(inside);
    if(!arrived.empty())landing=std::move(arrived);
}

void Projection::write(Writer& out,const Game& g,int side){
    Writer w;w.data.reserve(32768);
    int mines=int(g.arena.mines.size());
    w(g.frame,local(side,g.winner),revision,g.launches[side],g.intercepted[side]);
    economy(w,g.sides[side]);protocol(w,g.protocols[side]);
    for(auto& a:alerts)contact(w,a);
    group(w,landing);
    auto visible=[&](const Entity& e){return (e.carrier&&e.side==side)||g.hasIntel(side,e);};
    auto filtered=[&](const auto& source,auto show,auto write){
        int n=0;auto pos=w.data.size();w(n);
        for(const auto& e:source)if(show(e)){write(e);++n;}
        std::memcpy(w.data.data()+pos,&n,4);
    };
    filtered(g.entities,visible,[&](auto& e){unit(w,e,side,mines);});
    w(int(g.relays.size()),int(g.houses.size()));
    for(auto& e:g.relays){
        if(visible(e))relay(w,e,side,mines);
        else{
            // The station flag and service are public on the tactical map.
            // A hidden engineer's capture progress is private.
            Relay flag(K::Station,e.id,e.p);
            flag.alive=e.alive;flag.side=e.side;flag.service=e.service;flag.seaborne=e.seaborne;
            relay(w,flag,side,mines);
        }
    }
    for(auto& e:g.houses){
        if(visible(e))relay(w,e,side,mines);
        else if(e.fieldFort){
            Relay empty(K::House,e.id,{});empty.alive=false;empty.fieldFort=true;
            relay(w,empty,side,mines);
        }else{
            // Fog only exposes the original public town footprint.
            Relay neutral(K::House,e.id,e.p);
            relay(w,neutral,side,mines);
        }
    }
    list(w,g.memory[side],maxId,[&](auto& f){record(w,f);});
    auto publicArea=[&](auto& a){return a.side==side||g.canSee(side,a.p);};
    auto change=[&](auto a){a.side=local(side,a.side);return a;};
    filtered(g.protocolFields,publicArea,[&](auto a){a=change(a);area(w,a);});
    filtered(g.missions,[](auto&){return true;},[&](auto a){a=change(a);beacon(w,a);});
    filtered(g.scans,[&](auto& a){return a.side==side;},[&](auto a){a=change(a);beacon(w,a);});
    filtered(g.fallen,[&](auto& f){return g.canSee(side,f.p);},[&](auto a){a=change(a);fallen(w,a);});
    filtered(g.traps,[&](auto& m){return g.mineVisible(side,m);},[&](auto a){a=change(a);mine(w,a);});
    filtered(g.smoke,publicArea,[&](auto a){a=change(a);smoke(w,a);});
    filtered(g.zones,publicArea,[&](auto a){a=change(a);zone(w,a);});
    filtered(g.effects,[&](auto& e){
        if(e.kind==Fx::Income&&e.side!=side)return false;
        return (g.canSee(side,e.a)&&g.canSee(side,e.b))||e.side==side;
    },[&](auto e){e=change(e);effect(w,e);});
    // Only audible battlefield effects. Order acknowledgements, purchases
    // and "ready" cues are generated from the recipient's own screen.
    filtered(g.sounds,[&](auto& s){return s.id>=Cue::Gun&&s.p!=P{}&&g.canSee(side,s.p);},
             [&](auto& s){sound(w,s);});
    w.raw(terrain.data(),terrain.size());
    encodeChanges(out,previous,w.data);previous=w.finish();
}

void Replica::read(Reader& in,Game& g){
    auto current=decodeChanges(in,previous);
    Reader r(current);
    int mines=int(g.arena.mines.size());
    int fog;
    r(g.frame,g.winner,fog,g.launches[0],g.intercepted[0]);
    require(g.frame>=0&&g.frame<=10000000&&g.winner>=-1&&g.winner<=2&&fog>=0);
    g.clock=g.frame*timeStep;g.started=true;
    Economy balance;economy(r,balance);protocol(r,g.protocols[0]);
    for(auto& a:g.contacts)contact(r,a);
    group(r,g.lastLanding);
    auto old=footprints(g);
    int n;r(n);require(n>=0&&n<=4096);
    Id last=0;
    for(int i=0;i<n;i++){
        Entity e;unit(r,e,0,mines);
        require(e.id>last&&e.id<=maxId&&e.side>=0&&!civic(e.kind));
        while(int(g.entities.size())<e.id){
            auto& gap=g.entities.emplace_back();gap.alive=false;
        }
        for(;last<e.id-1;++last){
            auto& empty=g.entities[last];
            if(empty.id){empty=Entity{};empty.alive=false;}
        }
        g.entities[last++]=std::move(e);
    }
    while(int(g.entities.size())>last)g.entities.pop_back();
    int nr,nh;r(nr,nh);
    require(nr==int(g.arena.stations.size())&&nh>=int(g.arena.towns.size())&&nh<=4096);
    g.relays.clear();g.houses.clear();
    for(int i=0;i<nr+nh;i++){
        auto& t=i<nr?g.relays:g.houses;
        auto& h=t.emplace_back(K::House,-i-1,P{});
        relay(r,h,0,mines);
        require(h.id==-i-1&&h.kind==(i<nr?K::Station:K::House));
    }
    auto validate=[&](const auto& source){
        for(auto& e:source)for(auto id:e.passengers)
            require(id<=int(g.entities.size())&&g.entities[id-1].carrier==e.id);
    };
    validate(g.entities);validate(g.houses);
    list(r,g.memory[0],maxId,[&](auto& f){record(r,f);});
    list(r,g.protocolFields,512,[&](auto& a){area(r,a);});
    list(r,g.missions,512,[&](auto& a){beacon(r,a);});
    list(r,g.scans,512,[&](auto& a){beacon(r,a);});
    list(r,g.fallen,4096,[&](auto& a){fallen(r,a);});
    list(r,g.traps,4096,[&](auto& a){mine(r,a);});
    list(r,g.smoke,512,[&](auto& a){smoke(r,a);});
    list(r,g.zones,512,[&](auto& a){zone(r,a);});
    list(r,g.effects,8192,[&](auto& e){effect(r,e);});
    std::vector<Sound> sounds;
    list(r,sounds,64,[&](auto& s){sound(r,s);});
    for(auto& s:sounds)g.cue(s.id,s.p,s.volume);
    bool redraw=fog!=revision||g.fogRevision!=fog;
    if(redraw)g.fog.fill(0);
    int begin=0;
    while(true){
        int at;r(at);if(at==-1)break;
        int count;Byte value;r(count,value);
        require(at>=begin&&at<World::cells&&count>0&&count<=World::cells-at&&value>=1&&value<=2);
        begin=at+count;
        if(redraw)std::fill(g.fog.begin()+at,g.fog.begin()+begin,value);
    }
    r.done();
    g.fogRevision=revision=fog;
    if(old!=footprints(g)){
        g.grid.revision=0;g.refresh();
    }
    g.sides[0]=balance;g.sides[1]={};g.sides[1].cash=0;
    std::erase_if(g.messages,[&](const Message& m){return m.expiry<g.clock;});
    previous=std::move(current);
}
}
