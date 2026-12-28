#include "pvp/orders.hpp"
#include "pvp/state.hpp"
#include "match.hpp"
#include <iostream>
#include <stdexcept>
using namespace forge;
using namespace forge::pvp;
#define CHECK(x) do{if(!(x))throw std::runtime_error("failed: " #x);}while(false)

void checkOrders(){
    auto game=Settings{}.make(Faction::Seawall,Faction::Gale);
    auto& g=*game;
    CHECK(g.difficulty<0&&g.started&&g.winner<0);
    Id west=g.first(0,K::MCV)->id,east=g.first(1,K::MCV)->id;
    Action deploy(Verb::Use,west);deploy.at=World::invalid;
    CHECK(!apply(g,1,deploy).accepted);
    CHECK(apply(g,0,deploy).accepted);
    deploy.actor=east;CHECK(apply(g,1,deploy).accepted);
    for(int i=0;i<70;i++)g.tick();
    CHECK(g.find(west)->kind==K::Base&&g.find(east)->kind==K::Base);
    for(int s:{0,1}){
        Id yard=s?east:west;
        Action build(Verb::Train,yard);build.code=ix(K::Plant);build.seq=3;
        CHECK(!apply(g,1-s,build).accepted);
        CHECK(apply(g,s,build).accepted);
        CHECK(g.find(yard)->queue.front().receipt==3);
        CHECK(g.sides[s].cash==minOpeningCash-rule(K::Plant).cost);
        Action cancel(Verb::Cancel,yard);cancel.receipt=1;
        CHECK(!apply(g,s,cancel).accepted);
        cancel.receipt=3;CHECK(apply(g,s,cancel).accepted);
        CHECK(g.sides[s].cash==minOpeningCash);
        for(int k:{-1,ix(K::Base),ix(K::House),ix(K::None),1073741824}){
            build.code=k;CHECK(!apply(g,s,build).accepted);
        }
        Action sell(Verb::Sell,yard);
        CHECK(!apply(g,1-s,sell).accepted);
        auto id=g.first(s,K::Tank)->id;
        Action order;order.units={id};order.code=int(Act::Attack);order.target=s?west:east;
        CHECK(!apply(g,s,order).accepted);
        order.target=0;order.code=int(Act::Mine);order.mine=-1;
        CHECK(!apply(g,s,order).accepted);
        order.code=int(Act::Move);order.at=g.arena.bases[1-s];
        CHECK(!apply(g,1-s,order).accepted);
        CHECK(apply(g,s,order).accepted);
        order.at={0,10};order.flag=true;
        CHECK(apply(g,s,order).accepted);
        Action undo(Verb::Undo);undo.units={id};
        CHECK(apply(g,s,undo).accepted);
        Action squad(Verb::Squad);squad.units={id};squad.code=3;
        CHECK(apply(g,s,squad).accepted);
        CHECK(g.find(id)->groups==squadBit(3));
    }
}
void checkProjection(){
    auto origin=Settings{}.make(Faction::Seawall,Faction::Gale);
    auto& g=*origin;
    for(int s:{0,1}){
        Projection p;Replica replica;
        auto client=Settings{}.make(g.factions[s],g.factions[1-s]);
        Id mine=g.first(s,K::MCV)->id;
        Id enemy=g.first(1-s,K::MCV)->id;
        auto send=[&](){
            Writer w;p.sample(g,s);p.write(w,g,s);
            Reader r(w.data);replica.read(r,*client);r.done();
            return w.data.size();
        };
        auto bytes=send();
        CHECK(client->first(0,K::MCV)->id==mine&&!client->find(enemy));
        CHECK(!client->seen(g.find(enemy)->p)&&client->visible(g.find(mine)->p));
        CHECK(send()<40&&bytes<30000);
        g.find(enemy)->queue.push_back({K::Plant,.35f,73});
        g.find(enemy)->groups=7;g.find(enemy)->marked=5;
        g.sides[1-s].cash=11259;
        send();
        auto* foe=client->find(enemy);
        CHECK(foe&&foe->side==1&&foe->queue.empty()&&!foe->groups);
        CHECK(client->sides[1].cash!=11259);
        g.find(enemy)->marked=0;g.find(enemy)->queue.clear();g.find(enemy)->groups=0;
        send();CHECK(!client->find(enemy));
        for(auto& h:g.houses)if(!g.hasIntel(s,h)){
            h.side=1-s;h.hp=5;h.claimed=true;
            send();
            auto* unknown=client->find(h.id);
            CHECK(unknown&&unknown->side==-1&&unknown->hp>5&&!unknown->claimed);
            h.side=-1;h.hp=float(h.maxHealth());h.claimed=false;
            break;
        }
        for(auto& post:g.relays)if(!g.hasIntel(s,post)){
            post.occupant=1-s;post.progress=2;
            send();
            CHECK(client->objective(post.id)->occupant==-1&&client->objective(post.id)->progress==0);
            post.occupant=-1;post.progress=0;
            break;
        }
        p.previous.clear();replica.previous.clear();
        send();CHECK(client->find(mine)->side==0&&!client->find(enemy));
        Writer w;p.write(w,g,s);
        w.data.pop_back();Reader broken(w.data);
        bool rejected=false;
        try{replica.read(broken,*client);}catch(const Invalid&){rejected=true;}
        CHECK(rejected);
    }
}
void checkFirefight(){
    // Start with an established front to exercise combat, fog, neutral
    // sites, aircraft, mining, missiles and protocols in a short test.
    Game g(-1,true,false,true,false,false,false,Faction::Seawall,Faction::Gale);
    g.begin();
    Projection projections[2];Replica receivers[2];
    auto west=Settings{}.make(g.factions[0],g.factions[1]);
    auto east=Settings{}.make(g.factions[1],g.factions[0]);
    for(int i:{0,1}){
        g.protocols[i].merit=5400;
        auto key=i?ProtocolId::Flare:ProtocolId::Survey;
        CHECK(g.learnProtocol(i,i?ProtocolId::Racks:ProtocolId::Aviation));
        CHECK(g.learnProtocol(i,key)&&g.castProtocol(i,key,{}));
        auto team=g.military(i);
        CHECK(g.give(team,{Act::Advance,{0,0}})>0);
        auto* barracks=g.first(i,K::Barracks);
        CHECK(barracks&&g.train(i,K::Rifle,barracks->id));
    }
    bool contact=false,damage=false,earned=false;
    std::size_t transferred=0,maxPacket=0;
    for(int t=1;t<=900&&g.winner<0;++t){
        g.tick();
        for(int i:{0,1}){
            auto& c=i?*east:*west;
            auto& sender=projections[i];
            if(t==394){sender.previous.clear();receivers[i]=Replica{};}
            Writer w;sender.sample(g,i);sender.write(w,g,i);
            transferred+=w.data.size();maxPacket=std::max(maxPacket,w.data.size());
            Reader r(w.data);receivers[i].read(r,c);r.done();
            CHECK(c.frame==g.frame&&c.sides[0].cash==g.sides[i].cash);
            CHECK(c.protocols[0].learned==g.protocols[i].learned);
            CHECK(c.military(0).size()==g.military(i).size());
            for(auto& u:g.entities){
                auto* local=c.find(u.id);
                CHECK((local!=nullptr)==g.hasIntel(i,u));
                if(!local)continue;
                CHECK(local->side==(u.side^i)&&local->kind==u.kind&&local->hp==u.hp);
                CHECK(local->queue.size()==(u.side==i?u.queue.size():0));
                if(local->side)contact=true;
                if(local->hp<u.maxHealth())damage=true;
            }
            earned|=c.sides[0].earned>0;
            c.sounds.clear();
        }
        g.sounds.clear();
    }
    CHECK(contact&&damage&&earned);
    std::cout<<"Both perspectives checked for "<<g.frame<<" ticks, "<<transferred/(2*g.frame)
        <<" bytes per player per tick, peak "<<maxPacket<<" bytes\n";
}
void checkRoomIsolation(){
    std::map<Peer,std::deque<Bytes>> mail;
    Host host(2,false,[&](Peer id,Bytes b){mail[id].push_back(std::move(b));});
    for(Peer p=1;p<=6;p++)host.connected(p,false);
    auto create=packet(Msg::Create,"海岸",Faction::Seawall,false,4000);
    auto room=[&](Peer id){
        RoomInfo info;Reader r(mail.at(id).back());CHECK(r.header()==Msg::Room);
        info.wire(r);r.done();return info;
    };
    for(Peer p:{1,3}){
        CHECK(host.receive(p,create));
        CHECK(host.receive(p+1,packet(Msg::Join,"海峡",Faction::Gale,room(p).code)));
    }
    CHECK(host.rooms()==2&&room(1).code!=room(3).code);
    CHECK(host.receive(5,create));
    auto error=[&](Peer p){
        Reader r(mail.at(p).back());CHECK(r.header()==Msg::Error);forge::pvp::Error e;r(e);return e;
    };
    CHECK(error(5)==forge::pvp::Error::Busy);
    auto second=room(2);
    CHECK(host.receive(6,packet(Msg::Resume,second.code,second.token)));
    CHECK(error(6)==forge::pvp::Error::Busy);
    mail.clear();
    auto line=packet(Msg::Say,"只发给我的对手");
    CHECK(host.receive(1,line)&&mail.size()==2&&mail.contains(1)&&mail.contains(2));
    CHECK(host.receive(1,line)&&error(1)==forge::pvp::Error::Rate&&mail[2].size()==1);
    auto ready=packet(Msg::Ready,true);
    for(Peer p=1;p<=4;p++)CHECK(host.receive(p,ready));
    for(int i=0;i<61;++i)host.step();
    mail.clear();host.disconnected(2);host.step();
    CHECK(Reader(mail.at(1).back()).header()==Msg::Waiting);
    CHECK(Reader(mail.at(3).back()).header()==Msg::Frame&&Reader(mail.at(4).back()).header()==Msg::Frame);
    CHECK(host.receive(3,packet(Msg::Surrender)));
    CHECK(Reader(mail.at(4).back()).header()==Msg::Result);
    CHECK(Reader(mail.at(1).back()).header()==Msg::Waiting);
    for(int i=0;i<22;i++)host.step();
    CHECK(host.receive(6,packet(Msg::Resume,second.code,second.token)));
    host.step();CHECK(Reader(mail.at(6).back()).header()==Msg::Frame);
    for(Peer p:{1,3,4,6})CHECK(host.receive(p,packet(Msg::Leave)));
    CHECK(host.rooms()==0);
}
void checkMatch(){
    std::map<Peer,std::deque<Bytes>> mail;
    Host host(1,true,[&](Peer id,Bytes b){mail[id].push_back(std::move(b));});
    auto last=[&](Peer id,Msg type){
        auto& queue=mail.at(id);Reader r(queue.back());CHECK(r.header()==type);return r;
    };
    auto room=[&](Peer id){RoomInfo i;auto r=last(id,Msg::Room);i.wire(r);r.done();return i;};
    auto create=packet(Msg::Create,"岸防",Faction::Seawall,false,6000);
    host.connected(1,true);host.connected(2,false);host.connected(3,false);
    CHECK(host.receive(2,create));last(2,Msg::Error);CHECK(host.rooms()==0);
    CHECK(host.receive(1,create));auto a=room(1);
    auto join=packet(Msg::Join,"岚翼",Faction::Gale,a.code);
    CHECK(host.receive(3,join));auto b=room(3);
    CHECK(a.token!=b.token&&b.seat==1&&a.seat==0&&b.rules.cash==6000);
    CHECK(host.receive(2,join));last(2,Msg::Error);
    auto say=packet(Msg::Say,"金矿旁边可以建精炼厂");
    CHECK(host.receive(3,say));auto t=last(1,Msg::Text);
    int seat;std::string line;t(seat,line);t.done();
    CHECK(seat==1&&line=="金矿旁边可以建精炼厂");
    auto ready=packet(Msg::Ready,true);
    host.receive(1,ready);host.receive(3,ready);
    for(int i=0;i<62;++i)host.step();
    last(1,Msg::Frame);last(3,Msg::Frame);
    host.disconnected(3);last(1,Msg::Waiting);
    host.connected(4,false);
    host.receive(4,packet(Msg::Resume,b.code,a.token));last(4,Msg::Error);
    for(int i=0;i<22;++i)host.step();
    host.receive(4,packet(Msg::Resume,b.code,b.token));
    host.step();last(1,Msg::Frame);last(4,Msg::Frame);
    host.receive(4,packet(Msg::Surrender));
    auto result=last(1,Msg::Result);int winner;Finish why;result(winner,why);
    CHECK(winner==0&&why==Finish::Conceded);
    // The winning peer lost the last packet, after the room had settled.
    // A reconnect must deliver the result even though the game was freed.
    host.disconnected(1);host.connected(5,true);
    CHECK(host.receive(5,packet(Msg::Resume,a.code,a.token)));
    result=last(5,Msg::Result);result(winner,why);result.done();
    CHECK(winner==0&&why==Finish::Conceded);
    host.receive(5,ready);host.receive(4,ready);
    for(int i=0;i<65;++i)host.step();
    last(4,Msg::Frame);host.disconnected(5);
    // Surrender can also arrive while the other seat is reconnecting.
    CHECK(host.receive(4,packet(Msg::Surrender)));
    host.connected(6,true);CHECK(host.receive(6,packet(Msg::Resume,a.code,a.token)));
    result=last(6,Msg::Result);result(winner,why);result.done();
    CHECK(winner==0&&why==Finish::Conceded);
    host.receive(6,ready);host.receive(4,ready);
    for(int i=0;i<65;++i)host.step();
    last(4,Msg::Frame);host.disconnected(6);
    for(int i=0;i<601;++i)host.step();
    result=last(4,Msg::Result);result(winner,why);
    CHECK(winner==0&&why==Finish::Disconnected);
    host.receive(4,packet(Msg::Leave));CHECK(host.rooms()==0);
}
int main(){
    try{
        checkOrders();
        checkProjection();
        checkFirefight();
        checkRoomIsolation();
        checkMatch();
        CHECK(validText("灯塔舰长",4)&&!validText("灯塔舰长",3)&&!validText("\xc0\x80",2)&&!validText("a\nb",5));
        std::cout<<"PvP authority checks passed\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
