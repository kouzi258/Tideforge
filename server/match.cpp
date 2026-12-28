#include "match.hpp"

namespace forge::pvp {
namespace {
constexpr int fps=20,grace=30*fps,maxTicks=2*60*60*fps;
int relative(int s,int winner){return winner==Game::simultaneousDraw?winner:s^winner;}
}
Host::Host(int capacity,bool localOnly,Send send):maxRooms(capacity),lan(localOnly),transmit(std::move(send)){}
void Host::connected(Peer id,bool loopback){guests[id].local=loopback;}
void Host::disconnected(Peer id){
    auto it=guests.find(id);
    if(it==guests.end())return;
    detach(it->second,false);
    guests.erase(it);
}
std::string Host::generate(int n){
    std::string result;
    std::uniform_int_distribution<int> pick(0,int(alphabet.size())-1);
    for(int i=0;i<n;++i)result+=alphabet[pick(random)];
    return result;
}
void Host::report(Match& m){
    for(int i:{0,1})if(auto& s=m.seats[i];s.peer){
        RoomInfo info{m.code,s.token,i,m.rules,{m.seats[0].player,m.seats[1].player}};
        Writer w(Msg::Room);info.wire(w);transmit(s.peer,w.finish());
    }
}
void Host::wait(Match& m){
    for(int i:{0,1})if(auto& s=m.seats[i];s.peer){
        auto& other=m.seats[1-i];
        transmit(s.peer,packet(Msg::Waiting,other.peer?0:(other.remaining+fps-1)/fps));
    }
}
void Host::detach(Guest& g,bool intentional){
    if(g.code.empty())return;
    auto it=matches.find(g.code);g.code.clear();
    if(it==matches.end())return;
    auto& m=it->second;auto& s=m.seats[g.seat];
    s.peer=0;s.player.connected=false;s.player.ready=false;
    m.countdown=0;
    if(m.live()&&!intentional){
        // Freeze both clocks, discard unacknowledged input and keep the
        // existing seat reserved. Disconnects share one finite grace budget.
        for(auto& seat:m.seats)seat.pending.clear();
        report(m);wait(m);return;
    }
    if(!intentional&&!m.game){
        s.remaining=15*fps;
        report(m);return;
    }
    s=Seat{};
    if(m.seats[1-g.seat].token.empty()){matches.erase(it);return;}
    if(m.live())finish(m,1-g.seat,Finish::Conceded);
    else report(m);
}
void Host::open(Guest& guest,Peer peer,Msg type,Reader& in){
    auto error=[&](Error value){transmit(peer,packet(Msg::Error,value));};
    require(guest.code.empty());
    if(now<guest.nextJoin){error(Error::Rate);return;}
    guest.nextJoin=now+fps/2;
    std::string code,token;
    Player newcomer;
    if(type==Msg::Resume){
        in(code,token);in.done();require(validCode(code)&&token.size()==32);
    }else{
        in(newcomer.name,newcomer.faction);
        require(validText(newcomer.name,nameLimit)&&newcomer.faction<=Faction::Gale);
        if(type==Msg::Join){in(code);in.done();require(validCode(code));}
    }
    if(type==Msg::Create){
        Settings config;config.wire(in);in.done();
        if(lan&&!guest.local){error(Error::LocalOnly);return;}
        if(matches.size()>=std::size_t(maxRooms)){error(Error::Busy);return;}
        do{code=generate(6);}while(matches.contains(code));
        auto& m=matches[code];m.code=code;m.rules=config;
    }
    auto it=matches.find(code);
    if(it==matches.end()){error(type==Msg::Resume?Error::Expired:Error::Missing);return;}
    auto& m=it->second;int seat=-1;
    if(type==Msg::Resume){
        for(int i:{0,1})if(m.seats[i].token==token){
            // After a one-way network failure the old socket can still be
            // timing out. Retry the same ticket without evicting a live peer.
            if(m.seats[i].peer){error(Error::Busy);return;}
            seat=i;
        }
        if(seat<0){error(Error::Expired);return;}
    }else{
        if(m.live()){error(Error::Started);return;}
        for(int i:{0,1})if(m.seats[i].token.empty()){seat=i;break;}
        if(seat<0){error(Error::Full);return;}
    }
    auto& s=m.seats[seat];
    guest.code=code;guest.seat=seat;s.peer=peer;
    if(type!=Msg::Resume){s.player=newcomer;s.token=generate(32);}
    s.player.connected=true;
    report(m);
    if(type==Msg::Resume&&m.live()){
        firstFrame(m,seat,true);
        wait(m);
    }else if(type==Msg::Resume&&s.result>=0){
        // The last transport may have failed between deciding the outcome
        // and delivering it. Only the original ticket gets its result back.
        transmit(peer,packet(Msg::Result,s.result,s.reason));
    }
}
bool Host::receive(Peer peer,std::span<const Byte> data){
    auto it=guests.find(peer);
    if(it==guests.end()||data.size()>maxUpload)return false;
    auto& guest=it->second;
    try{
        if(--guest.credit<0)return false;
        Reader in(data);U32 v;Msg type;in(v,type);
        if(v!=version){transmit(peer,packet(Msg::Error,Error::Version));return true;}
        process(peer,guest,type,in);
        return true;
    }catch(const Invalid&){return false;}
}
void Host::process(Peer peer,Guest& guest,Msg type,Reader& in){
    if(type==Msg::Ping){U32 timestamp;in(timestamp);in.done();transmit(peer,packet(Msg::Pong,timestamp));return;}
    if(type==Msg::Leave){in.done();detach(guest,true);return;}
    if(type==Msg::Create||type==Msg::Join||type==Msg::Resume){open(guest,peer,type,in);return;}
    auto it=matches.find(guest.code);
    require(it!=matches.end());
    auto& m=it->second;
    auto& self=m.seats[guest.seat];auto& foe=m.seats[1-guest.seat];
    switch(type){
    case Msg::Ready:{
        bool ready;in(ready);in.done();
        if(m.live())return;
        self.player.ready=ready;
        m.countdown=ready&&foe.peer&&foe.player.ready?3*fps:0;
        report(m);
        if(m.countdown)for(auto& s:m.seats)transmit(s.peer,packet(Msg::Countdown,3));
        break;
    }
    case Msg::Say:{
        std::string line;in(line);in.done();
        if(now-guest.lastChat<12){transmit(peer,packet(Msg::Error,Error::Rate));return;}
        require(validText(line,chatLimit));
        guest.lastChat=now;
        for(auto& s:m.seats)if(s.peer)transmit(s.peer,packet(Msg::Text,guest.seat,line));
        break;
    }
    case Msg::Input:{
        Action a;a.wire(in);in.done();
        if(!m.live()||!foe.peer)return;
        auto last=self.pending.empty()?self.ack:self.pending.back().seq;
        if(a.seq<=last)return;
        require(a.seq==last+1&&a.seq<=10000000&&self.pending.size()<96&&a.op<=Verb::Link);
        self.pending.push_back(std::move(a));
        break;
    }
    case Msg::Surrender:
        in.done();if(m.live())finish(m,1-guest.seat,Finish::Conceded);
        break;
    default:throw Invalid();
    }
}
void Host::finish(Match& m,int winner,Finish reason){
    m.game->winner=winner;
    for(int i:{0,1}){
        auto& s=m.seats[i];
        if(!s.peer&&s.remaining<=0){s=Seat{};continue;}
        if(!s.peer)s.remaining=std::min(s.remaining,15*fps);
        s.player.ready=false;s.pending.clear();
        s.view=Projection{};s.result=relative(i,winner);s.reason=reason;
    }
    report(m);
    for(auto& s:m.seats)if(s.peer)transmit(s.peer,packet(Msg::Result,s.result,s.reason));
    // Clients retain their own debrief. Do not keep a complete battlefield
    // or either player's delta history attached to an idle lobby.
    m.game.reset();
}
void Host::firstFrame(Match& m,int i,bool resume){
    auto& s=m.seats[i];
    transmit(s.peer,packet(Msg::Start,s.ack,resume));
    s.view.previous.clear();
    Writer w(Msg::Frame);w(s.ack,0);
    s.view.sample(*m.game,i);s.view.write(w,*m.game,i);
    transmit(s.peer,w.finish());
}
void Host::start(Match& m){
    m.game=m.rules.make(m.seats[0].player.faction,m.seats[1].player.faction);
    for(auto& s:m.seats){
        s.ack=0;s.pending.clear();s.view=Projection{};
        s.remaining=grace;s.player.ready=false;s.result=-1;
    }
    report(m);firstFrame(m,0,false);firstFrame(m,1,false);
}
void Host::play(Match& m){
    auto& g=*m.game;
    std::vector<std::pair<int,int>> feedback[2];
    // Alternate priority on conflicting same-tick orders. A long Shift
    // batch from one player cannot postpone the other player's first order.
    auto first=g.frame&1;
    for(int n=0;n<16&&(!m.seats[0].pending.empty()||!m.seats[1].pending.empty());++n){
        for(int i:{first,1-first}){
            auto& s=m.seats[i];if(s.pending.empty())continue;
            auto& a=s.pending.front();
            auto result=apply(g,i,a);s.ack=a.seq;
            if(!result.accepted||!result.created.empty())
                feedback[i].emplace_back(a.seq,result.created.empty()?0:result.created.back());
            s.pending.pop_front();
        }
    }
    g.tick();
    if(g.frame>=maxTicks||g.entities.size()>=maxId||g.houses.size()>=4096){
        finish(m,Game::simultaneousDraw,Finish::Limit);return;
    }
    for(int i:{0,1}){
        auto& s=m.seats[i];
        Writer w(Msg::Frame);w(s.ack,int(feedback[i].size()));
        for(auto& [seq,placed]:feedback[i])w(seq,placed);
        s.view.sample(g,i);s.view.write(w,g,i);transmit(s.peer,w.finish());
    }
    g.sounds.clear();
    if(g.winner>=0)finish(m,g.winner,Finish::Decided);
}
void Host::step(){
    ++now;
    for(auto& [id,g]:guests)g.credit=std::min(g.credit+4,100);
    for(auto it=matches.begin();it!=matches.end();){
        auto& m=it->second;
        try{
            if(m.live()){
                if(m.seats[0].peer&&m.seats[1].peer)play(m);
                else{
                    for(int i:{0,1})if(auto& s=m.seats[i];!s.peer&&--s.remaining<=0){
                        finish(m,1-i,Finish::Disconnected);break;
                    }
                    if(m.live()&&now%fps==0)wait(m);
                }
            }else{
                for(auto& s:m.seats)if(!s.peer&&!s.token.empty()&&--s.remaining<=0){s=Seat{};report(m);}
                if(m.countdown&&--m.countdown==0)start(m);
                else if(m.countdown&&m.countdown%fps==0)for(auto& s:m.seats)
                    transmit(s.peer,packet(Msg::Countdown,m.countdown/fps));
            }
        }catch(const Invalid&){
            // A match exceeding a projection budget must not stop other rooms.
            if(m.game)finish(m,Game::simultaneousDraw,Finish::Limit);
        }
        if(m.seats[0].token.empty()&&m.seats[1].token.empty())it=matches.erase(it);
        else ++it;
    }
}
}
